// Fisica de plataforma: gravidade, colisao com tiles e bloqueios, coyote time e jump buffer
#include <cmath>

#include "sim.h"

namespace simx {

void collectBlockers(const World& w, std::vector<Blocker>& out) {
    out.clear();
    for (auto& s : w.structs) {
        if (!s.active || !s.built) continue;
        if (!w.bal->structs[s.type].blocks) continue;
        out.push_back({s.rect(), s.team});
    }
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

float heroSpeedMult(const Hero& h, const ClassDef& cd) {
    if (h.freeze > 0) return 0.f;
    float m = 1.f;
    if (h.blocking) m = 0.35f;
    if (h.act >= 0) m = std::min(m, cd.ab[h.act].moveMult);
    return m;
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
    bool dashing = false;
    if (h.act >= 0) {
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
            float target = in.mx * cd.speed * mult;
            float acc = b.onGround ? bal.groundAccel : bal.airAccel;
            if (in.mx != 0 && mult > 0) b.vel.x = approach(b.vel.x, target, acc * dt);
            else b.vel.x = approach(b.vel.x, 0, (b.onGround ? bal.friction : bal.airAccel * 0.5f) * dt);
            if (in.mx != 0 && h.act < 0 && !h.blocking) h.facing = int8_t(in.mx > 0 ? 1 : -1);
        } else {
            b.vel.x = approach(b.vel.x, 0, (b.onGround ? bal.friction * 0.6f : 220.f) * dt);
        }
    }
    if (!alive) { b.vel.x = 0; }
    if (b.onGround) b.coyote = bal.coyote; else b.coyote -= dt;
    if (jumpPress) b.jumpBuffer = bal.jumpBuffer; else b.jumpBuffer -= dt;
    // baixo sozinho (ou baixo + pulo) desce da plataforma de mao unica
    bool onlyPlat = false;
    if (control && !dashing && in.my > 0 && b.onGround && supportUnder(m, b, true, &onlyPlat) && onlyPlat) {
        b.dropTimer = 0.25f; b.jumpBuffer = 0; b.coyote = 0; b.onGround = false; b.pos.y += 1.5f; b.vel.y = 40;
    } else if (control && b.jumpBuffer > 0 && !dashing) {
        if (b.coyote > 0 && mult > 0.2f) {
            b.vel.y = -cd.jump; b.coyote = 0; b.jumpBuffer = 0; b.onGround = false;
            if (jumped) *jumped = true;
        }
    }
    if (!jumpHeld && b.jumpHeld && b.vel.y < 0) b.vel.y *= bal.jumpCut;
    b.jumpHeld = jumpHeld;
    b.vel.y = std::min(b.vel.y + bal.gravity * dt, bal.maxFall);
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
    const NavEdge* e = m.nextEdge(cur, tgt);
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
