// PortWars: Conquest - efeitos das ultimates e dos poderes v2 (cena escura, faixa, orbes, retículas, feixes)
#pragma once
#include "../game/snapshot.h"
#include "fx_effects.h"
#include "gfx.h"
#include "particles.h"

class Audio;

class PowerFxRenderer {
public:
    void reset();
    void update(float dt);
    // devolve tremor sugerido (0 = nenhum)
    float onEvent(const GameEvent& e, const Snapshot& s, WorldFx& fx, Particles& parts, Audio& au, int localSlot, float vol);
    void drawUnder(Gfx& g, float camX, float camY);                               // tela escura (antes dos herois)
    void drawHeroAura(Gfx& g, const SnapHero& h, float camX, float camY, float time);   // brilho da ultimate/estados atras do heroi
    void drawOver(Gfx& g, const Snapshot& s, float camX, float camY, float time); // esferas, retículas, feixes, leao
    void drawUi(Gfx& g, const Snapshot& s);                                       // faixa da ultimate (640x480)
    void drawProjectiles(Gfx& g, const Snapshot& s, float camX, float camY, float time);   // projeteis dos poderes v2
    void drawHeroStatus(Gfx& g, const SnapHero& h, float camX, float camY, float time, int top, bool local);   // marcas, cargas, furia
    // arco de corte desenhado na hora (golpes corpo a corpo): style 0 leve, 1 pesado, 2 estocada, 3 giro
    void addSlash(float x, float y, int dir, int style, int cls, float radius);
    bool reduceFlashes = false;
    bool casting(int slot) const { return cine_.t >= 0 && cine_.slot == slot; }

private:
    struct Cine { float t = -1; int slot = 0, cls = 0, team = 0; };
    Cine cine_;
    struct Timed { bool on = false; uint8_t code = 0; float x = 0, y = 0, x2 = 0, t = 0, life = 0, p = 0; int cls = 0, slot = 0; };
    static constexpr int MAX_T = 32;
    Timed t_[MAX_T];
    Timed& add(uint8_t code, float x, float y, float life);
    struct Slash { bool on = false; float x = 0, y = 0, r = 20, t = 0; int dir = 1, style = 0, cls = 0, seed = 0; };
    static constexpr int MAX_S = 16;
    Slash sl_[MAX_S];
    int slNext_ = 0;
    void drawSlash(Gfx& g, const Slash& s, float camX, float camY);
};
