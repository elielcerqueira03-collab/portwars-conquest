#include "fx_effects.h"

#include <cmath>
#include <cstring>

#include "fx_assets.h"

namespace {
uint32_t hx(int a, int b) {
    uint32_t v = uint32_t(a) * 374761393u + uint32_t(b) * 668265263u + 1013904223u;
    v = (v ^ (v >> 13)) * 1274126177u;
    return v ^ (v >> 16);
}
float wrap(float v, float span) {
    float r = std::fmod(v, span);
    return r < 0 ? r + span : r;
}
Color impactColor(int kind) {
    static const Color c[6] = {rgba(255, 240, 170), rgba(255, 205, 120), rgba(160, 225, 255),
                               rgba(255, 150, 70), rgba(215, 145, 255), rgba(160, 255, 170)};
    return c[kind >= 0 && kind < 6 ? kind : 0];
}
}  // namespace

void WorldFx::reset() {
    for (auto& v : d_) v.on = false;
    next_ = 0;
    flash_ = 0;
}

void WorldFx::update(float dt) {
    for (auto& v : d_) {
        if (!v.on) continue;
        v.t += dt;
        if (v.t >= v.life) v.on = false;
    }
    if (flash_ > 0) flash_ = std::max(0.f, flash_ - dt);
}

void WorldFx::emit(uint8_t kind, float x, float y, float life, float p0, float p1, Color c, Uint8 alpha, bool ground) {
    if (life <= 0) return;
    FxDecal* v = nullptr;
    for (int k = 0; k < MAX_DECAL; k++) {
        FxDecal& t = d_[next_];
        next_ = (next_ + 1) % MAX_DECAL;
        if (t.on) continue;
        v = &t;
        break;
    }
    if (!v) { v = &d_[next_]; next_ = (next_ + 1) % MAX_DECAL; }
    v->on = true; v->kind = kind; v->x = x; v->y = y; v->t = 0; v->life = life;
    v->p0 = p0; v->p1 = p1; v->p2 = 0; v->c = c; v->alpha = alpha; v->ground = ground;
}

void WorldFx::ring(float x, float y, float r0, float r1, float life, Color c, Uint8 alpha, bool ground) {
    emit(FXD_RING, x, y, life, r0, r1, c, alpha, ground);
}
void WorldFx::beam(float x, float y, float w, float h, float life, Color c, Uint8 alpha) {
    emit(FXD_BEAM, x, y, life, w, h, c, alpha, false);
}
void WorldFx::soul(float x, float y, Color c, float life) {
    emit(FXD_SOUL, x, y, life, 24.f, 1.25f, c, 235, false);
}
void WorldFx::line(float x, float y, float dx, float dy, float len, float life, Color c, Uint8 alpha) {
    emit(FXD_LINE, x, y, life, dx, dy, c, alpha, false);
    d_[(next_ + MAX_DECAL - 1) % MAX_DECAL].p2 = len;
}
void WorldFx::glow(float x, float y, float r0, float r1, float life, Color c, Uint8 alpha) {
    emit(FXD_GLOW, x, y, life, r0, r1, c, alpha, false);
}
void WorldFx::star(float x, float y, float size, float life, Color c) {
    emit(FXD_STAR, x, y, life, size, 80.f, c, 240, false);
}

