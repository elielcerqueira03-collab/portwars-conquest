// PortWars: Conquest - desenho do campo de batalha a partir de um retrato (snapshot)
#pragma once
#include <string>
#include <vector>

#include "../game/snapshot.h"
#include "gfx.h"
#include "particles.h"

class Audio;

struct BuildGhost { bool on = false; int type = 0; float x = 0, y = 0; bool valid = false; };

class WorldRenderer {
public:
    void reset(const Map* m);
    void follow(float tx, float ty, int facing, float peek, float dt);
    void lookAt(float x, float y) { camX = x - VIEW_W / 2; camY = y - VIEW_H / 2; clampCam(); }
    void draw(Gfx& g, const Snapshot& s, const Balance& bal, int localSlot, float time, bool parallax);
    void drawOverlay(Gfx& g, const Snapshot& s, int localSlot);   // nomes e numeros (escala de interface)
    void onEvents(const std::vector<GameEvent>& evs, const Snapshot& s, Audio& audio, int localSlot, bool shakeOn);
    void update(float dt);
    SDL_Texture* minimap(Gfx& g);
    void shake(float amount) { shake_ = std::max(shake_, amount); }
    int shakeX() const { return shakeX_; }
    int shakeY() const { return shakeY_; }
    float camX = 0, camY = 0;
    Particles parts;
    BuildGhost ghost;
    std::vector<std::string> messages;   // avisos para o jogador local (chaves de texto)
    std::vector<int> levelUps;
    const Map* map() const { return map_; }

private:
    void clampCam();
    float soundVol(float x, float y) const;
    void drawTiles(Gfx& g);
    void drawDecor(Gfx& g, float time);
    // tileset "sanctuary" e elementos de selva (sanctuary_render.cpp)
    bool sanct() const;
    void prepareSanct();
    void drawSanctBack(Gfx& g, float time);
    void drawSanctTiles(Gfx& g, float time);
    void drawSanctDecor(Gfx& g, float time, bool hanging);
    void drawGadgets(Gfx& g, const Snapshot& s, float time);
    void drawCreatures(Gfx& g, const Snapshot& s, const Balance& bal, float time);
    void drawSanctFront(Gfx& g, const Snapshot& s, float time);
    // estado visual por heroi: deformacao ao pousar/pular, rastro fantasma no dash
    struct Ghost { float x = 0, y = 0, age = 9; int frame = 0; bool flip = false; };
    struct HeroFx { bool wasGround = true; float lastVy = 0, land = 0, ghostT = 0, lastT = 0, deadT = 0; int lastHp = -1; Ghost ghosts[6]; int gi = 0; };
    HeroFx hfx_[MAX_HEROES];
    void impact(float x, float y, int type, float scale, bool crit);
    std::vector<uint8_t> depth_, dark_;
    std::vector<int8_t> decorIdx_;
    std::vector<float> padFx_;
    const Map* map_ = nullptr;
    SDL_Texture* mini_ = nullptr;
    const Map* miniFor_ = nullptr;
    float shake_ = 0;
    int shakeX_ = 0, shakeY_ = 0;
    uint32_t rng_ = 99;
};

int heroFrameFor(const SnapHero& h, const Balance& b, float time);
// quadro na folha heroes32 (deadT = segundos desde a morte, landing = acabou de pousar)
int heroFrame32(const SnapHero& h, const Balance& b, float time, float deadT, bool landing);
