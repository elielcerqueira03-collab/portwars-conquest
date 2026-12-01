// Efeitos das ultimates (poderes v2). A simulacao manda EV_ULT (cena) e EV_POWER (cada momento do poder);
// aqui viram tela escura, faixa com retrato, esferas, retículas, feixes, leao espectral e marcas.
#include "powers_fx.h"

#include <cmath>
#include <cstdio>
#include <string>

#include "../audio/audio.h"
#include "../core/loc.h"
#include "../game/powers.h"

using namespace simx;

namespace {
// duracao da cena e da tela escura (o startup das ultimates e 0,6 s)
constexpr float kCineHold = 0.62f, kDarkFade = 0.45f, kDarkMax = 175.f;

Color ultTint(int cls) {
    switch (cls) {
        case CL_ELYEL: return rgba(40, 10, 70);
        case CL_YOHANN: return rgba(10, 40, 80);
        case CL_PEDRAGON: return rgba(30, 30, 40);
        case CL_LEONHART: return rgba(70, 45, 5);
        case CL_BRUNOR: return rgba(80, 10, 5);
        case CL_VITHUR: return rgba(5, 45, 25);
        case CL_DANYEL: return rgba(60, 20, 10);
        default: return rgba(70, 20, 50);
    }
}
Color ultLight(int cls) {
    switch (cls) {
        case CL_ELYEL: return rgba(190, 120, 255);
        case CL_YOHANN: return rgba(160, 230, 255);
        case CL_PEDRAGON: return rgba(240, 240, 255);
        case CL_LEONHART: return rgba(255, 213, 106);
        case CL_BRUNOR: return rgba(255, 120, 60);
        case CL_VITHUR: return rgba(124, 255, 176);
        case CL_DANYEL: return rgba(255, 90, 70);
        default: return rgba(255, 179, 212);
    }
}
}  // namespace

void PowerFxRenderer::reset() {
    cine_ = Cine();
    for (auto& t : t_) t.on = false;
}

PowerFxRenderer::Timed& PowerFxRenderer::add(uint8_t code, float x, float y, float life) {
    for (auto& t : t_)
        if (!t.on) { t = Timed(); t.on = true; t.code = code; t.x = x; t.y = y; t.life = life; return t; }
    Timed& t = t_[0];
    t = Timed(); t.on = true; t.code = code; t.x = x; t.y = y; t.life = life;
    return t;
}

void PowerFxRenderer::update(float dt) {
    if (cine_.t >= 0) { cine_.t += dt; if (cine_.t > kCineHold + kDarkFade) cine_.t = -1; }
    for (auto& t : t_) if (t.on) { t.t += dt; if (t.t >= t.life) t.on = false; }
}