void WorldFx::onEvent(const GameEvent& e, const Snapshot& s, Particles& parts, int localSlot, float vol) {
    float x = e.x, y = e.y;
    switch (e.type) {
        case EV_HIT: {
            if (e.a == 2) {
                if (e.c) ring(x, y, 2, 8, 0.24f, rgba(220, 210, 235), 90);
                break;
            }
            if (e.a == 1) break;
            Color c = impactColor(e.c ? int(e.c) - 1 : (e.b == 3 ? IFX_BLUNT : IFX_CUT));
            bool heavy = e.v >= 25 || (e.c && int(e.c) - 1 == IFX_BLUNT);
            if (heavy) {
                ring(x, y, 3.f, 13.f + std::min<float>(e.v, 60.f) * 0.18f, 0.27f, c, 210);
                glow(x, y, 5.f, 15.f, 0.18f, c, 90);
            } else if (e.v >= 8) {
                ring(x, y, 2.f, 7.f, 0.18f, c, 70);
            }
            break;
        }
        case EV_CRIT:
            ring(x, y, 4.f, 31.f, 0.34f, rgba(255, 225, 140), 235);
            ring(x, y, 2.f, 17.f, 0.22f, rgba(255, 255, 255), 190);
            glow(x, y, 8.f, 24.f, 0.24f, rgba(255, 200, 90), 140);
            break;
        case EV_BLOCK:
            ring(x, y, 3.f, 11.f, 0.2f, rgba(170, 225, 255), 140);
            break;
        case EV_HERO_DIE: {
            int slot = e.a < MAX_HEROES ? e.a : 0;
            Color c = heroColor(s.heroes[slot].cls < CL_COUNT ? s.heroes[slot].cls : 0, 1);
            parts.burst(FX_CHIP, x, y - 10, 9, 115, 0.75f, 290, c);
            ring(x, y, 4.f, 34.f, 0.46f, c, 230);
            ring(x, y, 2.f, 18.f, 0.3f, rgba(255, 255, 255), 150);
            glow(x, y - 8, 8.f, 27.f, 0.35f, c, 160);
            soul(x, y - 12, c, 0.95f);
            if (slot == localSlot) localFlash(0.18f);
            break;
        }
        case EV_UNIT_DIE:
            ring(x, y, 2.f, 10.f, 0.24f, rgba(200, 200, 225), 85);
            break;
        case EV_STRUCT_DIE:
            ring(x, y - 12, 6.f, 36.f, 0.45f, rgba(255, 190, 110), 220);
            glow(x, y - 14, 12.f, 32.f, 0.32f, rgba(255, 130, 60), 130);
            break;
        case EV_CAPTURE: {
            Color c = teamColor(e.b < MAX_TEAMS ? e.b : 0, 1);
            ring(x, y, 6.f, 32.f, 0.5f, c, 235, true);
            ring(x, y, 3.f, 18.f, 0.32f, rgba(255, 255, 255), 170, true);
            glow(x, y - 8, 8.f, 26.f, 0.35f, c, 150);
            parts.burst(FX_STAR, x, y - 12, 6, 85, 0.55f, -20, c);
            break;
        }
        case EV_BUILD_DONE:
            beam(x, y, 20.f, 48.f, 0.65f, rgba(180, 235, 255), 180);
            ring(x, y, 3.f, 17.f, 0.4f, rgba(180, 235, 255), 180, true);
            break;
        case EV_EXPLODE: {
            float r = std::max<float>(8.f, float(e.a));
            ring(x, y, r * 0.25f, r * 1.45f, 0.38f, rgba(255, 175, 80), 225);
            if (e.c) ring(x, y, 3.f, r * 0.85f, 0.25f, rgba(255, 240, 190), 180);
            glow(x, y, r * 0.3f, r * 1.1f, 0.26f, rgba(255, 130, 50), 150);
            break;
        }
        case EV_LEVELUP:
            beam(x, y + 12, 26.f, 74.f, 0.8f, rgba(255, 220, 110), 205);
            ring(x, y, 4.f, 26.f, 0.5f, rgba(255, 235, 150), 220, true);
            glow(x, y - 6, 9.f, 28.f, 0.4f, rgba(255, 210, 100), 160);
            break;
        case EV_RESPAWN: {
            Color c = teamColor(e.b < MAX_TEAMS ? e.b : 0, 1);
            beam(x, y + 10, 24.f, 70.f, 0.62f, c, 215);
            ring(x, y, 3.f, 22.f, 0.45f, c, 220, true);
            glow(x, y - 10, 8.f, 25.f, 0.4f, c, 165);
            parts.burst(FX_STAR, x, y - 18, 7, 70, 0.6f, -45, c);
            break;
        }
        case EV_HEAL:
            if (e.a != 2) ring(x, y, 2.f, 12.f, 0.3f, rgba(150, 255, 175), 120);
            break;
        case EV_SLASH:
            if (e.b == 1) ring(x, y, 3.f, 15.f, 0.2f, rgba(255, 235, 180), 105);
            break;
        case EV_TRAP:
            ring(x, y, 3.f, 15.f, 0.3f, rgba(220, 190, 150), 120, true);
            break;
        case EV_LAUNCH:
            ring(x, y, 3.f, 19.f, 0.34f, rgba(150, 225, 255), 165, true);
            break;
        case EV_BARRIER:
            ring(x, y - 8, 8.f, 20.f, 0.36f, rgba(160, 230, 255), 175);
            break;
        case EV_PORTAL:
            glow(x, y - 18, 8.f, 24.f, 0.4f, rgba(190, 130, 255), 145);
            break;
        case EV_BOSS_CAST:
            ring(x, y, 6.f, 26.f, 0.4f, rgba(255, 120, 50), 150, true);
            break;
        default: break;
    }
    (void)vol;
}

