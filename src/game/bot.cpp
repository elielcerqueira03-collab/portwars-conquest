// IA dos herois-bot: utilidade para escolher objetivos + micro de combate por classe.
// A dificuldade muda frequencia de decisao, tempo de reacao, uso de habilidades e coordenacao.
#include <cmath>
#include <cstdlib>

#include "sim.h"

namespace simx {

struct BotParams { float think, react, abilityRate, retreatHp; bool coordinate; bool smartRecruit; };

static BotParams paramsFor(Difficulty d) {
    switch (d) {
        case Difficulty::Easy: return {1.1f, 0.6f, 0.30f, 0.2f, false, false};
        case Difficulty::Hard: return {0.4f, 0.14f, 0.9f, 0.35f, true, true};
        default: return {0.65f, 0.32f, 0.62f, 0.38f, true, true};
    }
}

static uint16_t buttonForAbility(int slot) {
    switch (slot) {
        case AB_BASIC: return BTN_ATTACK;
        case AB_SKILL1: return BTN_SKILL1;
        case AB_SKILL2: return BTN_SKILL2;
        case AB_SPECIAL: return BTN_SPECIAL;
        default: return BTN_DEFEND;
    }
}

static int chooseRecruit(World& w, const Hero& h, const BotParams& p) {
    const Balance& b = *w.bal;
    const ClassDef& cd = b.classes[h.cls];
    int have[UT_COUNT] = {0};
    for (auto& u : w.units) if (u.active && u.team == h.team) have[u.type]++;
    float g = h.gold;
    if (!p.smartRecruit) {
        if (g >= b.units[UT_ARCHER].cost && (cd.attack < 18 || w.rng.chance(0.4f))) return UT_ARCHER;
        return g >= b.units[UT_SOLDIER].cost ? UT_SOLDIER : -1;
    }
    int et = enemyTargetTeam(w, h.team, h.body.pos.x);
    bool nearGate = false;
    if (et >= 0) {
        for (auto& s : w.structs)
            if (s.active && s.team == et && (s.type == ST_GATE || s.type == ST_REINFGATE) && absf(s.pos.x - h.body.pos.x) < 500) nearGate = true;
    }
    // em vantagem (ou partida avancada) guarda ouro para maquinas de cerco
    bool ahead = et >= 0 && w.teams[h.team].flags > w.teams[et].flags;
    bool siegeReady = cd.buildSpeed > 1.5f || cd.attack < 16.f;
    if ((nearGate || ahead || w.time > 210) && have[UT_SIEGE] < 2 && siegeReady) {
        if (g >= b.units[UT_SIEGE].cost) return UT_SIEGE;
        if (ahead || nearGate) return -1;
    }
    int total = 0; for (int t = 0; t < UT_COUNT; t++) total += have[t];
    if (total >= 4 && have[UT_HEALER] == 0 && g >= b.units[UT_HEALER].cost) return UT_HEALER;
    if (g >= b.units[UT_KNIGHT].cost && (cd.defense > 30 || cd.attack > 22 || w.rng.chance(0.45f))) return UT_KNIGHT;
    if (have[UT_ARCHER] * 2 < total + 1 && g >= b.units[UT_ARCHER].cost && (cd.attack < 15 || cd.speed > 95 || w.rng.chance(0.5f))) return UT_ARCHER;
    if (g >= b.units[UT_SPEAR].cost && w.rng.chance(0.5f)) return UT_SPEAR;
    if (g >= b.units[UT_SOLDIER].cost) return UT_SOLDIER;
    return -1;
}

static int chooseBuild(World& w, const Hero& h, int spot) {
    const Balance& b = *w.bal;
    const BuildSpot& sp = w.map->spots[size_t(spot)];
    float sup = w.teams[h.team].supplies;
    float cm = b.classes[h.cls].buildCost;
    auto afford = [&](int t) { return sup >= float(b.structs[t].cost) * cm; };
    if (sp.castle) {
        if (afford(ST_REINFGATE) && w.rng.chance(0.35f)) return ST_REINFGATE;
        if (afford(ST_ARCHERTOWER)) return ST_ARCHERTOWER;
        return -1;
    }
    int opts[6]; int n = 0;
    if (afford(ST_ARCHERTOWER)) opts[n++] = ST_ARCHERTOWER;
    if (afford(ST_BARRICADE)) opts[n++] = ST_BARRICADE;
    if (afford(ST_HEALPOST)) opts[n++] = ST_HEALPOST;
    if (afford(ST_MAGICTOWER)) opts[n++] = ST_MAGICTOWER;
    if (afford(ST_CATAPULT)) opts[n++] = ST_CATAPULT;
    if (afford(ST_BARRACKS) && w.rng.chance(0.3f)) opts[n++] = ST_BARRACKS;
    if (n == 0) return -1;
    return opts[w.rng.irange(0, n - 1)];
}

void botUpdate(World& w, int slot, BotBrain* all, InputCmd& out, std::vector<ActionCmd>& acts) {
    BotBrain& br = all[slot];
    Hero& h = w.heroes[slot];
    const Balance& b = *w.bal;
    Difficulty diff = w.settings.difficulty;
    if (!w.teams[h.team].ai && diff == Difficulty::Easy) diff = Difficulty::Normal;  // substitui humanos desconectados
    BotParams P = paramsFor(diff);
    out = InputCmd();
    out.seq = ++br.seq;
    auto press = [&](uint16_t bt) { if (!(br.lastButtons & bt)) out.buttons |= bt; };
    auto finish = [&]() { br.lastButtons = out.buttons; };

    if (h.state == HeroState::Eliminated) { finish(); return; }
    // desenvolvimento: PW_OLD_ARENA_BOT=<mascara de slots> usa o cerebro antigo nesses slots (para comparar)
    static const int oldMask = std::getenv("PW_OLD_ARENA_BOT") ? std::atoi(std::getenv("PW_OLD_ARENA_BOT")) : 0;
    if (w.settings.mode == GameMode::Arena && !(oldMask & (1 << slot))) { botArena(w, slot, all, out); return; }   // luta pura: cerebro proprio

    // recrutamento e construcao (tambem enquanto morto, no caso de recrutar)
    br.recruitCheck -= SIM_DT;
    if (br.recruitCheck <= 0) {
        br.recruitCheck = 2.0f + w.rng.range(0, 1.5f) + (diff == Difficulty::Easy ? 3.f : 0.f);
        int units = w.teamUnits(h.team);
        if (units < w.unitCap) {
            int ut = chooseRecruit(w, h, P);
            // guarda as duas ultimas vagas para maquinas de cerco quando a partida pede pressao no castelo
            int sieges = 0;
            for (auto& u : w.units) if (u.active && u.team == h.team && u.type == UT_SIEGE) sieges++;
            bool wantSiege = P.smartRecruit && sieges < 2 && (w.time > 170 || w.teams[h.team].flags >= 2);
            if (ut >= 0 && ut != UT_SIEGE && wantSiege && units >= w.unitCap - 2) ut = -1;
            if (ut >= 0) acts.push_back({ActionType::Recruit, uint8_t(ut), 0});
        }
        if (h.order != TroopOrder::Attack && w.rng.chance(0.5f)) acts.push_back({ActionType::Command, uint8_t(TroopOrder::Attack), 0});
    }

    if (h.state == HeroState::Dead) {
        br.classCheck -= SIM_DT;
        if (br.classCheck <= 0) {
            br.classCheck = 3.f;
            int have[CL_COUNT] = {0};
            for (auto& o : w.heroes) if (o.active && o.team == h.team && o.slot != h.slot) have[o.cls]++;
            if (P.smartRecruit && w.rng.chance(0.35f)) {
                int pick = w.rng.irange(0, CL_COUNT - 1);
                if (have[pick] == 0) acts.push_back({ActionType::ChangeClass, uint8_t(pick), 0});
            }
            Vec2 opts[16];
            int n = respawnOptions(w, h.team, opts, 16);
            int et = enemyTargetTeam(w, h.team, h.body.pos.x);
            if (n > 1 && et >= 0) {
                const CastleDef& ec = w.map->castles[size_t(w.teams[et].castle)];
                float ex = (ec.x1 + ec.x2) * 0.5f;
                int best = 0; float bd = 1e9f;
                for (int i = 0; i < n; i++) { float d = absf(opts[i].x - ex); if (d < bd) { bd = d; best = i; } }
                acts.push_back({ActionType::SpawnPoint, uint8_t(best), 0});
            }
        }
        finish();
        return;
    }

    Vec2 pos = h.body.pos;
    float hpR = h.hp / std::max(1.f, h.maxHp);

    br.buildCheck -= SIM_DT;
    if (br.buildCheck <= 0) {
        br.buildCheck = 1.5f + w.rng.range(0, 1.f);
        int spot = nearestSpot(w, pos.x, pos.y, 30);
        if (spot >= 0 && spotStructure(w, spot) < 0 && spotUsable(w, spot, h.team)) {
            float chance = 0.35f + 0.22f * b.classes[h.cls].buildSpeed;
            if (diff == Difficulty::Easy) chance -= 0.2f;
            if (chance > 0.95f) chance = 0.95f;
            if (chance < 0.1f) chance = 0.1f;
            if (w.rng.chance(chance)) {
                int st = chooseBuild(w, h, spot);
                if (st >= 0) acts.push_back({ActionType::Build, uint8_t(st), 0});
            }
        }
    }

    // ------------------------------------------------ escolha de objetivo (utilidade)
    br.think -= SIM_DT;
    if (br.think <= 0) {
        br.think = P.think * w.rng.range(0.8f, 1.2f);
        float best = -1e9f;
        int kind = 0, idx = -1; float gx = pos.x, gy = pos.y;
        auto offer = [&](float score, int k, int i, float x, float y) {
            if (score > best) { best = score; kind = k; idx = i; gx = x; gy = y; }
        };
        int ownC = castleOfTeam(w, h.team);
        const CastleDef* oc = ownC >= 0 ? &w.map->castles[size_t(ownC)] : nullptr;
        // em desvantagem numerica recua mais cedo
        int foesNear = 0, alliesNear = 0;
        for (int j = 0; j < MAX_HEROES; j++) {
            const Hero& o = w.heroes[j];
            if (j == slot || !o.active || o.state != HeroState::Alive || absf(o.body.pos.x - pos.x) > 170.f || absf(o.body.pos.y - pos.y) > 60.f) continue;
            if (o.team == h.team) alliesNear++; else if (w.isEnemy(o.team, h.team) && o.stealth <= 0) foesNear++;
        }
        const bool outnumbered = P.coordinate && foesNear > alliesNear + 1;
        if (oc && (hpR < P.retreatHp || (outnumbered && hpR < 0.65f))) {
            // recua para a bandeira aliada mais proxima na direcao de casa (cura no territorio) ou para o castelo
            float rx = oc->spawn.x, ry = oc->spawn.y, bd = absf(oc->spawn.x - pos.x);
            float dirHome = oc->spawn.x >= pos.x ? 1.f : -1.f;
            for (int f = 0; f < w.numFlags; f++) {
                const Flag& fl = w.flags[f];
                if (fl.owner != h.team || fl.contested || (fl.pos.x - pos.x) * dirHome < 40) continue;
                float d = absf(fl.pos.x - pos.x);
                if (d < bd) { bd = d; rx = fl.pos.x; ry = fl.pos.y; }
            }
            offer(1.0f, 4, -1, rx, ry);
        }
        // defender nucleo/portao sob ataque
        if (oc && w.teams[h.team].coreAlarm > 0) {
            float dd = absf(pos.x - oc->core.x);
            offer(0.85f - dd / 4000.f, 2, -1, oc->gates.empty() ? oc->core.x : oc->gates[0].x - oc->facing * 10.f, oc->core.y);
        }
        // briga perto: junta-se a um aliado que esta lutando
        if (P.coordinate && hpR > 0.6f)
            for (int j = 0; j < MAX_HEROES; j++) {
                const Hero& o = w.heroes[j];
                if (!o.active || o.state != HeroState::Alive || !w.isEnemy(o.team, h.team) || o.stealth > 0) continue;
                float d = absf(o.body.pos.x - pos.x) + absf(o.body.pos.y - pos.y) * 1.5f;
                if (d > (w.map->lanes.empty() ? 900.f : 2200.f)) continue;
                for (int k = 0; k < MAX_HEROES; k++) {
                    const Hero& al = w.heroes[k];
                    if (k == slot || !al.active || al.state != HeroState::Alive || al.team != h.team || absf(al.body.pos.x - o.body.pos.x) > 180.f || absf(al.body.pos.y - o.body.pos.y) > 60.f) continue;
                    offer(0.74f - d * (w.map->lanes.empty() ? 1.f : 0.5f) / 2600.f, 2, -1, o.body.pos.x, o.body.pos.y);
                }
            }
        // bandeiras
        // coordenacao: evita que dois bots aliados corram para a mesma bandeira
        int mates[MAX_FLAGS] = {0};
        if (P.coordinate && all)
            for (int j = 0; j < MAX_HEROES; j++)
                if (j != slot && w.heroes[j].active && w.heroes[j].team == h.team && w.heroes[j].bot &&
                    all[j].goalKind == 1 && all[j].goalIdx >= 0 && all[j].goalIdx < MAX_FLAGS)
                    mates[all[j].goalIdx]++;
        for (int f = 0; f < w.numFlags; f++) {
            const Flag& fl = w.flags[f];
            float d = absf(fl.pos.x - pos.x) + absf(fl.pos.y - pos.y) * 1.5f;
            // bandeira nossa sendo tomada: defende
            if (fl.owner == h.team && (fl.contested || fl.progress < 0.9f)) { offer(0.82f - d * (w.map->lanes.empty() ? 1.f : 0.5f) / 2200.f, 2, f, fl.pos.x, fl.pos.y); continue; }
            if (w.time >= b.comebackAfter && canRetake(w, f, h.team)) {
                int diffF = w.teams[fl.owner].flags - w.teams[h.team].flags;
                offer(0.6f - d / 2500.f + 0.06f * float(diffF) + (w.time >= siegeStart(w) && diffF > 0 ? 0.2f : 0.f) - float(mates[f]) * 0.04f + (hpR > 0.6f ? 0.04f : -0.2f), 1, f, fl.pos.x, fl.pos.y);
                continue;
            }
            if (!canCapture(w, f, h.team)) {
                // bandeira neutra que o inimigo esta tomando: vale ir disputar mesmo fora da nossa frente
                if (fl.owner == NO_TEAM && fl.capTeam != NO_TEAM && fl.capTeam != h.team && fl.progress > 0.2f)
                    offer(0.7f - d / 3000.f, 2, f, fl.pos.x, fl.pos.y);
                continue;
            }
            float s = 0.62f - d / 2500.f + (fl.owner == NO_TEAM ? 0.05f : 0.f) - float(mates[f]) * 0.15f;
            if (!P.coordinate) s += w.rng.range(-0.15f, 0.15f);
            offer(s, 1, f, fl.pos.x, fl.pos.y);
        }
        // empurrar para o castelo inimigo
        int et = enemyTargetTeam(w, h.team, pos.x);
        if (et >= 0) {
            int myF = w.teams[h.team].flags, enF = w.teams[et].flags;
            float s = 0.45f + 0.12f * float(myF - enF) + std::min(0.25f, w.time / 1200.f) + (hpR > 0.7f ? 0.05f : -0.2f);
            float tx = 0, ty = 0; bool found = false; float bd = 1e9f;
            for (auto& st : w.structs) {
                if (!st.active || st.team != et) continue;
                if (st.type != ST_GATE && st.type != ST_REINFGATE && st.type != ST_CORE) continue;
                float d = absf(st.pos.x - pos.x) + (st.type == ST_CORE ? 150.f : 0.f);
                if (d < bd) { bd = d; tx = st.pos.x; ty = st.pos.y; found = true; }
            }
            if (found) offer(s, 3, et, tx, ty);
        }
        const ClassDef& repairCd = b.classes[h.cls];
        if (repairCd.ab[AB_SKILL1].kind == AbKind::Repair || repairCd.buildSpeed > 1.5f) {
            for (auto& st : w.structs) {
                if (!st.active || st.team != h.team || st.hp > st.maxHp * 0.7f || !st.built) continue;
                float d = absf(st.pos.x - pos.x);
                if (d < 400) offer(0.7f - d / 2000.f, 7, -1, st.pos.x, st.pos.y);
            }
        }
        // boss neutro: disputa quando esta perto, com vida e (de preferencia) com aliados juntos
        const Boss& bo = w.boss;
        if (bo.alive() && !bo.resetting) {
            float d = absf(bo.pos.x - pos.x) + absf(bo.pos.y - pos.y) * 1.5f;
            if (d < 900.f) {
                int allies = 0, foes = 0;
                for (int j = 0; j < MAX_HEROES; j++) {
                    const Hero& o = w.heroes[j];
                    if (!o.active || o.state != HeroState::Alive || j == slot) continue;
                    bool going = all && o.bot && o.team == h.team && all[j].goalKind == 8;
                    if (!going && absf(o.body.pos.x - bo.pos.x) > 220.f) continue;
                    if (o.team == h.team) allies++; else foes++;
                }
                int troops = 0;
                for (auto& u : w.units) if (u.active && u.team == h.team && absf(u.body.pos.x - bo.pos.x) < 220.f) troops++;
                float hpB = bo.hp / std::max(1.f, bo.maxHp);
                float waited = std::min(0.3f, std::max(0.f, w.time - bo.nextSpawn) / 200.f);   // quanto mais tempo vivo, mais vale
                float s = 0.95f + waited - d / 2500.f + 0.14f * float(allies) + 0.03f * float(std::min(troops, 5)) +
                          (hpR > 0.6f ? 0.05f : -0.35f) + (hpB < 0.35f ? 0.22f : 0.f) + (foes > 0 ? 0.08f : 0.f);
                if (P.coordinate && allies == 0 && foes == 0 && hpB > 0.6f && troops < 3) s -= 0.1f;   // sozinho nao compensa
                offer(s, 8, -1, bo.pos.x, bo.pos.y);
            }
        }
        // monstros da selva: bencaos valem a ida; os pequenos quando nao ha nada melhor por perto
        for (int ci = 0; ci < MAX_CREATURES; ci++) {
            const Creature& c = w.creatures[ci];
            if (!c.active || c.resetting || c.type >= b.creatures.size()) continue;
            if (c.angryTeam != NO_TEAM && c.angryTeam != h.team && c.hp > c.maxHp * 0.3f) continue;
            const Balance::CreatureDef& cd = b.creatures[c.type];
            float d = absf(c.body.pos.x - pos.x) + absf(c.body.pos.y - pos.y) * 1.5f;
            if (d > 750.f) continue;
            bool has = (cd.buff == Balance::BUFF_EMBER && h.buffEmber > 0) || (cd.buff == Balance::BUFF_SAP && h.buffSap > 0) ||
                       (cd.buff == Balance::BUFF_ABYSS && w.teams[h.team].abyssBuff > 0);
            float val = cd.buff == Balance::BUFF_ABYSS ? 0.85f : cd.buff != Balance::BUFF_NONE ? 0.66f : 0.32f;
            if (has) val -= 0.4f;
            float s = val - d / 2200.f + (hpR > 0.6f ? 0.f : -0.45f) + (c.angryTeam == h.team ? 0.3f : 0.f);
            if (cd.big) {
                int allies = 0;
                for (int j = 0; j < MAX_HEROES; j++) {
                    const Hero& o = w.heroes[j];
                    if (j != slot && o.active && o.state == HeroState::Alive && o.team == h.team && absf(o.body.pos.x - c.body.pos.x) < 320.f) allies++;
                }
                s += 0.12f * float(allies) - (allies == 0 && h.level < 3 ? 0.35f : 0.f);
            }
            offer(s, 9, ci, c.body.pos.x, c.body.pos.y);
        }
        br.goalKind = kind; br.goalIdx = idx; br.goalX = gx; br.goalY = gy;
    }

    // ------------------------------------------------ percepcao de alvos proximos
    br.targetHero = -1; br.targetUnit = -1; br.targetStruct = -1;
    float bestD = 1e9f;
    for (int j = 0; j < MAX_HEROES; j++) {
        Hero& o = w.heroes[j];
        if (!o.active || o.state != HeroState::Alive || !w.isEnemy(o.team, h.team)) continue;
        if (o.stealth > 0 || o.hidden) continue;   // invisivel ou fora de cena: o bot nao ve
        float dx = absf(o.body.pos.x - pos.x), dy = absf(o.body.pos.y - pos.y);
        if (h.taunt > 0 && h.tauntSrc == j && dx < 200 && dy < 60) { br.targetHero = j; bestD = -1e9f; continue; }   // provocado
        // prioriza quem esta com pouca vida (vale "mais perto" na conta), nao so o mais proximo
        float score = (dx + dy) * (0.45f + 0.55f * clampf(o.hp / std::max(1.f, o.maxHp), 0.f, 1.f));
        if (dx < 160 && dy < 48 && score < bestD) { bestD = score; br.targetHero = j; }
    }
    bestD = 1e9f;
    if (br.targetHero < 0) {
        for (int j = 0; j < MAX_UNITS; j++) {
            Unit& u = w.units[j];
            if (!u.active || !w.isEnemy(u.team, h.team)) continue;
            float dx = absf(u.body.pos.x - pos.x), dy = absf(u.body.pos.y - pos.y);
            if (dx < 120 && dy < 40 && dx + dy < bestD) { bestD = dx + dy; br.targetUnit = j; }
        }
    }
    if (br.targetHero < 0 && br.targetUnit < 0) {
        float range = br.goalKind == 3 ? 140.f : 50.f;
        // castelo ainda fortificado (inicio da partida): portao/nucleo/torres so se nao houver outra estrutura
        bool fortified = w.time < b.fortifyUntil;
        int fallback = -1; float fbD = 1e9f;
        for (int j = 0; j < MAX_STRUCTS; j++) {
            Structure& s = w.structs[j];
            if (!s.active || !w.isEnemy(s.team, h.team)) continue;
            float dx = absf(s.pos.x - pos.x), dy = absf(s.pos.y - pos.y);
            if (dx >= range || dy >= 60) continue;
            bool castlePart = s.type == ST_GATE || s.type == ST_REINFGATE || s.type == ST_CORE || s.type == ST_CTOWER;
            if (fortified && castlePart) { if (dx < fbD) { fbD = dx; fallback = j; } continue; }
            if (dx < bestD) { bestD = dx; br.targetStruct = j; }
        }
        if (br.targetStruct < 0) br.targetStruct = fallback;
    }
    // indo ao boss: ele e o alvo, a menos que um heroi inimigo esteja colado
    bool targetBoss = false;
    if (br.goalKind == 8 && w.boss.alive() && !w.boss.resetting) {
        float bdx = absf(w.boss.pos.x - pos.x), bdy = absf(w.boss.pos.y - pos.y);
        bool heroClose = br.targetHero >= 0 && absf(w.heroes[br.targetHero].body.pos.x - pos.x) < 60.f;
        if (bdx < 170.f && bdy < 64.f && !heroClose) { targetBoss = true; br.targetHero = br.targetUnit = br.targetStruct = -1; }
    }
    // indo a um monstro da selva: ele vira o alvo quando perto
    int targetCreature = -1;
    if (br.goalKind == 9 && br.goalIdx >= 0 && br.goalIdx < MAX_CREATURES && w.creatures[br.goalIdx].active) {
        const Creature& c = w.creatures[br.goalIdx];
        float cdx = absf(c.body.pos.x - pos.x), cdy = absf(c.body.pos.y - pos.y);
        bool heroClose = br.targetHero >= 0 && absf(w.heroes[br.targetHero].body.pos.x - pos.x) < 60.f;
        if (cdx < 150.f && cdy < 48.f && !heroClose) { targetCreature = br.goalIdx; br.targetHero = br.targetUnit = br.targetStruct = -1; }
        br.goalX = c.body.pos.x; br.goalY = c.body.pos.y;
    }
    bool retreating = br.goalKind == 4;
    if (retreating && br.targetHero >= 0 && absf(w.heroes[br.targetHero].body.pos.x - pos.x) > 40) br.targetHero = -1;

    // ------------------------------------------------ movimento
    float tx = br.goalX, ty = br.goalY;
    bool haveTarget = false;
    Vec2 tp;
    float tHalf = 5;
    if (br.targetHero >= 0) { tp = w.heroes[br.targetHero].body.pos; haveTarget = true; }
    else if (br.targetUnit >= 0) { tp = w.units[br.targetUnit].body.pos; haveTarget = true; tHalf = w.units[br.targetUnit].body.w * 0.5f; }
    else if (br.targetStruct >= 0) { tp = w.structs[br.targetStruct].pos; haveTarget = true; tHalf = w.structs[br.targetStruct].w * 0.5f; }
    else if (targetBoss) { tp = w.boss.pos; haveTarget = true; tHalf = w.boss.w * 0.5f; }
    else if (targetCreature >= 0) { tp = w.creatures[targetCreature].body.pos; haveTarget = true; tHalf = w.creatures[targetCreature].body.w * 0.5f; }
    const AbilityDef& basicMove = b.classes[h.cls].ab[AB_BASIC];
    float engage = 14;
    if (basicMove.kind == AbKind::Projectile || basicMove.kind == AbKind::Rain || basicMove.kind == AbKind::Explosion)
        engage = (basicMove.proj == PJ_ARROW || basicMove.proj == PJ_CHARGED) ? 105.f : 90.f;
    else if (basicMove.kind == AbKind::Melee || basicMove.kind == AbKind::Slam)
        engage = b.classes[h.cls].speed > 90 ? 16.f : 12.f;
    else if (basicMove.kind == AbKind::Dash || basicMove.kind == AbKind::Spin || basicMove.kind == AbKind::Dodge)
        engage = 18.f;
    else engage = 40.f;
    int mx = 0; bool wantJump = false, wantDown = false, wantUp = false;
    if (h.body.onGround && h.body.vel.y >= 0) br.airX = -1;  // pousou
    if (haveTarget && !retreating) {
        float dx = tp.x - pos.x;
        float want = engage + tHalf;
        float side = dx >= 0 ? 1.f : -1.f;
        if (absf(dx) > want + 8) {
            NavIntent ni = navToward(*w.map, h.body, tp.x - side * want, tp.y);
            mx = ni.mx; wantJump = ni.jump; wantDown = ni.down; wantUp = ni.up;
            if (ni.landX >= 0 && ni.jump) br.airX = ni.landX;
        } else if (absf(dx) < want * 0.55f && engage > 20) {
            mx = dx > 0 ? -1 : 1;  // recua para manter distancia
        }
        if (absf(tp.y - pos.y) > 40 && h.body.onGround) {
            NavIntent ni = navToward(*w.map, h.body, tp.x, tp.y);
            mx = ni.mx; wantJump = ni.jump; wantDown = ni.down; wantUp = ni.up;
        }
    } else {
        NavIntent ni = navToward(*w.map, h.body, tx, ty);
        if (!ni.arrived) { mx = ni.mx; wantJump = ni.jump; wantDown = ni.down; wantUp = ni.up; if (ni.landX >= 0 && ni.jump) br.airX = ni.landX; }
        else if (br.goalKind == 1 || br.goalKind == 2) {
            // fica sobre a bandeira, balancando um pouco
            if ((w.tick / 20) % 4 == 0) mx = (w.tick / 80) % 2 ? 1 : -1;
        }
    }
    if (!h.body.onGround && br.airX >= 0) {
        float adx = br.airX - pos.x;
        mx = absf(adx) < 3 ? 0 : (adx > 0 ? 1 : -1);
    }
    // Pisao Sismico telegrafado: sai da area antes do golpe (mais confiavel nas dificuldades altas)
    if (targetBoss && w.boss.cast == BC_SLAM && absf(w.boss.pos.x - pos.x) < b.boss.slamRadius + 6.f &&
        w.boss.castLeft < 0.9f)
        mx = pos.x >= w.boss.pos.x ? 1 : -1;
    // preso
    if (mx != 0 && absf(pos.x - br.lastX) < 0.25f) br.stuck += SIM_DT; else br.stuck = 0;
    br.lastX = pos.x;
    if (br.stuck > 0.7f) { wantJump = true; br.stuck = 0; br.airX = pos.x + mx * 32.f; }

    if (wantUp) out.my = -1;   // portal
    if (wantJump) {
        if (wantDown) { out.my = 1; press(BTN_JUMP); }
        else { press(BTN_JUMP); br.jumpHold = 0.35f; }
    }
    if (br.jumpHold > 0) {
        br.jumpHold -= SIM_DT;
        if (h.body.vel.y < 0 && (br.lastButtons & BTN_JUMP)) out.buttons |= BTN_JUMP;
    }
    out.mx = int8_t(mx);

    // ------------------------------------------------ combate
    br.react -= SIM_DT;
    br.abilityTimer -= SIM_DT;
    if (br.blockHold > 0) {
        br.blockHold -= SIM_DT;
        // vira para o atacante antes de erguer a guarda (bloqueio so vale de frente)
        int bface = br.targetHero >= 0 ? (w.heroes[br.targetHero].body.pos.x >= pos.x ? 1 : -1) : h.facing;
        if (h.facing != bface && !h.blocking) out.mx = int8_t(bface);
        else { out.buttons |= BTN_DEFEND; out.mx = 0; }
    }
    // projetil inimigo vindo na direcao do bot: pula ou usa o dash (chance conforme a dificuldade)
    if (br.react <= 0 && br.blockHold <= 0) {
        for (int i = 0; i < MAX_PROJ; i++) {
            const Projectile& p = w.projs[i];
            if (!p.active || !w.isEnemy(p.team, h.team)) continue;
            float pdx = pos.x - p.pos.x, pdy = absf((pos.y - 12.f) - p.pos.y);
            if (absf(pdx) > 80.f || pdy > 20.f || pdx * p.vel.x <= 0) continue;
            if (w.rng.chance(P.abilityRate * 0.6f)) {
                if (h.body.onGround) { press(BTN_JUMP); br.jumpHold = 0.3f; }
                else if (h.dashCd <= 0 && h.airDashLeft > 0) { out.mx = int8_t(p.vel.x > 0 ? 1 : -1); press(BTN_DASH); }
            }
            br.react = P.react + 0.2f;
            break;
        }
    }
    if (haveTarget) {
        float dx = tp.x - pos.x, adx = absf(dx), ady = absf(tp.y - pos.y);
        int face = dx >= 0 ? 1 : -1;
        if (h.facing != face && adx > 4 && h.act < 0 && out.mx == 0) out.mx = int8_t(face);
        bool facingOk = h.facing == face;
        // defesa reativa contra herois atacando de perto
        if (br.targetHero >= 0 && br.react <= 0) {
            Hero& o = w.heroes[br.targetHero];
            if (o.act >= 0 && adx < 40 && ady < 24 && (pos.x - o.body.pos.x) * o.facing > 0 && w.rng.chance(P.abilityRate * 0.8f)) {
                if (b.classes[h.cls].ab[AB_DEFENSE].kind == AbKind::Block) br.blockHold = 0.45f;
                else if (h.cd[AB_DEFENSE] <= 0 && b.classes[h.cls].ab[AB_DEFENSE].kind != AbKind::Repair) { out.mx = int8_t(-face); press(BTN_DEFEND); }
                br.react = P.react + 0.3f;
            } else if (o.act >= 0) {
                br.react = P.react;
            }
            // dash: foge de golpe quando esta com pouca vida; fecha distancia na mesma altura
            float hpR = h.hp / std::max(1.f, h.maxHp);
            if (h.dashCd <= 0 && h.act < 0 && br.blockHold <= 0) {
                if (hpR < 0.35f && o.act >= 0 && adx < 40 && w.rng.chance(P.abilityRate * 0.5f)) {
                    out.mx = int8_t(-face); press(BTN_DASH);
                } else if (adx > 60 && adx < 140 && ady < 20 && h.body.onGround && engage < 30 && w.rng.chance(P.abilityRate * 0.3f)) {
                    out.mx = int8_t(face); press(BTN_DASH);
                }
            }
        }
        if (facingOk && br.blockHold <= 0) {
            const AbilityDef& basicAtk = b.classes[h.cls].ab[AB_BASIC];
            float basicRange = (basicAtk.kind == AbKind::Projectile || basicAtk.kind == AbKind::Rain || basicAtk.kind == AbKind::Explosion)
                                   ? 150.f + basicAtk.speed * 0.06f : 26.f + tHalf;
            if (adx < basicRange && ady < (basicRange > 60 ? 26.f : 22.f) && (w.tick + slot) % 3 == 0) press(BTN_ATTACK);
            if (br.abilityTimer <= 0) {
                br.abilityTimer = 0.3f;
                if (w.rng.chance(P.abilityRate)) {
                    const ClassDef& cd = b.classes[h.cls];
                    int nearEnemies = 0;
                    for (auto& u : w.units) if (u.active && w.isEnemy(u.team, h.team) && absf(u.body.pos.x - pos.x) < 45 && absf(u.body.pos.y - pos.y) < 30) nearEnemies++;
                    for (auto& o : w.heroes) if (o.active && o.state == HeroState::Alive && w.isEnemy(o.team, h.team) && absf(o.body.pos.x - pos.x) < 45 && absf(o.body.pos.y - pos.y) < 30) nearEnemies += 2;
                    int allies = 0;
                    for (auto& u : w.units) if (u.active && u.team == h.team && absf(u.body.pos.x - pos.x) < 80) allies++;
                    bool used = false;
                    for (int s = AB_SPECIAL; s >= AB_SKILL1 && !used; s--) {
                        if (h.cd[s] > 0) continue;
                        const AbilityDef& a = cd.ab[s];
                        switch (a.kind) {
                            case AbKind::Repair: {
                                bool damaged = false;
                                for (auto& st : w.structs)
                                    if (st.active && st.team == h.team && (!st.built || st.hp < st.maxHp * 0.9f) && absf(st.pos.x - pos.x) < 60) damaged = true;
                                if (damaged && !haveTarget) { press(buttonForAbility(s)); used = true; }
                                break;
                            }
                            case AbKind::Turret:
                                if (h.body.onGround && adx < 130) { press(buttonForAbility(s)); used = true; }
                                break;
                            case AbKind::SiegeBoost:
                                if (allies >= 2 || br.targetStruct >= 0) { press(buttonForAbility(s)); used = true; }
                                break;
                            case AbKind::Barrier:
                                if (hpR < 0.55f || nearEnemies >= 2) { press(buttonForAbility(s)); used = true; }
                                break;
                            case AbKind::Dodge:
                                if (adx < 32 || nearEnemies >= 2) {
                                    if (s == AB_DEFENSE) out.mx = int8_t(-face);
                                    press(buttonForAbility(s)); used = true;
                                }
                                break;
                            case AbKind::Spin:
                            case AbKind::Slam:
                            case AbKind::Explosion:
                                if (nearEnemies >= 2 || (br.targetStruct >= 0 && a.structMult > 1.3f)) { press(buttonForAbility(s)); used = true; }
                                break;
                            case AbKind::Rain:
                                if (adx < 160 || br.targetStruct >= 0) { press(buttonForAbility(s)); used = true; }
                                break;
                            case AbKind::Projectile:
                            case AbKind::Melee:
                                if (adx > 40 && adx < 200 && ady < 28) { press(buttonForAbility(s)); used = true; }
                                break;
                            case AbKind::Dash:
                                if (adx > 35 && adx < 150 && ady < 24) { press(buttonForAbility(s)); used = true; }
                                break;
                            case AbKind::Block:
                                if (hpR < 0.4f && a.value > 1.4f) { press(buttonForAbility(s)); used = true; }
                                break;
                            case AbKind::Power: {
                                // poderes proprios: alcance por tipo (projetil, investida, area ou torreta)
                                int code = h.cls * 2 + (s == AB_SKILL2 ? 1 : 0);
                                bool proj = code == CL_ELYEL * 2 || code == CL_YOHANN * 2 || code == CL_VITHUR * 2 || code == CL_DANYEL * 2;
                                bool gap = code == CL_ELYEL * 2 + 1 || code == CL_VITHUR * 2 + 1 || code == CL_LEONHART * 2 || code == CL_CAROLYNA * 2;
                                bool turret = code == CL_DANYEL * 2 + 1;
                                bool fire = false;
                                if (proj) fire = haveTarget && adx < 190 && ady < 26;
                                else if (gap) fire = haveTarget && adx > 26 && adx < 105 && ady < 22;
                                else if (turret) fire = h.body.onGround && (haveTarget ? adx < 140 : br.targetStruct >= 0);
                                else fire = (haveTarget && adx < 42 && ady < 26) || nearEnemies >= 3 || (br.targetStruct >= 0 && a.structMult > 1.3f);
                                if (fire) { press(buttonForAbility(s)); used = true; }
                                break;
                            }
                            case AbKind::Ultimate: {
                                // ultimate: heroi inimigo no alcance, varios inimigos juntos ou (Danyel/Brunor) cerco
                                bool siege = (h.cls == CL_DANYEL || h.cls == CL_BRUNOR) && br.targetStruct >= 0;
                                bool inRange = haveTarget && adx < (a.radius > 0 ? std::min(a.radius, 120.f) : 90.f) && ady < 40;
                                bool boss = w.boss.alive() && absf(w.boss.rect().cx() - pos.x) < 80.f && absf(w.boss.rect().cy() - pos.y) < 60.f;
                                if (nearEnemies >= 4 || inRange || siege || boss) { press(buttonForAbility(s)); used = true; }
                                break;
                            }
                            default: break;
                        }
                    }
                }
            }
        }
    }
    const ClassDef& supportCd = b.classes[h.cls];
    bool canRepair = supportCd.ab[AB_SKILL1].kind == AbKind::Repair || supportCd.buildSpeed > 1.5f;
    for (auto& st : w.structs) {
        if (!st.active || st.team != h.team) continue;
        if (absf(st.pos.x - pos.x) > 28 || absf(st.pos.y - pos.y) > 40) continue;
        if (!st.built || st.hp < st.maxHp * 0.9f) {
            out.buttons |= BTN_INTERACT;
            if (canRepair && h.cd[AB_SKILL1] <= 0 && !haveTarget) press(BTN_SKILL1);
            break;
        }
    }
    finish();
}

}  // namespace simx
