// Castelos, fortificacoes, construcao, reparo e torres automaticas
#include <cmath>

#include "sim.h"

namespace simx {

int castleOfTeam(const World& w, int team) {
    if (team < 0 || team >= MAX_TEAMS) return -1;
    return w.teams[team].castle;
}

bool inOwnCastle(const World& w, int team, float x) {
    int c = castleOfTeam(w, team);
    if (c < 0) return false;
    const CastleDef& cd = w.map->castles[size_t(c)];
    return x >= cd.x1 && x <= cd.x2;
}

int enemyTargetTeam(const World& w, int team, float x) {
    int best = -1;
    float bd = 1e9f;
    for (int t = 0; t < MAX_TEAMS; t++) {
        if (t == team || !w.teams[t].active || w.teams[t].eliminated) continue;
        int c = w.teams[t].castle;
        if (c < 0) continue;
        const CastleDef& cd = w.map->castles[size_t(c)];
        float d = absf((cd.x1 + cd.x2) * 0.5f - x);
        if (d < bd) { bd = d; best = t; }
    }
    return best;
}

int spawnStruct(World& w, int type, int team, Vec2 pos, bool built, int spot, int castle) {
    for (int i = 0; i < MAX_STRUCTS; i++) {
        Structure& s = w.structs[i];
        if (s.active) continue;
        const StructDef& d = w.bal->structs[type];
        s = Structure();
        s.active = true;
        s.id = w.newId();
        s.type = uint8_t(type);
        s.team = uint8_t(team);
        s.pos = pos;
        s.w = d.w; s.h = d.h;
        s.maxHp = d.hp;
        s.built = built;
        s.progress = built ? 1.f : 0.f;
        s.hp = built ? d.hp : d.hp * 0.15f;
        s.spot = spot;
        s.castle = castle;
        s.cd = 1.f + float(i % 5) * 0.2f;
        return i;
    }
    return -1;
}

void setupCastles(World& w) {
    const Map& m = *w.map;
    for (size_t c = 0; c < m.castles.size(); c++) {
        const CastleDef& cd = m.castles[c];
        int t = cd.team;
        if (t < 0 || t >= MAX_TEAMS || !w.teams[t].active) continue;
        w.teams[t].castle = int(c);
        auto scaled = [&](int i) { if (i >= 0 && m.structHpMult != 1.f) { w.structs[i].maxHp *= m.structHpMult; w.structs[i].hp = w.structs[i].maxHp; } };
        w.teams[t].coreStruct = spawnStruct(w, ST_CORE, t, cd.core, true, -1, int(c));
        scaled(w.teams[t].coreStruct);
        for (auto& g : cd.gates) scaled(spawnStruct(w, ST_GATE, t, g, true, -1, int(c)));
        for (auto& tw : cd.towers) scaled(spawnStruct(w, ST_CTOWER, t, tw, true, -1, int(c)));
    }
}

int nearestSpot(const World& w, float x, float y, float maxDist) {
    int best = -1;
    float bd = maxDist;
    for (size_t i = 0; i < w.map->spots.size(); i++) {
        const BuildSpot& s = w.map->spots[i];
        float dx = absf(s.pos.x - x), dy = absf(s.pos.y - y);
        if (dy > 28 || dx > bd) continue;
        bd = dx; best = int(i);
    }
    return best;
}

int spotStructure(const World& w, int spot) {
    for (int i = 0; i < MAX_STRUCTS; i++)
        if (w.structs[i].active && w.structs[i].spot == spot) return i;
    return -1;
}

bool spotUsable(const World& w, int spot, int team) {
    if (spot < 0 || spot >= int(w.map->spots.size())) return false;
    const BuildSpot& s = w.map->spots[size_t(spot)];
    if (s.flag >= 0) return w.flags[s.flag].owner == team;
    return s.team == team;
}

bool buildAt(World& w, int slot, int type, int* fail) {
    auto setFail = [&](int f) { if (fail) *fail = f; return f == BF_OK; };
    Hero& h = w.heroes[slot];
    if (type < ST_FIRST_BUILDABLE || type >= ST_COUNT) return setFail(BF_NO_SPOT);
    if (h.state != HeroState::Alive) return setFail(BF_DEAD);
    int spot = nearestSpot(w, h.body.pos.x, h.body.pos.y, 30);
    if (spot < 0) return setFail(BF_NO_SPOT);
    if (spotStructure(w, spot) >= 0) return setFail(BF_OCCUPIED);
    if (!spotUsable(w, spot, h.team)) return setFail(BF_TERRITORY);
    const StructDef& d = w.bal->structs[type];
    if (d.castleOnly && !w.map->spots[size_t(spot)].castle) return setFail(BF_CASTLE_ONLY);
    float cost = float(d.cost) * w.bal->classes[h.cls].buildCost;
    TeamState& ts = w.teams[h.team];
    if (ts.supplies < cost) return setFail(BF_SUPPLIES);
    int si = spawnStruct(w, type, h.team, w.map->spots[size_t(spot)].pos, false, spot, -1);
    if (si < 0) return setFail(BF_OCCUPIED);
    ts.supplies -= cost;
    w.structs[si].builder = int8_t(slot);
    w.emit(EV_BUILD_START, w.structs[si].pos.x, w.structs[si].pos.y, uint8_t(type), h.team);
    return setFail(BF_OK);
}

void repairNearby(World& w, Hero& h, float dt) {
    if (h.state != HeroState::Alive || !(h.input.buttons & BTN_INTERACT)) { h.interactHeld = 0; return; }
    h.interactHeld += dt;
    const Balance& b = *w.bal;
    TeamState& ts = w.teams[h.team];
    for (int i = 0; i < MAX_STRUCTS; i++) {
        Structure& s = w.structs[i];
        if (!s.active || s.team != h.team || !s.built || s.hp >= s.maxHp) continue;
        Rect r = s.rect();
        if (absf(r.cx() - h.body.pos.x) > r.w * 0.5f + 20 || absf(r.cy() - (h.body.pos.y - 10)) > r.h * 0.5f + 24) continue;
        const ClassDef& cd = b.classes[h.cls];
        float rate = b.repairRate * (0.7f + 0.45f * cd.buildSpeed);
        if (cd.ab[AB_SKILL1].kind == AbKind::Repair && h.cd[AB_SKILL1] <= 0) rate *= 1.35f;
        float amount = std::min(rate * dt, s.maxHp - s.hp);
        float cost = amount * b.repairCostPerHp;
        if (ts.supplies < cost) return;
        ts.supplies -= cost;
        healStruct(w, i, amount, h.slot);
        if (w.tick % 10 == 0) w.emit(EV_HEAL, r.cx(), r.y + 4, 2, h.team);
        return;
    }
}

static bool findTarget(World& w, const Structure& s, const StructDef& d, bool preferStructs, Vec2& out) {
    float range = d.range;
    float bestD = 1e9f;
    bool found = false;
    Vec2 muzzle(s.pos.x, s.pos.y - s.h + 4);
    if (preferStructs) {
        for (auto& o : w.structs) {
            if (!o.active || !w.isEnemy(o.team, s.team)) continue;
            float dx = absf(o.pos.x - s.pos.x);
            if (dx > range || absf(o.pos.y - s.pos.y) > range * 0.6f) continue;
            if (dx < bestD) { bestD = dx; out = Vec2(o.pos.x, o.pos.y - o.h * 0.5f); found = true; }
        }
        if (found) return true;
    }
    for (auto& h : w.heroes) {
        if (!h.active || h.state != HeroState::Alive || !w.isEnemy(h.team, s.team)) continue;
        float dx = absf(h.body.pos.x - s.pos.x), dy = absf(h.body.pos.y - 10 - muzzle.y);
        if (dx > range || dy > range * 0.6f) continue;
        if (dx < bestD) { bestD = dx; out = Vec2(h.body.pos.x, h.body.pos.y - 10); found = true; }
    }
    for (auto& u : w.units) {
        if (!u.active || !w.isEnemy(u.team, s.team)) continue;
        float dx = absf(u.body.pos.x - s.pos.x), dy = absf(u.body.pos.y - 8 - muzzle.y);
        if (dx > range || dy > range * 0.6f) continue;
        if (dx + 8 < bestD) { bestD = dx + 8; out = Vec2(u.body.pos.x, u.body.pos.y - 8); found = true; }
    }
    return found;
}

// velocidade inicial para acertar (tx, ty) com gravidade g e velocidade horizontal media 'speed'
static Vec2 ballistic(Vec2 from, Vec2 to, float speed, float g) {
    float dx = to.x - from.x, dy = to.y - from.y;
    float dist = std::sqrt(dx * dx + dy * dy);
    float t = std::max(0.15f, dist / speed);
    return Vec2(dx / t, (dy - 0.5f * g * t * t) / t);
}

void updateStructures(World& w) {
    const Balance& b = *w.bal;
    for (int i = 0; i < MAX_STRUCTS; i++) {
        Structure& s = w.structs[i];
        if (!s.active) continue;
        const StructDef& d = b.structs[s.type];
        if (s.hurtFlash > 0) s.hurtFlash -= SIM_DT;
        if (s.boost > 0) s.boost -= SIM_DT;
        if (!s.built) {
            float mult = 1.f;
            for (auto& h : w.heroes) {
                if (!h.active || h.state != HeroState::Alive || h.team != s.team) continue;
                if (absf(h.body.pos.x - s.pos.x) > 40 || absf(h.body.pos.y - s.pos.y) > 40) continue;
                float lvl = 1.f + b.lvlBuild * float(h.level - 1);
                mult += (b.classes[h.cls].buildSpeed - 1.f) * lvl;
                if (h.input.buttons & BTN_INTERACT) mult += 0.5f * lvl;
            }
            float dp = SIM_DT * mult / std::max(0.5f, d.buildTime);
            s.progress += dp;
            s.hp = std::min(s.maxHp, s.hp + s.maxHp * dp * 0.85f);
            if (s.progress >= 1.f) {
                s.progress = 1.f;
                s.built = true;
                w.emit(EV_BUILD_DONE, s.pos.x, s.pos.y, s.type, s.team);
                if (s.builder >= 0 && w.heroes[s.builder].active) {
                    w.heroes[s.builder].stats.builds++;
                    grantXp(w, w.heroes[s.builder], float(b.xpBuild));
                }
            }
            continue;
        }
        if (d.lifetime > 0) {
            s.life -= SIM_DT;
            if (s.life <= 0) { s.active = false; w.emit(EV_STRUCT_DIE, s.pos.x, s.pos.y, s.type, s.team); continue; }
        }
        float dmgMult = s.boost > 0 ? 1.5f : 1.f;
        switch (d.role) {
            case StructRole::Tower:
            case StructRole::MagicTower:
            case StructRole::Catapult:
            case StructRole::Ballista: {
                s.cd -= SIM_DT * (s.boost > 0 ? 1.3f : 1.f);
                if (s.cd > 0) break;
                Vec2 target;
                if (!findTarget(w, s, d, d.role == StructRole::Catapult, target)) { s.cd = 0.25f; break; }
                Vec2 muzzle(s.pos.x, s.pos.y - s.h + 4);
                float g = 0;
                switch (d.proj) {
                    case PJ_ROCK: g = 380; break; case PJ_TOWERARROW: g = 160; break; case PJ_BALLISTA: g = 30; break;
                    case PJ_ARROW: g = 220; break; default: g = 0;
                }
                Vec2 v;
                if (g > 0) v = ballistic(muzzle, target, d.projSpeed, g);
                else { Vec2 dl = target - muzzle; float L = std::max(1.f, dl.len()); v = dl * (d.projSpeed / L); }
                int p = spawnProjectile(w, d.proj, s.team, -1, muzzle, v, d.damage * dmgMult);
                if (p >= 0 && d.radius > 0) w.projs[p].radius = d.radius;
                if (p >= 0 && d.role == StructRole::Catapult) w.projs[p].unitMult = 0.6f;
                s.cd = d.cooldown;
                break;
            }
            case StructRole::HealPost: {
                s.cd -= SIM_DT;
                if (s.cd > 0) break;
                s.cd = 1.f;
                bool any = false;
                for (int j = 0; j < MAX_HEROES; j++) {
                    Hero& h = w.heroes[j];
                    if (!h.active || h.team != s.team || h.state != HeroState::Alive) continue;
                    if (absf(h.body.pos.x - s.pos.x) > d.radius || absf(h.body.pos.y - s.pos.y) > d.radius) continue;
                    if (h.hp < h.maxHp) { healHero(w, j, d.heal, -1); any = true; }
                }
                for (int j = 0; j < MAX_UNITS; j++) {
                    Unit& u = w.units[j];
                    if (!u.active || u.team != s.team || absf(u.body.pos.x - s.pos.x) > d.radius) continue;
                    if (u.hp < u.maxHp) { healUnit(w, j, d.heal, -1); any = true; }
                }
                if (any) w.emit(EV_HEAL, s.pos.x, s.pos.y - s.h, 3, s.team);
                break;
            }
            default: break;
        }
    }
}

}  // namespace simx
