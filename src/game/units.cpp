// Tropas: recrutamento, ordens rapidas e IA por papel (corpo a corpo, distancia, cura, cerco)
#include <cmath>

#include "sim.h"

namespace simx {

static std::vector<Blocker> sBlockers;

int spawnUnit(World& w, int type, int team, int owner, Vec2 pos) {
    if (w.teamUnits(team) >= w.unitCap) return -1;
    for (int i = 0; i < MAX_UNITS; i++) {
        Unit& u = w.units[i];
        if (u.active) continue;
        const UnitDef& d = w.bal->units[type];
        u = Unit();
        u.active = true;
        u.id = w.newId();
        u.type = uint8_t(type);
        u.team = uint8_t(team);
        u.owner = int8_t(owner);
        u.body.pos = pos;
        u.body.w = d.w; u.body.h = d.h;
        u.hp = u.maxHp = d.hp;
        u.order = owner >= 0 ? w.heroes[owner].order : TroopOrder::Attack;
        int c = castleOfTeam(w, team);
        u.facing = int8_t(c >= 0 ? w.map->castles[size_t(c)].facing : 1);
        u.think = float(i % 6) * 0.05f;
        u.lastX = pos.x;
        // rota: tropa recrutada segue a rota mais proxima do heroi; ondas sao distribuidas pelo castelo
        const Map& m = *w.map;
        if (!m.lanes.empty()) {
            if (owner >= 0) {
                // recrutada: vai para a rota com menos tropas da equipe (empate: a mais perto do heroi)
                Vec2 hp = w.heroes[owner].body.pos;
                float bd = 1e9f;
                for (size_t l = 0; l < m.lanes.size(); l++) {
                    int n = 0;
                    for (auto& o : w.units) if (o.active && &o != &u && o.team == team && o.lane == int(l)) n++;
                    float near = 1e9f;
                    for (auto& p : m.lanes[l]) near = std::min(near, absf(p.x - hp.x) * 0.3f + absf(p.y - hp.y));
                    float dd = float(n) * 1000.f + near;
                    if (dd < bd) { bd = dd; u.lane = int8_t(l); }
                }
            } else u.lane = int8_t(w.teams[team].laneNext % int(m.lanes.size()));
        }
        return i;
    }
    return -1;
}

bool recruit(World& w, int slot, int type) {
    if (type < 0 || type >= UT_COUNT) return false;
    Hero& h = w.heroes[slot];
    const UnitDef& d = w.bal->units[type];
    if (h.gold < float(d.cost)) return false;
    if (w.teamUnits(h.team) >= w.unitCap) return false;
    int c = castleOfTeam(w, h.team);
    if (c < 0) return false;
    Vec2 pos = w.map->castles[size_t(c)].barracks;
    // quartel avancado mais proximo do heroi
    if (h.state == HeroState::Alive) {
        float bd = absf(pos.x - h.body.pos.x);
        for (auto& s : w.structs) {
            if (!s.active || !s.built || s.team != h.team || s.type != ST_BARRACKS) continue;
            float dd = absf(s.pos.x - h.body.pos.x);
            if (dd < bd) { bd = dd; pos = s.pos; }
        }
    }
    int u = spawnUnit(w, type, h.team, slot, pos);
    if (u < 0) return false;
    h.gold -= float(d.cost);
    w.emit(EV_RECRUIT, pos.x, pos.y, uint8_t(type), h.team, 0, h.slot);
    return true;
}

void commandTroops(World& w, int slot, TroopOrder order) {
    Hero& h = w.heroes[slot];
    h.order = order;
    for (auto& u : w.units) if (u.active && u.owner == slot) { u.order = order; u.think = 0; }
}

static Vec2 targetPos(const World& w, int kind, int idx) {
    if (kind == 1) { auto& h = w.heroes[idx]; return Vec2(h.body.pos.x, h.body.pos.y); }
    if (kind == 2) { auto& u = w.units[idx]; return u.body.pos; }
    if (kind == 3) { auto& s = w.structs[idx]; return s.pos; }
    if (kind == 4) return w.boss.pos;
    if (kind == 5) return w.creatures[idx].body.pos;
    return Vec2();
}
static bool targetValid(const World& w, int team, int kind, int idx) {
    if (idx < 0) return false;
    if (kind == 1) { auto& h = w.heroes[idx]; return h.active && h.state == HeroState::Alive && h.team != team && h.invuln <= 0.5f; }
    if (kind == 2) { auto& u = w.units[idx]; return u.active && u.team != team; }
    if (kind == 3) { auto& s = w.structs[idx]; return s.active && s.team != team; }
    if (kind == 4) return w.boss.alive() && !w.boss.resetting;
    if (kind == 5) return w.creatures[idx].active && !w.creatures[idx].resetting && w.creatures[idx].angryTeam == team;
    return false;
}
static float targetHalfW(const World& w, int kind, int idx) {
    if (kind == 1) return w.heroes[idx].body.w * 0.5f;
    if (kind == 2) return w.units[idx].body.w * 0.5f;
    if (kind == 3) return w.structs[idx].w * 0.5f;
    if (kind == 4) return w.boss.w * 0.5f;
    if (kind == 5) return w.creatures[idx].body.w * 0.5f;
    return 0;
}

static void chooseTarget(World& w, Unit& u, const UnitDef& d) {
    float aggro = u.retreating ? 40.f : std::max(w.bal->aggroRange, d.range + 20.f);
    u.targetKind = 0; u.targetIdx = -1;
    float best = 1e9f;
    Vec2 p = u.body.pos;
    if (d.role == UnitRole::Healer) return;
    bool siege = d.role == UnitRole::Siege;
    bool lobber = siege || d.role == UnitRole::Ranged;
    auto consider = [&](int kind, int idx, Vec2 tp, float bias, float maxDy = 48.f) {
        float dx = absf(tp.x - p.x), dy = absf(tp.y - p.y);
        if (dx > aggro || dy > maxDy) return;
        float score = dx + dy * 1.5f + bias;
        if (score < best) { best = score; u.targetKind = kind; u.targetIdx = idx; }
    };
    for (int i = 0; i < MAX_STRUCTS; i++) {
        auto& s = w.structs[i];
        if (!s.active || !w.isEnemy(s.team, u.team)) continue;
        float bias = siege ? -80.f : 30.f;
        if (w.bal->structs[s.type].blocks) bias -= 20.f;
        // torres do castelo ficam no alto da muralha: arqueiros e cerco alcancam por cima
        bool tower = s.type == ST_CTOWER;
        consider(3, i, s.pos, bias + (tower ? 40.f : 0.f), tower && lobber ? 190.f : 48.f);
    }
    // boss neutro: so entra na luta quem a propria equipe ja comecou (ou se ele esta colado)
    if (w.boss.alive() && !w.boss.resetting && u.team < MAX_TEAMS) {
        float bx = absf(w.boss.pos.x - p.x);
        if (w.boss.engaged[u.team] > 0 || bx < 40.f) consider(4, 0, w.boss.pos, 25.f, 64.f);
    }
    // monstro da selva: so quem a propria equipe provocou
    for (int i = 0; i < MAX_CREATURES; i++) {
        auto& c = w.creatures[i];
        if (c.active && !c.resetting && c.angryTeam == u.team && absf(c.body.pos.x - p.x) < 70.f) consider(5, i, c.body.pos, 20.f, 40.f);
    }
    for (int i = 0; i < MAX_HEROES; i++) {
        auto& h = w.heroes[i];
        if (!h.active || h.state != HeroState::Alive || !w.isEnemy(h.team, u.team)) continue;
        consider(1, i, h.body.pos, siege ? 60.f : (d.role == UnitRole::Reach ? -15.f : 0.f));
    }
    for (int i = 0; i < MAX_UNITS; i++) {
        auto& o = w.units[i];
        if (!o.active || !w.isEnemy(o.team, u.team)) continue;
        consider(2, i, o.body.pos, siege ? 60.f : 0.f);
    }
}

static void chooseGoal(World& w, Unit& u) {
    const Map& m = *w.map;
    int own = castleOfTeam(w, u.team);
    Vec2 home = own >= 0 ? m.castles[size_t(own)].barracks : u.body.pos;
    if (u.retreating) {
        // recua ate a bandeira aliada mais proxima na direcao de casa (ou o castelo)
        float dirHome = home.x >= u.body.pos.x ? 1.f : -1.f;
        Vec2 best = home; float bd = absf(home.x - u.body.pos.x);
        for (int f = 0; f < w.numFlags; f++) {
            const Flag& fl = w.flags[f];
            if (fl.owner != u.team) continue;
            float rel = (fl.pos.x - u.body.pos.x) * dirHome;
            if (rel < -20) continue;
            float d = absf(fl.pos.x - u.body.pos.x);
            if (d < bd) { bd = d; best = fl.pos; }
        }
        u.goalX = best.x; u.goalY = best.y;
        return;
    }
    TroopOrder ord = u.order;
    if (ord == TroopOrder::Follow) {
        if (u.owner >= 0 && w.heroes[u.owner].active && w.heroes[u.owner].state == HeroState::Alive) {
            const Hero& h = w.heroes[u.owner];
            float off = 18.f + float(u.id % 4) * 8.f;
            u.goalX = h.body.pos.x - h.facing * off;
            u.goalY = h.body.pos.y;
            return;
        }
        ord = TroopOrder::Defend;
    }
    if (ord == TroopOrder::Regroup) { u.goalX = home.x + float(int(u.id % 5) - 2) * 6.f; u.goalY = home.y; return; }
    if (ord == TroopOrder::Defend) {
        int best = -1; float bd = 1e9f;
        for (int f = 0; f < w.numFlags; f++) {
            const Flag& fl = w.flags[f];
            bool mine = fl.owner == u.team || (fl.owner == NO_TEAM && fl.capTeam == u.team);
            if (!mine) continue;
            float d = absf(fl.pos.x - u.body.pos.x) - (fl.contested ? 400.f : 0.f);
            if (d < bd) { bd = d; best = f; }
        }
        if (best >= 0) { u.goalX = w.flags[best].pos.x + float(int(u.id % 5) - 2) * 7.f; u.goalY = w.flags[best].pos.y; }
        else if (own >= 0 && !m.castles[size_t(own)].gates.empty()) {
            Vec2 g = m.castles[size_t(own)].gates[0];
            u.goalX = g.x + m.castles[size_t(own)].facing * 20.f; u.goalY = g.y;
        } else { u.goalX = home.x; u.goalY = home.y; }
        return;
    }
    // ataque: proxima bandeira que nao e nossa a caminho do castelo inimigo, depois portao e nucleo
    int et = enemyTargetTeam(w, u.team, u.body.pos.x);
    if (et < 0) { u.goalX = home.x; u.goalY = home.y; return; }
    const CastleDef& ec = m.castles[size_t(w.teams[et].castle)];
    float ecx = (ec.x1 + ec.x2) * 0.5f;
    float dir = ecx >= u.body.pos.x ? 1.f : -1.f;
    if (u.lane >= 0 && u.lane < int(m.lanes.size())) {
        Vec2 g = laneGoal(w, u, dir);
        if (g.x >= 0) { u.goalX = g.x; u.goalY = g.y; return; }
        // fim da rota: portao do castelo inimigo mais proximo desta rota (depois o nucleo)
        Vec2 end = dir > 0 ? m.lanes[size_t(u.lane)].back() : m.lanes[size_t(u.lane)].front();
        float bs = 1e9f; bool found = false;
        for (auto& s : w.structs) {
            if (!s.active || s.team != et || (s.type != ST_GATE && s.type != ST_REINFGATE && s.type != ST_CORE)) continue;
            float d = absf(s.pos.y - end.y) * 3.f + absf(s.pos.x - u.body.pos.x) + (s.type == ST_CORE ? 300.f : 0.f);
            if (d < bs) { bs = d; u.goalX = s.pos.x - dir * 10.f; u.goalY = s.pos.y; found = true; }
        }
        if (!found) { u.goalX = ec.core.x; u.goalY = ec.core.y; }
        return;
    }
    int bestF = -1; float bd = 1e9f;
    for (int f = 0; f < w.numFlags; f++) {
        const Flag& fl = w.flags[f];
        if (!canCapture(w, f, u.team)) continue;   // so a proxima bandeira neutra da frente de avanco
        float rel = (fl.pos.x - u.body.pos.x) * dir;
        if (rel < -60 || (fl.pos.x - ecx) * dir > 0) continue;
        float d = absf(fl.pos.x - u.body.pos.x) + absf(fl.pos.y - u.body.pos.y) * 0.5f;
        if (d < bd) { bd = d; bestF = f; }
    }
    if (bestF >= 0) { u.goalX = w.flags[bestF].pos.x; u.goalY = w.flags[bestF].pos.y; return; }
    float bestS = 1e9f; bool found = false;
    for (auto& s : w.structs) {
        if (!s.active || s.team != et || (s.type != ST_GATE && s.type != ST_REINFGATE && s.type != ST_CORE)) continue;
        float d = absf(s.pos.x - u.body.pos.x) + (s.type == ST_CORE ? 200.f : 0.f);
        if (d < bestS) { bestS = d; u.goalX = s.pos.x - dir * 10.f; u.goalY = s.pos.y; found = true; }
    }
    if (!found) { u.goalX = ec.core.x; u.goalY = ec.core.y; }
}

// proximo ponto da rota da tropa (segura na bandeira neutra da rota ate captura-la); x < 0 = fim
Vec2 laneGoal(const World& w, const Unit& uc, float dir) {
    Unit& u = const_cast<Unit&>(uc);
    const std::vector<Vec2>& L = w.map->lanes[size_t(u.lane)];
    int n = int(L.size());
    auto at = [&](int k) { return dir > 0 ? L[size_t(k)] : L[size_t(n - 1 - k)]; };
    if (u.laneStep < 0) {
        // entra na rota no primeiro ponto ainda a frente
        u.laneStep = int8_t(n);
        for (int k = 0; k < n; k++) if ((at(k).x - u.body.pos.x) * dir > -12.f) { u.laneStep = int8_t(k); break; }
    }
    while (u.laneStep < n) {
        Vec2 p = at(u.laneStep);
        for (int f = 0; f < w.numFlags; f++) {
            const Flag& fl = w.flags[f];
            if (absf(fl.pos.x - p.x) < 24 && absf(fl.pos.y - p.y) < 24 && fl.owner == NO_TEAM && canCapture(w, f, u.team)) return fl.pos;
        }
        bool reached = absf(p.x - u.body.pos.x) < 14.f && absf(p.y - u.body.pos.y) < 28.f;
        bool passed = (u.body.pos.x - p.x) * dir > 20.f && absf(p.y - u.body.pos.y) < 40.f;
        if (!reached && !passed) return p;
        u.laneStep++;
    }
    return Vec2(-1, -1);
}

// impulso territorial: +10% de dano por bandeira acima da equipe adversaria mais forte
static float momentum(const World& w, int team) {
    int mine = w.teams[team].flags, best = 0;
    for (int t = 0; t < MAX_TEAMS; t++) if (t != team && w.teams[t].active && !w.teams[t].eliminated) best = std::max(best, w.teams[t].flags);
    float m = 1.f + 0.1f * float(std::max(0, mine - best));
    if (w.teams[team].bossBuff > 0) m *= w.bal->boss.buffUnitDmg;   // Bencao do Colosso
    return m;
}

static void unitAttack(World& w, Unit& u, const UnitDef& d) {
    float dmg = d.attack * (u.boost > 0 ? 1.5f : 1.f) * momentum(w, u.team);
    Vec2 tp = targetPos(w, u.targetKind, u.targetIdx);
    if (d.role == UnitRole::Ranged || d.role == UnitRole::Siege) {
        Vec2 from(u.body.pos.x + u.facing * 6.f, u.body.pos.y - u.body.h + 4);
        Vec2 to(tp.x, tp.y - (u.targetKind == 3 ? w.structs[u.targetIdx].h * 0.5f : u.targetKind == 4 ? w.boss.h * 0.5f
                                : u.targetKind == 5 ? w.creatures[u.targetIdx].body.h * 0.5f : 10.f));
        float g = d.proj == PJ_ROCK ? 380.f : 220.f;
        float dx = to.x - from.x, dy = to.y - from.y;
        float t = std::max(0.2f, std::sqrt(dx * dx + dy * dy) / d.projSpeed);
        Vec2 v(dx / t, (dy - 0.5f * g * t * t) / t);
        int p = spawnProjectile(w, d.proj, u.team, -1, from, v, dmg);
        if (p >= 0) {
            w.projs[p].gravity = g;
            w.projs[p].structMult = d.structMult;
            w.projs[p].unitMult = d.unitMult;
            w.projs[p].fromUnit = true;
            if (d.role == UnitRole::Siege) w.projs[p].radius = 20;
        }
        return;
    }
    DmgInfo di;
    di.amount = dmg; di.team = u.team; di.srcHero = -1; di.srcX = u.body.pos.x;
    di.knockX = u.facing * (d.role == UnitRole::Heavy ? 150.f : 70.f);
    di.knockY = d.role == UnitRole::Heavy ? 60.f : 20.f;
    di.stun = d.role == UnitRole::Heavy ? 0.3f : 0.12f;
    di.structMult = d.structMult; di.unitMult = d.unitMult;
    di.fromUnit = true;
    w.emit(EV_SWING, u.body.pos.x, u.body.pos.y - 8, 255, 0, 0, u.type);
    if (u.targetKind == 1) damageHero(w, u.targetIdx, di);
    else if (u.targetKind == 2) damageUnit(w, u.targetIdx, di);
    else if (u.targetKind == 3) damageStruct(w, u.targetIdx, di);
    else if (u.targetKind == 4) damageBoss(w, di);
    else if (u.targetKind == 5) damageCreature(w, u.targetIdx, di);
}

void updateUnits(World& w) {
    const Balance& b = *w.bal;
    const Map& m = *w.map;
    collectBlockers(w, sBlockers);
    for (int i = 0; i < MAX_UNITS; i++) {
        Unit& u = w.units[i];
        if (!u.active) continue;
        const UnitDef& d = b.units[u.type];
        if (u.hurtFlash > 0) u.hurtFlash -= SIM_DT;
        if (u.hitstop > 0) { u.hitstop -= SIM_DT; continue; }   // parada de impacto
        u.animTime += SIM_DT;
        if (u.atkCd > 0) u.atkCd -= SIM_DT;
        if (u.boost > 0) u.boost -= SIM_DT;
        for (float& f : u.dmgFrom) if (f > 0) f -= SIM_DT;
        bool control = true;
        if (u.freeze > 0) { u.freeze -= SIM_DT; control = false; u.windup = 0; }
        else if (u.stun > 0) { u.stun -= SIM_DT; control = false; u.windup = 0; }

        // recuar com pouca vida e regenerar dentro do castelo
        // em cerco (perto de portao/nucleo inimigo) a tropa nao recua
        bool sieging = false;
        if (u.order == TroopOrder::Attack)
            for (auto& st : w.structs)
                if (st.active && w.isEnemy(st.team, u.team) && (st.type == ST_GATE || st.type == ST_CORE || st.type == ST_REINFGATE) &&
                    absf(st.pos.x - u.body.pos.x) < 220 && absf(st.pos.y - u.body.pos.y) < 64) { sieging = true; break; }
        if (!u.retreating && !sieging && u.hp < u.maxHp * b.retreatHp && d.role != UnitRole::Siege) { u.retreating = true; u.think = 0; }
        bool safe = inOwnCastle(w, u.team, u.body.pos.x);
        if (!safe && u.retreating)
            for (int f = 0; f < w.numFlags && !safe; f++)
                if (w.flags[f].owner == u.team && absf(w.flags[f].pos.x - u.body.pos.x) < 40 && absf(w.flags[f].pos.y - u.body.pos.y) < 40) safe = true;
        if (safe) {
            u.hp = std::min(u.maxHp, u.hp + u.maxHp * 0.06f * SIM_DT);
            if (u.retreating && u.hp > u.maxHp * 0.8f) { u.retreating = false; u.think = 0; }
        }

        int mx = 0;
        bool jump = false, down = false;
        if (u.body.onGround && u.body.vel.y >= 0) u.airX = -1;  // pousou: esquece o alvo do salto
        if (control) {
            u.think -= SIM_DT;
            if (u.think <= 0) {
                u.think = 0.3f + float(i % 5) * 0.03f;
                chooseTarget(w, u, d);
                chooseGoal(w, u);
            }
            if (u.targetKind && !targetValid(w, u.team, u.targetKind, u.targetIdx)) { u.targetKind = 0; u.targetIdx = -1; u.think = 0; }
            if (!u.targetKind && d.role != UnitRole::Healer) u.windup = 0;  // alvo sumiu no meio do golpe

            // curandeiro: cura o aliado mais ferido proximo
            bool busy = false;
            if (d.role == UnitRole::Healer) {
                int bestH = -1, bestU = -1; float worst = 0.95f;
                for (int j = 0; j < MAX_HEROES; j++) {
                    auto& h = w.heroes[j];
                    if (!h.active || h.state != HeroState::Alive || h.team != u.team) continue;
                    if (absf(h.body.pos.x - u.body.pos.x) > d.range || absf(h.body.pos.y - u.body.pos.y) > 50) continue;
                    float r = h.hp / h.maxHp;
                    if (r < worst) { worst = r; bestH = j; bestU = -1; }
                }
                for (int j = 0; j < MAX_UNITS; j++) {
                    auto& o = w.units[j];
                    if (!o.active || j == i || o.team != u.team) continue;
                    if (absf(o.body.pos.x - u.body.pos.x) > d.range || absf(o.body.pos.y - u.body.pos.y) > 50) continue;
                    float r = o.hp / o.maxHp;
                    if (r < worst) { worst = r; bestU = j; bestH = -1; }
                }
                if ((bestH >= 0 || bestU >= 0) && u.atkCd <= 0) {
                    float amt = d.heal * (u.boost > 0 ? 1.5f : 1.f);
                    Vec2 tp = bestH >= 0 ? w.heroes[bestH].body.pos : w.units[bestU].body.pos;
                    if (bestH >= 0) healHero(w, bestH, amt, -1); else healUnit(w, bestU, amt, -1);
                    w.emit(EV_HEAL, tp.x, tp.y - 12, 0, u.team);
                    u.atkCd = d.cooldown;
                    u.anim = 2; u.animTime = 0;
                    u.facing = int8_t(tp.x >= u.body.pos.x ? 1 : -1);
                    busy = true;
                }
            }

            if (u.targetKind) {
                Vec2 tp = targetPos(w, u.targetKind, u.targetIdx);
                float dx = tp.x - u.body.pos.x;
                float reach = d.range + targetHalfW(w, u.targetKind, u.targetIdx);
                float tH = u.targetKind == 3 ? w.structs[u.targetIdx].h : u.targetKind == 4 ? w.boss.h : 0.f;
                float ty = tp.y - tH * 0.5f;
                bool lob = d.role == UnitRole::Ranged || d.role == UnitRole::Siege;
                float dyLimit = lob ? 70.f : 22.f;
                if (lob && u.targetKind == 3 && w.structs[u.targetIdx].type == ST_CTOWER) dyLimit = 190.f;
                bool inRange = absf(dx) <= reach && absf(ty - u.body.pos.y) <= dyLimit + tH * 0.5f;
                if (inRange) {
                    busy = true;
                    u.facing = int8_t(dx >= 0 ? 1 : -1);
                    if (u.windup > 0) {
                        u.windup -= SIM_DT;
                        if (u.windup <= 0) { unitAttack(w, u, d); u.atkCd = d.cooldown; }
                    } else if (u.atkCd <= 0) {
                        u.windup = d.windup; u.anim = 2; u.animTime = 0;
                    }
                    // arqueiros mantem distancia
                    if (d.role == UnitRole::Ranged && absf(dx) < 40 && u.windup <= 0) mx = dx > 0 ? -1 : 1;
                } else if (!u.retreating) {
                    // perseguir ate um limite de distancia do objetivo
                    simx::NavIntent ni = navToward(m, u.body, tp.x, tp.y);
                    mx = ni.mx; jump = ni.jump; down = ni.down;
                    if (ni.landX >= 0 && jump) u.airX = ni.landX;
                    busy = true;
                }
            }
            if (!busy) {
                simx::NavIntent ni = navToward(m, u.body, u.goalX, u.goalY);
                if (!ni.arrived) { mx = ni.mx; jump = ni.jump; down = ni.down; if (ni.landX >= 0 && (jump || ni.mx)) u.airX = ni.landX; }
                if (ni.up) tryPortal(w, u.body, true);
            }
            if (mx != 0 && u.windup <= 0) u.facing = int8_t(mx);
            if (u.windup > 0) mx = 0;
        }

        // movimento
        float speed = d.speed * (u.boost > 0 ? 1.2f : 1.f);
        Body& bd = u.body;
        if (bd.launch > 0) { bd.launch -= SIM_DT; if (bd.onGround) bd.launch = 0; }
        if (!bd.onGround && bd.launch > 0) { mx = 0; control = false; }
        if (!bd.onGround && u.airX >= 0 && control) {
            float adx = u.airX - bd.pos.x;
            mx = absf(adx) < 3 ? 0 : (adx > 0 ? 1 : -1);
            speed = std::max(speed, 85.f);
        }
        if (control) bd.vel.x = approach(bd.vel.x, mx * speed, 900.f * SIM_DT);
        else if (bd.launch <= 0) bd.vel.x = approach(bd.vel.x, 0, 500.f * SIM_DT);
        if (control && bd.onGround) {
            if (down && jump) { bd.dropTimer = 0.25f; bd.pos.y += 1.5f; bd.onGround = false; }
            else if (jump) { bd.vel.y = -330.f; bd.onGround = false; w.emit(EV_JUMP, bd.pos.x, bd.pos.y, 1); }
        }
        // preso: tenta pular ou ataca o bloqueio a frente
        if (control && mx != 0) {
            if (absf(bd.pos.x - u.lastX) < 0.3f) u.stuck += SIM_DT; else u.stuck = 0;
            if (u.stuck > 0.6f) {
                Rect probe = bd.rect(); probe.x += mx * 6.f;
                for (int s = 0; s < MAX_STRUCTS; s++) {
                    auto& st = w.structs[s];
                    if (st.active && w.isEnemy(st.team, u.team) && st.rect().overlaps(probe)) { u.targetKind = 3; u.targetIdx = s; }
                }
                if (u.targetKind != 3 && bd.onGround) { bd.vel.y = -330.f; bd.onGround = false; u.airX = bd.pos.x + mx * 30.f; }
                u.stuck = 0;
            }
        }
        u.lastX = bd.pos.x;
        if (u.anim != 2 || u.animTime > 0.45f) u.anim = absf(bd.vel.x) > 8 ? 1 : 0;
        bd.vel.y = std::min(bd.vel.y + b.gravity * SIM_DT, b.maxFall);
        moveBody(bd, m, sBlockers, u.team, SIM_DT, true);
        if (bd.pos.y > m.pixelH() + 32) u.active = false;  // caiu do mapa
    }
    separateBodies(w);
}

}  // namespace simx
