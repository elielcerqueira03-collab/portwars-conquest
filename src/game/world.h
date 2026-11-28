// PortWars: Conquest - estado completo de uma partida (autoritativo no host)
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "../core/math.h"
#include "balance.h"
#include "map.h"

constexpr int MAX_HEROES = 4;
constexpr int MAX_TEAMS = 4;
constexpr int MAX_UNITS = 48;
constexpr int MAX_STRUCTS = 72;
constexpr int MAX_PROJ = 96;
constexpr int MAX_FLAGS = 8;
constexpr uint8_t NO_TEAM = 255;
constexpr float SIM_HZ = 30.f;
constexpr float SIM_DT = 1.f / SIM_HZ;

enum class GameMode : uint8_t { CastleWar, Duel, FourKingdoms, Coop, Training };
enum class Difficulty : uint8_t { Easy, Normal, Hard };
const char* modeKey(GameMode m);       // chave de texto
const char* modeMapTag(GameMode m);    // etiqueta usada em map.modes

enum Btn : uint16_t {
    BTN_JUMP = 1, BTN_ATTACK = 2, BTN_SKILL1 = 4, BTN_SKILL2 = 8, BTN_SPECIAL = 16, BTN_DEFEND = 32, BTN_INTERACT = 64
};

struct InputCmd {
    uint32_t seq = 0;
    int8_t mx = 0, my = 0;   // -1..1 (direcional)
    uint16_t buttons = 0;
};

enum class ActionType : uint8_t { None, Recruit, Build, Command, ChangeClass, SpawnPoint };
enum class TroopOrder : uint8_t { Attack, Defend, Follow, Regroup };
struct ActionCmd { ActionType type = ActionType::None; uint8_t arg = 0; uint8_t arg2 = 0; };

struct Body {
    Vec2 pos;          // pes (centro inferior)
    Vec2 vel;
    float w = 10, h = 18;
    bool onGround = false;
    float coyote = 0, jumpBuffer = 0;
    float dropTimer = 0;   // atravessando plataforma
    bool jumpHeld = false;
    Rect rect() const { return Rect(pos.x - w * 0.5f, pos.y - h, w, h); }
};

struct HeroStats {
    uint16_t kills = 0, deaths = 0, assists = 0, captures = 0, builds = 0, destroys = 0, unitKills = 0;
    uint32_t damage = 0, healing = 0;
    int score() const { return kills * 100 + assists * 50 + captures * 60 + builds * 30 + destroys * 50 + unitKills * 10 + int(damage / 20) + int(healing / 10); }
};

enum class HeroState : uint8_t { Alive, Dead, Eliminated };

struct Hero {
    bool active = false;
    bool bot = false;
    uint8_t slot = 0, team = 0, cls = CL_WARRIOR;
    char name[16] = {0};
    uint8_t cosmetic = 0;
    Body body;
    int8_t facing = 1;
    float hp = 100, maxHp = 100;
    HeroState state = HeroState::Alive;
    float respawn = 0, invuln = 0, stun = 0, stunImmune = 0, freeze = 0, barrier = 0, barrierMult = 0;
    float siegeBoost = 0;
    bool blocking = false;
    float cd[AB_COUNT] = {0, 0, 0, 0, 0};
    int act = -1;                 // habilidade em execucao
    float actTime = 0;
    bool actFired = false;
    int comboStep = 0;
    float comboWindow = 0;
    bool comboQueued = false;
    uint16_t hitIds[24];
    int hitCount = 0;
    float spinTick = 0;
    int level = 1;
    float xp = 0;
    float gold = 0;
    HeroStats stats;
    float dmgFrom[MAX_HEROES] = {0, 0, 0, 0};  // tempo desde o ultimo dano de cada heroi (assistencias)
    InputCmd input, prevInput;
    uint32_t lastSeq = 0;
    uint8_t pendingClass = 255;
    uint8_t spawnChoice = 0;
    TroopOrder order = TroopOrder::Attack;
    float interactHeld = 0;
    float regenDelay = 0;
    bool connected = true;
};

struct Unit {
    bool active = false;
    uint16_t id = 0;
    uint8_t type = UT_SOLDIER, team = 0;
    int8_t owner = -1;            // slot do heroi que recrutou (-1 = onda do castelo)
    Body body;
    int8_t facing = 1;
    float hp = 70, maxHp = 70;
    TroopOrder order = TroopOrder::Attack;
    float atkCd = 0, windup = 0, stun = 0, freeze = 0, think = 0, boost = 0, stuck = 0;
    float lastX = 0;
    int targetKind = 0;           // 0 nenhum, 1 heroi, 2 unidade, 3 estrutura
    int targetIdx = -1;
    bool retreating = false;
    float goalX = 0, goalY = 0;
    float airX = -1;
    uint8_t anim = 0;             // 0 parado,1 andando,2 atacando
    float animTime = 0;
    float dmgFrom[MAX_HEROES] = {0, 0, 0, 0};
};

