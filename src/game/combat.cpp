// Combate: habilidades, hitboxes, dano, bloqueio, criticos, projeteis e recompensas
#include <cmath>

#include "sim.h"
#include "powers.h"

namespace simx {

static constexpr uint16_t HERO_HIT_BASE = 65000;
static constexpr float kLightStun = 0.25f;   // ate aqui e hitstun leve (sem imunidade); acima, controle pesado

float heroMaxHp(const World& w, const Hero& h) {
    return w.bal->classes[h.cls].hp * (1.f + w.bal->lvlHp * float(h.level - 1)) + itemMods(*w.bal, h.items).v[IS_HP];
}
float heroAttack(const World& w, const Hero& h) {
    float a = w.bal->classes[h.cls].attack * (1.f + w.bal->lvlDmg * float(h.level - 1));
    a *= powersAttackMult(h);
    ItemMods im = itemMods(*w.bal, h.items);
    a *= 1.f + im.v[h.act >= AB_SKILL1 && h.act <= AB_SPECIAL ? IS_POWER : IS_ATTACK];
    if (h.bot) a *= w.bal->botDamage[clampi(int(w.settings.difficulty), 0, 2)];
    if (h.buffEmber > 0) a *= w.bal->emberDamage;   // Brasa Rubra
    return a;
}
float heroDefense(const World& w, const Hero& h) {
    return w.bal->classes[h.cls].defense + w.bal->lvlDef * float(h.level - 1) + itemMods(*w.bal, h.items).v[IS_DEFENSE];
}
float heroCooldownMult(const World& w, const Hero& h) {
    float m = std::max(0.5f, 1.f - w.bal->lvlCd * float(h.level - 1));
    if (h.buffSap > 0) m *= w.bal->sapCooldown;     // Seiva Viva
    m *= 1.f - itemMods(*w.bal, h.items).v[IS_HASTE];
    return m;
}

void grantXp(World& w, Hero& h, float xp) {
    if (!h.active) return;
    h.xp += xp;
    const auto& th = w.bal->levelXp;
    while (h.level < int(th.size()) && h.xp >= float(th[size_t(h.level)])) {
        float oldMax = heroMaxHp(w, h);
        h.level++;
        float nm = heroMaxHp(w, h);
        h.maxHp = nm;
        if (h.state == HeroState::Alive) h.hp += nm - oldMax;
        w.emit(EV_LEVELUP, h.body.pos.x, h.body.pos.y - 24, h.slot, uint8_t(h.level));
    }
}

void addGold(World& w, Hero& h, float g) {
    h.goldEarned += g;
    h.gold = std::min(float(w.bal->goldMax), h.gold + g);
}

static void heroDie(World& w, Hero& h, int killer) {
    const Balance& b = *w.bal;
    h.state = HeroState::Dead;
    h.hp = 0;
    h.act = -1;
    h.blocking = false;
    h.blockTime = 0;
    h.pressLatch = 0;
    h.dashTime = h.dashIframes = h.dashCd = 0;
    h.airDashLeft = int8_t(w.bal->dash.airDashes);
    h.stun = h.freeze = 0;
    powersReset(h);
    h.respawn = (b.respawnTime + b.respawnPerMin * w.time / 60.f) * (w.state == MatchState::SuddenDeath ? 1.5f : 1.f);
    // equipe em desvantagem renasce um pouco mais rapido
    int ownFlags = w.teams[h.team].flags, maxFlags = 0;
    for (int t = 0; t < MAX_TEAMS; t++) if (w.teams[t].active && t != h.team) maxFlags = std::max(maxFlags, w.teams[t].flags);
    if (ownFlags + 2 <= maxFlags) h.respawn *= 0.75f;
    if (gatesDown(w, h.team)) h.respawn *= 1.5f;   // castelo aberto: renascimento mais lento
    if (w.settings.mode == GameMode::Arena) h.respawn = ARENA_RESPAWN;
    h.stats.deaths++;
    w.emit(EV_HERO_DIE, h.body.pos.x, h.body.pos.y, h.slot, h.team);
    if (killer >= 0 && killer < MAX_HEROES && w.heroes[killer].active && w.heroes[killer].team != h.team) {
        Hero& k = w.heroes[killer];
        k.stats.kills++;
        addGold(w, k, float(b.goldKillHero));
        float bonus = inOwnCastle(w, k.team, h.body.pos.x) ? float(b.xpDefend) : 0.f;
        grantXp(w, k, float(b.xpKillHero) + bonus);
        // bencaos da selva passam para quem matou
        if (h.buffEmber > k.buffEmber) k.buffEmber = h.buffEmber;
        if (h.buffSap > k.buffSap) k.buffSap = h.buffSap;
    }
    h.buffEmber = h.buffSap = 0;
    for (int j = 0; j < MAX_HEROES; j++) {
        if (j == killer || h.dmgFrom[j] <= 0) continue;
        Hero& a = w.heroes[j];
        if (!a.active || a.team == h.team) continue;
        a.stats.assists++;
        addGold(w, a, float(b.goldAssist));
        grantXp(w, a, float(b.xpAssist));
    }
    for (float& f : h.dmgFrom) f = 0;
    GameEvent fe;
    fe.type = EV_KILLFEED;
    fe.a = uint8_t(killer >= 0 ? killer : 255);
    fe.b = h.slot;
    w.feed.push_back(fe);
}

void killHero(World& w, int slot, int killer) {
    Hero& h = w.heroes[slot];
    if (h.active && h.state == HeroState::Alive) heroDie(w, h, killer);
}

bool damageHero(World& w, int slot, DmgInfo d) {
    Hero& h = w.heroes[slot];
    const Balance& b = *w.bal;
    if (!h.active || h.state != HeroState::Alive || h.invuln > 0 || d.team == h.team) return false;
    if (h.dashIframes > 0) return false;   // inicio do dash atravessa golpes
    if (powersUntouchable(h)) return false;
    bool forceCrit = false, guardBreak = false;
    powersOnDamage(w, h, d, &forceCrit, &guardBreak);
    float amt = d.amount;
    bool fromFront = (d.srcX - h.body.pos.x) * float(h.facing) >= 0;
    bool crit = false;
    Hero* src = d.srcHero >= 0 && d.srcHero < MAX_HEROES && w.heroes[d.srcHero].active ? &w.heroes[d.srcHero] : nullptr;
    ItemMods sm;
    if (src) sm = itemMods(b, src->items);
    if (d.canCrit) {
        if (!fromFront) { amt *= b.backstabMult; crit = true; }
        else if (w.rng.chance(b.critChance + (src ? sm.v[IS_CRIT] : 0.f))) { amt *= b.critMult; crit = true; }
    }
    if (forceCrit && !crit) { amt *= b.critMult; crit = true; }
    bool blocked = h.blocking && fromFront && !guardBreak;
    if (blocked) {
        amt *= (1.f - b.blockReduction);
        d.knockX *= 0.3f; d.knockY = 0; d.stun = 0; d.freeze *= 0.5f;
        powersOnBlock(w, h, d);
        w.emit(EV_BLOCK, h.body.pos.x + h.facing * 6.f, h.body.pos.y - 12, h.slot);
    }
    // barreira: "value" no JSON e o divisor do dano (1,6 = toma 62%; 2,0 = toma 50%)
    if (h.barrier > 0 && h.barrierMult > 1.f) amt /= h.barrierMult;
    if (d.fromUnit) amt *= b.unitVsHero;
    amt *= powersTakenMult(h);
    if (w.teams[h.team].abyssBuff > 0) amt *= b.abyssArmor;   // Folego do Abismo
    float def = heroDefense(w, h);
    amt *= b.defenseK / (b.defenseK + def);
    if (amt < 1) amt = 1;
    h.hp -= amt;
    h.regenDelay = 3.f;
    powersAfterDamage(w, h, d, amt);
    if (src) {
        src->fightT = h.fightT = b.items.fightDelay;
        if (src->state == HeroState::Alive) {
            if (sm.v[IS_LIFESTEAL] > 0) src->hp = std::min(src->maxHp, src->hp + amt * sm.v[IS_LIFESTEAL]);
            float th = d.projectile ? 0.f : itemMods(b, h.items).v[IS_THORNS];   // espinhos: devolve parte do golpe, sem derrubar
            if (th > 0) src->hp = std::max(std::min(src->hp, 1.f), src->hp - amt * th);
        }
        if (sm.v[IS_SLOW] > 0 && src->act >= AB_SKILL1) { h.slow = std::max(h.slow, 1.f); h.slowAmt = std::max(h.slowAmt, sm.v[IS_SLOW]); }
    }
    if (d.srcHero >= 0 && d.srcHero < MAX_HEROES) {
        w.heroes[d.srcHero].stats.damage += uint32_t(amt);
        h.dmgFrom[d.srcHero] = b.assistWindow;
    }
    h.body.vel.x = d.knockX;
    if (d.knockY > 0) { h.body.vel.y = -d.knockY; h.body.onGround = false; }
    // a imunidade e lida uma vez: o atordoamento do mesmo golpe nao pode bloquear o congelamento
    bool immune = h.stunImmune > 0;
    if (d.stun > 0 && d.freeze <= 0) {
        if (d.stun <= kLightStun) {
            // hitstun leve (golpes basicos): atordoa sem ligar a imunidade, para nao "gastar" o controle pesado
            h.stun = std::max(h.stun, std::min(d.stun, b.maxStun));
            if (h.stun >= 0.15f) { h.act = -1; h.blocking = false; }
        } else if (!immune) {
            // controle pesado: usa e respeita a imunidade (sem travar o alvo em sequencia)
            h.stun = std::min(d.stun, b.maxStun);
            h.stunImmune = h.stun + b.stunImmunity;
            h.act = -1; h.blocking = false;
        }
    }
    if (d.freeze > 0 && !immune) {
        h.freeze = std::min(d.freeze, b.maxStun * 1.5f);
        h.stunImmune = h.freeze + b.stunImmunity;
        h.act = -1;
        w.emit(EV_FREEZE, h.body.pos.x, h.body.pos.y - 10, h.slot);
    }
    h.hurtFlash = 0.1f;
    // parada de impacto igual para quem bate e quem apanha (corpo a corpo); critico e golpe final pesam mais
    float hs = d.hitstop > 0 ? d.hitstop : clampf(0.05f + amt * 0.0024f, 0.055f, 0.13f) + (crit ? 0.035f : 0.f);
    if (h.hp <= 0) hs = 0.2f;   // o golpe que derruba para os dois por um instante
    if (blocked) hs *= 0.5f;
    h.hitstop = std::max(h.hitstop, hs);
    if (!d.projectile && !d.fromUnit && d.srcHero >= 0 && d.srcHero < MAX_HEROES) {
        Hero& atk = w.heroes[d.srcHero];
        if (atk.active && atk.state == HeroState::Alive) atk.hitstop = std::max(atk.hitstop, hs);
    }
    w.emit(crit ? EV_CRIT : EV_HIT, h.body.pos.x, h.body.pos.y - 12, blocked ? 1 : 0, 1, uint16_t(amt), uint8_t(d.fx + 1));
    if (h.hp <= 0) heroDie(w, h, d.srcHero);
    return true;
}

static void unitDie(World& w, Unit& u, int killer) {
    u.active = false;
    w.emit(EV_UNIT_DIE, u.body.pos.x, u.body.pos.y, u.type, u.team);
    int k = killer;
    if (k < 0) {  // credita o ultimo heroi inimigo que causou dano
        float best = 0;
        for (int j = 0; j < MAX_HEROES; j++) if (u.dmgFrom[j] > best) { best = u.dmgFrom[j]; k = j; }
    }
    if (k >= 0 && w.heroes[k].active && w.heroes[k].team != u.team) {
        Hero& h = w.heroes[k];
        h.stats.unitKills++;
        addGold(w, h, float(w.bal->goldKillUnit));
        grantXp(w, h, float(w.bal->xpKillUnit));
    }
}

bool damageUnit(World& w, int idx, DmgInfo d) {
    Unit& u = w.units[idx];
    if (!u.active || d.team == u.team) return false;
    const UnitDef& ud = w.bal->units[u.type];
    float amt = d.amount * d.unitMult;
    if (d.srcHero >= 0 && d.srcHero < MAX_HEROES) amt *= 1.f + itemMods(*w.bal, w.heroes[d.srcHero].items).v[IS_TROOPS];
    if (ud.role == UnitRole::Heavy) amt *= 0.8f;
    if (u.team < MAX_TEAMS && w.teams[u.team].bossBuff > 0) amt *= w.bal->boss.buffUnitArmor;
    if (amt < 1) amt = 1;
    u.hp -= amt;
    if (d.srcHero >= 0 && d.srcHero < MAX_HEROES) {
        w.heroes[d.srcHero].stats.damage += uint32_t(amt);
        u.dmgFrom[d.srcHero] = w.bal->assistWindow;
    }
    float km = ud.role == UnitRole::Siege ? 0.2f : (ud.role == UnitRole::Heavy ? 0.5f : 1.f);
    u.body.vel.x = d.knockX * km;
    if (d.knockY > 0 && ud.role != UnitRole::Siege) { u.body.vel.y = -d.knockY * km; u.body.onGround = false; }
    if (d.stun > 0) u.stun = std::min(d.stun * km, 0.8f);
    if (d.freeze > 0) { u.freeze = d.freeze; w.emit(EV_FREEZE, u.body.pos.x, u.body.pos.y - 8, 0); }
    u.hurtFlash = 0.1f;
    if (!d.fromUnit) u.hitstop = std::max(u.hitstop, u.hp <= 0 ? 0.08f : clampf(0.045f + amt * 0.0012f, 0.05f, 0.08f));
    w.emit(EV_HIT, u.body.pos.x, u.body.pos.y - 8, 0, 2, uint16_t(amt), uint8_t(d.fx + 1));
    if (!d.fromUnit) powersOnHitAny(w, d.srcHero);
    if (u.hp <= 0) unitDie(w, u, d.srcHero);
    return true;
}

bool damageStruct(World& w, int idx, DmgInfo d) {
    Structure& s = w.structs[idx];
    if (!s.active || d.team == s.team) return false;
    const Balance& b = *w.bal;
    float amt = d.amount * d.structMult;
    if (d.srcHero >= 0 && d.srcHero < MAX_HEROES && !d.fromUnit) amt *= 1.f + itemMods(b, w.heroes[d.srcHero].items).v[IS_SIEGE];
    if (!s.built) amt *= 1.5f;
    if (d.srcHero >= 0 && d.srcHero < MAX_HEROES && !d.projectile && !d.fromUnit) {
        Hero& atk = w.heroes[d.srcHero];
        if (atk.critNext && atk.cls == CL_BRUNOR) { amt *= 3.f; atk.critNext = false; atk.fury = 0; }   // Furia cheia derruba muralhas
        powersOnHitAny(w, d.srcHero);
    }
    if (d.team < MAX_TEAMS && w.teams[d.team].bossBuff > 0) amt *= b.boss.buffStructMult;   // Bencao do Colosso
    if (w.time < b.fortifyUntil && (s.type == ST_GATE || s.type == ST_REINFGATE || s.type == ST_CORE || s.type == ST_CTOWER)) amt *= b.fortifyMult;
    // dominio do mapa ou fase final: portoes e nucleo ficam frageis
    if ((s.type == ST_GATE || s.type == ST_REINFGATE || s.type == ST_CORE) && d.team < MAX_TEAMS && pressure(w, d.team)) amt *= 2.0f;
    if (w.settings.mode == GameMode::FourKingdoms && castleOfTeam(w, s.team) >= 0 && w.map->castles[size_t(castleOfTeam(w, s.team))].gates.size() > 1) amt *= 0.4f;
    if (amt < 1) amt = 1;
    s.hp -= amt;
    s.hurtFlash = 0.15f;
    if (d.srcHero >= 0 && d.srcHero < MAX_HEROES) w.heroes[d.srcHero].stats.damage += uint32_t(amt);
    w.emit(EV_HIT, d.srcX, s.pos.y - s.h * 0.5f, 0, 3, uint16_t(amt), uint8_t(IFX_BLUNT + 1));
    if (s.type == ST_CORE || s.type == ST_GATE) {
        TeamState& ts = w.teams[s.team];
        if (ts.coreAlarm <= 0) { w.emit(EV_CORE_ALARM, s.pos.x, s.pos.y, s.team, s.type); ts.coreAlarm = 8.f; }
    }
    if (s.hp <= 0) {
        s.active = false;
        w.emit(EV_STRUCT_DIE, s.pos.x, s.pos.y, s.type, s.team);
        bool castlePart = s.type == ST_GATE || s.type == ST_CORE || s.type == ST_CTOWER;
        if (d.srcHero >= 0 && d.srcHero < MAX_HEROES && w.heroes[d.srcHero].active) {
            Hero& h = w.heroes[d.srcHero];
            h.stats.destroys++;
            addGold(w, h, float(castlePart ? b.goldCastlePart : b.goldDestroy));
            grantXp(w, h, float(b.xpDestroy) * (castlePart ? 2.f : 1.f));
        }
        GameEvent fe; fe.type = EV_STRUCT_DIE; fe.a = s.type; fe.b = s.team;
        fe.c = uint8_t(d.srcHero >= 0 ? d.srcHero : 255);
        if (castlePart) w.feed.push_back(fe);
    }
    return true;
}

void healHero(World& w, int slot, float amount, int src) {
    Hero& h = w.heroes[slot];
    if (!h.active || h.state != HeroState::Alive || h.hp >= h.maxHp) return;
    float real = std::min(amount, h.maxHp - h.hp);
    h.hp += real;
    if (src >= 0 && src < MAX_HEROES && src != slot) {
        w.heroes[src].stats.healing += uint32_t(real);
        grantXp(w, w.heroes[src], real / 100.f * w.bal->xpHealPer100);
    }
}
void healUnit(World& w, int idx, float amount, int src) {
    Unit& u = w.units[idx];
    if (!u.active || u.hp >= u.maxHp) return;
    float real = std::min(amount, u.maxHp - u.hp);
    u.hp += real;
    if (src >= 0 && src < MAX_HEROES) {
        w.heroes[src].stats.healing += uint32_t(real);
        grantXp(w, w.heroes[src], real / 100.f * w.bal->xpHealPer100);
    }
}
void healStruct(World& w, int idx, float amount, int src) {
    Structure& s = w.structs[idx];
    if (!s.active || s.hp >= s.maxHp) return;
    float real = std::min(amount, s.maxHp - s.hp);
    s.hp += real;
    if (src >= 0 && src < MAX_HEROES) {
        w.heroes[src].stats.healing += uint32_t(real);
        grantXp(w, w.heroes[src], real / 100.f * w.bal->xpRepairPer100);
    }
}

int spawnProjectile(World& w, int type, int team, int ownerHero, Vec2 pos, Vec2 vel, float damage) {
    for (int i = 0; i < MAX_PROJ; i++) {
        Projectile& p = w.projs[i];
        if (p.active) continue;
        p = Projectile();
        p.active = true;
        p.id = w.newId();
        p.type = uint8_t(type);
        p.team = uint8_t(team);
        p.ownerHero = int8_t(ownerHero);
        p.pos = pos; p.vel = vel; p.damage = damage;
        switch (type) {
            case PJ_ARROW: p.gravity = 220; p.life = 1.6f; p.knock = 60; break;
            case PJ_CHARGED: p.gravity = 40; p.life = 1.4f; p.pierce = true; p.knock = 140; p.stun = 0.25f; break;
            case PJ_FIREBALL: p.life = 1.2f; p.radius = 26; p.knock = 150; p.stun = 0.3f; break;
            case PJ_ICE: p.life = 1.1f; p.knock = 30; break;
            case PJ_BOLT: p.life = 0.8f; p.knock = 50; break;
            case PJ_ROCK: p.gravity = 380; p.life = 3.f; p.radius = 22; p.knock = 120; p.structMult = 2.f; break;
            case PJ_BALLISTA: p.gravity = 30; p.life = 1.8f; p.pierce = true; p.knock = 160; p.stun = 0.2f; break;
            case PJ_TOWERARROW: p.gravity = 160; p.life = 1.6f; p.knock = 40; break;
            case PJ_ORB: p.life = 1.4f; p.radius = 18; p.knock = 60; break;
            case PJ_RAIN: p.gravity = 300; p.life = 1.5f; p.knock = 20; p.stun = 0.05f; break;
            default: break;
        }
        w.emit(EV_FIRE, pos.x, pos.y, uint8_t(type), uint8_t(team));
        return i;
    }
    return -1;
}

void areaDamage(World& w, float x, float y, float radius, DmgInfo d, bool hitStructs) {
    float r2 = radius * radius;
    for (int i = 0; i < MAX_HEROES; i++) {
        Hero& h = w.heroes[i];
        if (!h.active || h.state != HeroState::Alive || h.team == d.team) continue;
        Vec2 c(h.body.pos.x, h.body.pos.y - h.body.h * 0.5f);
        if ((c - Vec2(x, y)).len2() > r2) continue;
        DmgInfo dd = d; dd.srcX = x; dd.knockX = (c.x >= x ? 1.f : -1.f) * absf(d.knockX);
        damageHero(w, i, dd);
    }
    for (int i = 0; i < MAX_UNITS; i++) {
        Unit& u = w.units[i];
        if (!u.active || u.team == d.team) continue;
        Vec2 c(u.body.pos.x, u.body.pos.y - u.body.h * 0.5f);
        if ((c - Vec2(x, y)).len2() > r2) continue;
        DmgInfo dd = d; dd.srcX = x; dd.knockX = (c.x >= x ? 1.f : -1.f) * absf(d.knockX);
        damageUnit(w, i, dd);
    }
    if (d.team < MAX_TEAMS)
        for (int i = 0; i < MAX_CREATURES; i++) {
            Creature& c = w.creatures[i];
            if (!c.active) continue;
            Rect r = c.rect();
            float nx = clampf(x, r.x, r.x + r.w), ny = clampf(y, r.y, r.y + r.h);
            if ((Vec2(nx, ny) - Vec2(x, y)).len2() <= r2) { DmgInfo dd = d; dd.srcX = x; damageCreature(w, i, dd); }
        }
    if (d.team != BOSS_TEAM && w.boss.alive()) {
        Rect r = w.boss.rect();
        float nx = clampf(x, r.x, r.x + r.w), ny = clampf(y, r.y, r.y + r.h);
        if ((Vec2(nx, ny) - Vec2(x, y)).len2() <= r2) { DmgInfo dd = d; dd.srcX = x; damageBoss(w, dd); }
    }
    if (!hitStructs) return;
    for (int i = 0; i < MAX_STRUCTS; i++) {
        Structure& s = w.structs[i];
        if (!s.active || s.team == d.team) continue;
        Rect r = s.rect();
        float nx = clampf(x, r.x, r.x + r.w), ny = clampf(y, r.y, r.y + r.h);
        if ((Vec2(nx, ny) - Vec2(x, y)).len2() > r2) continue;
        DmgInfo dd = d; dd.srcX = x;
        damageStruct(w, i, dd);
    }
}

// ---------------------------------------------------------------- habilidades

static bool alreadyHit(Hero& h, uint16_t id) {
    for (int i = 0; i < h.hitCount; i++) if (h.hitIds[i] == id) return true;
    if (h.hitCount < 24) h.hitIds[h.hitCount++] = id;
    return false;
}

static void meleeHit(World& w, Hero& h, const AbilityDef& a, const Rect& box, float mult, float knockMult = 1.f) {
    DmgInfo d;
    d.amount = heroAttack(w, h) * a.dmg * mult * (h.siegeBoost > 0 ? 1.15f : 1.f);
    d.team = h.team; d.srcHero = h.slot; d.srcX = h.body.pos.x;
    d.knockX = h.facing * a.knock; d.knockY = a.knockUp; d.stun = a.stun;
    d.structMult = a.structMult; d.canCrit = true;
    d.fx = (a.kind == AbKind::Slam || a.dmg >= 1.5f) ? IFX_BLUNT : IFX_CUT;
    if (a.kind == AbKind::Spin) d.knockX = 0;
    int hitsBefore = h.hitCount;
    for (int i = 0; i < MAX_HEROES; i++) {
        Hero& o = w.heroes[i];
        if (!o.active || o.state != HeroState::Alive || o.team == h.team) continue;
        if (!o.body.rect().overlaps(box)) continue;
        if (alreadyHit(h, uint16_t(HERO_HIT_BASE + i))) continue;
        DmgInfo dd = d;
        if (a.kind == AbKind::Spin) { dd.knockX = (o.body.pos.x >= h.body.pos.x ? 1.f : -1.f) * a.knock * knockMult; dd.knockY *= knockMult; }
        damageHero(w, i, dd);
    }
    for (int i = 0; i < MAX_UNITS; i++) {
        Unit& u = w.units[i];
        if (!u.active || u.team == h.team || !u.body.rect().overlaps(box)) continue;
        if (alreadyHit(h, u.id)) continue;
        DmgInfo dd = d;
        if (a.kind == AbKind::Spin) { dd.knockX = (u.body.pos.x >= h.body.pos.x ? 1.f : -1.f) * a.knock * knockMult; dd.knockY *= knockMult; }
        damageUnit(w, i, dd);
    }
    if (w.boss.alive() && w.boss.rect().overlaps(box) && !alreadyHit(h, BOSS_HIT_ID)) {
        DmgInfo dd = d;
        damageBoss(w, dd);
    }
    for (int i = 0; i < MAX_CREATURES; i++) {
        Creature& c = w.creatures[i];
        if (!c.active || !c.rect().overlaps(box) || alreadyHit(h, uint16_t(CREATURE_HIT_BASE + i))) continue;
        DmgInfo dd = d;
        damageCreature(w, i, dd);
    }
    hitLevers(w, box);
    // herois: a parada do atacante sai em damageHero (simetrica); tropas, chefe e monstros dao uma curta
    if (h.hitCount > hitsBefore) h.hitstop = std::max(h.hitstop, 0.04f);
    bool hitStruct = false;
    for (int i = 0; i < MAX_STRUCTS; i++) {
        Structure& s = w.structs[i];
        if (!s.active || s.team == h.team || !s.rect().overlaps(box)) continue;
        if (alreadyHit(h, s.id)) continue;
        DmgInfo dd = d; dd.srcX = h.body.pos.x + h.facing * 4.f;
        if (damageStruct(w, i, dd)) hitStruct = true;
    }
    if (hitStruct) h.hitstop = std::max(h.hitstop, 0.045f);   // estrutura tambem "segura" o golpe
}

static void startAction(World& w, Hero& h, int slot) {
    const ClassDef& cd = w.bal->classes[h.cls];
    const AbilityDef& a = cd.ab[slot];
    if (slot == AB_BASIC && a.combo > 1) {
        h.comboStep = h.comboWindow > 0 ? (h.comboStep + 1) % a.combo : 0;
    } else if (slot != AB_BASIC) {
        h.comboStep = 0;
    }
    h.act = slot;
    h.actAir = !h.body.onGround;
    // o golpe sai para o lado que o jogador esta segurando (virar no meio da briga)
    if (h.input.mx != 0 && !h.blocking) h.facing = int8_t(h.input.mx > 0 ? 1 : -1);
    h.actTime = 0;
    h.actFired = false;
    h.hitCount = 0;
    h.spinTick = 0;
    h.comboQueued = false;
    h.cd[slot] = a.cooldown * heroCooldownMult(w, h) * (slot == AB_BASIC ? powersBasicCdMult(h) : 1.f);
    powersOnStart(w, h, slot);
    if (a.kind == AbKind::Dodge) w.emit(EV_DODGE, h.body.pos.x, h.body.pos.y, h.slot);
    else if (a.kind == AbKind::Ultimate) {}
    else w.emit(EV_SWING, h.body.pos.x, h.body.pos.y - 12, h.slot, uint8_t(slot), 0, h.cls);
}

static void fireAbility(World& w, Hero& h, const AbilityDef& a) {
    const Balance& b = *w.bal;
    float atk = heroAttack(w, h) * a.dmg;
    Vec2 origin(h.body.pos.x + h.facing * 8.f, h.body.pos.y - 12.f);
    switch (a.kind) {
        case AbKind::Projectile: {
            for (int i = 0; i < a.count; i++) {
                float ang = (float(i) - float(a.count - 1) * 0.5f) * a.spread * 3.14159f / 180.f;
                Vec2 v(std::cos(ang) * a.speed * h.facing, std::sin(ang) * a.speed - (a.gravity > 0 ? 40.f : 0.f));
                int p = spawnProjectile(w, a.proj, h.team, h.slot, origin, v, atk);
                if (p < 0) break;
                Projectile& pj = w.projs[p];
                pj.gravity = a.gravity;
                pj.knock = a.knock;
                pj.stun = a.stun;
                if (a.radius > 0) pj.radius = a.radius;
                if (a.proj == PJ_ICE) pj.freeze = a.value;
                pj.structMult = a.structMult;
                pj.pierce = a.pierce;
            }
            break;
        }
        case AbKind::Rain: {
            for (int i = 0; i < a.count; i++) {
                float px = h.body.pos.x + h.facing * (30.f + a.radius * 2.f * float(i) / float(std::max(1, a.count - 1)));
                px += w.rng.range(-6, 6);
                int p = spawnProjectile(w, PJ_RAIN, h.team, h.slot, Vec2(px - h.facing * 40.f, h.body.pos.y - 170.f - float(i % 3) * 14.f),
                                        Vec2(h.facing * 40.f, 160.f), atk);
                if (p >= 0) w.projs[p].structMult = a.structMult;
            }
            break;
        }
        case AbKind::Explosion: {
            DmgInfo d; d.amount = atk; d.team = h.team; d.srcHero = h.slot; d.knockX = a.knock; d.knockY = a.knockUp;
            d.stun = a.stun; d.structMult = a.structMult;
            float cy = h.body.pos.y - 10;
            w.emit(EV_EXPLODE, h.body.pos.x, cy, uint8_t(a.radius), h.team, 1);
            areaDamage(w, h.body.pos.x, cy, a.radius, d, true);
            break;
        }
        case AbKind::Barrier: {
            for (auto& o : w.heroes) {
                if (!o.active || o.state != HeroState::Alive || o.team != h.team) continue;
                if (absf(o.body.pos.x - h.body.pos.x) > a.radius || absf(o.body.pos.y - h.body.pos.y) > a.radius) continue;
                o.barrier = a.duration; o.barrierMult = a.value;
            }
            w.emit(EV_BARRIER, h.body.pos.x, h.body.pos.y - 10, h.slot, uint8_t(a.radius));
            break;
        }
        case AbKind::Repair: {
            bool any = false;
            for (int i = 0; i < MAX_STRUCTS; i++) {
                Structure& s = w.structs[i];
                if (!s.active || s.team != h.team) continue;
                Rect r = s.rect();
                if (absf(r.cx() - h.body.pos.x) > a.radius + r.w * 0.5f || absf(r.cy() - h.body.pos.y) > a.radius + r.h * 0.5f) continue;
                if (!s.built) s.progress = std::min(1.f, s.progress + 0.25f);
                healStruct(w, i, a.value, h.slot);
                any = true;
            }
            for (int i = 0; i < MAX_UNITS; i++) {
                Unit& u = w.units[i];
                if (!u.active || u.team != h.team || absf(u.body.pos.x - h.body.pos.x) > a.radius) continue;
                healUnit(w, i, b.units[u.type].role == UnitRole::Siege ? a.value * 0.6f : a.value * 0.2f, h.slot);
            }
            w.emit(EV_HEAL, h.body.pos.x + h.facing * 12.f, h.body.pos.y - 10, any ? 1 : 0, h.team);
            break;
        }
        case AbKind::Turret: {
            float tx = h.body.pos.x + h.facing * 22.f;
            float ty = w.map->groundBelow(tx, h.body.pos.y - 8);
            Rect r(tx - 7, ty - 18, 14, 18);
            bool free = true;
            for (auto& s : w.structs) if (s.active && s.rect().overlaps(r)) free = false;
            if (ty - h.body.pos.y > 40) free = false;
            if (free) {
                int si = spawnStruct(w, ST_TURRET, h.team, Vec2(tx, ty), true, -1, -1);
                if (si >= 0) {
                    w.structs[si].life = w.bal->structs[ST_TURRET].lifetime;
                    w.emit(EV_BUILD_DONE, tx, ty, ST_TURRET, h.team);
                }
            } else {
                h.cd[h.act] = 0.5f;  // reembolsa quase todo o tempo de recarga
            }
            break;
        }
        case AbKind::SiegeBoost: {
            for (int i = 0; i < MAX_UNITS; i++) {
                Unit& u = w.units[i];
                if (!u.active || u.team != h.team || absf(u.body.pos.x - h.body.pos.x) > a.radius) continue;
                u.boost = a.duration;
                healUnit(w, i, u.maxHp * 0.2f, h.slot);
            }
            for (int i = 0; i < MAX_STRUCTS; i++) {
                Structure& s = w.structs[i];
                if (!s.active || s.team != h.team || absf(s.pos.x - h.body.pos.x) > a.radius) continue;
                s.boost = a.duration;
                healStruct(w, i, s.maxHp * 0.1f, h.slot);
            }
            h.siegeBoost = a.duration;
            w.emit(EV_BARRIER, h.body.pos.x, h.body.pos.y - 10, h.slot, uint8_t(a.radius));
            break;
        }
        default: break;
    }
}

void updateHeroActions(World& w, Hero& h) {
    const ClassDef& cd = w.bal->classes[h.cls];
    for (float& c : h.cd) c = std::max(0.f, c - SIM_DT);
    if (h.dashCd > 0) h.dashCd -= SIM_DT;
    if (h.dashIframes > 0) h.dashIframes -= SIM_DT;
    bool canAct = h.state == HeroState::Alive && h.stun <= 0 && h.freeze <= 0;
    auto pressed = [&](uint16_t bt) { return (h.input.buttons & bt) && !(h.prevInput.buttons & bt); };
    const AbilityDef& def = cd.ab[AB_DEFENSE];
    if (def.kind == AbKind::Block) {
        bool want = canAct && (h.input.buttons & BTN_DEFEND) && h.act < 0 && h.cd[AB_DEFENSE] <= 0;
        // a guarda tem tempo maximo ("duration" da classe ou blockMaxHold); passou disso, entra em recarga
        float maxHold = def.duration > 0.f ? def.duration : w.bal->blockMaxHold;
        if (want) {
            h.blockTime += SIM_DT;
            if (h.blockTime > maxHold) want = false;
        }
        if (h.blocking && !want) h.cd[AB_DEFENSE] = def.cooldown * heroCooldownMult(w, h);
        if (!want) h.blockTime = 0.f;
        h.blocking = want;
    } else {
        h.blocking = false;
        h.blockTime = 0.f;
    }
    if (canAct) {
        int want = -1;
        if (pressed(BTN_ATTACK)) want = AB_BASIC;
        else if (pressed(BTN_SKILL1)) want = AB_SKILL1;
        else if (pressed(BTN_SKILL2)) want = AB_SKILL2;
        else if (pressed(BTN_SPECIAL)) want = AB_SPECIAL;
        if (w.debugForceUlt & (1u << h.slot)) { w.debugForceUlt &= uint8_t(~(1u << h.slot)); int fs = w.debugForceSlot; h.cd[fs] = 0; h.act = -1; want = fs; }
        else if (pressed(BTN_DEFEND) && def.kind != AbKind::Block) want = AB_DEFENSE;
        if (want == AB_BASIC && h.act == AB_BASIC) { h.comboQueued = true; want = -1; }
        // esquiva cancela a recuperacao de outros golpes
        if (want == AB_DEFENSE && h.act >= 0 && h.cd[AB_DEFENSE] <= 0) {
            const AbilityDef& cur = cd.ab[h.act];
            if (h.actTime >= cur.startup + cur.active) h.act = -1;
        }
        // habilidade cancela a recuperacao do ataque basico (golpe -> habilidade sem espera)
        if ((want == AB_SKILL1 || want == AB_SKILL2 || want == AB_SPECIAL) && h.act == AB_BASIC && h.cd[want] <= 0) {
            const AbilityDef& cur = cd.ab[AB_BASIC];
            if (h.actTime >= cur.startup + cur.active) { h.act = -1; h.comboQueued = false; }
        }
        if (want >= 0 && h.act < 0 && h.cd[want] <= 0 && !h.blocking) startAction(w, h, want);
        // dash universal: cancela a recuperacao de qualquer acao; 1 por pulo no ar
        if (pressed(BTN_DASH) && h.dashCd <= 0 && h.dashTime <= 0 && (h.body.onGround || h.airDashLeft > 0)) {
            bool canDash = h.act < 0;
            if (!canDash) {
                const AbilityDef& cur = cd.ab[h.act];
                canDash = h.actTime >= cur.startup + cur.active;
            }
            if (canDash) {
                const Balance::DashDef& dd = w.bal->dash;
                h.act = -1; h.comboQueued = false; h.blocking = false; h.blockTime = 0.f;
                h.dashDir = int8_t(h.input.mx != 0 ? (h.input.mx > 0 ? 1 : -1) : h.facing);
                h.facing = h.dashDir;
                h.dashTime = dd.time;
                h.dashIframes = dd.iframes;
                h.dashCd = dd.cooldown;
                bool air = !h.body.onGround;
                if (air) h.airDashLeft--;
                w.emit(EV_DASH, h.body.pos.x, h.body.pos.y, h.slot, air ? 1 : 0);
                powersOnMove(w, h, false, true);
            }
        }
    }
    if (h.comboWindow > 0) h.comboWindow -= SIM_DT;
    if (h.act < 0) return;

    const AbilityDef& a = cd.ab[h.act];
    float t0 = h.actTime;
    h.actTime += SIM_DT;
    float t1 = h.actTime;
    float s = a.startup, e = a.startup + a.active, total = e + a.recovery;
    bool activeNow = t1 > s && t0 < e;
    if (!h.actFired && t1 >= s) {
        h.actFired = true;
        if (!powersFire(w, h, h.act)) fireAbility(w, h, a);
        if (a.kind == AbKind::Melee || a.kind == AbKind::Slam || a.kind == AbKind::Dash || a.kind == AbKind::Spin) {
            uint8_t style = a.kind == AbKind::Spin ? 3 : (a.kind == AbKind::Slam || a.dmg >= 1.5f) ? 1 : (a.hitW >= a.hitH * 2.2f ? 2 : 0);
            float cx = a.kind == AbKind::Spin ? h.body.pos.x : h.body.pos.x + h.facing * a.hitX;
            w.emit(EV_SLASH, cx, h.body.pos.y - a.hitY, h.slot, style, uint16_t(a.kind == AbKind::Spin ? a.radius * 2 : a.hitW), h.cls);
        }
    }
    if (powersTick(w, h, h.act, t0, t1)) activeNow = false;
    if (activeNow) {
        float comboMult = (h.act == AB_BASIC && a.combo > 1 && h.comboStep == a.combo - 1) ? 1.4f : 1.f;
        switch (a.kind) {
            case AbKind::Melee:
            case AbKind::Slam:
            case AbKind::Dash: {
                Rect box(h.body.pos.x + h.facing * a.hitX - a.hitW * 0.5f, h.body.pos.y - a.hitY - a.hitH * 0.5f, a.hitW, a.hitH);
                meleeHit(w, h, a, box, comboMult);
                break;
            }
            case AbKind::Spin: {
                h.spinTick -= SIM_DT;
                if (h.spinTick <= 0) { h.hitCount = 0; h.spinTick = 0.2f; }
                Rect box(h.body.pos.x - a.radius, h.body.pos.y - a.hitY - a.hitH * 0.5f, a.radius * 2, a.hitH);
                // acertos do meio empurram pouco (o alvo fica na area); so a ultima volta lanca longe
                bool lastTurn = e - t1 < 0.2f;
                meleeHit(w, h, a, box, 1.f, lastTurn ? 1.f : 0.25f);
                break;
            }
            case AbKind::Dodge:
                h.invuln = std::max(h.invuln, SIM_DT * 1.5f);
                break;
            default: break;
        }
    }
    if (t1 >= total) {
        bool wasBasic = h.act == AB_BASIC;
        h.act = -1;
        if (wasBasic) {
            h.comboWindow = 0.3f;
            if (h.comboQueued && canAct && h.cd[AB_BASIC] <= 0) startAction(w, h, AB_BASIC);
        }
    }
}

void updateProjectiles(World& w) {
    const Map& m = *w.map;
    for (int i = 0; i < MAX_PROJ; i++) {
        Projectile& p = w.projs[i];
        if (!p.active) continue;
        const bool special = p.type >= PJ_WAVE;
        DmgInfo d;
        d.amount = p.damage; d.team = p.team; d.srcHero = p.ownerHero;
        float dir = p.vel.x >= 0 ? 1.f : -1.f;
        d.srcX = p.pos.x - dir * 12.f;
        d.knockX = dir * p.knock; d.knockY = p.knock * 0.3f; d.stun = p.stun; d.freeze = p.freeze;
        d.structMult = p.structMult; d.unitMult = p.unitMult; d.canCrit = p.ownerHero >= 0; d.projectile = true;
        d.fromUnit = p.fromUnit;
        d.fx = (p.type == PJ_SHARD) ? IFX_ICE : (p.type == PJ_WAVE || p.type == PJ_DART) ? IFX_ARCANE : (p.type == PJ_BOLTX) ? IFX_BLUNT : p.type == PJ_ICE ? IFX_ICE : p.type == PJ_FIREBALL ? IFX_FIRE : (p.type == PJ_BOLT || p.type == PJ_ORB || p.type == PJ_CHARGED) ? IFX_ARCANE
             : (p.type == PJ_ROCK || p.type == PJ_BALLISTA) ? IFX_BLUNT : IFX_CUT;
        // caixa de acerto do tamanho do desenho (bolas e orbes maiores que flechas)
        float phw = 5, phh = 3;
        if (p.type == PJ_FIREBALL || p.type == PJ_ORB || p.type == PJ_ROCK) { phw = 7; phh = 7; }
        else if (p.type == PJ_ICE || p.type == PJ_BOLT || p.type == PJ_CHARGED) { phw = 7; phh = 5; }
        auto explode = [&]() {
            if (p.radius > 0) {
                w.emit(EV_EXPLODE, p.pos.x, p.pos.y, uint8_t(p.radius), p.team, 0);
                DmgInfo dd = d; dd.knockX = absf(d.knockX);
                areaDamage(w, p.pos.x, p.pos.y, p.radius, dd, true);
            }
            p.active = false;
        };
        p.life -= SIM_DT;
        if (p.life <= 0) {
            if (p.radius <= 0 && d.fx != IFX_CUT) w.emit(EV_HIT, p.pos.x, p.pos.y, 2, 0, 0, uint8_t(d.fx + 1));   // dissipa no ar
            explode();
            if (special) powersProjEnd(w, p);
            continue;
        }
        p.vel.y += p.gravity * SIM_DT;
        // movimento em sub-passos para nao atravessar alvos finos
        int sub = 2;
        bool done = false;
        for (int k = 0; k < sub && !done; k++) {
            p.pos += p.vel * (SIM_DT / float(sub));
            if (p.pos.x < -32 || p.pos.x > m.pixelW() + 32 || p.pos.y > m.pixelH() + 32) { p.active = false; done = true; break; }
            if (m.solidAt(int(std::floor(p.pos.x / TILE)), int(std::floor(p.pos.y / TILE)))) {
                w.emit(EV_HIT, p.pos.x, p.pos.y, 2, 0, 0, uint8_t(d.fx + 1));
                explode(); done = true; break;
            }
            if (powersProjBlocked(w, p)) {   // muralha de cristal
                w.emit(EV_HIT, p.pos.x, p.pos.y, 2, 0, 0, uint8_t(IFX_ICE + 1));
                explode(); done = true; break;
            }
            Rect pr(p.pos.x - phw, p.pos.y - phh, phw * 2, phh * 2);
            for (int j = 0; j < MAX_HEROES && !done; j++) {
                Hero& h = w.heroes[j];
                if (!h.active || h.state != HeroState::Alive || h.team == p.team || !h.body.rect().overlaps(pr)) continue;
                uint16_t hid = uint16_t(HERO_HIT_BASE + j);
                bool seen = false;
                for (int q = 0; q < p.hitCount; q++) if (p.hitIds[q] == hid) seen = true;
                if (seen) continue;
                if (powersReflect(w, j, p)) { done = true; break; }   // Bastiao do Pedragon
                if (p.radius > 0) { explode(); done = true; break; }
                damageHero(w, j, d);
                if (!p.pierce) { p.active = false; done = true; break; }
                if (p.hitCount < 8) p.hitIds[p.hitCount++] = hid;
            }
            for (int j = 0; j < MAX_UNITS && !done; j++) {
                Unit& u = w.units[j];
                if (!u.active || u.team == p.team || !u.body.rect().overlaps(pr)) continue;
                bool seen = false;
                for (int q = 0; q < p.hitCount; q++) if (p.hitIds[q] == u.id) seen = true;
                if (seen) continue;
                if (p.radius > 0) { explode(); done = true; break; }
                damageUnit(w, j, d);
                if (!p.pierce) { p.active = false; done = true; break; }
                if (p.hitCount < 8) p.hitIds[p.hitCount++] = u.id;
            }
            for (int j = 0; j < MAX_CREATURES && !done && p.team < MAX_TEAMS; j++) {
                Creature& c = w.creatures[j];
                if (!c.active || !c.rect().overlaps(pr)) continue;
                uint16_t hid = uint16_t(CREATURE_HIT_BASE + j);
                bool seen = false;
                for (int q = 0; q < p.hitCount; q++) if (p.hitIds[q] == hid) seen = true;
                if (seen) continue;
                if (p.radius > 0) { explode(); done = true; break; }
                damageCreature(w, j, d);
                if (!p.pierce) { p.active = false; done = true; break; }
                if (p.hitCount < 8) p.hitIds[p.hitCount++] = hid;
            }
            if (!done && p.ownerHero >= 0) hitLevers(w, pr);
            if (!done && p.team != BOSS_TEAM && w.boss.alive() && w.boss.rect().overlaps(pr)) {
                bool seen = false;
                for (int q = 0; q < p.hitCount; q++) if (p.hitIds[q] == BOSS_HIT_ID) seen = true;
                if (!seen) {
                    if (p.radius > 0) { explode(); done = true; }
                    else {
                        damageBoss(w, d);
                        if (!p.pierce) { p.active = false; done = true; }
                        else if (p.hitCount < 8) p.hitIds[p.hitCount++] = BOSS_HIT_ID;
                    }
                }
            }
            for (int j = 0; j < MAX_STRUCTS && !done; j++) {
                Structure& s = w.structs[j];
                if (!s.active || s.team == p.team || !s.rect().overlaps(pr)) continue;
                bool seen = false;
                for (int q = 0; q < p.hitCount; q++) if (p.hitIds[q] == s.id) seen = true;
                if (seen) continue;
                if (p.radius > 0) { explode(); done = true; break; }
                damageStruct(w, j, d);
                if (!p.pierce) { p.active = false; done = true; break; }
                if (p.hitCount < 8) p.hitIds[p.hitCount++] = s.id;
            }
        }
        if (special && !p.active) powersProjEnd(w, p);
    }
}

}  // namespace simx