void WorldFx::ambience(Gfx& g, int theme, int depth, int idx, float time, float camX, float camY, float seed) {
    int icon = fx2::MOTE_X;
    Color c = rgba(190, 235, 255);
    float drift = 4.f, bob = 5.f, rate = 0.8f, size = 3.f;
    bool halo = false, spin = false;
    if (theme == 0) {
        if (depth == 0) { c = rgba(185, 235, 255); drift = 3.f; size = 3.f; halo = true; }
        else if (depth == 1) { icon = fx2::PETAL_X; c = rgba(255, 170, 205); drift = -8.f; bob = 9.f; rate = 1.4f; size = 5.f; spin = true; }
        else { icon = fx2::PETAL_X; c = rgba(255, 205, 225); drift = -13.f; bob = 12.f; rate = 1.9f; size = 7.f; spin = true; }
    } else if (theme == 1) {
        if (depth == 0) { c = rgba(205, 255, 130); drift = 5.f; size = 3.f; halo = true; }
        else if (depth == 1) { icon = fx2::LEAF_X; c = rgba(125, 210, 120); drift = -6.f; bob = 11.f; rate = 1.1f; size = 5.f; spin = true; }
        else { c = rgba(255, 240, 130); drift = 2.f; bob = 7.f; size = 3.5f; halo = true; }
    } else if (theme == 2) {
        if (depth == 0) { c = rgba(215, 205, 230); drift = -2.f; size = 2.5f; }
        else if (depth == 1) { icon = fx2::EMBER_X; c = rgba(255, 150, 75); drift = 6.f; bob = 8.f; size = 4.f; halo = true; }
        else { icon = fx2::EMBER_X; c = rgba(255, 205, 110); drift = 11.f; bob = 10.f; size = 5.f; halo = true; }
    } else {
        if (depth == 1) { icon = fx2::WISP_X; c = rgba(205, 255, 145); drift = 4.f; size = 4.f; halo = true; }
        else { icon = fx2::MOTE_X; c = rgba(130, 230, 255); drift = -3.f; bob = 6.f; size = 3.5f; halo = true; }
    }
    uint32_t h = hx(idx, depth * 53 + theme * 31);
    float bx = float(h & 2047) / 2047.f;
    float by = float((h >> 11) & 2047) / 2047.f;
    float par = depth == 0 ? 0.07f : (depth == 1 ? 0.2f : 0.42f);
    float sx = wrap(bx * (VIEW_W + 48) - camX * par + time * drift, VIEW_W + 48) - 24.f;
    float sy = wrap(by * (VIEW_H + 36) - camY * par * 0.4f + std::sin(time * rate + seed) * bob + time * (theme == 2 ? -6.f : 0.f),
                    VIEW_H + 36) - 18.f;
    if (sx < -10 || sx > VIEW_W + 10 || sy < -10 || sy > VIEW_H + 10) return;
    float tw = 0.55f + 0.45f * std::sin(time * 2.6f + seed * 1.7f);
    int sz = int(size + 0.5f);
    Uint8 a = Uint8(90 + 125 * tw);
    double ang = spin ? std::sin(time * rate * 0.7f + seed) * 38.0 : 0.0;
    g.sprite(assets.sheet, icon, fx2::ICON_Y, fx2::ICON_SIZE, fx2::ICON_SIZE,
             int(sx) - sz / 2, int(sy) - sz / 2, false, a, c, ang, sz, sz);
    if (halo) {
        if (g.light) g.sprite(g.light, 0, 0, 64, 64, int(sx) - 5, int(sy) - 5, false, Uint8(32 + 40 * tw), c, 0, 10, 10);
        else g.sprite(assets.sheetAdd, fx2::STAR_X, fx2::STAR_Y, fx2::STAR_W, fx2::STAR_H,
                      int(sx) - 4, int(sy) - 4, false, Uint8(55 * tw), c);
    }
}

