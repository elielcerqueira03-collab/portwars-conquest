#pragma once
#include <cstdint>

#include "../game/snapshot.h"
#include "fx_assets.h"
#include "particles.h"

enum FxDecalKind : uint8_t { FXD_RING, FXD_BEAM, FXD_SOUL, FXD_LINE, FXD_GLOW, FXD_STAR };

struct FxDecal {
    bool on = false;
    uint8_t kind = 0;
    float x = 0, y = 0, t = 0, life = 0, p0 = 0, p1 = 0, p2 = 0;
    Color c;
    Uint8 alpha = 255;
    bool ground = false;
};

class WorldFx {
public:
    FxAssets assets;
    bool reduceFlashes = false;   // acessibilidade: sem clarao branco de tela cheia
    void ensure(Gfx& g) { assets.ensure(g); }
    void reset();
    void update(float dt);
    void onEvent(const GameEvent& e, const Snapshot& s, Particles& parts, int localSlot, float vol);
    void ring(float x, float y, float r0, float r1, float life, Color c, Uint8 alpha = 230, bool ground = false);
    void beam(float x, float y, float w, float h, float life, Color c, Uint8 alpha = 220);
    void soul(float x, float y, Color c, float life = 0.9f);
    void line(float x, float y, float dx, float dy, float len, float life, Color c, Uint8 alpha = 180);
    void glow(float x, float y, float r0, float r1, float life, Color c, Uint8 alpha = 140);
    void star(float x, float y, float size, float life, Color c);
    void ambient(Gfx& g, int theme, float time, float camX, float camY, int depth);
    void fog(Gfx& g, int theme, float time, float camX, float camY);
    void capture(Gfx& g, const SnapFlag& fl, float time, float camX, float camY);
    void draw(Gfx& g, float camX, float camY);
    void grade(Gfx& g);
    void localFlash(float t) { if (t > flash_) flash_ = t; }
    float flash() const { return flash_; }

private:
    static constexpr int MAX_DECAL = 80;
    FxDecal d_[MAX_DECAL];
    int next_ = 0;
    float flash_ = 0;
    void emit(uint8_t kind, float x, float y, float life, float p0, float p1, Color c, Uint8 alpha, bool ground);
    void drawDecal(Gfx& g, const FxDecal& v, float camX, float camY);
    void ambience(Gfx& g, int theme, int depth, int idx, float time, float camX, float camY, float seed);
};
