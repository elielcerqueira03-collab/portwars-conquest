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
float slashLife(int style);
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
    for (auto& sl : sl_) if (sl.on) { sl.t += dt; if (sl.t >= slashLife(sl.style)) sl.on = false; }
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
        if (e.b < CL_COUNT) au.voice(e.a, std::string("vo_") + classKey(e.b) + "_ult", std::min(1.f, v + 0.1f), true);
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
        // ---------------- fase B (passivas, Q e W)
        case PF_MARK_BURST:
            fx.ring(x, y - 12, 3, 22, 0.35f, rgba(190, 120, 255), 240);
            fx.glow(x, y - 12, 4, 20, 0.3f, rgba(160, 90, 240), 220);
            parts.burst(FX_STAR, x, y - 12, 10, 110, 0.45f, 60, rgba(200, 140, 255));
            au.play("hit_magic", vol);
            shake = 3.f;
            break;
        case PF_STEP: {
            float fx0 = float(e.v), dx = x - fx0;
            Color sc = e.c == CL_VITHUR ? rgba(124, 255, 176) : rgba(190, 120, 255);
            fx.line(fx0, y - 12, dx, 0.001f, std::fabs(dx) + 1.f, 0.26f, sc, 230);
            fx.line(fx0, y - 6, dx, 0.001f, std::fabs(dx) + 1.f, 0.18f, rgba(255, 255, 255), 150);
            parts.burst(FX_SMOKE, fx0, y - 10, 6, 40, 0.5f, -20, e.c == CL_VITHUR ? rgba(40, 90, 60) : rgba(60, 30, 90));
            parts.burst(FX_STAR, x, y - 12, 6, 70, 0.35f, 0, sc);
            au.play("pw_teleport", vol);
            break;
        }
        case PF_ICEWALL: {
            Timed& t = add(PF_ICEWALL, x, y, float(e.v) / 100.f);
            (void)t;
            parts.burst(FX_ICE, x, y - 14, 16, 110, 0.6f, 120, rgba(200, 240, 255));
            fx.ring(x, y - 2, 3, 22, 0.3f, rgba(170, 230, 255), 220, true);
            au.play("pw_freeze", vol * 0.8f);
            shake = 2.5f;
            break;
        }
        case PF_PILLAR:
            add(PF_PILLAR, x, y, 0.55f).p = float(e.c);
            parts.burst(FX_CHIP, x, y - 4, 7, 120, 0.6f, 380);
            parts.burst(FX_DUST, x, y - 2, 6, 70, 0.5f, -10);
            au.play("hit_blunt", vol * 0.8f);
            shake = 3.f;
            break;
        case PF_TAUNT:
            fx.ring(x, y - 14, 6, float(e.v), 0.45f, rgba(255, 220, 140), 230);
            fx.ring(x, y - 14, 4, float(e.v) * 0.6f, 0.55f, rgba(255, 255, 255), 160);
            au.play("block", vol);
            au.play("pw_roar", vol * 0.5f);
            shake = 2.f;
            break;
        case PF_TAUNTED:
            parts.burst(FX_STAR, x, y - 26, 4, 30, 0.4f, 0, rgba(255, 140, 90));
            break;
        case PF_LEON_X:
            add(PF_LEON_X, x, y, 0.3f);
            parts.sparks(x, y - 12, 10, 160, 0, 3.f, 0.35f, rgba(255, 220, 120));
            fx.glow(x, y - 12, 5, 22, 0.25f, rgba(255, 213, 106), 210);
            au.play("swing_heavy", vol);
            au.play("hit_cut", vol * 0.8f);
            shake = 3.f;
            break;
        case PF_LEON_SPIN:
            fx.ring(x, y - 12, 4, float(e.v), 0.3f, e.c == 2 ? rgba(255, 240, 180) : rgba(255, 213, 106), 230);
            parts.sparks(x, y - 12, 6 + e.c * 3, 140, 0, 3.f, 0.3f, rgba(255, 220, 120));
            au.play("swing_sword", vol);
            if (e.c == 2) { au.play("swing_heavy", vol); shake = 3.f; }
            break;
        case PF_CRATER: {
            float r = float(e.v);
            add(PF_CRATER, x, y, 0.9f).p = r;
            fx.ring(x, y - 2, 4, r, 0.4f, rgba(255, 200, 140), 230, true);
            parts.burst(FX_CHIP, x, y - 4, 14, 170, 0.8f, 420);
            parts.burst(FX_DUST, x, y - 2, 12, 110, 0.7f, -10);
            au.play("pw_quake", vol * 0.8f);
            au.play("hit_blunt", vol);
            shake = 6.f;
            break;
        }
        case PF_CYCLONE:
            au.play("swing_axe", vol * 0.8f);
            parts.sparks(x, y - 12, 4, 130, 0, 3.f, 0.25f, rgba(230, 235, 245));
            break;
        case PF_POOL:
            add(PF_POOL, x, y, float(e.v) / 100.f);
            parts.burst(FX_HEAL, x, y - 2, 8, 60, 0.6f, 40, rgba(90, 220, 120));
            au.play("pw_poison", vol);
            break;
        case PF_BOMB:
            add(PF_BOMB, x, y, float(e.v) / 100.f);
            au.play("block", vol * 0.5f);
            break;
        case PF_TURRET_THROW: {
            Timed& t = add(PF_TURRET_THROW, x, y, 0.42f); t.x2 = float(e.v);
            au.play("swing_heavy", vol * 0.7f);
            break;
        }
        case PF_WIND_TRAIL:
            fx.line(x, y - 10, float(s.heroes[e.a % MAX_HEROES].facing), 0.001f, 40.f, 0.3f,
                    e.c == CL_LEONHART ? rgba(255, 213, 106) : rgba(255, 179, 212), 200);
            parts.burst(FX_DUST, x, y - 1, 5, 60, 0.4f, -10);
            au.play(e.c == CL_LEONHART ? "pw_roar" : "pw_wind", vol * (e.c == CL_LEONHART ? 0.45f : 0.8f));
            break;
        case PF_TORNADO:
            add(PF_TORNADO, x, y, float(e.v) / 100.f);
            parts.burst(FX_DUST, x, y - 2, 10, 90, 0.5f, -30);
            au.play("pw_wind", vol);
            break;
        case PF_SHARD_BURST:
            fx.glow(x, y, 4, 16, 0.25f, rgba(170, 230, 255), 220);
            parts.burst(FX_ICE, x, y, 10, 120, 0.5f, 150, rgba(200, 240, 255));
            au.play("hit_ice", vol);
            break;
        // ---------------- fase C (defesas)
        case PF_PARRY: {
            float fx0 = float(e.v), dx = x - fx0;
            fx.line(fx0, y - 12, dx, 0.001f, std::fabs(dx) + 1.f, 0.3f, rgba(190, 120, 255), 240);
            fx.ring(x, y - 12, 3, 26, 0.35f, rgba(230, 200, 255), 240);
            parts.burst(FX_STAR, x, y - 12, 10, 120, 0.4f, 0, rgba(210, 160, 255));
            au.play("block", vol);
            au.play("pw_teleport", vol);
            if (!reduceFlashes) fx.localFlash(0.08f);
            shake = 4.f;
            break;
        }
        case PF_CLONE: {
            Timed& t = add(PF_CLONE, x, y, 0.6f); t.slot = e.a; t.p = e.c ? -1.f : 1.f;
            parts.burst(FX_ICE, x, y - 10, 8, 60, 0.4f, 0, rgba(200, 240, 255));
            au.play("ice", vol * 0.7f);
            break;
        }
        case PF_CLONE_BURST:
            fx.ring(x, y - 10, 4, float(e.v), 0.35f, rgba(190, 240, 255), 240);
            parts.burst(FX_ICE, x, y - 10, 18, 150, 0.6f, 140, rgba(210, 245, 255));
            au.play("hit_ice", vol);
            shake = 3.f;
            break;
        case PF_BASTION:
            add(PF_BASTION, x, y, float(e.v) / 100.f).slot = e.a;
            parts.burst(FX_DUST, x, y - 2, 10, 80, 0.5f, -10);
            fx.ring(x, y - 14, 4, 22, 0.35f, rgba(229, 188, 87), 230);
            au.play("block", vol);
            au.play("hit_blunt", vol * 0.6f);
            shake = 2.5f;
            break;
        case PF_REFLECT:
            fx.glow(x, y, 4, 14, 0.2f, rgba(255, 230, 150), 230);
            parts.sparks(x, y, 6, 130, 0, 3.f, 0.25f, rgba(255, 230, 160));
            au.play("hit_metal", vol);
            break;
        case PF_ROAR_SHORT:
            fx.ring(x + float(s.heroes[e.a % MAX_HEROES].facing) * 16.f, y - 12, 4, 26, 0.3f, rgba(255, 213, 106), 230);
            au.play("pw_roar", vol * 0.8f);
            shake = 2.f;
            break;
        case PF_IRON_FURY:
            fx.ring(x, y - 12, 3, 20, 0.3f, rgba(255, 120, 60), 230);
            parts.burst(FX_FIRE, x, y - 10, 8, 70, 0.4f, -20);
            au.play("hit_metal", vol * 0.8f);
            break;
        case PF_SMOKE:
            for (int k = 0; k < 18; k++) {
                float a = k * 0.349f;
                parts.spawn(FX_SMOKE, x + std::cos(a) * 6, y - 10 + std::sin(a) * 6, std::cos(a) * 45, std::sin(a) * 30 - 10, 0.9f, -15,
                            rgba(60, 140, 90));
            }
            au.play("pw_poison", vol * 0.6f);
            au.play("pw_teleport", vol * 0.5f);
            break;
        case PF_WOODWALL:
            add(PF_WOODWALL, x, y, float(e.v) / 100.f);
            parts.burst(FX_CHIP, x, y - 6, 6, 70, 0.4f, 300);
            au.play("build_done", vol * 0.8f);
            au.play("hit_blunt", vol * 0.6f);
            break;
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
    if (h.cls == CL_BRUNOR && h.act == AB_SKILL2 && h.actTime > 0.12f && h.actTime < 1.52f) {
        // Ciclone de Machados: dois machados orbitando e anel de vento
        for (int k = 0; k < 2; k++) {
            float ang = time * 22.f + k * 3.14159f;
            int ax = cx + int(std::cos(ang) * 17), ay = cy + 2 + int(std::sin(ang) * 6);
            g.fill(ax - 3, ay - 2, 7, 5, rgba(200, 205, 215));
            g.fill(ax - 1, ay - 1, 3, 3, rgba(240, 243, 248));
        }
        for (int q = 0; q < 24; q++) {
            float ang = q * 0.2618f + time * 10.f;
            g.fill(cx + int(std::cos(ang) * 19), cy + 2 + int(std::sin(ang) * 7), 2, 1, rgba(255, 220, 190, 120));
        }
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
            // ---------------- fase B
            case PF_ICEWALL: {
                // muralha de cristal: brota do chao em 0,15 s, racha e derrete no fim
                float grow = std::min(1.f, t.t / 0.15f);
                float melt = t.life - t.t < 0.4f ? (t.life - t.t) / 0.4f : 1.f;
                int hgt = int(32 * grow);
                int a = int(240 * melt);
                for (int yy = 0; yy < hgt; yy++) {
                    int ww = 12 - (yy * 6) / std::max(1, hgt) + ((yy / 3) % 2);
                    Color c = yy > hgt - 5 ? rgba(235, 250, 255, a) : (yy % 7 < 2) ? rgba(140, 210, 245, a) : rgba(100, 180, 235, a);
                    g.fill(x - ww / 2, y - yy, ww, 1, c);
                }
                // espinhos e brilho
                for (int q = -1; q <= 1; q++) g.fill(x + q * 4, y - hgt - 3 + std::abs(q) * 3, 2, 4, rgba(220, 245, 255, a));
                g.fill(x - 3, y - hgt + 6, 1, hgt - 10 > 0 ? hgt - 10 : 1, rgba(255, 255, 255, a / 2));
                if (g.light) g.sprite(g.light, 0, 0, 64, 64, x - 14, y - hgt - 6, false, Uint8(90 * melt), rgba(150, 220, 255), 0, 28, hgt + 12);
                break;
            }
            case PF_PILLAR: {
                // pilar de pedra sobe rapido, segura e afunda
                float up = t.t < 0.08f ? t.t / 0.08f : t.t > 0.35f ? std::max(0.f, 1.f - (t.t - 0.35f) / 0.2f) : 1.f;
                int hgt = int((18 + 4 * t.p) * up);
                for (int yy = 0; yy < hgt; yy++) {
                    int ww = 9 - (yy > hgt - 4 ? (yy - (hgt - 4)) : 0);
                    Color c = (yy + int(t.p)) % 5 == 0 ? rgba(90, 80, 70) : yy > hgt - 3 ? rgba(170, 160, 145) : rgba(125, 112, 98);
                    g.fill(x - ww / 2, y - yy, ww, 1, c);
                }
                g.fill(x - 4, y - hgt, 2, hgt, rgba(160, 148, 130, 160));
                break;
            }
            case PF_LEON_X: {
                int a = int(250 * (1.f - k)), L = 12;
                for (int q = -L; q <= L; q++) {
                    g.fill(x + q, y - 12 + q, 2, 2, rgba(255, 228, 140, a));
                    g.fill(x + q, y - 12 - q, 2, 2, rgba(255, 250, 230, a));
                }
                break;
            }
            case PF_CRATER: {
                int a = int(200 * (1.f - k));
                int r = int(t.p);
                g.fill(x - r, y - 1, r * 2, 2, rgba(40, 28, 20, a));
                for (int q = 0; q < 6; q++) g.fill(x - r + q * r / 3, y - 2 - (q % 2), 3, 1, rgba(70, 50, 35, a));
                break;
            }
            case PF_POOL: {
                float fade = t.life - t.t < 0.5f ? (t.life - t.t) / 0.5f : std::min(1.f, t.t / 0.15f);
                int a = int(200 * fade);
                for (int yy = -2; yy <= 2; yy++) {
                    int ww = int(24 * std::sqrt(1.f - (yy * yy) / 6.f));
                    g.fill(x - ww, y - 1 + yy, ww * 2, 1, yy < 0 ? rgba(110, 230, 120, a) : rgba(40, 140, 70, a));
                }
                // bolhas
                for (int q = 0; q < 4; q++) {
                    float ph = std::fmod(time * 1.6f + q * 0.27f, 1.f);
                    int bx = x - 16 + q * 10, by = y - 2 - int(ph * 8);
                    g.fill(bx, by, 2, 2, rgba(170, 255, 170, int(a * (1.f - ph))));
                }
                if (g.light) g.sprite(g.light, 0, 0, 64, 64, x - 26, y - 10, false, Uint8(70 * fade), rgba(90, 230, 110), 0, 52, 16);
                break;
            }
            case PF_BOMB: {
                bool on = int(time * (6.f + 18.f * k)) % 2 == 0;
                g.fill(x - 3, y - 2, 6, 3, rgba(110, 80, 50));
                g.fill(x - 1, y - 3, 2, 1, on ? rgba(255, 60, 50) : rgba(120, 30, 25));
                if (on && g.light) g.sprite(g.light, 0, 0, 64, 64, x - 8, y - 10, false, 160, rgba(255, 60, 50), 0, 16, 16);
                break;
            }
            case PF_TURRET_THROW: {
                // caixa da torreta em arco ate o ponto de montagem
                float sx = t.x2 - camX, ex = float(x);
                float px = sx + (ex - sx) * k;
                float py = float(y) - 10.f - std::sin(k * 3.14159f) * 34.f;
                g.fill(int(px) - 4, int(py) - 4, 8, 8, rgba(120, 85, 50));
                g.fill(int(px) - 4, int(py) - 4, 8, 2, rgba(212, 166, 62));
                g.fill(int(px) - 1, int(py) - 6, 2, 3, rgba(140, 145, 160));
                break;
            }
            case PF_TORNADO: {
                float fade = t.life - t.t < 0.3f ? (t.life - t.t) / 0.3f : std::min(1.f, t.t / 0.12f);
                int a = int(220 * fade);
                for (int q = 0; q < 14; q++) {
                    float hh = q / 13.f;
                    int yy = y - int(hh * 52);
                    int rx = int(6 + hh * 16);
                    float ang = time * 18.f + q * 0.9f;
                    int px = x + int(std::cos(ang) * rx);
                    g.fill(px - 2, yy, 5, 2, (q % 3 == 0) ? rgba(255, 255, 255, a) : rgba(255, 190, 225, a));
                    g.fill(x - rx, yy, rx * 2, 1, rgba(255, 200, 230, a / 4));
                }
                break;
            }
            // ---------------- fase C (defesas)
            case PF_CLONE: {
                // clone de gelo: copia azul translucida do Yohann, rachando antes de explodir
                if (t.slot < MAX_HEROES && s.heroes[t.slot].active) {
                    const SnapHero& h = s.heroes[t.slot];
                    SDL_Texture* tex = h.cls < CL_COUNT ? g.heroesV3[h.cls] : nullptr;
                    if (tex) {
                        int cs = g.heroesV3Cell[h.cls];
                        Uint8 a = Uint8(170 + 60 * std::sin(time * 30.f * (0.3f + k)));
                        g.sprite(tex, 0, h.team * cs, cs, cs, x - cs / 2, y - cs, t.p < 0, a, rgba(150, 220, 255));
                    }
                }
                break;
            }
            case PF_BASTION: {
                // escudo cravado no chao a frente do Pedragon
                if (t.slot < MAX_HEROES && s.heroes[t.slot].active) {
                    const SnapHero& h = s.heroes[t.slot];
                    int bx = int(h.x - camX) + h.facing * 9, by = int(h.y - camY);
                    float fade = t.life - t.t < 0.15f ? (t.life - t.t) / 0.15f : 1.f;
                    int a = int(255 * fade);
                    g.fill(bx - 4, by - 22, 8, 22, rgba(229, 188, 87, a));
                    g.fill(bx - 3, by - 21, 6, 20, rgba(60, 90, 200, a));
                    g.fill(bx - 1, by - 16, 2, 2, rgba(255, 240, 200, a));
                    if (g.light) g.sprite(g.light, 0, 0, 64, 64, bx - 12, by - 30, false, Uint8(110 * fade), rgba(255, 220, 140), 0, 24, 36);
                }
                break;
            }
            case PF_WOODWALL: {
                float fade = t.life - t.t < 0.25f ? (t.life - t.t) / 0.25f : std::min(1.f, t.t / 0.08f);
                int a = int(255 * fade);
                for (int q = 0; q < 4; q++) g.fill(x - 5, y - 30 + q * 8, 10, 7, rgba(130, 90, 55, a));
                g.fill(x - 5, y - 30, 10, 2, rgba(140, 145, 160, a));
                g.fill(x - 5, y - 16, 10, 2, rgba(140, 145, 160, a));
                g.fill(x - 1, y - 26, 2, 2, rgba(212, 166, 62, a));
                g.fill(x - 1, y - 10, 2, 2, rgba(212, 166, 62, a));
                break;
            }
            default: break;
        }
    }
    drawProjectiles(g, s, camX, camY, time);
    for (auto& sl : sl_) if (sl.on) drawSlash(g, sl, camX, camY);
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