void WorldFx::ambient(Gfx& g, int theme, float time, float camX, float camY, int depth) {
    if (!assets.sheet) return;
    theme = theme < 0 || theme > 3 ? 0 : theme;
    int count = depth == 0 ? 15 : (depth == 1 ? 13 : 9);
    for (int i = 0; i < count; i++)
        ambience(g, theme, depth, i, time, camX, camY, float(i) * 1.37f + depth * 4.1f);
}

void WorldFx::fog(Gfx& g, int theme, float time, float camX, float camY) {
    if (!assets.sheet) return;
    static const Color tint[4] = {rgba(160, 125, 220), rgba(120, 190, 175), rgba(220, 140, 150), rgba(125, 175, 225)};
    Color c = tint[theme < 0 || theme > 3 ? 0 : theme];
    for (int band = 0; band < 2; band++) {
        float scroll = wrap(time * (band ? 2.6f : 1.7f) + camX * (band ? 0.13f : 0.06f), float(BG_W));
        int x = -int(scroll);
        int y = 40 + band * 78 + int(std::sin(time * 0.21f + band * 2.3f) * 5.f) - int(camY * 0.04f);
        for (int k = 0; k * BG_W + x < VIEW_W; k++)
            g.sprite(assets.sheet, fx2::FOG_X, fx2::FOG_Y, fx2::FOG_W, fx2::FOG_H,
                     x + k * BG_W, y, false, band ? 21 : 26, c, 0, BG_W, 52);
    }
}

void WorldFx::capture(Gfx& g, const SnapFlag& fl, float time, float camX, float camY) {
    if (!assets.sheetAdd || fl.capTeam == NO_TEAM || fl.progress <= 0) return;
    int x = int(fl.x - camX), y = int(fl.y - camY) - 3;
    if (x < -40 || x > VIEW_W + 40 || y < -40 || y > VIEW_H + 40) return;
    float p = clampf(float(fl.progress) / 255.f, 0.f, 1.f);
    Color c = teamColor(fl.capTeam, 1);
    int f = std::min(fx2::RING_FRAMES - 1, int(p * fx2::RING_FRAMES));
    int r = int(9.f + 11.f * p);
    Uint8 a = Uint8(85 + 105 * p);
    if (fl.contested && (int(time * 9) & 1)) c = rgba(255, 240, 240);
    g.sprite(assets.sheetAdd, f * 32, fx2::RING_Y, 32, 32, x - r, y - int(r * 0.42f) - 2,
             false, a, c, 0, r * 2, std::max(4, int(r * 0.84f)));
    float ang = p * 6.2832f;
    int dx = x + int(std::cos(ang) * r), dy = y + int(std::sin(ang) * r * 0.42f) - 2;
    g.sprite(assets.sheetAdd, fx2::STAR_X, fx2::STAR_Y, fx2::STAR_W, fx2::STAR_H,
             dx - 3, dy - 3, false, Uint8(150 + 90 * p), c, float(ang) * 57.3f, 7, 7);
}

