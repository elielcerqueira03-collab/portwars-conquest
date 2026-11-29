// Selva e engenhocas do mapa: monstros neutros em acampamentos (com bencaos para quem mata),
// portais ligados, geiseres que lancam para outra camada e alcapoes abertos por alavanca.
#include <cmath>
#include <cstdlib>

#include "sim.h"

namespace simx {

static std::vector<Blocker> sNoBlockers;

static const Balance::CreatureDef* campDef(const World& w, int camp) {
    if (!w.map || camp < 0 || camp >= int(w.map->camps.size())) return nullptr;
    int t = w.bal->creatureIndex(w.map->camps[size_t(camp)].type);
    return t >= 0 ? &w.bal->creatures[size_t(t)] : nullptr;
}

void setupJungle(World& w) {
    for (auto& c : w.creatures) c = Creature();
    for (auto& t : w.traps) t = TrapState();
    for (auto& o : w.trapOpen) o = 0;
    // Nina, a curandeira: aparece em momentos aleatorios (nao no treino) e cura todos os herois
    w.ninaNext = w.settings.mode == GameMode::Training ? -1.f : 150.f + w.rng.range(0.f, 90.f);
    if (const char* at = std::getenv("PW_NINA_AT")) w.ninaNext = float(std::atof(at));   // desenvolvimento: forca o horario
    if (std::getenv("PW_BUFFS")) {   // desenvolvimento: todas as bencaos no heroi 0 (ver os pets)
        w.heroes[0].buffEmber = w.heroes[0].buffSap = 999.f;
        w.teams[w.heroes[0].team].abyssBuff = w.teams[w.heroes[0].team].bossBuff = 999.f;
    }
    for (int i = 0; i < MAX_CREATURES; i++) {
        CampState& cs = w.camps[i];
        cs = CampState();
        const Balance::CreatureDef* d = campDef(w, i);
        cs.respawnAt = d ? d->firstSpawn : -1.f;
    }
}

static int nearestTeamHero(const World& w, int team, Vec2 p, float maxD) {
    int best = -1; float bd = maxD;
    for (int i = 0; i < MAX_HEROES; i++) {
        const Hero& h = w.heroes[i];
        if (!h.active || h.state != HeroState::Alive || h.team != team) continue;
        float d = absf(h.body.pos.x - p.x) + absf(h.body.pos.y - p.y) * 0.5f;
        if (d < bd) { bd = d; best = i; }
    }
    return best;
}

static void creatureDie(World& w, int idx, int team, int srcHero) {
    Creature& c = w.creatures[idx];
    const Balance::CreatureDef* d = campDef(w, c.camp);
    c.active = false;
    w.emit(EV_EXPLODE, c.body.pos.x, c.body.pos.y - c.body.h * 0.5f, uint8_t(clampf(c.body.w, 12, 60)), 1);
    w.emit(EV_UNIT_DIE, c.body.pos.x, c.body.pos.y, 255, CREATURE_TEAM);
    if (!d) return;
    w.camps[c.camp].respawnAt = w.time + d->respawn;
    w.camps[c.camp].announced = false;
    if (team < 0 || team >= MAX_TEAMS) return;
    int taker = (srcHero >= 0 && srcHero < MAX_HEROES && w.heroes[srcHero].active && w.heroes[srcHero].team == team)
                ? srcHero : nearestTeamHero(w, team, c.body.pos, 220.f);
    if (taker >= 0) {
        Hero& h = w.heroes[taker];
        h.gold = std::min(float(w.bal->goldMax), h.gold + float(d->gold));
        grantXp(w, h, float(d->xp));
        if (d->buff == Balance::BUFF_EMBER) h.buffEmber = d->buffTime;
        if (d->buff == Balance::BUFF_SAP) h.buffSap = d->buffTime;
        // quem estava junto ganha metade da experiencia
        for (int j = 0; j < MAX_HEROES; j++) {
            Hero& o = w.heroes[j];
            if (j == taker || !o.active || o.state != HeroState::Alive || o.team != team) continue;
            if (absf(o.body.pos.x - c.body.pos.x) < 200 && absf(o.body.pos.y - c.body.pos.y) < 120) grantXp(w, o, float(d->xp) * 0.5f);
        }
    }
    if (d->buff == Balance::BUFF_ABYSS) {
        w.teams[team].abyssBuff = d->buffTime;
        for (auto& h : w.heroes)
            if (h.active && h.team == team) { h.gold = std::min(float(w.bal->goldMax), h.gold + float(d->gold) * 0.5f); }
    }
    if (d->buff != Balance::BUFF_NONE || d->big) {
        GameEvent fe; fe.type = EV_CAMP_KILL; fe.a = uint8_t(team); fe.b = uint8_t(taker >= 0 ? taker : 255);
        fe.c = uint8_t(w.bal->creatureIndex(d->id)); fe.v = uint16_t(d->buffTime);
        w.feed.push_back(fe);
    }
}

bool damageCreature(World& w, int idx, DmgInfo d) {
    if (idx < 0 || idx >= MAX_CREATURES) return false;
    Creature& c = w.creatures[idx];
    if (!c.active || d.team >= MAX_TEAMS) return false;
    const Balance::CreatureDef* def = campDef(w, c.camp);
    float amt = d.amount * d.unitMult;
    bool near = def && absf(d.srcX - c.home.x) <= def->leash + 30.f;
    if (c.resetting && !near) amt *= 0.2f;   // puxado para longe: volta quase imune
    if (amt < 1) amt = 1;
    c.hp -= amt;
    c.hurtFlash = 0.12f;
    if (near) c.resetting = false;
    if (c.angryTeam == NO_TEAM || c.calm > 1.5f) c.angryTeam = d.team;
    c.calm = 0;
    if (d.srcHero >= 0 && d.srcHero < MAX_HEROES) w.heroes[d.srcHero].stats.damage += uint32_t(amt);
    if (!def || !def->big) c.body.vel.x += clampf(d.knockX, -60, 60) * 0.4f;
    w.emit(EV_HIT, c.body.pos.x, c.body.pos.y - c.body.h * 0.6f, 0, 2, uint16_t(amt));
    if (c.hp <= 0) creatureDie(w, idx, d.team, d.srcHero);
    return true;
}

static bool inArea(const Creature& c, const Balance::CreatureDef& d, Vec2 p) {
    return absf(p.x - c.home.x) <= d.leash + 24.f && absf(p.y - c.home.y) <= 52.f;
}

static void creatureAttack(World& w, int idx, const Balance::CreatureDef& d) {
    Creature& c = w.creatures[idx];
    DmgInfo di;
    di.amount = d.damage; di.team = CREATURE_TEAM; di.srcHero = -1; di.srcX = c.body.pos.x;
    di.knockX = 110; di.knockY = d.area > 0 ? 140 : 80; di.stun = d.area > 0 ? 0.3f : 0.12f; di.unitMult = 1.4f;
    float reach = c.body.w * 0.5f + d.range;
    if (d.area > 0) {
        float cx = c.body.pos.x + c.facing * reach * 0.6f;
        areaDamage(w, cx, c.body.pos.y - c.body.h * 0.4f, d.area, di, false);
        w.emit(EV_EXPLODE, cx, c.body.pos.y - 6, uint8_t(clampf(d.area * 0.6f, 10, 60)), 0);
    } else if (c.tgtKind == 1 && c.tgtIdx >= 0) {
        Hero& h = w.heroes[c.tgtIdx];
        if (absf(h.body.pos.x - c.body.pos.x) <= reach + 8 && absf(h.body.pos.y - c.body.pos.y) < 34) {
            di.knockX = (h.body.pos.x >= c.body.pos.x ? 1.f : -1.f) * di.knockX;
            damageHero(w, c.tgtIdx, di);
        }
    } else if (c.tgtKind == 2 && c.tgtIdx >= 0) {
        Unit& u = w.units[c.tgtIdx];
        if (u.active && absf(u.body.pos.x - c.body.pos.x) <= reach + 8 && absf(u.body.pos.y - c.body.pos.y) < 34) {
            di.knockX = (u.body.pos.x >= c.body.pos.x ? 1.f : -1.f) * di.knockX;
            damageUnit(w, c.tgtIdx, di);
        }
    }
    w.emit(EV_CAMP_ATTACK, c.body.pos.x, c.body.pos.y, uint8_t(idx));
}

static void updateCreatures(World& w) {
    const Map& m = *w.map;
    int n = std::min(int(m.camps.size()), MAX_CREATURES);
    for (int i = 0; i < n; i++) {
        Creature& c = w.creatures[i];
        CampState& cs = w.camps[i];
        const Balance::CreatureDef* dp = campDef(w, i);
        if (!dp) continue;
        const Balance::CreatureDef& d = *dp;
        if (!c.active) {
            if (cs.respawnAt < 0 || w.state == MatchState::Ended) continue;
            if (d.big && !cs.announced && w.time >= cs.respawnAt - 20.f) {
                cs.announced = true;
                GameEvent fe; fe.type = EV_CAMP_SPAWN; fe.c = uint8_t(w.bal->creatureIndex(d.id)); fe.v = uint16_t(std::max(0.f, cs.respawnAt - w.time));
                w.feed.push_back(fe);
            }
            if (w.time < cs.respawnAt) continue;
            c = Creature();
            c.active = true; c.camp = int8_t(i); c.type = uint8_t(w.bal->creatureIndex(d.id));
            c.home = m.camps[size_t(i)].at;
            c.body.pos = c.home; c.body.w = d.w; c.body.h = d.h;
            c.hp = c.maxHp = d.hp;
            c.facing = int8_t(c.home.x < m.pixelW() * 0.5f ? 1 : -1);
            c.think = float(i % 4) * 0.07f;
            cs.alive = true;
            w.emit(EV_EXPLODE, c.home.x, c.home.y - 8, 16, 1);
            continue;
        }
        if (c.hurtFlash > 0) c.hurtFlash -= SIM_DT;
        if (c.atkCd > 0) c.atkCd -= SIM_DT;
        c.animTime += SIM_DT;
        c.calm += SIM_DT;
        int mx = 0;
        float speed = d.speed;
        c.think -= SIM_DT;
        if (c.think <= 0 && c.angryTeam != NO_TEAM && !c.resetting) {
            c.think = 0.25f;
            c.tgtKind = 0; c.tgtIdx = -1;
            float best = 1e9f;
            for (int h = 0; h < MAX_HEROES; h++) {
                const Hero& hh = w.heroes[h];
                if (!hh.active || hh.state != HeroState::Alive || hh.team != c.angryTeam || !inArea(c, d, hh.body.pos)) continue;
                float dd = absf(hh.body.pos.x - c.body.pos.x) - 10.f;
                if (dd < best) { best = dd; c.tgtKind = 1; c.tgtIdx = int8_t(h); }
            }
            for (int u = 0; u < MAX_UNITS; u++) {
                const Unit& uu = w.units[u];
                if (!uu.active || uu.team != c.angryTeam || !inArea(c, d, uu.body.pos)) continue;
                float dd = absf(uu.body.pos.x - c.body.pos.x);
                if (dd < best) { best = dd; c.tgtKind = 2; c.tgtIdx = int8_t(u); }
            }
            if (c.tgtKind) c.calm = std::min(c.calm, 1.f);
            else if (c.calm > 2.5f) { c.resetting = true; c.angryTeam = NO_TEAM; c.windup = 0; }
        }
        if (c.resetting) {
            float dx = c.home.x - c.body.pos.x;
            if (absf(dx) > 2) { mx = dx > 0 ? 1 : -1; speed *= 1.6f; }
            c.hp = std::min(c.maxHp, c.hp + c.maxHp * 0.25f * SIM_DT);
            if (absf(dx) <= 2 && c.hp >= c.maxHp) { c.resetting = false; c.tgtKind = 0; }
        } else if (c.tgtKind) {
            Vec2 tp = c.tgtKind == 1 ? w.heroes[c.tgtIdx].body.pos : w.units[c.tgtIdx].body.pos;
            bool ok = c.tgtKind == 1 ? (w.heroes[c.tgtIdx].active && w.heroes[c.tgtIdx].state == HeroState::Alive)
                                     : w.units[c.tgtIdx].active;
            if (!ok) { c.tgtKind = 0; c.think = 0; }
            else {
                float dx = tp.x - c.body.pos.x;
                float reach = c.body.w * 0.5f + d.range + 4.f;
                if (c.windup <= 0) c.facing = int8_t(dx >= 0 ? 1 : -1);
                if (c.windup > 0) {
                    c.windup -= SIM_DT;
                    if (c.windup <= 0) { creatureAttack(w, i, d); c.atkCd = d.cooldown; }
                } else if (absf(dx) <= reach && absf(tp.y - c.body.pos.y) < 36) {
                    if (c.atkCd <= 0) { c.windup = d.windup; c.anim = 2; c.animTime = 0; }
                } else mx = dx > 0 ? 1 : -1;
            }
        } else if (absf(c.body.pos.x - c.home.x) > 3) {
            mx = c.home.x > c.body.pos.x ? 1 : -1;   // volta ao lugar
        }
        // nunca sai da propria area
        if ((mx > 0 && c.body.pos.x > c.home.x + d.leash) || (mx < 0 && c.body.pos.x < c.home.x - d.leash)) mx = 0;
        if (c.windup > 0) mx = 0;
        Body& b = c.body;
        b.vel.x = approach(b.vel.x, mx * speed, 600.f * SIM_DT);
        b.vel.y = std::min(b.vel.y + w.bal->gravity * SIM_DT, w.bal->maxFall);
        moveBody(b, m, sNoBlockers, CREATURE_TEAM, SIM_DT, true);
        if (c.anim != 2 || c.animTime > 0.5f) c.anim = absf(b.vel.x) > 6 ? 1 : 0;
        if (b.pos.y > m.pixelH() + 32) { b.pos = c.home; b.vel = Vec2(); }
    }
}

// ---------------------------------------------------------------- engenhocas

static bool nearPoint(const Body& b, Vec2 p, float rx, float ry) {
    return absf(b.pos.x - p.x) <= rx && absf(b.pos.y - p.y) <= ry;
}

bool tryPortal(World& w, Body& b, bool unit) {
    if (b.portalCd > 0) return false;
    for (auto& p : w.map->portals) {
        Vec2 from, to;
        if (nearPoint(b, p.a, 10, 18)) { from = p.a; to = p.b; }
        else if (nearPoint(b, p.b, 10, 18)) { from = p.b; to = p.a; }
        else continue;
        b.pos = to; b.vel = Vec2(); b.onGround = false; b.portalCd = 1.0f; b.launch = 0;
        w.emit(EV_PORTAL, from.x, from.y, unit ? 1 : 0);
        w.emit(EV_PORTAL, to.x, to.y, unit ? 1 : 0);
        return true;
    }
    return false;
}

static void tryPad(World& w, Body& b) {
    if (!b.onGround || b.launch > 0) return;
    for (auto& p : w.map->pads) {
        if (!nearPoint(b, p.at, 9, 2)) continue;
        float g = w.bal->gravity;
        float dx = p.to.x - p.at.x, dy = p.to.y - p.at.y;     // dy < 0: alvo acima
        float apex = std::max(0.f, -dy) + 44.f;
        float vy = -std::sqrt(2.f * g * apex);
        float tUp = -vy / g;
        float tDown = std::sqrt(2.f * std::max(8.f, apex + dy) / g);
        b.vel = Vec2(dx / (tUp + tDown), vy);
        b.onGround = false; b.pos.y -= 1.f;
        b.launch = tUp + tDown + 0.1f;
        w.emit(EV_LAUNCH, p.at.x, p.at.y);
        return;
    }
}

void hitLevers(World& w, const Rect& box) {
    for (size_t i = 0; i < w.map->traps.size() && i < size_t(MAX_TRAPS); i++) {
        TrapState& t = w.traps[i];
        if (t.cd > 0) continue;
        Vec2 lv = w.map->traps[i].lever;
        Rect r(lv.x - 6, lv.y - 16, 12, 16);
        if (!r.overlaps(box)) continue;
        t.open = 3.0f; t.cd = 9.0f;
        w.trapOpen[i] = 1;
        const TrapDef& td = w.map->traps[i];
        w.emit(EV_TRAP, float((td.x0 + td.x1 + 1) * TILE) * 0.5f, float(td.row * TILE), uint8_t(i), 1);
    }
}

static void updateNina(World& w) {
    if (w.ninaNext < 0 || w.time < w.ninaNext || w.state == MatchState::Ended) return;
    w.ninaNext = w.time + w.rng.range(150.f, 270.f);
    for (int i = 0; i < MAX_HEROES; i++) {
        Hero& h = w.heroes[i];
        if (!h.active || h.state != HeroState::Alive) continue;
        h.hp = std::min(h.maxHp, h.hp + h.maxHp * 0.6f);   // cura 60% da vida de todos, das duas equipes
        w.emit(EV_HEAL, h.body.pos.x, h.body.pos.y - 12, 0, h.team);
    }
    w.emit(EV_NINA, w.map->pixelW() * 0.5f, 0);
    GameEvent fe; fe.type = EV_NINA;
    w.feed.push_back(fe);
}

void updateJungle(World& w) {
    const Map& m = *w.map;
    updateNina(w);
    m.setTraps(w.trapOpen);
    // alcapoes
    for (size_t i = 0; i < m.traps.size() && i < size_t(MAX_TRAPS); i++) {
        TrapState& t = w.traps[i];
        if (t.cd > 0) t.cd -= SIM_DT;
        if (t.open > 0) {
            t.open -= SIM_DT;
            if (t.open <= 0) {
                t.open = 0; w.trapOpen[i] = 0;
                const TrapDef& td = m.traps[i];
                w.emit(EV_TRAP, float((td.x0 + td.x1 + 1) * TILE) * 0.5f, float(td.row * TILE), uint8_t(i), 0);
            }
        }
    }
    // bencaos
    for (int t = 0; t < MAX_TEAMS; t++) if (w.teams[t].abyssBuff > 0) w.teams[t].abyssBuff = std::max(0.f, w.teams[t].abyssBuff - SIM_DT);
    for (int i = 0; i < MAX_HEROES; i++) {
        Hero& h = w.heroes[i];
        if (!h.active) continue;
        if (h.buffEmber > 0) h.buffEmber = std::max(0.f, h.buffEmber - SIM_DT);
        if (h.buffSap > 0) h.buffSap = std::max(0.f, h.buffSap - SIM_DT);
        if (h.body.portalCd > 0) h.body.portalCd -= SIM_DT;
        if (h.state != HeroState::Alive) continue;
        if (h.buffSap > 0) h.hp = std::min(h.maxHp, h.hp + h.maxHp * w.bal->sapRegen * SIM_DT);
        // portal: CIMA dentro do portal (humano precisa soltar e apertar de novo)
        if (h.input.my < 0 && (h.upPressed || h.bot) && h.stun <= 0 && h.freeze <= 0) tryPortal(w, h.body, false);
        tryPad(w, h.body);
    }
    for (int i = 0; i < MAX_UNITS; i++) {
        Unit& u = w.units[i];
        if (!u.active) continue;
        if (u.body.portalCd > 0) u.body.portalCd -= SIM_DT;
        tryPad(w, u.body);
    }
    if (!m.camps.empty()) updateCreatures(w);
}

}  // namespace simx
