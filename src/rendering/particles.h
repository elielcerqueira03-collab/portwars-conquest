// PortWars: Conquest - particulas e numeros flutuantes (pool fixo, sem alocacao durante o jogo)
#pragma once
#include <cstdint>
#include <string>

#include "gfx.h"

struct Particle { bool on = false; uint8_t fx = 0; bool streak = false; float x, y, vx, vy, life, max, grav; Color tint; };
// animacao de efeito (folha vfx.png): cortes, impactos, explosoes, clarões
struct AnimFx { bool on = false; bool add = false; bool flip = false; int sx = 0, sy = 0, w = 0, h = 0, frames = 1; float fps = 20, t = 0, x = 0, y = 0, angle = 0, scale = 1; Color tint; };
struct FloatText { bool on = false; float x, y, life; char text[12]; Color c; int big; };

class Particles {
public:
    static constexpr int MAX = 320, MAX_TEXT = 24;
    int limit = MAX;   // reduzido na qualidade baixa
    void clear();
    void spawn(int fx, float x, float y, float vx, float vy, float life, float grav = 0, Color tint = Color{});
    void burst(int fx, float x, float y, int n, float speed, float life, float grav, Color tint = Color{});
    void number(float x, float y, const char* t, Color c, int big = 0);
    // faiscas alongadas na direcao do movimento
    void sparks(float x, float y, int n, float speed, float dirX, float spread, float life, Color tint);
    void anim(int sx, int sy, int w, int h, int frames, float fps, float x, float y, bool flip = false, float angle = 0,
              float scale = 1, Color tint = Color{}, bool additive = false);
    void drawAnims(Gfx& g, float camX, float camY);
    void update(float dt);
    void draw(Gfx& g, float camX, float camY);
    void drawText(Gfx& g, float camX, float camY);   // em escala de interface (2x)
private:
    Particle p_[MAX];
    static constexpr int MAX_ANIM = 64;
    AnimFx a_[MAX_ANIM];
    int nextA_ = 0;
    FloatText t_[MAX_TEXT];
    int next_ = 0, nextT_ = 0;
    uint32_t rng_ = 12345;
    float rnd() { rng_ = rng_ * 1664525u + 1013904223u; return float((rng_ >> 8) & 0xFFFF) / 65535.f; }
};
