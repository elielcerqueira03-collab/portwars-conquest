// PortWars: Conquest - particulas e numeros flutuantes (pool fixo, sem alocacao durante o jogo)
#pragma once
#include <cstdint>
#include <string>

#include "gfx.h"

struct Particle { bool on = false; uint8_t fx = 0; float x, y, vx, vy, life, max, grav; Color tint; };
struct FloatText { bool on = false; float x, y, life; char text[12]; Color c; int big; };

class Particles {
public:
    static constexpr int MAX = 320, MAX_TEXT = 24;
    int limit = MAX;   // reduzido na qualidade baixa
    void clear();
    void spawn(int fx, float x, float y, float vx, float vy, float life, float grav = 0, Color tint = Color{});
    void burst(int fx, float x, float y, int n, float speed, float life, float grav, Color tint = Color{});
    void number(float x, float y, const char* t, Color c, int big = 0);
    void update(float dt);
    void draw(Gfx& g, float camX, float camY);
    void drawText(Gfx& g, float camX, float camY);   // em escala de interface (2x)
private:
    Particle p_[MAX];
    FloatText t_[MAX_TEXT];
    int next_ = 0, nextT_ = 0;
    uint32_t rng_ = 12345;
    float rnd() { rng_ = rng_ * 1664525u + 1013904223u; return float((rng_ >> 8) & 0xFFFF) / 65535.f; }
};