void WorldFx::drawDecal(Gfx& g, const FxDecal& v, float camX, float camY) {
    float p = clampf(v.t / v.life, 0.f, 1.f);
    float fade = 1.f - p;
    Uint8 a = Uint8(v.alpha * (fade * 0.75f + 0.25f * fade * fade));
    int x = int(v.x - camX), y = int(v.y - camY);
    if (x < -100 || x > VIEW_W + 100 || y < -120 || y > VIEW_H + 100) return;
    if (!assets.sheetAdd) return;
    if (v.kind == FXD_RING) {
        int f = std::min(fx2::RING_FRAMES - 1, int(p * fx2::RING_FRAMES));
        int r = int(v.p0 + (v.p1 - v.p0) * p);
        if (r < 1) return;
        int h = v.ground ? std::max(4, int(r * 0.72f)) : r * 2;
        g.sprite(assets.sheetAdd, f * 32, fx2::RING_Y, 32, 32, x - r, y - h / 2 - (v.ground ? 2 : 0),
                 false, a, v.c, 0, r * 2, h);
    } else if (v.kind == FXD_BEAM) {
        float rise = std::min<float>(1.f, p * 7.f);
        Uint8 ba = Uint8(v.alpha * rise * (0.25f + 0.75f * fade));
        int w = int(v.p0 * (0.72f + 0.28f * p)), h = int(v.p1 * (0.72f + 0.28f * p));
        g.sprite(assets.sheetAdd, fx2::BEAM_X, fx2::BEAM_Y, fx2::BEAM_W, fx2::BEAM_H,
                 x - w / 2, y - h, false, ba, v.c, 0, w, h);
        if (g.light) g.sprite(g.light, 0, 0, 64, 64, x - w, y - 12, false, Uint8(ba * 0.55f), v.c, 0, w * 2, 24);
    } else if (v.kind == FXD_SOUL) {
        int f = std::min(fx2::SOUL_FRAMES - 1, int(p * fx2::SOUL_FRAMES));
        float rise = v.p0 * p;
        int sz = int(fx2::SOUL_W * v.p1);
        g.sprite(assets.sheetAdd, fx2::SOUL_X + f * fx2::SOUL_W, fx2::SOUL_Y, fx2::SOUL_W, fx2::SOUL_H,
                 x - sz / 2 + int(std::sin(p * 7.f) * 3.f), int(y - rise) - sz / 2,
                 false, Uint8(a * (1.f - p * 0.55f)), v.c, 0, sz, sz);
    } else if (v.kind == FXD_LINE) {
        int len = int(v.p2);
        double ang = std::atan2(double(v.p1), double(v.p0)) * 57.2958;
        int dx = int(std::cos(std::atan2(double(v.p1), double(v.p0))) * len * 0.4f);
        int dy = int(std::sin(std::atan2(double(v.p1), double(v.p0))) * len * 0.4f);
        g.sprite(assets.sheetAdd, fx2::LINE_X, fx2::LINE_Y, fx2::LINE_W, fx2::LINE_H,
                 x - dx - len / 2, y - dy - 1, false, a, v.c, ang, len, std::max(2, int(4 * fade + 1)));
    } else if (v.kind == FXD_GLOW) {
        int r = int(v.p0 + (v.p1 - v.p0) * p);
        if (r < 1) return;
        if (g.light) g.sprite(g.light, 0, 0, 64, 64, x - r, y - r, false, a, v.c, 0, r * 2, r * 2);
        else g.sprite(assets.sheetAdd, fx2::MOTE_X, fx2::ICON_Y, 8, 8, x - r, y - r, false, a, v.c, 0, r * 2, r * 2);
    } else if (v.kind == FXD_STAR) {
        int sz = int(v.p0 * (1.f + p * 0.35f));
        g.sprite(assets.sheetAdd, fx2::STAR_X, fx2::STAR_Y, fx2::STAR_W, fx2::STAR_H,
                 x - sz / 2, y - sz / 2, false, a, v.c, v.p1 * p, sz, sz);
    }
}

void WorldFx::draw(Gfx& g, float camX, float camY) {
    if (!assets.sheetAdd) return;
    for (auto& v : d_) if (v.on) drawDecal(g, v, camX, camY);
}

void WorldFx::grade(Gfx& g) {
    // sem camada de cor por cima do mundo: ela puxava tudo para um tom medio e apagava contraste e saturacao.
    // A atmosfera fica nos fundos e na luz; aqui so uma vinheta leve nas bordas.
    if (assets.vignette) g.sprite(assets.vignette, 0, 0, 320, 240, 0, 0, false, 95, Color{}, 0, VIEW_W, VIEW_H);
    if (flash_ > 0 && !reduceFlashes) {
        float k = std::min<float>(1.f, flash_ / 0.18f);
        g.fill(0, 0, VIEW_W, VIEW_H, rgba(255, 244, 230, int(205 * k * k)));
    }
}