void PowerFxRenderer::drawProjectiles(Gfx& g, const Snapshot& s, float camX, float camY, float time) {
    for (auto& p : s.projs) {
        if (p.type < PJ_WAVE) continue;
        int x = int(p.x - camX), y = int(p.y - camY);
        if (x < -24 || x > VIEW_W + 24 || y < -24 || y > VIEW_H + 24) continue;
        int dir = p.vx >= 0 ? 1 : -1;
        switch (p.type) {
            case PJ_WAVE: {   // onda sombria: crescente violeta rente ao chao
                if (g.light) g.sprite(g.light, 0, 0, 64, 64, x - 14, y - 16, false, 170, rgba(170, 100, 255), 0, 28, 30);
                for (int yy = -11; yy <= 8; yy++) {
                    int ww = 6 - std::abs(yy + 2) / 3;
                    if (ww <= 0) continue;
                    int ox = dir > 0 ? -std::abs(yy) / 4 : std::abs(yy) / 4;
                    g.fill(x + ox - (dir > 0 ? ww : 0), y + yy, ww, 1, std::abs(yy + 2) < 4 ? rgba(240, 220, 255) : rgba(150, 80, 230));
                }
                for (int k = 1; k <= 3; k++) g.fill(x - dir * (6 + k * 5) - 1, y - 6 + k, 3, 8 - k * 2, rgba(120, 60, 200, 160 - k * 40));
                break;
            }
            case PJ_SHARD: {   // cristal grande girando
                if (g.light) g.sprite(g.light, 0, 0, 64, 64, x - 12, y - 12, false, 190, rgba(140, 220, 255), 0, 24, 24);
                int fr = int(time * 16) % 2;
                g.fill(x - 4, y - 1, 9, 3, rgba(120, 200, 245));
                g.fill(x - 2 + fr, y - 3, 5, 7, rgba(170, 230, 255));
                g.fill(x - 1, y - 2, 2, 2, rgba(255, 255, 255));
                g.fill(x + dir * 5, y, 2, 1, rgba(230, 250, 255));
                break;
            }
            case PJ_DART: {   // agulha verde
                if (g.light) g.sprite(g.light, 0, 0, 64, 64, x - 7, y - 7, false, 150, rgba(110, 240, 140), 0, 14, 14);
                g.fill(x - (dir > 0 ? 6 : 0), y, 7, 1, rgba(90, 200, 120));
                g.fill(x + (dir > 0 ? 1 : -1), y, 1, 1, rgba(230, 255, 235));
                g.fill(x - dir * 6, y - 1, 1, 3, rgba(60, 40, 30));
                break;
            }
            case PJ_BOLTX: {   // virote com carga piscando
                g.fill(x - (dir > 0 ? 7 : 0), y, 8, 1, rgba(200, 180, 140));
                g.fill(x + (dir > 0 ? 0 : -1), y - 1, 2, 3, rgba(140, 145, 160));
                bool on = int(time * 14) % 2 == 0;
                g.fill(x - dir * 3, y - 1, 2, 2, on ? rgba(255, 70, 50) : rgba(120, 40, 30));
                if (on && g.light) g.sprite(g.light, 0, 0, 64, 64, x - 7, y - 7, false, 130, rgba(255, 80, 60), 0, 14, 14);
                break;
            }
            case PJ_WINDBLADE: {   // lamina de vento rosa
                if (g.light) g.sprite(g.light, 0, 0, 64, 64, x - 14, y - 14, false, 160, rgba(255, 170, 210), 0, 28, 28);
                for (int yy = -8; yy <= 8; yy++) {
                    int off = (yy * yy) / 10;
                    g.fill(x - dir * off, y + yy, 2, 1, std::abs(yy) < 4 ? rgba(255, 245, 250) : rgba(255, 150, 200));
                }
                break;
            }
            default: break;
        }
    }
}

