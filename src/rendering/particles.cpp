#include <algorithm>
#include <cstdlib>
#include <cstdio>
#include "particles.h"

#include <cmath>
#include <cstring>

void Particles::clear() {
    for (auto& p : p_) p.on = false;
    for (auto& t : t_) t.on = false;
    for (auto& a : a_) a.on = false;
}

void Particles::sparks(float x, float y, int n, float speed, float dirX, float spread, float life, Color tint) {
    for (int i = 0; i < n; i++) {
        float base = dirX > 0 ? 0.f : dirX < 0 ? 3.1416f : rnd() * 6.2832f;
        float a = base + (rnd() - 0.5f) * spread;
        float s = speed * (0.5f + rnd() * 0.7f);
        spawn(FX_SPARK, x, y, std::cos(a) * s, std::sin(a) * s - speed * 0.15f, life * (0.6f + rnd() * 0.5f), 260.f, tint);
        int idx = (next_ + limit - 1) % limit;
        p_[idx].streak = true;
    }
}

void Particles::anim(int sx, int sy, int w, int h, int frames, float fps, float x, float y, bool flip, float angle, float scale,
                     Color tint, bool additive) {
    AnimFx& a = a_[nextA_];
    nextA_ = (nextA_ + 1) % MAX_ANIM;
    a.on = true; a.sx = sx; a.sy = sy; a.w = w; a.h = h; a.frames = frames; a.fps = fps; a.t = 0;
    a.x = x; a.y = y; a.flip = flip; a.angle = angle; a.scale = scale; a.tint = tint; a.add = additive;
}

void Particles::drawAnims(Gfx& g, float cx, float cy) {
    if (!g.vfx) return;
    for (auto& a : a_) {
        if (!a.on) continue;
        int f = int(a.t * a.fps);
        if (f >= a.frames) { a.on = false; continue; }
        int dw = int(a.w * a.scale), dh = int(a.h * a.scale);
        int x = int(a.x - cx) - dw / 2, y = int(a.y - cy) - dh / 2;
        if (x < -dw || y < -dh || x > VIEW_W || y > VIEW_H) continue;
        g.sprite(a.add && g.vfxAdd ? g.vfxAdd : g.vfx, a.sx + f * a.w, a.sy, a.w, a.h, x, y, a.flip, 255, a.tint, a.angle, dw, dh);
    }
}

void Particles::spawn(int fx, float x, float y, float vx, float vy, float life, float grav, Color tint) {
    for (int k = 0; k < limit; k++) {
        Particle& p = p_[next_];
        next_ = (next_ + 1) % limit;
        if (p.on && k < limit - 1) continue;
        p.on = true; p.streak = false; p.fx = uint8_t(fx); p.x = x; p.y = y; p.vx = vx; p.vy = vy; p.life = p.max = life; p.grav = grav; p.tint = tint;
        return;
    }
}

void Particles::burst(int fx, float x, float y, int n, float speed, float life, float grav, Color tint) {
    for (int i = 0; i < n; i++) {
        float a = rnd() * 6.2832f, s = speed * (0.4f + rnd() * 0.6f);
        spawn(fx, x, y, std::cos(a) * s, std::sin(a) * s - speed * 0.3f, life * (0.6f + rnd() * 0.4f), grav, tint);
    }
}

void Particles::number(float x, float y, const char* t, Color c, int big) {
    // golpes seguidos no mesmo alvo viram um numero so, somado
    char* end = nullptr;
    long add = std::strtol(t, &end, 10);
    if (end != t && (*end == 0 || *end == '!'))
        for (auto& o : t_) {
            if (!o.on || o.life < 0.35f || std::fabs(o.x - x) > 16 || std::fabs(o.y - y) > 20) continue;
            if (o.c.r != c.r || o.c.g != c.g) continue;
            char* e2 = nullptr;
            long old = std::strtol(o.text, &e2, 10);
            if (e2 == o.text || (*e2 != 0 && *e2 != '!')) continue;
            std::snprintf(o.text, sizeof o.text, "%ld%s", old + add, (*e2 == '!' || *end == '!') ? "!" : "");
            o.life = 0.8f; o.big = std::max(o.big, big);
            return;
        }
    FloatText& f = t_[nextT_];
    nextT_ = (nextT_ + 1) % MAX_TEXT;
    // empilha acima de numeros recentes no mesmo lugar (nao encavalam)
    float ny = y;
    for (int pass = 0; pass < 4; pass++) {
        bool moved = false;
        for (auto& o : t_)
            if (o.on && &o != &f && o.life > 0.45f && std::fabs(o.x - x) < 14 && std::fabs(o.y - ny) < 7) { ny = o.y - 8; moved = true; }
        if (!moved) break;
    }
    f.on = true; f.x = x + (rnd() - 0.5f) * 6; f.y = ny; f.life = 0.8f; f.c = c; f.big = big;
    std::strncpy(f.text, t, sizeof f.text - 1);
    f.text[sizeof f.text - 1] = 0;
}

void Particles::update(float dt) {
    for (auto& p : p_) {
        if (!p.on) continue;
        p.life -= dt;
        if (p.life <= 0) { p.on = false; continue; }
        p.vy += p.grav * dt;
        p.x += p.vx * dt; p.y += p.vy * dt;
        p.vx *= 1.f - 1.5f * dt;
    }
    for (auto& a : a_) if (a.on) a.t += dt;
    for (auto& t : t_) {
        if (!t.on) continue;
        t.life -= dt;
        t.y -= 28 * dt;
        if (t.life <= 0) t.on = false;
    }
}

void Particles::draw(Gfx& g, float cx, float cy) {
    for (auto& p : p_) {
        if (!p.on) continue;
        int x = int(p.x - cx) - 4, y = int(p.y - cy) - 4;
        if (x < -8 || y < -8 || x > VIEW_W || y > VIEW_H) continue;
        Uint8 a = Uint8(255 * std::fmin(1.f, p.life / p.max * 1.6f));
        if (p.streak) {
            // faisca: risco fino alongado pela velocidade
            float sp = std::sqrt(p.vx * p.vx + p.vy * p.vy);
            int len = std::max(3, std::min(12, int(sp * 0.03f)));
            double ang = std::atan2(p.vy, p.vx) * 57.2958;
            g.sprite(g.fx, p.fx * 8, 3, 8, 2, int(p.x - cx) - len / 2, int(p.y - cy) - 1, false, a, p.tint, ang, len, 1);
            continue;
        }
        g.sprite(g.fx, p.fx * 8, 0, 8, 8, x, y, false, a, p.tint);
    }
}

void Particles::drawText(Gfx& g, float cx, float cy) {
    for (auto& t : t_) {
        if (!t.on) continue;
        Color c = t.c;
        c.a = Uint8(255 * std::fmin(1.f, t.life * 2.5f));
        g.text(int((t.x - cx) * WORLD_TO_UI), int((t.y - cy) * WORLD_TO_UI), t.text, t.big ? 2 : 1, c, Align::Center);
    }
}
