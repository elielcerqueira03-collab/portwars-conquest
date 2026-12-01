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

}  // namespace

// ---------------------------------------------------------------- API
void powersOnStart(World& w, Hero& h, int slot) {
    if (slot != AB_SPECIAL || abOf(w, h, slot).kind != AbKind::Ultimate) return;
    h.ultStep = 0; h.ultN = 0;
    for (auto& t : h.ultTgt) t = -1;
    h.body.vel = Vec2(0, 0);
    w.emit(EV_ULT, h.body.pos.x, h.body.pos.y, h.slot, h.cls, 0, h.team);
}

bool powersFire(World& w, Hero& h, int slot) {
    return slot == AB_SPECIAL && abOf(w, h, slot).kind == AbKind::Ultimate;   // o trabalho e feito em powersTick
}

bool powersTick(World& w, Hero& h, int slot, float t0, float t1) {
    const AbilityDef& a = abOf(w, h, slot);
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
    dec(h.slow); dec(h.berserk); dec(h.roar); dec(h.stealth); dec(h.taunt); dec(h.armor);
    if (h.markT > 0) { h.markT -= SIM_DT; if (h.markT <= 0) h.marks = 0; }
    if (h.chillT > 0) { h.chillT -= SIM_DT; if (h.chillT <= 0) h.chill = 0; }
    if (h.chill > 0) { h.slow = std::max(h.slow, 0.1f); h.slowAmt = std::max(h.slowAmt, 0.15f * h.chill); }
    if (h.slow <= 0) h.slowAmt = 0;
    if (h.berserk <= 0 && h.fury > 0 && h.cls == CL_BRUNOR && h.act != AB_SPECIAL) h.fury = std::min<uint8_t>(h.fury, 99);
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

void powersReset(Hero& h) {
    h.slow = h.slowAmt = h.poison = h.poisonDps = 0; h.poisonSrc = -1;
    h.berserk = h.roar = h.stealth = h.taunt = h.armor = h.armorAmt = 0;
    h.markT = h.chillT = 0; h.marks = h.chill = 0;
    h.fury = 0; h.wind = 0; h.critNext = false; h.hidden = false;
    h.ultStep = h.ultN = 0;
    for (auto& t : h.ultTgt) t = -1;
}

bool powersMotion(const Hero& h, const ClassDef& cd, Vec2& vel) {
    if (h.act != AB_SPECIAL) return false;
    const AbilityDef& a = cd.ab[AB_SPECIAL];
    if (a.kind != AbKind::Ultimate) return false;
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

void powersOnDamage(World& w, Hero& v, DmgInfo& d) {
    (void)w;
    if (v.berserk > 0) {   // furia: imune a controle, empurrao reduzido
        d.stun = 0; d.freeze = 0; d.knockX *= 0.4f; d.knockY *= 0.4f;
    }
    if (v.stealth > 0 && v.act != AB_SPECIAL) v.stealth = 0;   // tomar dano revela
}

void powersAfterDamage(World& w, Hero& v, const DmgInfo& d, float amount) {
    (void)v;
    if (d.srcHero < 0 || d.srcHero >= MAX_HEROES || d.projectile) return;
    Hero& atk = w.heroes[d.srcHero];
    if (!atk.active || atk.state != HeroState::Alive) return;
    if (atk.berserk > 0) atk.hp = std::min(atk.maxHp, atk.hp + amount * 0.2f);   // furia: rouba vida
}

}  // namespace simx