float PowerFxRenderer::onEvent(const GameEvent& e, const Snapshot& s, WorldFx& fx, Particles& parts, Audio& au,
                               int localSlot, float vol) {
    float x = e.x, y = e.y;
    float shake = 0;
    if (e.type == EV_ULT) {
        cine_.t = 0; cine_.slot = e.a; cine_.cls = e.b; cine_.team = e.c;
        float v = std::max(vol, e.a == localSlot ? 1.f : 0.45f);   // a cena se ouve longe
        au.play("ult_cine", v);
        static const char* us[CL_COUNT] = {"ult_elyel", "ult_yohann", "ult_pedragon", "ult_leonhart",
                                           "ult_brunor", "ult_vithur", "ult_danyel", "ult_carolyna"};
        if (e.b < CL_COUNT) au.play(us[e.b], v);
        Color c = ultLight(e.b);
        fx.ring(x, y - 12, 4, 46, 0.6f, c, 220);
        fx.glow(x, y - 14, 6, 40, 0.7f, c, 200);
        parts.burst(FX_STAR, x, y - 14, 14, 90, 0.7f, -20, c);
        return 2.f;
    }
    if (e.type != EV_POWER) return 0;
    int cls = e.a < MAX_HEROES ? s.heroes[e.a].cls : 0;
    Color c = ultLight(cls);
    switch (e.b) {
        case PF_ELYEL_CUT: {
            float fx0 = float(e.v);
            float dx = x - fx0;
            fx.line(fx0, y - 12, dx, 0.001f, std::fabs(dx) + 1.f, 0.28f, c, 230);
            fx.line(fx0, y - 13, dx, 0.001f, std::fabs(dx) + 1.f, 0.18f, rgba(255, 255, 255), 200);
            Timed& t = add(PF_ELYEL_CUT, x, y, 0.22f); t.p = float(e.c); t.cls = cls;
            parts.sparks(x, y - 12, 8, 140, (e.c % 2) ? 1.f : -1.f, 1.f, 0.3f, c);
            parts.burst(FX_STAR, x, y - 12, 4, 60, 0.3f, 0, c);
            au.play("pw_teleport", vol * 0.6f);
            au.play("swing_sword", vol * 0.9f);
            shake = 1.8f;
            break;
        }
        case PF_ELYEL_END:
            add(PF_ELYEL_END, x, y, 0.9f).p = float(e.v);
            fx.ring(x, y - 8, 6, float(e.v), 0.45f, c, 240, true);
            fx.glow(x, y - 10, 10, float(e.v), 0.4f, c, 220);
            parts.burst(FX_STAR, x, y - 10, 18, 160, 0.6f, 120, c);
            au.play("hit_blunt", vol);
            if (!reduceFlashes) fx.localFlash(0.12f);
            shake = 6.f;
            break;
        case PF_YOHANN_ORB:
            add(PF_YOHANN_ORB, x, y, 0.5f).p = float(e.v);
            add(PF_RETICLE, x, y, 0.5f).cls = CL_YOHANN;
            au.play("ice", vol);
            break;
        case PF_YOHANN_HIT: {
            Timed& t = add(PF_YOHANN_HIT, x, y, 1.6f); t.p = float(e.v);
            fx.ring(x, y - 6, 8, float(e.v), 0.5f, rgba(200, 245, 255), 250, true);
            fx.ring(x, y - 6, 4, float(e.v) * 0.7f, 0.7f, rgba(120, 200, 255), 200, true);
            fx.glow(x, y - 10, 12, float(e.v), 0.6f, rgba(170, 230, 255), 230);
            parts.burst(FX_ICE, x, y - 10, 30, 190, 0.9f, 160, rgba(200, 240, 255));
            for (int k = 0; k < 12; k++) {
                float a = k * 0.5236f;
                parts.spawn(FX_STAR, x + std::cos(a) * 10, y - 10 + std::sin(a) * 6, std::cos(a) * 150, std::sin(a) * 90 - 40, 0.8f, 120,
                            rgba(220, 250, 255));
            }
            au.play("pw_freeze", vol);
            au.play("explosion", vol * 0.7f);
            if (!reduceFlashes) fx.localFlash(0.14f);
            shake = 7.f;
            break;
        }
        case PF_LEAP:
            fx.beam(x, y - 60, 10, 120, 0.35f, c, 200);
            parts.burst(FX_DUST, x, y - 1, 12, 90, 0.5f, -20);
            fx.ring(x, y, 4, 26, 0.3f, rgba(220, 210, 190), 180, true);
            au.play("pw_wind", vol);
            break;
        case PF_RETICLE: {
            float life = e.c == CL_DANYEL ? 1.6f : e.c == CL_PEDRAGON ? 0.62f : 0.6f;
            Timed& t = add(PF_RETICLE, x, y, life); t.cls = e.c; t.p = float(e.v);
            break;
        }
        case PF_PED_IMPACT: {
            float r = float(e.v);
            add(PF_PED_IMPACT, x, y, 1.0f).p = r;
            fx.ring(x, y - 2, 6, r, 0.55f, rgba(255, 245, 220), 250, true);
            fx.ring(x, y - 2, 4, r * 0.75f, 0.8f, rgba(229, 188, 87), 220, true);
            fx.glow(x, y - 8, 14, r * 0.8f, 0.5f, rgba(255, 240, 200), 230);
            parts.burst(FX_CHIP, x, y - 4, 26, 220, 1.0f, 420);
            parts.burst(FX_DUST, x, y - 2, 22, 160, 0.9f, -10);
            parts.sparks(x, y - 6, 14, 220, 0, 3.f, 0.5f, rgba(255, 225, 160));
            au.play("pw_quake", vol);
            au.play("hit_blunt", vol);
            if (!reduceFlashes) fx.localFlash(0.16f);
            shake = 10.f;
            break;
        }
        case PF_CARO_IMPACT: {
            float r = float(e.v);
            add(PF_CARO_IMPACT, x, y, 0.8f).p = r;
            fx.beam(x, y - 120, 14, 240, 0.4f, rgba(255, 200, 230), 240);
            fx.ring(x, y - 2, 6, r, 0.5f, rgba(255, 179, 212), 250, true);
            fx.glow(x, y - 10, 8, r * 0.55f, 0.35f, rgba(255, 220, 240), 170);
            parts.burst(FX_STAR, x, y - 10, 22, 200, 0.7f, 150, rgba(255, 190, 225));
            parts.burst(FX_DUST, x, y - 2, 14, 140, 0.7f, -10);
            au.play("hit_cut", vol);
            au.play("pw_quake", vol * 0.6f);
            if (!reduceFlashes) fx.localFlash(0.14f);
            shake = 8.f;
            break;
        }
        case PF_LEON_CHARGE: {
            Timed& t = add(PF_LEON_CHARGE, x, y, 0.75f); t.slot = e.a; t.p = e.c ? -1.f : 1.f;
            fx.glow(x, y - 14, 8, 50, 0.6f, rgba(255, 213, 106), 220);
            parts.burst(FX_STAR, x, y - 14, 16, 140, 0.7f, 0, rgba(255, 228, 150));
            au.play("pw_roar", vol);
            shake = 4.f;
            break;
        }
        case PF_LEON_BUFF:
            fx.ring(x, y - 12, 3, 18, 0.5f, rgba(255, 213, 106), 220);
            parts.burst(FX_STAR, x, y - 14, 8, 60, 0.6f, -40, rgba(255, 228, 150));
            break;
        case PF_BRUNOR_RAGE:
            fx.ring(x, y - 10, 6, float(e.v) * 1.4f, 0.5f, rgba(255, 110, 50), 240, true);
            fx.glow(x, y - 14, 10, 40, 0.6f, rgba(255, 90, 40), 230);
            for (int k = 0; k < 16; k++) {
                float a = k * 0.3927f;
                parts.spawn(FX_FIRE, x, y - 12, std::cos(a) * 130, std::sin(a) * 100 - 30, 0.55f, 80);
            }
            parts.burst(FX_DUST, x, y - 2, 12, 120, 0.6f, -10);
            au.play("explosion", vol * 0.6f);
            shake = 6.f;
            break;
        case PF_VITHUR_MARK: {
            Timed& t = add(PF_VITHUR_MARK, x, y, 1.25f); t.p = float(e.c);
            break;
        }
        case PF_VITHUR_STRIKE: {
            float fx0 = float(e.v), dx = x - fx0;
            fx.line(fx0, y - 12, dx, 0.001f, std::fabs(dx) + 1.f, 0.25f, rgba(124, 255, 176), 230);
            parts.sparks(x, y - 12, 8, 150, dx >= 0 ? 1.f : -1.f, 1.f, 0.3f, rgba(160, 255, 200));
            parts.burst(FX_HEAL, x, y - 12, 6, 50, 0.6f, 60, rgba(90, 220, 120));
            add(PF_VITHUR_STRIKE, x, y, 0.2f);
            au.play("swing_dagger", vol);
            au.play("pw_poison", vol * 0.7f);
            shake = 2.5f;
            break;
        }
        case PF_DANYEL_DROP:
            au.play("pw_bomb", vol);
            break;
        case PF_POISON_TICK: {
            char b[12]; std::snprintf(b, sizeof b, "%d", int(e.v));
            parts.number(x, y, b, rgba(120, 240, 130), 0);
            parts.burst(FX_HEAL, x, y, 2, 20, 0.5f, -20, rgba(90, 220, 120));
            break;
        }
        default: break;
    }
    return shake * std::min(1.f, vol + 0.3f);
}

