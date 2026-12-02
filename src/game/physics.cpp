// Fisica de plataforma: gravidade, colisao com tiles e bloqueios, coyote time e jump buffer
#include <cmath>

#include "sim.h"
#include "powers.h"

namespace simx {

void collectBlockers(const World& w, std::vector<Blocker>& out) {
    out.clear();
    for (auto& s : w.structs) {
        if (!s.active || !s.built) continue;
        if (!w.bal->structs[s.type].blocks) continue;
        out.push_back({s.rect(), s.team});
    }
    powersBlockers(w, out);   // muralhas de cristal
}

static bool hitsSolid(const Map& m, const Rect& r) {
    int x0 = int(std::floor(r.x / TILE)), x1 = int(std::floor((r.x + r.w - 0.01f) / TILE));
    int y0 = int(std::floor(r.y / TILE)), y1 = int(std::floor((r.y + r.h - 0.01f) / TILE));
    for (int y = y0; y <= y1; y++)
        for (int x = x0; x <= x1; x++)
            if (m.solidAt(x, y)) return true;
    return false;
}

static bool hitsBlocker(const std::vector<Blocker>& bl, int team, const Rect& r) {
    for (auto& b : bl) if (b.team != team && b.r.overlaps(r)) return true;
    return false;
}

static bool supportUnder(const Map& m, const Body& b, bool allowPlatform, bool* onlyPlatform) {
    if (std::fmod(b.pos.y, float(TILE)) > 0.05f) return false;
    int row = int(std::lround(b.pos.y / TILE));
    int x0 = int(std::floor((b.pos.x - b.w * 0.5f) / TILE)), x1 = int(std::floor((b.pos.x + b.w * 0.5f - 0.01f) / TILE));
    bool any = false, solid = false;
    for (int x = x0; x <= x1; x++) {
        if (m.solidAt(x, row)) { any = true; solid = true; }
        else if (allowPlatform && m.platformAt(x, row)) any = true;
    }
    if (onlyPlatform) *onlyPlatform = any && !solid;
    return any;
}

void moveBody(Body& b, const Map& m, const std::vector<Blocker>& bl, int team, float dt, bool allowStep) {
    if (b.dropTimer > 0) b.dropTimer -= dt;
    // ---- eixo X, em passos de no maximo 1 px
    float dx = b.vel.x * dt;
    while (dx != 0) {
        float step = dx > 0 ? std::min(dx, 1.f) : std::max(dx, -1.f);
        Rect r = b.rect();
        r.x += step;
        if (!hitsSolid(m, r) && !hitsBlocker(bl, team, r)) { b.pos.x += step; dx -= step; continue; }
        if (allowStep && b.onGround) {
            float feet = std::floor((b.pos.y - 0.5f) / TILE) * TILE;  // um tile acima
            Rect up = r;
            up.y = feet - b.h;
            if (b.pos.y - feet <= TILE + 0.1f && !hitsSolid(m, up) && !hitsBlocker(bl, team, up)) {
                b.pos.y = feet; b.pos.x += step; dx -= step; continue;
            }
        }
        b.vel.x = 0;
        break;
    }
    // limites do mapa
    float half = b.w * 0.5f;
    if (b.pos.x < half) { b.pos.x = half; b.vel.x = 0; }
    if (b.pos.x > m.pixelW() - half) { b.pos.x = m.pixelW() - half; b.vel.x = 0; }

    // ---- eixo Y
    float dy = b.vel.y * dt;
    bool landed = false;
    while (dy != 0) {
        float step = dy > 0 ? std::min(dy, 1.f) : std::max(dy, -1.f);
        float prevFeet = b.pos.y;
        float nf = prevFeet + step;
        if (step > 0) {
            // cruzou a borda de uma linha de tiles?
            float boundary = std::floor(nf / TILE) * TILE;
            if (prevFeet <= boundary + 0.001f && nf > boundary) {
                Body probe = b;
                probe.pos.y = boundary;
                bool onlyPlat = false;
                if (supportUnder(m, probe, b.dropTimer <= 0, &onlyPlat)) {
                    b.pos.y = boundary; landed = true; break;
                }
            }
            Rect r = b.rect(); r.y += step;
            bool blockerLand = false;
            for (auto& k : bl) {
                if (k.team == team || !k.r.overlaps(r)) continue;
                if (prevFeet <= k.r.y + 0.5f) { b.pos.y = k.r.y; blockerLand = true; break; }
            }
            if (blockerLand) { landed = true; break; }
            if (hitsSolid(m, r)) { landed = true; break; }
            b.pos.y = nf; dy -= step;
        } else {
            Rect r = b.rect(); r.y += step;
            if (hitsSolid(m, r) || hitsBlocker(bl, team, r)) { b.vel.y = 0; break; }
            b.pos.y = nf; dy -= step;
        }
    }
    if (landed) { b.vel.y = 0; b.onGround = true; }
    else b.onGround = false;
    if (b.pos.y > m.pixelH() + 64) { b.pos.y = m.pixelH() + 64; b.vel.y = 0; }
}

void nudgeBody(Body& b, const Map& m, float dx) {
    while (absf(dx) > 0.01f) {
        float step = dx > 0 ? std::min(dx, 1.f) : std::max(dx, -1.f);
        Rect r = b.rect();
        r.x += step;
        if (hitsSolid(m, r)) return;
        // nao empurra para fora da borda de uma plataforma
        if (b.onGround) {
            Body t = b; t.pos.x += step;
            if (!supportUnder(m, t, true, nullptr)) return;
        }
        b.pos.x += step; dx -= step;
    }
}

void separateBodies(World& w) {
    struct Ref { Body* b; uint8_t team; bool hero; };
    Ref list[MAX_UNITS + MAX_HEROES];
    int n = 0;
    for (auto& u : w.units) if (u.active) list[n++] = {&u.body, u.team, false};
    for (auto& h : w.heroes) if (h.active && h.state == HeroState::Alive) list[n++] = {&h.body, h.team, true};
    for (int i = 0; i < n; i++)
        for (int j = i + 1; j < n; j++) {
            Body& a = *list[i].b; Body& c = *list[j].b;
            if (absf(a.pos.y - c.pos.y) > 10.f) continue;
            float minD = (a.w + c.w) * 0.5f;
            float dx = c.pos.x - a.pos.x;
            float ov = minD - absf(dx);
            if (ov <= 0) continue;
            bool same = list[i].team == list[j].team;
            if (same && list[i].hero != list[j].hero) continue;    // heroi passa pelas proprias tropas
            float k = same ? 0.25f : 0.5f;                        // aliados se espalham; inimigos se bloqueiam
            float push = std::min(ov * k, same ? 0.6f : 1.5f);
            float dir = dx > 0 ? 1.f : dx < 0 ? -1.f : ((i + j) % 2 ? 1.f : -1.f);
            nudgeBody(a, *w.map, -dir * push);
            nudgeBody(c, *w.map, dir * push);
        }
}

float heroSpeedMult(const Hero& h, const ClassDef& cd) {
    if (h.freeze > 0) return 0.f;
    float m = 1.f;
    if (h.blocking) m = 0.35f;
    if (h.act >= 0) m = std::min(m, cd.ab[h.act].moveMult);
    return m * powersSpeedMult(h) * (1.f + h.itemSpeed);
}

void heroMove(Hero& h, const ClassDef& cd, const Balance& bal, const Map& m, const std::vector<Blocker>& bl,
              float dt, float extraMult, bool* jumped) {
    Body& b = h.body;
    if (jumped) *jumped = false;
    bool alive = h.state == HeroState::Alive;
    bool control = alive && h.stun <= 0 && h.freeze <= 0;
    const InputCmd& in = h.input;
    bool jumpPress = (in.buttons & BTN_JUMP) && !(h.prevInput.buttons & BTN_JUMP);
    bool jumpHeld = (in.buttons & BTN_JUMP) != 0;
    float mult = heroSpeedMult(h, cd) * extraMult;
    // golpe no ar mantem o embalo: o redutor de movimento das habilidades vale so para golpes comecados no chao
    // (no ar e depois de pousar, a corrida continua na mesma velocidade)
    if (h.act >= 0 && (!b.onGround || h.actAir) && h.freeze <= 0 && !h.blocking) mult = std::max(mult, extraMult);
    bool dashing = false;
    if (h.dashTime > 0 && alive) {
        // dash universal: reto, sem gravidade, na direcao escolhida ao apertar
        h.dashTime -= dt;
        dashing = true;
        b.vel.x = float(h.dashDir) * bal.dash.speed;
        b.vel.y = 0;
    } else if (alive && powersMotion(h, cd, b.vel)) {
        dashing = true;   // o poder controla a velocidade (cena, teleportes, investida, salto)
    } else if (h.act >= 0) {
        const AbilityDef& a = cd.ab[h.act];
        if ((a.kind == AbKind::Dash || a.kind == AbKind::Dodge) && h.actTime >= a.startup && h.actTime < a.startup + a.active) {
            dashing = true;
            b.vel.x = h.facing * a.dashSpeed;
            if (b.vel.y > 60) b.vel.y = 60;
        }
    }
    if (b.launch > 0) b.launch -= dt;
    if (!dashing && b.launch > 0) {
        // lancado pelo geiser: mantem a trajetoria, so corrige um pouco
        if (control && in.mx != 0) b.vel.x = approach(b.vel.x, b.vel.x + in.mx * 40.f, bal.airAccel * 0.25f * dt);
    } else if (!dashing) {
        if (control) {
            // no ar o heroi anda um pouco mais (o pulo nunca "freia" a corrida)
            float target = in.mx * cd.speed * mult * (b.onGround ? 1.f : 1.08f);
            float acc = b.onGround ? bal.groundAccel : bal.airAccel;
            if (in.mx != 0 && mult > 0) b.vel.x = approach(b.vel.x, target, acc * dt);
            else b.vel.x = approach(b.vel.x, 0, (b.onGround ? bal.friction : bal.airAccel * 0.5f) * dt);
            // vira livremente fora de golpes e tambem na recuperacao (depois que o golpe ja saiu)
            bool canTurn = h.act < 0 || h.actTime >= cd.ab[h.act].startup + cd.ab[h.act].active;
            if (in.mx != 0 && canTurn && !h.blocking) h.facing = int8_t(in.mx > 0 ? 1 : -1);
        } else {
            b.vel.x = approach(b.vel.x, 0, (b.onGround ? bal.friction * 0.6f : 220.f) * dt);
        }
    }
    if (!alive) { b.vel.x = 0; }
    if (b.onGround) { b.coyote = bal.coyote; h.airDashLeft = int8_t(bal.dash.airDashes); } else b.coyote -= dt;
    // pulo apertado no fim de um golpe pesado (movimento travado) fica guardado um pouco mais e sai quando liberar
    if (jumpPress) b.jumpBuffer = mult <= 0.2f ? std::max(bal.jumpBuffer, 0.25f) : bal.jumpBuffer;
    else b.jumpBuffer -= dt;
    // descer da plataforma de mao unica: baixo + pulo, ou baixo segurado 0,2 s (um toque sem querer no direcional nao derruba)
    if (control && in.my > 0 && b.onGround) b.downHold += dt; else b.downHold = 0;
    bool wantDrop = in.my > 0 && (jumpPress || b.downHold >= 0.2f);
    bool onlyPlat = false;
    if (control && !dashing && wantDrop && b.onGround && supportUnder(m, b, true, &onlyPlat) && onlyPlat) {
        b.downHold = 0;
        b.dropTimer = 0.25f; b.jumpBuffer = 0; b.coyote = 0; b.onGround = false; b.pos.y += 1.5f; b.vel.y = 40;
    } else if (control && b.jumpBuffer > 0 && !dashing) {
        if (b.coyote > 0 && mult > 0.2f) {
            b.vel.y = -cd.jump; b.coyote = 0; b.jumpBuffer = 0; b.onGround = false;
            // impulso: segurando a direcao, o pulo ja sai na velocidade de corrida
            if (in.mx != 0) b.vel.x = float(in.mx) * std::max(absf(b.vel.x) * (b.vel.x * in.mx > 0 ? 1.f : 0.f), cd.speed * mult);
            if (jumped) *jumped = true;
        }
    }
    // parede (estilo TowerFall): segurando contra a parede no ar, o heroi gruda por um instante,
    // depois escorrega devagar; pular dali lanca para o lado oposto
    int touch = 0;
    if (alive && !b.onGround && !dashing) {
        Rect probe = b.rect();
        for (int side = -1; side <= 1; side += 2) {
            Rect r = probe; r.x += float(side) * 1.5f;
            if (hitsSolid(m, r)) { touch = side; break; }
        }
    }
    bool clinging = control && touch != 0 && in.mx == touch && b.vel.y > -60.f && b.launch <= 0;
    if (b.onGround) { b.wallTime = 0; b.wallCoyote = 0; b.wallDir = 0; }
    if (clinging) {
        b.wallDir = int8_t(touch);
        b.wallCoyote = 0.12f;
        b.wallTime += dt;
        if (h.act < 0) h.facing = int8_t(-touch);   // olha para fora da parede
    } else if (b.wallCoyote > 0) b.wallCoyote -= dt;
    if (control && !dashing && !b.onGround && b.coyote <= 0 && b.jumpBuffer > 0 && b.wallCoyote > 0 && b.wallDir != 0 && mult > 0.2f) {
        b.vel.y = -cd.jump * 0.95f;
        b.vel.x = -float(b.wallDir) * 165.f;
        b.launch = 0.16f;            // impulso para longe da parede antes de devolver o controle
        h.facing = int8_t(-b.wallDir);
        b.jumpBuffer = 0; b.wallCoyote = 0; b.wallTime = 0.35f;   // o proximo agarrao e mais curto
        if (jumped) *jumped = true;
    }
    if (!jumpHeld && b.jumpHeld && b.vel.y < 0 && b.launch <= 0) b.vel.y *= bal.jumpCut;
    b.jumpHeld = jumpHeld;
    if (!dashing) {
        // queda mais rapida que a subida, e um respiro no topo do pulo enquanto o botao esta seguro
        float g = bal.gravity;
        if (b.vel.y > 0) g *= bal.fallGravityMult;
        else if (jumpHeld && b.vel.y > -40.f) g *= bal.apexGravityMult;
        b.vel.y = std::min(b.vel.y + g * dt, bal.maxFall);
    }
    if (clinging && b.vel.y > 0) b.vel.y = std::min(b.vel.y, b.wallTime < 0.7f ? 8.f : 55.f);
    moveBody(b, m, bl, h.team, dt, true);
    if (b.onGround) b.launch = 0;
}

NavIntent navToward(const Map& m, const Body& b, float gx, float gy) {
    NavIntent r;
    float x = b.pos.x;
    int cur = b.onGround ? m.segmentAt(x, b.pos.y) : -1;
    int tgt = m.segmentBelow(gx, gy - 8);
    if (cur < 0) {
        if (absf(gx - x) > 4) r.mx = gx > x ? 1 : -1;
        return r;
    }
    if (tgt < 0) { r.unreachable = true; r.mx = absf(gx - x) > 6 ? (gx > x ? 1 : -1) : 0; return r; }
    if (cur == tgt) {
        if (absf(gx - x) < 6) r.arrived = true;
        else r.mx = gx > x ? 1 : -1;
        return r;
    }
    const NavEdge* e = m.nextEdge(cur, tgt, x, gx);
    if (!e) { r.unreachable = true; r.mx = absf(gx - x) > 6 ? (gx > x ? 1 : -1) : 0; return r; }
    float dx = e->takeoffX - x;
    r.landX = e->landX;
    switch (e->kind) {
        case NE_WALK:
        case NE_DROP:
            r.mx = e->landX > x ? 1 : -1;
            break;
        case NE_DROPTHROUGH:
            if (absf(dx) < 5) { r.down = true; r.jump = true; }
            else r.mx = dx > 0 ? 1 : -1;
            break;
        case NE_PORTAL:
            if (absf(dx) < 5) r.up = true;
            else r.mx = dx > 0 ? 1 : -1;
            break;
        case NE_LAUNCH:
            r.landX = e->landX;
            if (absf(dx) >= 3) r.mx = dx > 0 ? 1 : -1;   // em cima do geiser: espera o disparo
            break;
        case NE_JUMP:
            if (absf(dx) < 6) {
                r.jump = true;
                float ldx = e->landX - x;
                r.mx = absf(ldx) < 4 ? 0 : (ldx > 0 ? 1 : -1);
            } else r.mx = dx > 0 ? 1 : -1;
            break;
    }
    return r;
}

}  // namespace simx
