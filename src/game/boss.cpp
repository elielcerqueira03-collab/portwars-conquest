// Boss neutro: o Colosso de Basalto desperta na arena do mapa no meio da partida. Muita vida,
// soco em area e duas habilidades telegrafadas (Pisao Sismico e Chuva de Magma). Se ninguem
// fica na arena ele volta ao centro e se cura. A equipe que der o golpe final recebe a
// Bencao do Colosso: tropas mais fortes e dano extra contra estruturas por um tempo.
#include <cmath>

#include "sim.h"

namespace simx {

float bossSpawnTime(const World& w) {
    const Balance::BossDef& d = w.bal->boss;
    if (!d.enabled || !w.map || !w.map->hasBoss || w.settings.mode == GameMode::Training) return -1;
    if (w.settings.timeLimitMin <= 0) return d.unlimitedSpawn;
    float limit = float(w.settings.timeLimitMin * 60);
    // proporcional a duracao (8 min em 15), nunca antes de minSpawn e com tempo para usar a bencao
    float t = std::max(d.minSpawn, limit * d.spawnFraction);
    if (t > limit - 60.f) return -1;
    return t;
}

void setupBoss(World& w) {
    Boss& b = w.boss;
    b = Boss();
    float t = bossSpawnTime(w);
    if (t < 0) return;
    b.phase = BP_WAITING;
    b.home = b.pos = w.map->boss;
    b.nextSpawn = t;
}

static int activeHeroes(const World& w) {
    int n = 0;
    for (auto& h : w.heroes) n += h.active;
    return n;
}

void bossDie(World& w, int team, int srcHero) {
    Boss& b = w.boss;
    const Balance::BossDef& d = w.bal->boss;
    b.phase = BP_DEAD;
    b.hp = 0;
    b.cast = BC_NONE; b.numMarks = 0;
    b.kills++;
    w.emit(EV_EXPLODE, b.pos.x, b.pos.y - b.h * 0.5f, 60, 2);
    if (team >= 0 && team < MAX_TEAMS) {
        w.teams[team].bossBuff = d.buffTime;
        for (auto& h : w.heroes) {
            if (!h.active || h.team != team) continue;
            h.gold = std::min(float(w.bal->goldMax), h.gold + float(d.goldTeam));
            grantXp(w, h, float(d.xpTeam));
        }
        if (srcHero >= 0 && srcHero < MAX_HEROES) w.heroes[srcHero].stats.destroys++;
    }
    GameEvent fe; fe.type = EV_BOSS_KILL; fe.a = uint8_t(team); fe.b = uint8_t(srcHero >= 0 ? srcHero : 255);
    fe.v = uint16_t(d.buffTime);
    w.feed.push_back(fe);
    // volta mais tarde se ainda houver partida suficiente para aproveitar
    float next = w.time + d.respawn;
    bool fits = w.timeLeft < 0 || w.timeLeft - d.respawn >= d.minLeft;
    b.nextSpawn = fits ? next : -1.f;
    b.warned = false;
}

bool damageBoss(World& w, DmgInfo d) {
    Boss& b = w.boss;
    if (!b.alive() || d.team >= MAX_TEAMS) return false;
    float amt = d.amount * d.unitMult;
    if (b.resetting) amt *= 0.25f;   // voltando ao centro: quase imune (nao da para "roubar" de longe)
    if (amt < 1) amt = 1;
    b.hp -= amt;
    b.hurtFlash = 0.12f;
    b.engaged[d.team] = 8.f;
    if (d.srcHero >= 0 && d.srcHero < MAX_HEROES) w.heroes[d.srcHero].stats.damage += uint32_t(amt);
    w.emit(EV_HIT, b.pos.x, b.pos.y - b.h * 0.6f, 0, 2, uint16_t(amt));
    if (b.hp <= 0) bossDie(w, d.team, d.srcHero);
    return true;
}

// alvo inimigo mais proximo dentro da arena; devolve a distancia horizontal (ou -1)
static float nearestTarget(const World& w, Vec2& out) {
    const Boss& b = w.boss;
    const Balance::BossDef& d = w.bal->boss;
    float best = 1e9f;
    auto consider = [&](Vec2 p) {
        if (absf(p.x - b.home.x) > d.leash || absf(p.y - b.home.y) > d.aggroY) return;
        float dx = absf(p.x - b.pos.x);
        if (dx > d.aggroX + d.roam) return;
        if (dx < best) { best = dx; out = p; }
    };
    for (auto& h : w.heroes) if (h.active && h.state == HeroState::Alive) consider(h.body.pos);
    for (auto& u : w.units) if (u.active) consider(u.body.pos);
    return best < 1e8f ? best : -1.f;
}

static DmgInfo bossHit(float amount, float srcX) {
    DmgInfo di;
    di.amount = amount; di.team = BOSS_TEAM; di.srcHero = -1; di.srcX = srcX;
    di.knockX = 160; di.knockY = 120; di.stun = 0.2f;
    return di;
}

static void resolveCast(World& w) {
    Boss& b = w.boss;
    const Balance::BossDef& d = w.bal->boss;
    switch (b.cast) {
        case BC_PUNCH: {
            float cx = b.pos.x + b.facing * (b.w * 0.5f + d.punchRange * 0.5f);
            DmgInfo di = bossHit(d.punchDamage, b.pos.x);
            di.unitMult = d.vsUnitMult;
            areaDamage(w, cx, b.pos.y - 14, d.punchRange, di, false);
            w.emit(EV_EXPLODE, cx, b.pos.y - 10, 18, 0);
            break;
        }
        case BC_SLAM: {
            DmgInfo di = bossHit(d.slamDamage, b.pos.x);
            di.stun = d.slamStun; di.knockY = 200; di.unitMult = d.vsUnitMult;
            areaDamage(w, b.pos.x, b.pos.y - 8, d.slamRadius, di, false);
            w.emit(EV_EXPLODE, b.pos.x, b.pos.y - 6, uint8_t(d.slamRadius * 0.7f), 2);
            break;
        }
        case BC_RAIN:
            for (int i = 0; i < b.numMarks; i++) {
                DmgInfo di = bossHit(d.rainDamage, b.marks[i].x);
                di.knockX = 60; di.knockY = 80; di.unitMult = d.vsUnitMult;
                areaDamage(w, b.marks[i].x, b.marks[i].y - 8, d.rainRadius, di, false);
                w.emit(EV_EXPLODE, b.marks[i].x, b.marks[i].y - 6, 24, 1);
            }
            break;
        default: break;
    }
    b.cast = BC_NONE;
    b.numMarks = 0;
}

static void startCast(World& w, uint8_t cast, float windup) {
    Boss& b = w.boss;
    b.cast = cast; b.castLeft = b.castTotal = windup;
    w.emit(EV_BOSS_CAST, b.pos.x, b.pos.y, cast);
}

void updateBoss(World& w) {
    const Balance::BossDef& d = w.bal->boss;
    for (int t = 0; t < MAX_TEAMS; t++) {
        TeamState& ts = w.teams[t];
        if (ts.bossBuff <= 0) continue;
        ts.bossBuff -= SIM_DT;
        if (ts.bossBuff <= 0) {
            ts.bossBuff = 0;
            GameEvent fe; fe.type = EV_BOSS_BUFF_END; fe.a = uint8_t(t);
            w.feed.push_back(fe);
        }
    }
    Boss& b = w.boss;
    if (b.phase == BP_OFF) return;
    if (b.phase != BP_ALIVE) {
        if (b.nextSpawn < 0 || w.state == MatchState::Ended) return;
        if (!b.warned && w.time >= b.nextSpawn - d.warn) {
            b.warned = true;
            GameEvent fe; fe.type = EV_BOSS_WARN; fe.v = uint16_t(std::max(0.f, b.nextSpawn - w.time) + 0.5f);
            w.feed.push_back(fe);
        }
        if (w.time >= b.nextSpawn) {
            b.phase = BP_ALIVE;
            b.pos = b.home;
            b.maxHp = b.hp = d.hp + d.hpPerHero * float(activeHeroes(w));
            b.cast = BC_NONE; b.numMarks = 0;
            b.abilityCd = 4.f; b.punchCd = 1.f; b.idle = 0; b.resetting = false;
            for (auto& e : b.engaged) e = 0;
            b.warned = false;
            GameEvent fe; fe.type = EV_BOSS_SPAWN; w.feed.push_back(fe);
            w.emit(EV_EXPLODE, b.pos.x, b.pos.y - 10, 40, 2);
        }
        return;
    }

    if (b.hurtFlash > 0) b.hurtFlash -= SIM_DT;
    for (auto& e : b.engaged) if (e > 0) e -= SIM_DT;
    if (b.punchCd > 0) b.punchCd -= SIM_DT;
    if (b.abilityCd > 0) b.abilityCd -= SIM_DT;

    // golpe telegrafado em andamento: termina antes de qualquer outra coisa
    if (b.cast != BC_NONE) {
        b.castLeft -= SIM_DT;
        if (b.castLeft <= 0) resolveCast(w);
        return;
    }

    Vec2 tp;
    float dist = nearestTarget(w, tp);
    if (dist < 0) {
        // ninguem na arena: depois de um tempo volta ao centro e se cura
        b.idle += SIM_DT;
        bool displaced = b.hp < b.maxHp || absf(b.pos.x - b.home.x) > 1.f;
        if (b.idle >= d.resetDelay && displaced) b.resetting = true;
    } else {
        b.idle = 0;
        if (b.resetting && absf(b.pos.x - b.home.x) < 4.f) b.resetting = false;
    }
    if (b.resetting) {
        float dx = b.home.x - b.pos.x;
        if (absf(dx) > 1.f) { b.facing = int8_t(dx > 0 ? 1 : -1); b.pos.x += clampf(dx, -d.speed * 2.f * SIM_DT, d.speed * 2.f * SIM_DT); }
        b.hp = std::min(b.maxHp, b.hp + b.maxHp * d.healPct * SIM_DT);
        if (b.hp >= b.maxHp && absf(dx) <= 1.f) { b.resetting = false; b.idle = 0; }
        return;
    }
    if (dist < 0) return;

    b.facing = int8_t(tp.x >= b.pos.x ? 1 : -1);
    float reach = b.w * 0.5f + d.punchRange;
    // habilidades: alterna Pisao (quando ha gente colada) e Chuva de Magma (alvos espalhados)
    if (b.abilityCd <= 0) {
        int nearCount = 0;
        b.numMarks = 0;
        auto mark = [&](Vec2 p) {
            if (absf(p.x - b.home.x) > d.leash || absf(p.y - b.home.y) > d.aggroY) return;
            if (absf(p.x - b.pos.x) <= d.slamRadius) nearCount++;
            if (b.numMarks < BOSS_MAX_MARKS && absf(p.x - b.pos.x) > d.slamRadius * 0.5f) b.marks[b.numMarks++] = p;
        };
        for (auto& h : w.heroes) if (h.active && h.state == HeroState::Alive) mark(h.body.pos);
        for (auto& u : w.units) if (u.active && b.numMarks < BOSS_MAX_MARKS) mark(u.body.pos);
        bool slam = b.nextAbility == 0 ? nearCount > 0 : b.numMarks == 0;
        if (slam) { b.numMarks = 0; startCast(w, BC_SLAM, d.slamWindup); }
        else {
            if (b.numMarks == 0) b.marks[b.numMarks++] = tp;
            startCast(w, BC_RAIN, d.rainWindup);
        }
        b.nextAbility ^= 1;
        b.abilityCd = d.abilityCd;
        return;
    }
    if (dist <= reach) {
        if (b.punchCd <= 0) { startCast(w, BC_PUNCH, d.punchWindup); b.punchCd = d.punchCd; }
        return;
    }
    // anda devagar ate o alvo, sem sair da sua area
    float nx = b.pos.x + float(b.facing) * d.speed * SIM_DT;
    b.pos.x = clampf(nx, b.home.x - d.roam, b.home.x + d.roam);
}

}  // namespace simx