void PowerFxRenderer::drawUnder(Gfx& g, float camX, float camY) {
    (void)camX; (void)camY;
    if (cine_.t < 0) return;
    float t = cine_.t;
    float k = t < 0.12f ? t / 0.12f : t < kCineHold ? 1.f : 1.f - (t - kCineHold) / kDarkFade;
    k = clampf(k, 0.f, 1.f);
    float maxA = reduceFlashes ? kDarkMax * 0.55f : kDarkMax;
    Color tc = ultTint(cine_.cls);
    g.fill(0, 0, VIEW_W, VIEW_H, rgba(tc.r, tc.g, tc.b, int(maxA * k)));
}

void PowerFxRenderer::drawHeroAura(Gfx& g, const SnapHero& h, float camX, float camY, float time) {
    if (!g.light) return;
    int cx = int(h.x - camX), cy = int(h.y - camY) - 14;
    if (casting(h.slot)) {
        Color c = ultLight(h.cls);
        int r = 22 + int(std::sin(time * 20) * 3);
        g.sprite(g.light, 0, 0, 64, 64, cx - r, cy - r, false, 230, c, 0, r * 2, r * 2);
    }
    if (h.status & SS_ROAR) {
        int r = 16 + int(std::sin(time * 8) * 2);
        g.sprite(g.light, 0, 0, 64, 64, cx - r, cy - r, false, 150, rgba(255, 213, 106), 0, r * 2, r * 2);
    }
    if (h.status & SS_BERSERK) {
        int r = 20 + int(std::sin(time * 14) * 3);
        g.sprite(g.light, 0, 0, 64, 64, cx - r, cy - r, false, 190, rgba(255, 70, 30), 0, r * 2, r * 2);
    }
    if (h.status & SS_POISON) {
        g.sprite(g.light, 0, 0, 64, 64, cx - 11, cy - 11, false, 110, rgba(90, 230, 110), 0, 22, 22);
    }
}