struct Structure {
    bool active = false;
    uint16_t id = 0;
    uint8_t type = ST_BARRICADE, team = 0;
    Vec2 pos;                     // pes
    float w = 16, h = 16;
    float hp = 1, maxHp = 1;
    float progress = 1;           // 0..1 construcao
    bool built = true;
    int spot = -1;
    int castle = -1;
    float cd = 0, life = 0, boost = 0, hurtFlash = 0;
    int8_t builder = -1;
    Rect rect() const { return Rect(pos.x - w * 0.5f, pos.y - h, w, h); }
};

struct Projectile {
    bool active = false;
    uint16_t id = 0;
    uint8_t type = PJ_ARROW, team = 0;
    int8_t ownerHero = -1;
    Vec2 pos, vel;
    float damage = 10, life = 2, gravity = 0, radius = 0, knock = 80, stun = 0.1f, freeze = 0;
    float structMult = 1, unitMult = 1;
    bool pierce = false;
    bool fromUnit = false;
    uint16_t hitIds[8];
    int hitCount = 0;
};

struct Flag {
    Vec2 pos;
    uint8_t owner = NO_TEAM;
    uint8_t capTeam = NO_TEAM;
    float progress = 0;   // 0..1 (controle do capTeam/owner)
    bool contested = false;
};

struct TeamState {
    bool active = false;
    bool eliminated = false;
    bool ai = false;
    float supplies = 0;
    int flags = 0;
    int castle = -1;
    int coreStruct = -1;
    float waveTimer = 0;
    float coreAlarm = 0;
    bool dominanceAnnounced = false;
};

enum EventType : uint8_t {
    EV_HIT, EV_BLOCK, EV_CRIT, EV_HERO_DIE, EV_UNIT_DIE, EV_STRUCT_DIE, EV_CAPTURE, EV_NEUTRAL, EV_BUILD_DONE,
    EV_FIRE, EV_EXPLODE, EV_HEAL, EV_LEVELUP, EV_RESPAWN, EV_SWING, EV_JUMP, EV_RECRUIT, EV_BUILD_START,
    EV_FREEZE, EV_CORE_ALARM, EV_DODGE, EV_BARRIER, EV_MATCH_END, EV_KILLFEED,
    EV_PLAYER_LEFT, EV_PLAYER_BACK, EV_DOMINATION, EV_FINAL_PHASE
};

constexpr float FINAL_PHASE_TIME = 720.f;   // 12 min: fase final com cerco automatico

// Regra das bandeiras (estilo torres do LoL): uma bandeira capturada nunca muda de dono, e a
// equipe so captura a bandeira neutra que esta na sua frente de avanco (todas as bandeiras
// entre o seu castelo e ela, do mesmo lado, ja sao suas).
bool flagCapturable(int flag, int team, const uint8_t* owners, const float* xs, const float* ys, int numFlags, float castleX);
struct GameEvent { uint8_t type = 0, a = 0, b = 0, c = 0; int16_t x = 0, y = 0; uint16_t v = 0; };

enum class MatchState : uint8_t { Playing, SuddenDeath, Ended };

struct SlotConfig {
    bool used = false;
    bool bot = false;
    uint8_t team = 0, cls = CL_WARRIOR;
    std::string name;
    uint8_t cosmetic = 0;
};

struct MatchSettings {
    GameMode mode = GameMode::CastleWar;
    Difficulty difficulty = Difficulty::Normal;
    std::string mapId = "vale";
    int timeLimitMin = 15;        // 0 = sem limite
    SlotConfig slots[MAX_HEROES];
    int unitCapOverride = 0;
    bool freeWaves = true;
};

struct World {
    const Map* map = nullptr;
    const Balance* bal = nullptr;
    MatchSettings settings;
    uint32_t tick = 0;
    float time = 0, timeLeft = 0;
    MatchState state = MatchState::Playing;
    uint8_t winner = NO_TEAM;
    float suddenLeft = 0;
    int numTeams = 2;
    Hero heroes[MAX_HEROES];
    Unit units[MAX_UNITS];
    Structure structs[MAX_STRUCTS];
    Projectile projs[MAX_PROJ];
    Flag flags[MAX_FLAGS];
    int numFlags = 0;
    TeamState teams[MAX_TEAMS];
    std::vector<GameEvent> events;   // eventos deste tick (efeitos/sons)
    std::vector<GameEvent> feed;     // eventos importantes (enviados de forma confiavel)
    Rng rng;
    uint16_t nextId = 1;
    int unitCap = 12;

    uint16_t newId() { uint16_t v = nextId++; if (nextId == 0) nextId = 1; return v; }
    void emit(uint8_t type, float x, float y, uint8_t a = 0, uint8_t b = 0, uint16_t v = 0, uint8_t c = 0) {
        if (events.size() < 256) {
            GameEvent e; e.type = type; e.a = a; e.b = b; e.c = c; e.x = int16_t(x); e.y = int16_t(y); e.v = v;
            events.push_back(e);
        }
    }
    int teamUnits(int team) const {
        int c = 0;
        for (auto& u : units) if (u.active && u.team == team) c++;
        return c;
    }
    bool isEnemy(int a, int b) const { return a != b && a != NO_TEAM && b != NO_TEAM; }
};
