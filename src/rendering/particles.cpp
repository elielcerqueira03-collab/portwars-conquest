#include "particles.h"

#include <cmath>
#include <cstring>

void Particles::clear() {
    for (auto& p : p_) p.on = false;
    for (auto& t : t_) t.on = false;
}

void Particles::spawn(int fx, float x, float y, float vx, float vy, float life, float grav, Color tint) {
    for (int k = 0; k < limit; k++) {
        Particle& p = p_[next_];
        next_ = (next_ + 1) % limit;
        if (p.on && k < limit - 1) continue;
        p.on = true; p.fx = uint8_t(fx); p.x = x; p.y = y; p.vx = vx; p.vy = vy; p.life = p.max = life; p.grav = grav; p.tint = tint;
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
    FloatText& f = t_[nextT_];
    nextT_ = (nextT_ + 1) % MAX_TEXT;
    f.on = true; f.x = x + (rnd() - 0.5f) * 6; f.y = y; f.life = 0.8f; f.c = c; f.big = big;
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
        g.sprite(g.fx, p.fx * 8, 0, 8, 8, x, y, false, a, p.tint);
    }
}

void Particles::drawText(Gfx& g, float cx, float cy) {
    for (auto& t : t_) {
        if (!t.on) continue;
        Color c = t.c;
        c.a = Uint8(255 * std::fmin(1.f, t.life * 2.5f));
        g.text(int((t.x - cx) * 2), int((t.y - cy) * 2), t.text, t.big ? 2 : 1, c, Align::Center);
    }
}