void PowerFxRenderer::drawHeroStatus(Gfx& g, const SnapHero& h, float camX, float camY, float time, int top, bool local) {
    if (h.state != uint8_t(HeroState::Alive) || (h.status & SS_HIDDEN)) return;
    int cx = int(h.x - camX), ty = int(h.y - camY) - top - 6;
    // marcas do Elyel (violeta) e cargas de Gelado (azul) sobre a cabeca
    auto pips = [&](int n, Color c, int y) {
        for (int k = 0; k < n; k++) {
            int px = cx - (n - 1) * 3 + k * 6;
            g.fill(px - 1, y, 3, 3, c);
            g.fill(px, y - 1, 1, 5, c);
        }
    };
    int y = ty;
    if (h.marks) { pips(h.marks, rgba(190, 120, 255), y); y -= 6; }
    if (h.chill) { pips(h.chill, rgba(150, 220, 255), y); y -= 6; }
    // cargas de vento da Carolyna e furia do Brunor (so o dono e aliados precisam ler, mas todos veem)
    if (h.cls == CL_CAROLYNA && h.wind) {
        for (int k = 0; k < 3; k++) g.fill(cx - 7 + k * 5, ty + 2, 4, 2, k < h.wind ? rgba(255, 179, 212) : rgba(70, 40, 60, 160));
        if (h.wind >= 3 && g.light) g.sprite(g.light, 0, 0, 64, 64, cx - 10, ty - 6, false, Uint8(120 + 60 * std::sin(time * 12)), rgba(255, 179, 212), 0, 20, 14);
    }
    if (h.cls == CL_BRUNOR) {
        int w = 16, f = int(w * h.fury / 100);
        g.fill(cx - w / 2 - 1, ty + 2, w + 2, 3, rgba(20, 10, 10, 200));
        g.fill(cx - w / 2, ty + 3, f, 1, h.fury >= 100 ? (int(time * 10) % 2 ? rgba(255, 240, 160) : rgba(255, 90, 40)) : rgba(230, 90, 40));
    }
    if (h.status & SS_TAUNT) {   // provocado: espada quebrada vermelha
        g.fill(cx - 3, y - 4, 1, 5, rgba(255, 110, 90));
        g.fill(cx + 1, y - 2, 1, 4, rgba(255, 110, 90));
        g.fill(cx - 4, y, 7, 1, rgba(255, 200, 120));
    }
    if (h.status & SS_ARMOR) {   // armadura: brilho metalico nas bordas
        if (g.light) g.sprite(g.light, 0, 0, 64, 64, cx - 12, int(h.y - camY) - 26, false, 90, rgba(220, 225, 240), 0, 24, 28);
    }
    if ((h.status & SS_CRITNEXT) && int(time * 10) % 2) {
        int gx = cx + h.facing * 8;
        g.fill(gx, int(h.y - camY) - 14, 2, 2, h.cls == CL_BRUNOR ? rgba(255, 200, 80) : rgba(180, 255, 200));
    }
    (void)local;
}