void PowerFxRenderer::drawOver(Gfx& g, const Snapshot& s, float camX, float camY, float time) {
    for (auto& t : t_) {
        if (!t.on) continue;
        float k = t.t / std::max(0.01f, t.life);
        int x = int(t.x - camX), y = int(t.y - camY);
        switch (t.code) {
            case PF_YOHANN_ORB: {
                // esfera gigante de gelo caindo do ceu; sombra cresce no chao
                float fy = t.y - 150.f * (1.f - k * k);
                int ox = x, oy = int(fy - camY) - 14;
                int r = 15;
                int sr = 6 + int(14 * k);
                g.fill(x - sr, y - 1, sr * 2, 2, rgba(10, 20, 40, 120 + int(80 * k)));
                if (g.light) g.sprite(g.light, 0, 0, 64, 64, ox - 30, oy - 30, false, 200, rgba(140, 220, 255), 0, 60, 60);
                for (int yy = -r; yy <= r; yy++) {
                    int ww = int(std::sqrt(float(r * r - yy * yy)));
                    Color c = yy < -r / 2 ? rgba(230, 250, 255) : yy < 0 ? rgba(160, 225, 255) : yy < r / 2 ? rgba(90, 180, 240) : rgba(50, 120, 200);
                    g.fill(ox - ww, oy + yy, ww * 2, 1, c);
                }
                g.fill(ox - 6, oy - 9, 4, 3, rgba(255, 255, 255));
                // rastro
                for (int q = 1; q <= 4; q++) g.fill(ox - 6 + q, oy - r - q * 6, 12 - q * 2, 5, rgba(180, 235, 255, 140 - q * 30));
                break;
            }
            case PF_YOHANN_HIT: {
                // cristais espetados no chao, derretendo
                int n = 9;
                for (int q = 0; q < n; q++) {
                    float px = t.x + (float(q) - (n - 1) * 0.5f) * (t.p * 2.f / n);
                    int hgt = int((10 + (q * 7) % 13) * (1.f - k * 0.7f));
                    int sx = int(px - camX);
                    for (int yy = 0; yy < hgt; yy++) {
                        int ww = std::max(1, (hgt - yy) * 3 / std::max(1, hgt));
                        g.fill(sx - ww / 2, y - yy, ww, 1, yy > hgt * 2 / 3 ? rgba(230, 250, 255, int(230 * (1 - k))) : rgba(120, 200, 245, int(220 * (1 - k))));
                    }
                }
                break;
            }
            case PF_RETICLE: {
                Color c = t.cls == CL_DANYEL ? rgba(255, 60, 50) : ultLight(t.cls);
                float r = t.p > 0 ? t.p : 40.f;
                float pulse = 0.85f + 0.15f * std::sin(time * 22.f);
                int rr = int(r * pulse * (t.cls == CL_DANYEL ? 1.f : (1.f - 0.3f * k)));
                int a = int(220 * (0.6f + 0.4f * std::sin(time * 16.f)));
                // elipse achatada no chao + cruz
                for (int q = 0; q < 48; q++) {
                    float ang = q * 6.2832f / 48;
                    int px = x + int(std::cos(ang) * rr), py = y - 2 + int(std::sin(ang) * rr * 0.28f);
                    g.fill(px, py, 2, 1, rgba(c.r, c.g, c.b, a));
                }
                g.fill(x - rr / 2, y - 2, rr, 1, rgba(c.r, c.g, c.b, a));
                g.fill(x, y - 2 - rr / 4, 1, rr / 2, rgba(c.r, c.g, c.b, a));
                if (t.cls == CL_DANYEL) {   // cantos da mira e alerta piscando
                    for (int sx : {-1, 1})
                        for (int sy : {-1, 1}) {
                            g.fill(x + sx * rr - (sx > 0 ? 6 : 0), y - 2 + sy * rr / 3, 6, 1, rgba(c.r, c.g, c.b, 230));
                            g.fill(x + sx * rr - (sx > 0 ? 1 : 0), y - 2 + sy * rr / 3 - (sy > 0 ? 4 : 0), 1, 5, rgba(c.r, c.g, c.b, 230));
                        }
                    if (int(time * 8) % 2) g.text(x, y - 30, "!", 2, c, Align::Center);
                }
                if (g.light) g.sprite(g.light, 0, 0, 64, 64, x - rr, y - 10, false, 70, c, 0, rr * 2, 16);
                break;
            }
            case PF_PED_IMPACT: case PF_CARO_IMPACT: {
                // rachaduras no chao
                Color cc = t.code == PF_PED_IMPACT ? rgba(40, 30, 25) : rgba(120, 40, 80);
                int a = int(220 * (1.f - k));
                for (int q = 0; q < 7; q++) {
                    float dir = (q % 2 ? 1.f : -1.f);
                    int len = int(t.p * (0.3f + 0.1f * q));
                    for (int l = 0; l < len; l += 2) g.fill(x + int(dir * l), y - 1 + ((l / 6 + q) % 2), 2, 1, rgba(cc.r, cc.g, cc.b, a));
                }
                break;
            }
            case PF_ELYEL_END: {
                // sol negro com coroa violeta no ceu
                int ex = x, ey = y - 46;
                float fade = k < 0.2f ? k / 0.2f : 1.f - (k - 0.2f) / 0.8f;
                if (g.light) g.sprite(g.light, 0, 0, 64, 64, ex - 34, ey - 34, false, Uint8(230 * fade), rgba(190, 120, 255), 0, 68, 68);
                int r = 13;
                for (int yy = -r; yy <= r; yy++) {
                    int ww = int(std::sqrt(float(r * r - yy * yy)));
                    g.fill(ex - ww, ey + yy, ww * 2, 1, rgba(8, 4, 16, int(250 * fade)));
                }
                break;
            }
            case PF_ELYEL_CUT: {
                // X violeta no ponto do corte
                Color cc = ultLight(CL_ELYEL);
                int a = int(240 * (1 - k)), L = 9;
                for (int q = -L; q <= L; q++) {
                    g.fill(x + q, y - 12 + q, 2, 1, rgba(cc.r, cc.g, cc.b, a));
                    g.fill(x + q, y - 12 - q, 2, 1, rgba(255, 255, 255, a));
                }
                break;
            }
            case PF_VITHUR_MARK: {
                // olho verde sobre o alvo (segue o heroi mais proximo do ponto marcado)
                float mx = t.x, my = t.y;
                float best = 30.f * 30.f;
                for (auto& h : s.heroes) if (h.active) { float d = (h.x - t.x) * (h.x - t.x) + (h.y - t.y) * (h.y - t.y); if (d < best) { best = d; mx = h.x; my = h.y; } }
                for (auto& u : s.units) { float d = (u.x - t.x) * (u.x - t.x) + (u.y - t.y) * (u.y - t.y); if (d < best) { best = d; mx = u.x; my = u.y; } }
                int ix = int(mx - camX), iy = int(my - camY) - 36;
                int a = int(255 * std::min(1.f, (1.f - k) * 4.f));
                if (g.light) g.sprite(g.light, 0, 0, 64, 64, ix - 10, iy - 10, false, Uint8(a * 0.7f), rgba(124, 255, 176), 0, 20, 20);
                g.fill(ix - 4, iy, 9, 1, rgba(20, 60, 40, a));
                g.fill(ix - 3, iy - 1, 7, 3, rgba(124, 255, 176, a));
                g.fill(ix - 1, iy - 1, 2, 3, rgba(8, 20, 14, a));
                g.fill(ix, iy - 1, 1, 1, rgba(232, 255, 242, a));
                break;
            }
            case PF_LEON_CHARGE: {
                // leao espectral: copia gigante e dourada do heroi correndo junto
                if (t.slot < MAX_HEROES && s.heroes[t.slot].active) {
                    const SnapHero& h = s.heroes[t.slot];
                    SDL_Texture* tex = h.cls < CL_COUNT ? g.heroesV3[h.cls] : nullptr;
                    if (tex) {
                        int cs = g.heroesV3Cell[h.cls];
                        int sz = int(cs * 2.6f);
                        int lx = int(h.x - camX) - sz / 2 - int(t.p * 10), ly = int(h.y - camY) - sz + 6;
                        Uint8 a = Uint8(170 * (1.f - k));
                        g.sprite(g.vfxAdd ? tex : tex, 40 * cs, h.team * cs, cs, cs, lx, ly, t.p < 0, a, rgba(255, 200, 80), 0, sz, sz);
                        if (g.light) g.sprite(g.light, 0, 0, 64, 64, lx, ly, false, Uint8(120 * (1.f - k)), rgba(255, 213, 106), 0, sz, sz);
                    }
                }
                break;
            }
            default: break;
        }
    }
}

