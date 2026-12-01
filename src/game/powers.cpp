// Poderes v2: ultimates com cena (tela escura + faixa), estados novos e modificadores
// Desenho e regras em docs/PODERES_v2.md. Numeros das ultimates em data/classes/*.json ("special").
#include "powers.h"

#include <algorithm>
#include <cmath>

namespace simx {
namespace {

const AbilityDef& abOf(const World& w, const Hero& h, int slot) { return w.bal->classes[h.cls].ab[slot]; }

bool isUlt(const World& w, const Hero& h) {
    return h.act == AB_SPECIAL && abOf(w, h, AB_SPECIAL).kind == AbKind::Ultimate;
}

float groundAt(const World& w, float x, float y) {
    float g = w.map->groundBelow(x, y);
    if (g - y > 160.f || g < 0) return y;   // sem chao perto: fica na altura de partida
    return g;
}

// ponto a frente do heroi, dentro do mapa
float aheadX(const World& w, const Hero& h, float dist) {
    float x = h.body.pos.x + float(h.facing) * dist;
    return clampf(x, 16.f, float(w.map->pixelW()) - 16.f);
}

// mira inteligente: heroi inimigo mais perto (depois tropa) dentro do alcance; sem alvo, a frente.
// Vira o heroi para o alvo.
float aimX(const World& w, Hero& h, float range, float fallback) {
    float best = 1e9f, bx = 0; bool found = false;
    for (const Hero& o : w.heroes) {
        if (!o.active || o.state != HeroState::Alive || !w.isEnemy(o.team, h.team) || o.hidden) continue;
        float dx = o.body.pos.x - h.body.pos.x, dy = absf(o.body.pos.y - h.body.pos.y);
        if (absf(dx) > range || dy > 80.f) continue;
        float score = absf(dx) + (dx * h.facing < 0 ? 25.f : 0.f);   // prefere quem esta na frente
        if (score < best) { best = score; bx = o.body.pos.x; found = true; }
    }
    if (!found)
        for (const Unit& u : w.units) {
            if (!u.active || !w.isEnemy(u.team, h.team)) continue;
            float dx = u.body.pos.x - h.body.pos.x;
            if (absf(dx) > range || absf(u.body.pos.y - h.body.pos.y) > 60.f) continue;
            float score = absf(dx) + 200.f;
            if (score < best) { best = score; bx = u.body.pos.x; found = true; }
        }
    if (!found) return aheadX(w, h, fallback);
    if (absf(bx - h.body.pos.x) > 2.f) h.facing = int8_t(bx > h.body.pos.x ? 1 : -1);
    return clampf(bx, 16.f, float(w.map->pixelW()) - 16.f);
}

DmgInfo baseDmg(const World& w, const Hero& h, const AbilityDef& a, float mult) {
    DmgInfo d;
    d.amount = heroAttack(w, h) * a.dmg * mult;
    d.team = h.team; d.srcHero = h.slot; d.srcX = h.body.pos.x;
    d.knockX = h.facing * a.knock; d.knockY = a.knockUp; d.stun = a.stun;
    d.structMult = a.structMult; d.canCrit = false;
    d.hitstop = 0.06f;
    return d;
}

// alvos inimigos proximos (herois primeiro, depois tropas), do mais perto ao mais longe
int collectTargets(const World& w, const Hero& h, float rx, float ry, int8_t* out, int maxOut) {
    struct C { float d; int8_t id; };
    C list[MAX_HEROES + MAX_UNITS];
    int n = 0;
    for (int i = 0; i < MAX_HEROES; i++) {
        const Hero& o = w.heroes[i];
        if (!o.active || o.state != HeroState::Alive || !w.isEnemy(o.team, h.team) || o.hidden) continue;
        float dx = absf(o.body.pos.x - h.body.pos.x), dy = absf(o.body.pos.y - h.body.pos.y);
        if (dx <= rx && dy <= ry) list[n++] = {dx - 1000.f, int8_t(i)};   // heroi sempre antes de tropa
    }
    for (int i = 0; i < MAX_UNITS; i++) {
        const Unit& u = w.units[i];
        if (!u.active || !w.isEnemy(u.team, h.team)) continue;
        float dx = absf(u.body.pos.x - h.body.pos.x), dy = absf(u.body.pos.y - h.body.pos.y);
        if (dx <= rx && dy <= ry) list[n++] = {dx, int8_t(MAX_HEROES + i)};
    }
    std::sort(list, list + n, [](const C& a, const C& b) { return a.d < b.d; });
    int k = std::min(n, maxOut);
    for (int i = 0; i < k; i++) out[i] = list[i].id;
    return k;
}

bool targetPos(const World& w, int8_t id, Vec2& pos, int& facing) {
    if (id < 0) return false;
    if (id < MAX_HEROES) {
        const Hero& o = w.heroes[id];
        if (!o.active || o.state != HeroState::Alive || o.hidden) return false;
        pos = o.body.pos; facing = o.facing; return true;
    }
    const Unit& u = w.units[id - MAX_HEROES];
    if (!u.active) return false;
    pos = u.body.pos; facing = u.facing; return true;
}

void hitTarget(World& w, int8_t id, DmgInfo d) {
    if (id < 0) return;
    if (id < MAX_HEROES) damageHero(w, id, d);
    else damageUnit(w, id - MAX_HEROES, d);
}

void emitPower(World& w, float x, float y, const Hero& h, PowerFx fx, uint8_t c = 0, uint16_t v = 0) {
    w.emit(EV_POWER, x, y, h.slot, uint8_t(fx), v, c);
}

// ---------------------------------------------------------------- ultimates
// t = tempo desde o fim da cena (startup); dt = passo
void ultElyel(World& w, Hero& h, const AbilityDef& a, float t0, float t1) {
    // ECLIPSE: some e reaparece cortando ate 6 vezes (0,2 s cada), depois cai cortando em area
    const float step = 0.2f;
    h.invuln = std::max(h.invuln, 0.1f);
    for (int k = 0; k < 6; k++) {
        float tk = k * step;
        if (!(t0 < tk + 1e-4f && t1 >= tk)) continue;
        if (k == 0) h.ultN = uint8_t(collectTargets(w, h, a.radius, 70.f, h.ultTgt, 6));
        Vec2 tp; int tf = 1;
        int8_t id = h.ultN ? h.ultTgt[k % h.ultN] : int8_t(-1);
        float fromX = h.body.pos.x;
        if (targetPos(w, id, tp, tf)) {
            int side = (k % 2) ? 1 : -1;   // alterna os lados
            h.body.pos.x = clampf(tp.x + side * 14.f, 8.f, float(w.map->pixelW()) - 8.f);
            h.body.pos.y = tp.y;
            h.facing = int8_t(tp.x >= h.body.pos.x ? 1 : -1);
            DmgInfo d = baseDmg(w, h, a, 0.55f);
            d.knockX = h.facing * 40.f; d.knockY = 30.f; d.stun = 0.2f; d.srcX = h.body.pos.x;
            hitTarget(w, id, d);
        } else {
            DmgInfo d = baseDmg(w, h, a, 0.4f);
            areaDamage(w, h.body.pos.x + h.facing * 16.f, h.body.pos.y - 10.f, 26.f, d, false);
        }
        emitPower(w, h.body.pos.x, h.body.pos.y, h, PF_ELYEL_CUT, uint8_t(k), uint16_t(clampf(fromX, 0, 65535)));
    }
    float tEnd = a.active - 0.05f;
    if (t0 < tEnd && t1 >= tEnd) {
        DmgInfo d = baseDmg(w, h, a, 1.3f);
        d.knockX = h.facing * a.knock; d.knockY = a.knockUp; d.stun = 0.5f;
        areaDamage(w, h.body.pos.x, h.body.pos.y - 10.f, 44.f, d, true);
        emitPower(w, h.body.pos.x, h.body.pos.y, h, PF_ELYEL_END, 0, 44);
    }
}

void ultYohann(World& w, Hero& h, const AbilityDef& a, float t0, float t1) {
    // INVERNO ETERNO: esfera gigante de gelo cai a frente e congela tudo na area
    if (t0 <= 0.f && t1 > 0.f) {
        h.ultX = aimX(w, h, 150.f, 78.f);
        h.ultY = groundAt(w, h.ultX, h.body.pos.y - 30.f);
        emitPower(w, h.ultX, h.ultY, h, PF_YOHANN_ORB, 0, uint16_t(a.radius));
    }
    const float hit = 0.5f;
    if (t0 < hit && t1 >= hit) {
        DmgInfo d = baseDmg(w, h, a, 1.f);
        d.freeze = a.duration; d.stun = 0; d.knockX = 60; d.knockY = 90; d.fx = IFX_ICE;
        areaDamage(w, h.ultX, h.ultY - 14.f, a.radius, d, true);
        for (auto& o : w.heroes)
            if (o.active && o.state == HeroState::Alive && w.isEnemy(o.team, h.team) &&
                absf(o.body.pos.x - h.ultX) < a.radius && absf(o.body.pos.y - h.ultY) < a.radius) { o.chill = 3; o.chillT = 4.f; }
        emitPower(w, h.ultX, h.ultY, h, PF_YOHANN_HIT, 0, uint16_t(a.radius));
    }
}

void ultLeap(World& w, Hero& h, const AbilityDef& a, float t0, float t1, bool pedragon) {
    // JUIZO DO MARTELO / LANCA DOS CEUS: sai da tela, marca o chao e cai como meteoro
    if (t0 <= 0.f && t1 > 0.f) {
        emitPower(w, h.body.pos.x, h.body.pos.y, h, PF_LEAP, h.cls);
        h.hidden = true;
        h.ultX = aimX(w, h, 150.f, pedragon ? 70.f : 84.f);
        h.ultY = groundAt(w, h.ultX, h.body.pos.y - 30.f);
        emitPower(w, h.ultX, h.ultY, h, PF_RETICLE, h.cls, uint16_t(a.radius));
    }
    float hit = a.active * 0.7f;
    if (t0 < hit && t1 >= hit) {
        h.hidden = false;
        h.body.pos = Vec2(h.ultX, h.ultY);
        h.body.vel = Vec2(0, 0);
        DmgInfo d = baseDmg(w, h, a, 1.f);
        d.knockX = 120; d.knockY = a.knockUp; d.stun = a.stun; d.hitstop = 0.1f;
        d.fx = pedragon ? IFX_BLUNT : IFX_CUT;
        areaDamage(w, h.ultX, h.ultY - 10.f, a.radius, d, true);
        emitPower(w, h.ultX, h.ultY, h, pedragon ? PF_PED_IMPACT : PF_CARO_IMPACT, h.cls, uint16_t(a.radius));
        if (!pedragon) {
            // lancas de vento caindo em volta
            for (int k = 0; k < 6; k++) {
                float ox = (float(k) - 2.5f) * 22.f;
                int p = spawnProjectile(w, PJ_RAIN, h.team, h.slot, Vec2(h.ultX + ox, h.ultY - 120.f - float(k % 2) * 18.f),
                                        Vec2(0, 260.f), heroAttack(w, h) * 0.6f);
                if (p >= 0) w.projs[p].knock = 60;
            }
        }
    }
    if (h.hidden) h.invuln = std::max(h.invuln, 0.1f);
}

void ultLeonhart(World& w, Hero& h, const AbilityDef& a, float t0, float t1) {
    // RUGIDO DO REI: leao espectral, investida longa atravessando todos e bencao aos aliados
    if (t0 <= 0.f && t1 > 0.f) {
        aimX(w, h, 160.f, 0.f);   // so vira para o alvo
        emitPower(w, h.body.pos.x, h.body.pos.y, h, PF_LEON_CHARGE, h.facing < 0 ? 1 : 0);
        for (auto& o : w.heroes) {
            if (!o.active || o.state != HeroState::Alive || o.team != h.team) continue;
            if (absf(o.body.pos.x - h.body.pos.x) > 130.f || absf(o.body.pos.y - h.body.pos.y) > 80.f) continue;
            o.roar = a.duration;
            emitPower(w, o.body.pos.x, o.body.pos.y, h, PF_LEON_BUFF, o.slot);
        }
        h.roar = a.duration;
    }
    h.invuln = std::max(h.invuln, SIM_DT * 1.5f);
    Rect box(h.body.pos.x - 16.f, h.body.pos.y - 26.f, 32.f, 28.f);
    DmgInfo d = baseDmg(w, h, a, 1.f);
    d.knockX = h.facing * a.knock; d.knockY = a.knockUp; d.stun = a.stun; d.fx = IFX_CUT;
    for (int i = 0; i < MAX_HEROES; i++) {
        Hero& o = w.heroes[i];
        if (!o.active || o.state != HeroState::Alive || !w.isEnemy(o.team, h.team) || !o.body.rect().overlaps(box)) continue;
        bool seen = false;
        for (int q = 0; q < h.hitCount; q++) if (h.hitIds[q] == uint16_t(65000 + i)) seen = true;
        if (seen) continue;
        if (h.hitCount < 24) h.hitIds[h.hitCount++] = uint16_t(65000 + i);
        damageHero(w, i, d);
    }
    for (int i = 0; i < MAX_UNITS; i++) {
        Unit& u = w.units[i];
        if (!u.active || !w.isEnemy(u.team, h.team) || !u.body.rect().overlaps(box)) continue;
        bool seen = false;
        for (int q = 0; q < h.hitCount; q++) if (h.hitIds[q] == u.id) seen = true;
        if (seen) continue;
        if (h.hitCount < 24) h.hitIds[h.hitCount++] = u.id;
        damageUnit(w, i, d);
    }
    if (w.boss.alive() && w.boss.rect().overlaps(box)) {
        bool seen = false;
        for (int q = 0; q < h.hitCount; q++) if (h.hitIds[q] == BOSS_HIT_ID) seen = true;
        if (!seen) { if (h.hitCount < 24) h.hitIds[h.hitCount++] = BOSS_HIT_ID; damageBoss(w, d); }
    }
    (void)t1;
}

void ultBrunor(World& w, Hero& h, const AbilityDef& a, float t0, float t1) {
    // FURIA DO BERSERKER: rugido que empurra; depois 7 s maior, mais forte e imune a controle
    if (t0 <= 0.f && t1 > 0.f) {
        h.berserk = a.duration;
        h.fury = 100;
        DmgInfo d = baseDmg(w, h, a, 1.f);
        d.knockX = a.knock; d.knockY = a.knockUp; d.stun = a.stun; d.fx = IFX_FIRE;
        areaDamage(w, h.body.pos.x, h.body.pos.y - 12.f, a.radius, d, true);
        emitPower(w, h.body.pos.x, h.body.pos.y, h, PF_BRUNOR_RAGE, 0, uint16_t(a.radius));
    }
}

void ultVithur(World& w, Hero& h, const AbilityDef& a, float t0, float t1) {
    // MIL PICADAS: invisivel, marca ate 3 alvos e aparece nas costas de cada um
    h.stealth = std::max(h.stealth, 0.2f);
    h.invuln = std::max(h.invuln, 0.1f);
    if (t0 <= 0.f && t1 > 0.f) {
        h.ultN = uint8_t(collectTargets(w, h, a.radius, 80.f, h.ultTgt, 3));
        for (int k = 0; k < h.ultN; k++) {
            Vec2 tp; int tf;
            if (targetPos(w, h.ultTgt[k], tp, tf)) emitPower(w, tp.x, tp.y, h, PF_VITHUR_MARK, uint8_t(k));
        }
    }
    if (h.ultN == 0 && t0 < 0.4f && t1 >= 0.4f) {   // sem alvo: golpe em area (monstros, chefe)
        DmgInfo d = baseDmg(w, h, a, 1.f);
        areaDamage(w, h.body.pos.x + h.facing * 14.f, h.body.pos.y - 10.f, 30.f, d, false);
    }
    for (int k = 0; k < 3; k++) {
        float tk = 0.4f + k * 0.25f;
        if (!(t0 < tk && t1 >= tk) || k >= h.ultN) continue;
        Vec2 tp; int tf = 1;
        if (!targetPos(w, h.ultTgt[k], tp, tf)) continue;
        float fromX = h.body.pos.x;
        // nas costas do alvo (o golpe pelas costas e critico)
        h.body.pos.x = clampf(tp.x - float(tf) * 12.f, 8.f, float(w.map->pixelW()) - 8.f);
        h.body.pos.y = tp.y;
        h.facing = int8_t(tp.x >= h.body.pos.x ? 1 : -1);
        DmgInfo d = baseDmg(w, h, a, 1.f);
        d.canCrit = true; d.knockX = h.facing * a.knock; d.knockY = a.knockUp; d.stun = a.stun; d.srcX = h.body.pos.x;
        d.fx = IFX_CUT;
        int8_t id = h.ultTgt[k];
        hitTarget(w, id, d);
        if (id >= 0 && id < MAX_HEROES) {
            Hero& o = w.heroes[id];
            o.poison = 3.f; o.poisonDps = heroAttack(w, h) * 0.35f; o.poisonSrc = int8_t(h.slot);
        }
        emitPower(w, h.body.pos.x, h.body.pos.y, h, PF_VITHUR_STRIKE, uint8_t(k), uint16_t(clampf(fromX, 0, 65535)));
    }
}

void ultDanyel(World& w, Hero& h, const AbilityDef& a, float t0, float t1) {
    // BOMBARDEIO DE CERCO: retícula na frente e 8 bombas de catapulta
    if (t0 <= 0.f && t1 > 0.f) {
        h.ultX = aimX(w, h, 170.f, 92.f);
        h.ultY = groundAt(w, h.ultX, h.body.pos.y - 30.f);
        emitPower(w, h.ultX, h.ultY, h, PF_RETICLE, h.cls, uint16_t(a.radius));
    }
    for (int k = 0; k < a.count; k++) {
        float tk = 0.55f + k * 0.11f;
        if (!(t0 < tk && t1 >= tk)) continue;
        if (k == 0) emitPower(w, h.ultX, h.ultY, h, PF_DANYEL_DROP);
        static const float offs[] = {-0.1f, 0.6f, -0.7f, 0.25f, 0.95f, -0.4f, -1.0f, 0.4f};
        float bx = h.ultX + offs[k % 8] * a.radius;
        int p = spawnProjectile(w, PJ_ROCK, h.team, h.slot, Vec2(bx, h.ultY - 150.f), Vec2(0, 200.f), heroAttack(w, h) * a.dmg);
        if (p >= 0) {
            Projectile& pj = w.projs[p];
            pj.radius = 24; pj.structMult = a.structMult; pj.knock = a.knock; pj.stun = a.stun; pj.gravity = 420; pj.life = 2.f;
        }
    }
}


// ---------------------------------------------------------------- zonas e kits (Q, W, passivas)
Zone* addZone(World& w, uint8_t type, const Hero& h, float x, float y, float r, float life, float dmg) {
    for (auto& z : w.zones) {
        if (z.active) continue;
        z = Zone(); z.active = true; z.type = type; z.team = h.team; z.owner = int8_t(h.slot); z.dir = h.facing;
        z.x = x; z.y = y; z.r = r; z.life = life; z.dmg = dmg;
        return &z;
    }
    return nullptr;
}

bool powerKind(const World& w, const Hero& h, int slot) { return abOf(w, h, slot).kind == AbKind::Power; }

// dano em todos os inimigos na caixa, uma vez por acao (hitIds)
int hitBox(World& w, Hero& h, const Rect& box, DmgInfo d, bool* hadMarks = nullptr) {
    int n = 0;
    for (int i = 0; i < MAX_HEROES; i++) {
        Hero& o = w.heroes[i];
        if (!o.active || o.state != HeroState::Alive || !w.isEnemy(o.team, h.team) || o.hidden || !o.body.rect().overlaps(box)) continue;
        bool seen = false;
        for (int q = 0; q < h.hitCount; q++) if (h.hitIds[q] == uint16_t(65000 + i)) seen = true;
        if (seen) continue;
        if (h.hitCount < 24) h.hitIds[h.hitCount++] = uint16_t(65000 + i);
        if (hadMarks && o.marks >= 2) *hadMarks = true;
        DmgInfo dd = d; dd.knockX = (o.body.pos.x >= h.body.pos.x ? 1.f : -1.f) * absf(d.knockX);
        if (damageHero(w, i, dd)) n++;
    }
    for (int i = 0; i < MAX_UNITS; i++) {
        Unit& u = w.units[i];
        if (!u.active || !w.isEnemy(u.team, h.team) || !u.body.rect().overlaps(box)) continue;
        bool seen = false;
        for (int q = 0; q < h.hitCount; q++) if (h.hitIds[q] == u.id) seen = true;
        if (seen) continue;
        if (h.hitCount < 24) h.hitIds[h.hitCount++] = u.id;
        DmgInfo dd = d; dd.knockX = (u.body.pos.x >= h.body.pos.x ? 1.f : -1.f) * absf(d.knockX);
        if (damageUnit(w, i, dd)) n++;
    }
    for (int i = 0; i < MAX_CREATURES; i++) {
        Creature& c = w.creatures[i];
        if (!c.active || !c.rect().overlaps(box)) continue;
        bool seen = false;
        for (int q = 0; q < h.hitCount; q++) if (h.hitIds[q] == uint16_t(CREATURE_HIT_BASE + i)) seen = true;
        if (seen) continue;
        if (h.hitCount < 24) h.hitIds[h.hitCount++] = uint16_t(CREATURE_HIT_BASE + i);
        damageCreature(w, i, d);
    }
    if (w.boss.alive() && w.boss.rect().overlaps(box)) {
        bool seen = false;
        for (int q = 0; q < h.hitCount; q++) if (h.hitIds[q] == BOSS_HIT_ID) seen = true;
        if (!seen) { if (h.hitCount < 24) h.hitIds[h.hitCount++] = BOSS_HIT_ID; damageBoss(w, d); }
    }
    return n;
}

// avanca ate 'dist' na direcao do heroi, parando antes de parede
float freePathX(const World& w, const Hero& h, float dist) {
    float x = h.body.pos.x;
    int dir = h.facing;
    for (float s = 4.f; s <= dist; s += 4.f) {
        float nx = h.body.pos.x + dir * s;
        float y0 = h.body.pos.y - h.body.h + 1.f, y1 = h.body.pos.y - 2.f;
        bool solid = false;
        for (float yy = y0; yy <= y1; yy += 6.f)
            if (w.map->solidAt(int(std::floor((nx + dir * 5.f) / TILE)), int(std::floor(yy / TILE)))) solid = true;
        if (solid || nx < 8.f || nx > float(w.map->pixelW()) - 8.f) break;
        x = nx;
    }
    return x;
}

int spawnPowerProj(World& w, Hero& h, int type, Vec2 pos, Vec2 vel, float dmg) {
    int p = spawnProjectile(w, type, h.team, h.slot, pos, vel, dmg);
    if (p < 0) return -1;
    Projectile& pj = w.projs[p];
    switch (type) {
        case PJ_WAVE: pj.life = 0.75f; pj.pierce = true; pj.knock = 120; pj.stun = 0.3f; break;
        case PJ_SHARD: pj.life = 0.9f; pj.knock = 70; pj.stun = 0.15f; break;
        case PJ_DART: pj.life = 0.7f; pj.gravity = 30; pj.knock = 30; pj.stun = 0.05f; break;
        case PJ_BOLTX: pj.life = 1.0f; pj.gravity = 60; pj.knock = 40; pj.stun = 0.1f; break;
        case PJ_WINDBLADE: pj.life = 0.6f; pj.pierce = true; pj.knock = 110; pj.stun = 0.2f; break;
        default: break;
    }
    return p;
}

// Q/W: momento do disparo (fim do startup)
void kitFire(World& w, Hero& h, int slot, const AbilityDef& a) {
    float atk = heroAttack(w, h) * a.dmg;
    float fx = h.body.pos.x, fy = h.body.pos.y;
    if (slot == AB_DEFENSE) {
        switch (h.cls) {
            case CL_PEDRAGON:   // Bastiao: crava o escudo; imovel, invencivel, devolve projeteis
                emitPower(w, fx, fy, h, PF_BASTION, 0, uint16_t(a.active * 100.f));
                break;
            case CL_VITHUR:     // Veu Esmeralda: fumaca e invisibilidade
                h.stealth = a.duration > 0 ? a.duration : 2.5f;
                emitPower(w, fx, fy, h, PF_SMOKE);
                break;
            case CL_DANYEL: {   // Muralha Portatil: escudo de madeira e ferro a frente
                float dur = a.duration > 0 ? a.duration : 2.f;
                float wx = aheadX(w, h, 12.f);
                float wy = groundAt(w, wx, fy - 20.f);
                addZone(w, ZN_WOODWALL, h, wx, wy, 5.f, dur, 0);
                emitPower(w, wx, wy, h, PF_WOODWALL, 0, uint16_t(dur * 100.f));
                break;
            }
            default: break;
        }
        return;
    }
    // mira assistida dos projeteis de Q: vira para o inimigo mais perto (preferindo quem esta na frente)
    if (slot == AB_SKILL1 && (h.cls == CL_ELYEL || h.cls == CL_YOHANN || h.cls == CL_VITHUR || h.cls == CL_DANYEL)) aimX(w, h, 200.f, 0.f);
    switch (h.cls * 2 + (slot == AB_SKILL2 ? 1 : 0)) {
        case CL_ELYEL * 2:   // Onda Sombria
            spawnPowerProj(w, h, PJ_WAVE, Vec2(fx + h.facing * 8.f, fy - 9.f), Vec2(h.facing * a.speed, 0), atk);
            break;
        case CL_ELYEL * 2 + 1: {   // Passo das Sombras
            float nx = freePathX(w, h, a.radius > 0 ? a.radius : 72.f);
            Rect box(std::min(fx, nx) - 6.f, fy - 24.f, absf(nx - fx) + 12.f, 26.f);
            h.body.pos.x = nx;
            bool marked = false;
            DmgInfo d = baseDmg(w, h, a, 1.f); d.fx = IFX_CUT; d.canCrit = true;
            hitBox(w, h, box, d, &marked);
            if (marked) h.cd[AB_SKILL2] *= 0.5f;   // atravessou alvo marcado: recarga pela metade
            h.invuln = std::max(h.invuln, 0.15f);
            emitPower(w, nx, fy, h, PF_STEP, h.cls, uint16_t(clampf(fx, 0, 65535)));
            break;
        }
        case CL_YOHANN * 2:   // Estilhaco Glacial
            spawnPowerProj(w, h, PJ_SHARD, Vec2(fx + h.facing * 9.f, fy - 13.f), Vec2(h.facing * a.speed, -10.f), atk);
            break;
        case CL_YOHANN * 2 + 1: {   // Muralha de Cristal
            float wx = aheadX(w, h, 24.f);
            float wy = groundAt(w, wx, fy - 20.f);
            addZone(w, ZN_ICEWALL, h, wx, wy, 6.f, a.duration, 0);
            DmgInfo d = baseDmg(w, h, a, 1.f); d.knockX = 40; d.knockY = 260; d.stun = 0.3f; d.fx = IFX_ICE;
            areaDamage(w, wx, wy - 12.f, 16.f, d, false);
            emitPower(w, wx, wy, h, PF_ICEWALL, 0, uint16_t(a.duration * 100.f));
            break;
        }
        case CL_PEDRAGON * 2:   // Quebra-Terra: 3 pilares em sequencia
            addZone(w, ZN_PILLARS, h, fx, fy, 14.f, 0.5f, atk);
            break;
        case CL_PEDRAGON * 2 + 1: {   // Provocacao de Ferro
            for (auto& o : w.heroes) {
                if (!o.active || o.state != HeroState::Alive || !w.isEnemy(o.team, h.team)) continue;
                if (absf(o.body.pos.x - fx) > a.radius || absf(o.body.pos.y - fy) > 50.f) continue;
                o.taunt = a.duration; o.tauntSrc = int8_t(h.slot);
                emitPower(w, o.body.pos.x, o.body.pos.y, h, PF_TAUNTED, o.slot);
            }
            h.armor = a.duration; h.armorAmt = 0.3f;
            emitPower(w, fx, fy, h, PF_TAUNT, 0, uint16_t(a.radius));
            break;
        }
        case CL_LEONHART * 2:   // Bote do Leao: impulso para cima (o resto em kitTick e powersMotion)
            h.body.vel.y = -260.f; h.body.onGround = false;
            emitPower(w, fx, fy, h, PF_WIND_TRAIL, h.cls);
            break;
        case CL_BRUNOR * 2: {   // Demolidor: cratera
            DmgInfo d = baseDmg(w, h, a, 1.f); d.knockX = 90; d.knockY = 190; d.stun = 0.5f; d.fx = IFX_BLUNT; d.hitstop = 0.08f;
            float cx = fx + h.facing * 12.f;
            areaDamage(w, cx, fy - 6.f, a.radius, d, true);
            emitPower(w, cx, fy, h, PF_CRATER, 0, uint16_t(a.radius));
            break;
        }
        case CL_VITHUR * 2:   // Dardo Venenoso
            spawnPowerProj(w, h, PJ_DART, Vec2(fx + h.facing * 8.f, fy - 13.f), Vec2(h.facing * a.speed, -20.f), atk);
            break;
        case CL_VITHUR * 2 + 1: {   // Passo da Vibora: nas costas do inimigo mais perto
            int8_t ids[1];
            int n = collectTargets(w, h, a.radius > 0 ? a.radius : 110.f, 50.f, ids, 1);
            Vec2 tp; int tf = 1;
            if (n && targetPos(w, ids[0], tp, tf)) {
                h.body.pos.x = clampf(tp.x - float(tf) * 12.f, 8.f, float(w.map->pixelW()) - 8.f);
                h.body.pos.y = tp.y;
                h.facing = int8_t(tp.x >= h.body.pos.x ? 1 : -1);
            } else {
                h.body.pos.x = freePathX(w, h, 50.f);
            }
            h.critNext = true;
            h.stealth = std::max(h.stealth, 0.25f);
            h.invuln = std::max(h.invuln, 0.2f);
            emitPower(w, h.body.pos.x, h.body.pos.y, h, PF_STEP, h.cls, uint16_t(clampf(fx, 0, 65535)));
            break;
        }
        case CL_DANYEL * 2:   // Virote Explosivo
            spawnPowerProj(w, h, PJ_BOLTX, Vec2(fx + h.facing * 9.f, fy - 12.f), Vec2(h.facing * a.speed, -30.f), atk);
            break;
        case CL_DANYEL * 2 + 1: {   // Torreta de Arremesso
            float tx = aimX(w, h, 90.f, 56.f);
            if (absf(tx - fx) < 30.f) tx = aheadX(w, h, 40.f);
            float ty = groundAt(w, tx, fy - 30.f);
            addZone(w, ZN_TURRET, h, tx, ty, 7.f, 0.42f, 0);
            emitPower(w, tx, ty, h, PF_TURRET_THROW, 0, uint16_t(clampf(fx, 0, 65535)));
            break;
        }
        case CL_CAROLYNA * 2:   // Investida do Vento (movimento em powersMotion, acertos em kitTick)
            emitPower(w, fx, fy, h, PF_WIND_TRAIL, h.cls);
            if (h.wind < 3) h.wind++;
            break;
        case CL_CAROLYNA * 2 + 1: {   // Tornado
            float tx = aheadX(w, h, 28.f);
            float ty = groundAt(w, tx, fy - 20.f);
            addZone(w, ZN_TORNADO, h, tx, ty, a.radius, a.duration, atk);
            emitPower(w, tx, ty, h, PF_TORNADO, 0, uint16_t(a.duration * 100.f));
            break;
        }
        default: break;
    }
}

// Q/W: a cada passo da acao
void kitTick(World& w, Hero& h, int slot, const AbilityDef& a, float t0, float t1) {
    float s = a.startup, e = a.startup + a.active;
    if (slot == AB_DEFENSE) {
        if (h.cls == CL_PEDRAGON && t1 >= s && t0 <= e) h.invuln = std::max(h.invuln, SIM_DT * 1.5f);
        return;
    }
    switch (h.cls * 2 + (slot == AB_SKILL2 ? 1 : 0)) {
        case CL_LEONHART * 2: {   // Bote: corte em X ao fim do salto
            if (t0 < e && t1 >= e) {
                DmgInfo d = baseDmg(w, h, a, 1.f); d.knockX = 140; d.knockY = 120; d.stun = 0.35f; d.fx = IFX_CUT; d.canCrit = true;
                Rect box(h.body.pos.x + h.facing * 10.f - 16.f, h.body.pos.y - 28.f, 32.f, 30.f);
                hitBox(w, h, box, d);
                emitPower(w, h.body.pos.x + h.facing * 10.f, h.body.pos.y, h, PF_LEON_X);
            }
            break;
        }
        case CL_LEONHART * 2 + 1: {   // Danca do Rei: 3 giros crescentes
            for (int k = 0; k < 3; k++) {
                float tk = s + k * 0.18f;
                if (!(t0 < tk && t1 >= tk)) continue;
                h.hitCount = 0;
                float r = 22.f + k * 6.f;
                DmgInfo d = baseDmg(w, h, a, k == 2 ? 1.6f : 1.f);
                d.knockX = k == 2 ? 170.f : 40.f; d.knockY = k == 2 ? 200.f : 40.f; d.stun = k == 2 ? 0.4f : 0.18f; d.fx = IFX_CUT;
                Rect box(h.body.pos.x - r, h.body.pos.y - 28.f, r * 2.f, 30.f);
                hitBox(w, h, box, d);
                emitPower(w, h.body.pos.x, h.body.pos.y, h, PF_LEON_SPIN, uint8_t(k), uint16_t(r));
            }
            break;
        }
        case CL_BRUNOR * 2 + 1: {   // Ciclone de Machados: puxa e corta a cada 0,25 s
            if (t1 < s || t0 > e) break;
            for (auto& o : w.heroes) {
                if (!o.active || o.state != HeroState::Alive || !w.isEnemy(o.team, h.team) || o.berserk > 0) continue;
                float dx = h.body.pos.x - o.body.pos.x;
                if (absf(dx) < a.radius * 1.7f && absf(dx) > 6.f && absf(o.body.pos.y - h.body.pos.y) < 30.f)
                    o.body.vel.x = (dx > 0 ? 1.f : -1.f) * 75.f;
            }
            float u0 = t0 - s, u1 = t1 - s;
            if (int(std::floor(u1 / 0.25f)) != int(std::floor(u0 / 0.25f))) {
                h.hitCount = 0;
                emitPower(w, h.body.pos.x, h.body.pos.y, h, PF_CYCLONE, 0, uint16_t(a.radius));
                DmgInfo d = baseDmg(w, h, a, 1.f); d.knockX = 20; d.knockY = 30; d.stun = 0.15f; d.fx = IFX_CUT;
                Rect box(h.body.pos.x - a.radius, h.body.pos.y - 28.f, a.radius * 2.f, 30.f);
                hitBox(w, h, box, d);
            }
            break;
        }
        case CL_CAROLYNA * 2: {   // Investida do Vento: atravessa acertando
            if (t1 < s || t0 > e) break;
            DmgInfo d = baseDmg(w, h, a, 1.f); d.knockX = 150; d.knockY = 70; d.stun = 0.3f; d.fx = IFX_CUT; d.canCrit = true;
            Rect box(h.body.pos.x - 8.f + h.facing * 6.f, h.body.pos.y - 24.f, 22.f, 26.f);
            hitBox(w, h, box, d);
            break;
        }
        default: break;
    }
}

void zonesUpdate(World& w) {
    for (auto& z : w.zones) {
        if (!z.active) continue;
        float t0 = z.t;
        z.t += SIM_DT;
        Hero* owner = (z.owner >= 0 && z.owner < MAX_HEROES) ? &w.heroes[z.owner] : nullptr;
        auto mkDmg = [&](float amt) {
            DmgInfo d; d.amount = amt; d.team = z.team; d.srcHero = z.owner; d.srcX = z.x;
            return d;
        };
        switch (z.type) {
            case ZN_PILLARS:
                for (int k = 0; k < 3; k++) {
                    float tk = k * 0.12f;
                    if (!(t0 <= tk && z.t > tk)) continue;
                    float px = z.x + z.dir * (18.f + 18.f * k);
                    float py = groundAt(w, px, z.y - 20.f);
                    DmgInfo d = mkDmg(z.dmg * (k == 2 ? 1.3f : 1.f)); d.knockX = 60; d.knockY = 220; d.stun = 0.3f; d.fx = IFX_BLUNT; d.structMult = 1.5f;
                    areaDamage(w, px, py - 8.f, z.r, d, true);
                    if (owner) emitPower(w, px, py, *owner, PF_PILLAR, uint8_t(k));
                }
                break;
            case ZN_POISON:
                if (int(z.t / 0.5f) != int(t0 / 0.5f))
                    for (auto& o : w.heroes) {
                        if (!o.active || o.state != HeroState::Alive || o.team == z.team) continue;
                        if (absf(o.body.pos.x - z.x) > z.r || absf(o.body.pos.y - z.y) > 18.f) continue;
                        o.poison = std::max(o.poison, 2.f);
                        o.poisonDps = std::max(o.poisonDps, z.dmg);
                        o.poisonSrc = z.owner;
                        o.slow = std::max(o.slow, 0.6f); o.slowAmt = std::max(o.slowAmt, 0.2f);
                    }
                break;
            case ZN_TORNADO: {
                bool tick = int(z.t / 0.3f) != int(t0 / 0.3f);
                for (int i = 0; i < MAX_HEROES; i++) {
                    Hero& o = w.heroes[i];
                    if (!o.active || o.state != HeroState::Alive || o.team == z.team || o.berserk > 0) continue;
                    float dx = z.x - o.body.pos.x;
                    if (absf(dx) > z.r || o.body.pos.y < z.y - 60.f || o.body.pos.y > z.y + 6.f) continue;
                    o.body.vel.y = std::min(o.body.vel.y, -95.f); o.body.onGround = false;   // segura no ar
                    o.body.vel.x = dx * 3.f;
                    if (tick) { DmgInfo d = mkDmg(z.dmg); d.stun = 0.1f; d.fx = IFX_CUT; d.hitstop = 0.02f; damageHero(w, i, d); }
                }
                for (int i = 0; i < MAX_UNITS; i++) {
                    Unit& u = w.units[i];
                    if (!u.active || u.team == z.team) continue;
                    float dx = z.x - u.body.pos.x;
                    if (absf(dx) > z.r || u.body.pos.y < z.y - 60.f || u.body.pos.y > z.y + 6.f) continue;
                    u.body.vel.y = std::min(u.body.vel.y, -95.f); u.body.onGround = false; u.body.vel.x = dx * 3.f;
                    if (tick) { DmgInfo d = mkDmg(z.dmg); d.stun = 0.1f; damageUnit(w, i, d); }
                }
                break;
            }
            case ZN_BOMB:
                if (z.t >= z.life) {
                    DmgInfo d = mkDmg(z.dmg); d.knockX = 140; d.knockY = 120; d.stun = 0.35f; d.fx = IFX_FIRE; d.structMult = 1.6f;
                    w.emit(EV_EXPLODE, z.x, z.y, uint8_t(z.r), z.team, 0);
                    areaDamage(w, z.x, z.y, z.r, d, true);
                }
                break;
            case ZN_TURRET:
                if (z.t >= z.life && owner) {
                    Rect r(z.x - 7, z.y - 18, 14, 18);
                    bool free = true;
                    for (auto& st : w.structs) if (st.active && st.rect().overlaps(r)) free = false;
                    if (free) {
                        int si = spawnStruct(w, ST_TURRET, z.team, Vec2(z.x, z.y), true, -1, -1);
                        if (si >= 0) {
                            w.structs[si].life = w.bal->structs[ST_TURRET].lifetime * 1.5f;   // Engenhoca: dura mais
                            w.emit(EV_BUILD_DONE, z.x, z.y, ST_TURRET, z.team);
                        }
                    } else owner->cd[AB_SKILL2] = 1.f;
                }
                break;
            case ZN_CLONE:
                if (z.t >= z.life) {
                    DmgInfo d = mkDmg(z.dmg); d.knockX = 90; d.knockY = 90; d.stun = 0.2f; d.fx = IFX_ICE; d.projectile = true;
                    areaDamage(w, z.x, z.y - 10.f, z.r, d, false);
                    if (owner) emitPower(w, z.x, z.y, *owner, PF_CLONE_BURST, 0, uint16_t(z.r));
                }
                break;
            default: break;
        }
        if (z.t >= z.life) z.active = false;
    }
}

}  // namespace

// ---------------------------------------------------------------- API
static bool gPassive = false;   // evita que o dano extra das passivas e defesas dispare a passiva de novo

void powersOnStart(World& w, Hero& h, int slot) {
    if (h.cls == CL_VITHUR && slot != AB_DEFENSE && slot != AB_SPECIAL && slot != AB_SKILL2) h.stealth = 0;   // atacar revela
    if (slot == AB_DEFENSE) {
        if (h.cls == CL_YOHANN) {   // Passo de Neve: deixa um clone de gelo que explode
            addZone(w, ZN_CLONE, h, h.body.pos.x, h.body.pos.y, 26.f, 0.6f, heroAttack(w, h) * 0.6f);
            emitPower(w, h.body.pos.x, h.body.pos.y, h, PF_CLONE, h.facing < 0 ? 1 : 0);
        } else if (h.cls == CL_BRUNOR) {   // Ira de Ferro: armadura de 50% por 2 s
            h.armor = 2.f; h.armorAmt = 0.5f;
            emitPower(w, h.body.pos.x, h.body.pos.y, h, PF_IRON_FURY);
        } else if (h.cls == CL_CAROLYNA && h.wind < 3) h.wind++;
    }
    if (slot != AB_SPECIAL || abOf(w, h, slot).kind != AbKind::Ultimate) return;
    h.ultStep = 0; h.ultN = 0;
    for (auto& t : h.ultTgt) t = -1;
    h.body.vel = Vec2(0, 0);
    w.emit(EV_ULT, h.body.pos.x, h.body.pos.y, h.slot, h.cls, 0, h.team);
}

bool powersFire(World& w, Hero& h, int slot) {
    if (slot == AB_SPECIAL && abOf(w, h, slot).kind == AbKind::Ultimate) return true;   // feito em powersTick
    if (powerKind(w, h, slot)) { kitFire(w, h, slot, abOf(w, h, slot)); return true; }
    // Ventania (Carolyna): com 3 cargas, o ataque basico solta uma lamina de vento (e ainda golpeia)
    if (slot == AB_BASIC && h.cls == CL_CAROLYNA && h.wind >= 3) {
        h.wind = 0;
        spawnPowerProj(w, h, PJ_WINDBLADE, Vec2(h.body.pos.x + h.facing * 10.f, h.body.pos.y - 12.f),
                       Vec2(h.facing * 300.f, 0), heroAttack(w, h) * 1.2f);
    }
    return false;
}

bool powersTick(World& w, Hero& h, int slot, float t0, float t1) {
    const AbilityDef& a = abOf(w, h, slot);
    if (a.kind == AbKind::Power) { kitTick(w, h, slot, a, t0, t1); return true; }
    if (!(slot == AB_SPECIAL && a.kind == AbKind::Ultimate)) return false;
    if (t1 < a.startup) {   // cena: parado e invencivel
        h.invuln = std::max(h.invuln, 0.1f);
        return true;
    }
    if (t0 > a.startup + a.active) return true;   // recuperacao
    float u0 = t0 - a.startup, u1 = t1 - a.startup;
    switch (h.cls) {
        case CL_ELYEL: ultElyel(w, h, a, u0, u1); break;
        case CL_YOHANN: ultYohann(w, h, a, u0, u1); break;
        case CL_PEDRAGON: ultLeap(w, h, a, u0, u1, true); break;
        case CL_LEONHART: ultLeonhart(w, h, a, u0, u1); break;
        case CL_BRUNOR: ultBrunor(w, h, a, u0, u1); break;
        case CL_VITHUR: ultVithur(w, h, a, u0, u1); break;
        case CL_DANYEL: ultDanyel(w, h, a, u0, u1); break;
        case CL_CAROLYNA: ultLeap(w, h, a, u0, u1, false); break;
        default: break;
    }
    return true;
}

void powersUpdate(World& w, Hero& h) {
    auto dec = [](float& v) { if (v > 0) v = std::max(0.f, v - SIM_DT); };
    dec(h.slow); dec(h.berserk); dec(h.roar); dec(h.stealth); dec(h.taunt); dec(h.armor); dec(h.defT);
    if (h.taunt <= 0) h.tauntSrc = -1;
    if (h.markT > 0) { h.markT -= SIM_DT; if (h.markT <= 0) h.marks = 0; }
    if (h.chillT > 0) { h.chillT -= SIM_DT; if (h.chillT <= 0) h.chill = 0; }
    if (h.chill > 0) { h.slow = std::max(h.slow, 0.1f); h.slowAmt = std::max(h.slowAmt, 0.15f * h.chill); }
    if (h.slow <= 0) h.slowAmt = 0;
    // Furia cheia (Brunor): proximo golpe corpo a corpo e critico e quebra a guarda
    if (h.cls == CL_BRUNOR && h.fury >= 100) h.critNext = true;
    // veneno: dano continuo sem evento por passo (o numero aparece a cada 0,5 s)
    if (h.poison > 0 && h.state == HeroState::Alive) {
        h.poison -= SIM_DT;
        float dmg = h.poisonDps * SIM_DT;
        h.hp -= dmg;
        h.regenDelay = std::max(h.regenDelay, 1.f);
        if (h.poisonSrc >= 0 && h.poisonSrc < MAX_HEROES) {
            w.heroes[h.poisonSrc].stats.damage += uint32_t(dmg + 0.5f);
            h.dmgFrom[h.poisonSrc] = w.bal->assistWindow;
        }
        if (w.tick % 15 == 0) w.emit(EV_POWER, h.body.pos.x, h.body.pos.y - 16, h.slot, uint8_t(PF_POISON_TICK), uint16_t(h.poisonDps * 0.5f + 0.5f), 0);
        if (h.hp <= 0) { h.hp = 0; killHero(w, h.slot, h.poisonSrc); return; }
        if (h.poison <= 0) { h.poisonDps = 0; h.poisonSrc = -1; }
    }
    // saiu da ultimate de salto sem cair (morte, troca de acao): volta a cena
    if (h.hidden && !isUlt(w, h)) h.hidden = false;
}

void powersWorldUpdate(World& w) { zonesUpdate(w); }

void powersReset(Hero& h) {
    h.slow = h.slowAmt = h.poison = h.poisonDps = 0; h.poisonSrc = -1;
    h.berserk = h.roar = h.stealth = h.taunt = h.armor = h.armorAmt = 0;
    h.markT = h.chillT = 0; h.marks = h.chill = 0;
    h.fury = 0; h.wind = 0; h.critNext = false; h.hidden = false;
    h.ultStep = h.ultN = 0; h.tauntSrc = -1;
    for (auto& t : h.ultTgt) t = -1;
}

bool powersMotion(const Hero& h, const ClassDef& cd, Vec2& vel) {
    if (h.act < 0) return false;
    const AbilityDef& a = cd.ab[h.act];
    if (a.kind == AbKind::Power) {
        bool active = h.actTime >= a.startup && h.actTime < a.startup + a.active;
        if (!active) return false;
        if ((h.cls == CL_LEONHART || h.cls == CL_CAROLYNA) && h.act == AB_SKILL1) {
            vel.x = float(h.facing) * a.dashSpeed;
            if (h.cls == CL_CAROLYNA && vel.y > 40.f) vel.y = 40.f;
            return true;
        }
        if ((h.cls == CL_ELYEL || h.cls == CL_VITHUR) && h.act == AB_SKILL2) { vel = Vec2(0, 0); return true; }
        return false;
    }
    if (h.act != AB_SPECIAL || a.kind != AbKind::Ultimate) return false;
    if (h.actTime < a.startup || h.hidden) { vel = Vec2(0, 0); return true; }   // cena / fora de cena
    float u = h.actTime - a.startup;
    if (u <= a.active) {
        switch (h.cls) {
            case CL_ELYEL: case CL_VITHUR: vel = Vec2(0, 0); return true;      // teleportes: paira
            case CL_LEONHART: vel = Vec2(float(h.facing) * a.dashSpeed, std::min(vel.y, 40.f)); return true;
            case CL_YOHANN: case CL_DANYEL: vel.x = 0; return true;
            default: break;
        }
    }
    return false;
}

bool powersUntouchable(const Hero& h) { return h.hidden; }

float powersAttackMult(const Hero& h) {
    float m = 1.f;
    if (h.berserk > 0) m *= 1.5f;
    if (h.roar > 0) m *= 1.3f;
    if (h.taunt > 0) m *= 0.6f;
    // Coracao de Leao (Leonhart): abaixo de 40% da vida, +25% de dano
    if (h.cls == CL_LEONHART && h.hp < h.maxHp * 0.4f) m *= 1.25f;
    return m;
}

float powersTakenMult(const Hero& h) {
    float m = 1.f;
    if (h.armor > 0) m *= 1.f - clampf(h.armorAmt, 0.f, 0.8f);
    return m;
}

float powersSpeedMult(const Hero& h) {
    float m = 1.f;
    if (h.slow > 0) m *= 1.f - clampf(h.slowAmt, 0.f, 0.6f);
    if (h.roar > 0) m *= 1.3f;
    if (h.berserk > 0) m *= 1.12f;
    return m;
}

float powersBasicCdMult(const Hero& h) { return h.berserk > 0 ? 0.7f : 1.f; }

void powersOnDamage(World& w, Hero& v, DmgInfo& d, bool* forceCrit, bool* guardBreak) {
    if (v.berserk > 0) {   // furia: imune a controle, empurrao reduzido
        d.stun = 0; d.freeze = 0; d.knockX *= 0.4f; d.knockY *= 0.4f;
    }
    if (v.stealth > 0 && v.act != AB_SPECIAL) v.stealth = 0;   // tomar dano revela
    // golpe preparado (Furia cheia do Brunor, Passo da Vibora): critico garantido e quebra a guarda
    if (d.srcHero >= 0 && d.srcHero < MAX_HEROES && !d.projectile && d.amount > 0) {
        Hero& atk = w.heroes[d.srcHero];
        if (atk.critNext) {
            atk.critNext = false;
            if (atk.cls == CL_BRUNOR) atk.fury = 0;
            if (forceCrit) *forceCrit = true;
            if (guardBreak) *guardBreak = atk.cls == CL_BRUNOR;
        }
    }
}

void powersOnBlock(World& w, Hero& v, DmgInfo& d) {
    if (v.defT <= 0 && d.srcHero >= 0 && d.srcHero < MAX_HEROES && !d.projectile && !gPassive) {
        Hero& atk = w.heroes[d.srcHero];
        if (v.cls == CL_ELYEL && v.blockTime < 0.22f && atk.active && atk.state == HeroState::Alive) {
            // aparo perfeito: some e aparece nas costas do atacante, devolvendo um golpe
            v.defT = 1.f;
            float fromX = v.body.pos.x;
            v.body.pos.x = clampf(atk.body.pos.x - float(atk.facing) * 12.f, 8.f, float(w.map->pixelW()) - 8.f);
            v.body.pos.y = atk.body.pos.y;
            v.facing = int8_t(atk.body.pos.x >= v.body.pos.x ? 1 : -1);
            v.blocking = false; v.blockTime = 0; v.invuln = std::max(v.invuln, 0.3f);
            DmgInfo c; c.amount = heroAttack(w, v) * 1.3f; c.team = v.team; c.srcHero = v.slot; c.srcX = v.body.pos.x;
            c.knockX = v.facing * 140.f; c.knockY = 80; c.stun = 0.45f; c.canCrit = true; c.fx = IFX_ARCANE; c.hitstop = 0.1f;
            gPassive = true; damageHero(w, atk.slot, c); gPassive = false;
            w.emit(EV_POWER, v.body.pos.x, v.body.pos.y, v.slot, uint8_t(PF_PARRY), uint16_t(clampf(fromX, 0, 65535)), 0);
        } else if (v.cls == CL_LEONHART) {
            // rugido ao bloquear: empurra todos a frente
            v.defT = 1.2f;
            DmgInfo r; r.amount = heroAttack(w, v) * 0.3f; r.team = v.team; r.srcHero = v.slot; r.srcX = v.body.pos.x;
            r.knockX = 220; r.knockY = 90; r.stun = 0.2f; r.fx = IFX_BLUNT;
            gPassive = true; areaDamage(w, v.body.pos.x + v.facing * 18.f, v.body.pos.y - 12.f, 26.f, r, false); gPassive = false;
            w.emit(EV_POWER, v.body.pos.x, v.body.pos.y, v.slot, uint8_t(PF_ROAR_SHORT), 0, 0);
        }
    }
    // Inabalavel (Pedragon): bloqueando nao e empurrado e ganha armadura
    if (v.cls == CL_PEDRAGON) { d.knockX = 0; d.knockY = 0; v.armor = 2.f; v.armorAmt = std::max(v.armorAmt, 0.3f); }
}

void powersAfterDamage(World& w, Hero& v, const DmgInfo& d, float amount) {
    if (d.srcHero < 0 || d.srcHero >= MAX_HEROES || gPassive) return;
    Hero& atk = w.heroes[d.srcHero];
    if (!atk.active) return;
    bool alive = atk.state == HeroState::Alive;
    if (alive && !d.projectile) {
        if (atk.berserk > 0) atk.hp = std::min(atk.maxHp, atk.hp + amount * 0.2f);   // furia: rouba vida
        if (atk.cls == CL_LEONHART && atk.hp < atk.maxHp * 0.4f) atk.hp = std::min(atk.maxHp, atk.hp + amount * 0.15f);
    }
    if (v.state != HeroState::Alive) return;
    switch (atk.cls) {
        case CL_ELYEL:   // Marca do Eclipse: 3 marcas explodem em sombra
            v.marks = uint8_t(std::min(3, v.marks + 1)); v.markT = 4.f;
            if (v.marks >= 3) {
                v.marks = 0; v.markT = 0;
                v.slow = std::max(v.slow, 1.5f); v.slowAmt = std::max(v.slowAmt, 0.3f);
                DmgInfo b; b.amount = heroAttack(w, atk) * 0.6f; b.team = atk.team; b.srcHero = atk.slot; b.srcX = v.body.pos.x;
                b.knockY = 60; b.stun = 0.2f; b.fx = IFX_ARCANE; b.hitstop = 0.08f;
                gPassive = true; damageHero(w, v.slot, b); gPassive = false;
                w.emit(EV_POWER, v.body.pos.x, v.body.pos.y, atk.slot, uint8_t(PF_MARK_BURST), 0, 0);
            }
            break;
        case CL_YOHANN:   // Frio Cortante: 3 cargas congelam
            v.chill = uint8_t(std::min(3, v.chill + 1)); v.chillT = 2.5f;
            if (v.chill >= 3) {
                v.chill = 0; v.chillT = 0;
                if (v.stunImmune <= 0 && v.berserk <= 0) {
                    v.freeze = 0.7f; v.stunImmune = 0.7f + w.bal->stunImmunity * 1.5f; v.act = -1;
                    w.emit(EV_FREEZE, v.body.pos.x, v.body.pos.y - 10, v.slot);
                }
            }
            break;
        case CL_VITHUR:   // Peconha: veneno acumula ate 3 vezes
            v.poison = 3.f; v.poisonSrc = int8_t(atk.slot);
            v.poisonDps = std::min(heroAttack(w, atk) * 0.6f, v.poisonDps + heroAttack(w, atk) * 0.2f);
            break;
        default: break;
    }
    powersOnHitAny(w, atk.slot);
}

void powersOnHitAny(World& w, int srcHero) {
    if (srcHero < 0 || srcHero >= MAX_HEROES) return;
    Hero& atk = w.heroes[srcHero];
    if (!atk.active || atk.state != HeroState::Alive) return;
    if (atk.cls == CL_BRUNOR && !atk.critNext) atk.fury = uint8_t(std::min(100, atk.fury + 12));
    if (atk.cls == CL_CAROLYNA && atk.wind < 3) atk.wind++;
}

void powersOnMove(World& w, Hero& h, bool jumped, bool dashed) {
    (void)w;
    if (h.cls == CL_CAROLYNA && (jumped || dashed) && h.wind < 3) h.wind++;
}

void powersProjEnd(World& w, const Projectile& p) {
    if (p.ownerHero < 0 || p.ownerHero >= MAX_HEROES) return;
    Hero& h = w.heroes[p.ownerHero];
    switch (p.type) {
        case PJ_SHARD:   // estoura em 5 fragmentos
            for (int k = 0; k < 5; k++) {
                float ang = (-150.f + k * 30.f) * 3.14159f / 180.f;
                int q = spawnProjectile(w, PJ_ICE, p.team, p.ownerHero, p.pos, Vec2(std::cos(ang) * 190.f, std::sin(ang) * 190.f), p.damage * 0.35f);
                if (q >= 0) { w.projs[q].life = 0.35f; w.projs[q].knock = 40; w.projs[q].stun = 0.1f; }
            }
            w.emit(EV_POWER, p.pos.x, p.pos.y, uint8_t(p.ownerHero), uint8_t(PF_SHARD_BURST), 0, 0);
            break;
        case PJ_DART: {   // poca de veneno no chao
            float gy = groundAt(w, p.pos.x, p.pos.y - 4.f);
            if (gy - p.pos.y < 60.f) {
                addZone(w, ZN_POISON, h, p.pos.x, gy, 24.f, 3.f, heroAttack(w, h) * 0.25f);
                w.emit(EV_POWER, p.pos.x, gy, uint8_t(p.ownerHero), uint8_t(PF_POOL), 300, 0);
            }
            break;
        }
        case PJ_BOLTX:   // gruda e explode 0,6 s depois
            addZone(w, ZN_BOMB, h, p.pos.x, p.pos.y, 30.f, 0.6f, p.damage * 1.2f);
            w.emit(EV_POWER, p.pos.x, p.pos.y, uint8_t(p.ownerHero), uint8_t(PF_BOMB), 60, 0);
            break;
        default: break;
    }
}

bool powersProjBlocked(World& w, const Projectile& p) {
    for (auto& z : w.zones) {
        if (!z.active || (z.type != ZN_ICEWALL && z.type != ZN_WOODWALL) || z.team == p.team) continue;
        if (absf(p.pos.x - z.x) <= z.r + 2.f && p.pos.y <= z.y + 2.f && p.pos.y >= z.y - 32.f) return true;
    }
    return false;
}

void powersBlockers(const World& w, std::vector<Blocker>& out) {
    for (auto& z : w.zones)
        if (z.active && (z.type == ZN_ICEWALL || z.type == ZN_WOODWALL)) out.push_back({Rect(z.x - z.r, z.y - 32.f, z.r * 2.f, 32.f), z.team});
}

bool powersReflect(World& w, int slot, Projectile& p) {
    Hero& h = w.heroes[slot];
    if (h.cls != CL_PEDRAGON || h.act != AB_DEFENSE || abOf(w, h, AB_DEFENSE).kind != AbKind::Power) return false;
    const AbilityDef& a = abOf(w, h, AB_DEFENSE);
    if (h.actTime < a.startup || h.actTime > a.startup + a.active) return false;
    // devolve: troca de lado e de dono, mais rapido
    p.vel.x = -p.vel.x * 1.15f; p.vel.y = -absf(p.vel.y) * 0.3f;
    p.team = h.team; p.ownerHero = int8_t(h.slot); p.fromUnit = false; p.hitCount = 0;
    p.pos.x += p.vel.x > 0 ? 6.f : -6.f;
    p.life = std::max(p.life, 0.8f);
    w.emit(EV_POWER, p.pos.x, p.pos.y, uint8_t(h.slot), uint8_t(PF_REFLECT), 0, 0);
    return true;
}

}  // namespace simx
