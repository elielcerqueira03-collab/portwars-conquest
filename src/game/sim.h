// PortWars: Conquest - simulacao autoritativa (30 Hz, sem dependencia de video/rede)
#pragma once
#include <string>
#include <vector>

#include "world.h"

struct Blocker { Rect r; uint8_t team; };

struct BotBrain {
    int goalKind = 0;        // 0 nada,1 bandeira,2 defender,3 atacar castelo,4 recuar,5 caçar heroi,6 construir,7 reparar,8 boss,9 monstro
    int goalIdx = -1;
    float goalX = 0, goalY = 0;
    float think = 0, react = 0, abilityTimer = 0, stuck = 0, lastX = 0, jumpHold = 0;
    int targetHero = -1, targetUnit = -1, targetStruct = -1;
    bool wantDefend = false;
    float shopCheck = 0, buildCheck = 0, blockHold = 0, airX = -1, classCheck = 0;
    int8_t blockFace = 1;
    uint16_t lastButtons = 0;
    uint32_t seq = 0;
    // arena (bot_arena.cpp)
    int aTarget = -1;
    float aRetarget = 0, aDisengage = 0, aDance = 0;
    int8_t aStrafe = 1;
    int aThreatKey = -1;   // golpe inimigo ja percebido (reage uma vez por golpe)
    float aLevelT = 0;     // tempo separado do alvo em andares diferentes
};

class Sim {
public:
    World w;
    bool init(const MatchSettings& s, const Map* map, const Balance* bal, uint32_t seed, std::string& err);
    void setInput(int slot, const InputCmd& in);
    void action(int slot, const ActionCmd& a);
    void step();
    void setBot(int slot, bool bot);
    bool ended() const { return w.state == MatchState::Ended; }
    BotBrain brains[MAX_HEROES];
private:
    std::vector<ActionCmd> pending_[MAX_HEROES];
};

// ---------------------------------------------------------------- funcoes internas
namespace simx {
// fisica
void collectBlockers(const World& w, std::vector<Blocker>& out);
void moveBody(Body& b, const Map& m, const std::vector<Blocker>& blockers, int team, float dt, bool allowStep);
void nudgeBody(Body& b, const Map& m, float dx);   // empurrao lateral que respeita paredes (separacao de corpos)
void separateBodies(World& w);                      // tropas e herois nao se atravessam nem se empilham
void heroMove(Hero& h, const ClassDef& cd, const Balance& bal, const Map& m, const std::vector<Blocker>& blockers,
              float dt, float extraMoveMult, bool* jumped);
float heroSpeedMult(const Hero& h, const ClassDef& cd);

// navegacao: produz intencao de movimento para alcancar (gx, gy)
struct NavIntent { int mx = 0; bool jump = false; bool down = false; bool up = false; bool arrived = false; bool unreachable = false; float landX = -1; };
NavIntent navToward(const Map& m, const Body& b, float gx, float gy);

// combate
struct DmgInfo {
    float amount = 0;
    uint8_t team = NO_TEAM;
    int srcHero = -1;
    float srcX = 0;
    float knockX = 0, knockY = 0, stun = 0, freeze = 0;
    float structMult = 1, unitMult = 1;
    bool canCrit = false;
    bool projectile = false;
    bool fromUnit = false;
    uint8_t fx = 0;          // ImpactFx (efeito visual do acerto)
    float hitstop = 0;       // parada de impacto aplicada na vitima (0 = automatica)
};
bool damageHero(World& w, int slot, DmgInfo d);
void killHero(World& w, int slot, int killer);
int respawnOptions(const World& w, int team, Vec2* out, int maxOut);
bool damageUnit(World& w, int idx, DmgInfo d);
bool damageStruct(World& w, int idx, DmgInfo d);
void healHero(World& w, int slot, float amount, int srcHero);
void healUnit(World& w, int idx, float amount, int srcHero);
void healStruct(World& w, int idx, float amount, int srcHero);
int spawnProjectile(World& w, int type, int team, int ownerHero, Vec2 pos, Vec2 vel, float damage);
void updateHeroActions(World& w, Hero& h);
void updateProjectiles(World& w);
void grantXp(World& w, Hero& h, float xp);
float heroAttack(const World& w, const Hero& h);
float heroDefense(const World& w, const Hero& h);
float heroCooldownMult(const World& w, const Hero& h);
float heroMaxHp(const World& w, const Hero& h);
void areaDamage(World& w, float x, float y, float radius, DmgInfo d, bool hitStructs);

// loja
ItemMods itemMods(const Balance& b, const uint8_t* items);
int itemSlotOfLine(const uint8_t* items, int line);
int itemPrice(const Balance& b, const uint8_t* items, int item);
bool itemUseful(GameMode mode, int item);
int itemCheck(const Balance& b, GameMode mode, const uint8_t* items, float gold, bool inShop, int item);
bool inShop(const World& w, const Hero& h);
bool buyItem(World& w, int slot, int item);
bool sellItem(World& w, int slot, int idx);
int nextItem(const Balance& b, GameMode mode, int cls, const uint8_t* items);   // proxima compra recomendada (-1 = nada)
void addGold(World& w, Hero& h, float g);

// tropas
int spawnUnit(World& w, int type, int team, int owner, Vec2 pos);
void updateUnits(World& w);

// estruturas
void setupCastles(World& w);
int spawnStruct(World& w, int type, int team, Vec2 pos, bool built, int spot, int castle);
bool buildAt(World& w, int slot, int type, int* failReason);
int nearestSpot(const World& w, float x, float y, float maxDist);
bool spotUsable(const World& w, int spot, int team);
int spotStructure(const World& w, int spot);
void updateStructures(World& w);
void repairNearby(World& w, Hero& h, float dt);

// boss neutro (Colosso de Basalto)
float bossSpawnTime(const World& w);   // -1 = sem boss nesta partida
void setupBoss(World& w);
void updateBoss(World& w);
bool damageBoss(World& w, DmgInfo d);
void bossDie(World& w, int team, int srcHero);

// selva e engenhocas do mapa (monstros, portais, geiseres, alcapoes)
void setupJungle(World& w);
void updateJungle(World& w);
bool damageCreature(World& w, int idx, DmgInfo d);
bool tryPortal(World& w, Body& b, bool unit);
void hitLevers(World& w, const Rect& box);
Vec2 laneGoal(const World& w, const Unit& u, float dir);

// bots
void botUpdate(World& w, int slot, BotBrain* brains, InputCmd& out, std::vector<ActionCmd>& actions);
void botArena(World& w, int slot, BotBrain* brains, InputCmd& out);   // IA de luta da Arena PvP

// utilitarios
bool canCapture(const World& w, int flag, int team);   // bandeira neutra na frente de avanco da equipe
bool canRetake(const World& w, int flag, int team);    // bandeira inimiga retomavel apos o comeback
float siegeStart(const World& w);
bool dominant(const World& w, int team);               // maioria das bandeiras (5 min+) ou portao inimigo derrubado
bool gatesDown(const World& w, int team);              // castelo sem nenhum portao de pe
bool pressure(const World& w, int team);               // dominio ou fase final: ondas de elite e portoes frageis
int castleOfTeam(const World& w, int team);
bool inOwnCastle(const World& w, int team, float x);
Vec2 respawnPoint(const World& w, const Hero& h);
int enemyTargetTeam(const World& w, int team, float x);
}  // namespace simx

enum BuildFail { BF_OK, BF_NO_SPOT, BF_OCCUPIED, BF_TERRITORY, BF_SUPPLIES, BF_CASTLE_ONLY, BF_DEAD };