void PowerFxRenderer::drawUi(Gfx& g, const Snapshot& s) {
    if (cine_.t < 0 || cine_.t > kCineHold + 0.15f) return;
    float t = cine_.t;
    // faixa diagonal entra pela esquerda, segura e sai pela direita
    float slide = t < 0.12f ? -1.f + t / 0.12f : t < kCineHold - 0.08f ? 0.f : (t - (kCineHold - 0.08f)) / 0.23f;
    int off = int(slide * 700.f);
    Color hc = ultLight(cine_.cls);
    Color dark = ultTint(cine_.cls);
    int by = 92, bh = 78;   // faixa no terco de cima: a acao no centro continua visivel
    g.skewBar(-40 + off, by - 6, 720, bh + 12, 40, rgba(255, 255, 255, 230));
    g.skewBar(-40 + off, by, 720, bh, 40, rgba(dark.r + 10, dark.g + 10, dark.b + 10, 245));
    g.skewBar(-40 + off, by + bh - 10, 720, 6, 40, rgba(hc.r, hc.g, hc.b, 255));
    // linhas de velocidade
    for (int k = 0; k < 7; k++) {
        int lx = (int(t * 2400) + k * 137) % 760 - 60 + off;
        g.fill(lx, by + 8 + k * 10, 60 + (k * 23) % 50, 2, rgba(hc.r, hc.g, hc.b, 150));
    }
    // retrato grande do heroi
    if (cine_.cls < CL_COUNT && g.portraits[cine_.cls]) {
        int px = 60 + off, py = by - 22;
        g.sprite(g.portraits[cine_.cls], 0, 0, 96, 96, px, py, false, 255, Color{}, 0, 120, 120);
    }
    std::string key = "hero.skill." + std::to_string(cine_.cls) + ".3";
    std::string name = T(key.c_str());
    // maiusculas (ASCII e acentos latinos em UTF-8: C3 A0..BE -> C3 80..9E)
    for (size_t i = 0; i < name.size(); i++) {
        unsigned char ch = (unsigned char)name[i];
        if (ch >= 'a' && ch <= 'z') name[i] = char(ch - 32);
        else if (ch == 0xC3 && i + 1 < name.size()) {
            unsigned char n = (unsigned char)name[i + 1];
            if (n >= 0xA0 && n <= 0xBE && n != 0xB7) name[i + 1] = char(n - 0x20);
            i++;
        }
    }
    int tx = 200 + off;
    g.textUiOutline(tx, by + 16, name, 1, hc, Align::Left);
    const SnapHero& h = s.heroes[cine_.slot % MAX_HEROES];
    if (h.active) g.textUiOutline(tx, by + 50, h.name, 0, rgba(240, 235, 255), Align::Left);
}