// ---------------------------------------------------------------- arcos de corte (golpes)
namespace {
Color slashMid(int cls) {
    switch (cls) {
        case CL_ELYEL: return rgba(150, 90, 240);
        case CL_YOHANN: return rgba(80, 180, 245);
        case CL_PEDRAGON: return rgba(229, 188, 87);
        case CL_LEONHART: return rgba(255, 190, 70);
        case CL_BRUNOR: return rgba(255, 120, 50);
        case CL_VITHUR: return rgba(70, 210, 130);
        case CL_DANYEL: return rgba(220, 180, 110);
        default: return rgba(240, 106, 166);
    }
}
float slashLife(int style) { return style == 1 ? 0.28f : style == 3 ? 0.3f : 0.2f; }
}  // namespace

void PowerFxRenderer::addSlash(float x, float y, int dir, int style, int cls, float radius) {
    Slash& s = sl_[slNext_];
    slNext_ = (slNext_ + 1) % MAX_S;
    s = Slash();
    s.on = true; s.x = x; s.y = y; s.dir = dir >= 0 ? 1 : -1; s.style = style; s.cls = cls; s.r = radius;
    s.seed = int(x * 7 + y * 13) & 1023;
}

void PowerFxRenderer::drawSlash(Gfx& g, const Slash& s, float camX, float camY) {
    float life = slashLife(s.style);
    float u = s.t / life;
    float fade = u < 0.3f ? 1.f : std::max(0.f, 1.f - (u - 0.3f) / 0.7f);
    Color mid = slashMid(s.cls);
    Color light = rgba((mid.r + 255 * 2) / 3, (mid.g + 255 * 2) / 3, (mid.b + 255 * 2) / 3);
    int cx = int(s.x - camX), cy = int(s.y - camY);
    if (s.style == 2) {
        // estocada: lanca de luz reta, grossa perto do heroi e fina na ponta
        float len = s.r * 2.6f * std::min(1.f, s.t / 0.05f);
        for (int i = 0; i < int(len); i++) {
            float k = float(i) / std::max(1.f, len);
            int th = int((5.f * (1.f - k) + 1.f) * fade + 0.5f);
            int px = cx + s.dir * i;
            if (th <= 0) continue;
            g.fill(px, cy - th, 1, th * 2 + 1, rgba(mid.r, mid.g, mid.b, int(150 * fade)));
            g.fill(px, cy - th / 2, 1, th + 1, rgba(light.r, light.g, light.b, int(220 * fade)));
            if (i % 2 == 0) g.fill(px, cy, 1, 1, rgba(255, 255, 255, int(255 * fade)));
        }
        for (int q = 0; q < 3; q++) {   // linhas de velocidade
            int off = (q - 1) * 7 + ((s.seed + q * 5) % 3);
            int l = int(len * (0.4f + 0.2f * q));
            g.fill(s.dir > 0 ? cx - 6 : cx + 6 - l, cy + off, l, 1, rgba(light.r, light.g, light.b, int(110 * fade)));
        }
        if (g.light) g.sprite(g.light, 0, 0, 64, 64, cx + s.dir * int(len * 0.5f) - int(len * 0.6f), cy - 10, false, Uint8(110 * fade), mid, 0, int(len * 1.2f), 20);
        return;
    }
    // arco: angulos em graus (0 = frente, positivo = para baixo)
    float a0 = -70.f, a1 = 65.f;
    if (s.style == 1) { a0 = -135.f; a1 = 75.f; }
    if (s.style == 3) { a0 = -180.f; a1 = 180.f; }
    float sweep = std::min(1.f, s.t / (s.style == 3 ? 0.09f : 0.055f));
    float aEnd = a0 + (a1 - a0) * sweep;
    float span = a1 - a0;
    float R = s.r;
    float T = R * (s.style == 1 ? 0.5f : 0.42f) * (0.55f + 0.45f * fade);
    if (g.light) {
        int gr = int(R * 1.5f);
        g.sprite(g.light, 0, 0, 64, 64, cx + s.dir * int(R * 0.35f) - gr, cy - gr, false, Uint8(120 * fade), mid, 0, gr * 2, gr * 2);
    }
    for (float ang = a0; ang <= aEnd; ang += 2.2f) {
        float k = (ang - a0) / span;
        float taper = std::sin(3.14159f * k);                       // pontas finas
        float fresh = 1.f - std::min(1.f, (aEnd - ang) / (span * 0.8f));   // a parte recem-cortada e mais grossa
        float th = T * taper * (0.45f + 0.55f * fresh);
        if (th < 0.6f) continue;
        float rad = ang * 3.14159f / 180.f;
        float dx = std::cos(rad) * float(s.dir), dy = std::sin(rad);
        for (float rr = R - th; rr <= R; rr += 1.f) {
            float w = (rr - (R - th)) / std::max(0.01f, th);           // 0 dentro, 1 na borda externa
            Color c;
            int al;
            if (w > 0.78f) { c = rgba(255, 255, 255); al = int(255 * fade); }
            else if (w > 0.45f) { c = light; al = int(235 * fade); }
            else { c = mid; al = int((90 + 120 * w) * fade); }
            g.fill(cx + int(dx * rr), cy + int(dy * rr), 2, 2, rgba(c.r, c.g, c.b, al));
        }
    }
    // faiscas na ponta do arco
    if (sweep < 1.f || u < 0.5f) {
        float rad = aEnd * 3.14159f / 180.f;
        int tx = cx + int(std::cos(rad) * float(s.dir) * R), ty = cy + int(std::sin(rad) * R);
        for (int q = 0; q < 3; q++) {
            int ox = ((s.seed + q * 37 + int(s.t * 400)) % 7) - 3, oy = ((s.seed + q * 53 + int(s.t * 300)) % 7) - 3;
            g.fill(tx + ox, ty + oy, 1, 1, rgba(255, 255, 255, int(220 * fade)));
        }
    }
}
