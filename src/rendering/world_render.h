// PortWars: Conquest - desenho do campo de batalha a partir de um retrato (snapshot)
#pragma once
#include <string>
#include <vector>

#include "../game/snapshot.h"
#include "fx_effects.h"
#include "gfx.h"
#include "particles.h"
#include "powers_fx.h"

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
    void shake(float amount, float dx = 0.f, float dy = 0.f);
    int shakeX() const { return shakeX_; }
    int shakeY() const { return shakeY_; }
    float camX = 0, camY = 0;
    Particles parts;
    WorldFx fx;
    PowerFxRenderer pfx;   // ultimates e poderes v2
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
    void ensureSanctDark(Gfx& g);
    void drawSanctBack(Gfx& g, float time);
    void drawSanctTiles(Gfx& g, float time);
    void drawSanctDecor(Gfx& g, float time, bool hanging);
    void drawGadgets(Gfx& g, const Snapshot& s, float time);
    void drawCreatures(Gfx& g, const Snapshot& s, const Balance& bal, float time);
    void drawSanctFront(Gfx& g, const Snapshot& s, float time);
    // estado visual por heroi: deformacao, inclinacao, rastro, poeira de passo e blessings
    struct Ghost { float x = 0, y = 0, age = 9; int frame = 0; bool flip = false; float angle = 0; };
    struct HeroFx {
        bool wasGround = true, init = false;
        float lastVy = 0, land = 0, ghostT = 0, lastT = 0, deadT = 0;
        float lastX = 0, lastVx = 0, runDist = 0, lean = 0, squash = 0, turnT = 0, takeoffT = 0, wallT = 0, buffT = 0, lineT = 0;
        int8_t lastFacing = 1;
        int lastHp = -1, lastGold = -1;
        float aliveT = 9.f, skidDir = 0, dashBurst = 0;
        float flipT = 9.f, flipDir = 1.f;   // cambalhota do pulo (tempo desde o inicio; 9 = sem giro)
        float hurtT = 9.f, hurtDir = 0.f;  // reacao ao golpe (tempo desde o dano; lado do empurrao)
        float dieDir = 1.f, dieOx = 0.f;    // corpo voando na morte (lado e deslocamento final)
        float petX[4] = {0, 0, 0, 0}, petY[4] = {0, 0, 0, 0};   // pets de bencao seguindo o heroi
        bool petOn[4] = {false, false, false, false};   // tempo desde que renasceu; sentido da derrapagem (velocidade)
        Ghost ghosts[6]; int gi = 0;
        int lastFrame = 0, lastW = 0, lastH = 0;
        float lastDX = 0, lastDY = 0;
        bool lastFlip = false, lastDrawn = false;
    };
    HeroFx hfx_[MAX_HEROES];
    uint8_t whiteHero_[MAX_HEROES] = {}, whiteUnit_[MAX_UNITS] = {}, whiteStruct_[MAX_STRUCTS] = {}, whiteCreature_[MAX_CREATURES] = {};
    void impact(float x, float y, int type, float scale, bool crit);
    void drawNina(Gfx& g);
    float ninaT_ = -1.f;   // evento da Nina: tempo desde que apareceu (-1 = fora de cena)
    std::vector<uint8_t> depth_, dark_;
    SDL_Texture* darkTex_ = nullptr;
    const Map* darkFor_ = nullptr;
    std::vector<int8_t> decorIdx_;
    std::vector<float> padFx_;
    const Map* map_ = nullptr;
    SDL_Texture* mini_ = nullptr;
    const Map* miniFor_ = nullptr;
    float shake_ = 0, shakeDirX_ = 0, shakeDirY_ = 0;
    int shakeX_ = 0, shakeY_ = 0;
    uint32_t rng_ = 99;
    float camSlowT_ = 0;
    float voiceCd_[MAX_HEROES] = {0, 0, 0, 0};   // intervalo entre falas de esforco/dor de cada heroi
};

int heroFrameFor(const SnapHero& h, const Balance& b, float time);
// quadro na folha heroes32 (deadT = segundos desde a morte, landing = acabou de pousar)
int heroFrame32(const SnapHero& h, const Balance& b, float time, float deadT, bool landing, bool v2 = false);
