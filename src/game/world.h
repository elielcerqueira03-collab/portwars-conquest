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

enum class GameMode : uint8_t { CastleWar, Duel, FourKingdoms, Coop, Training, Arena };
constexpr uint8_t GAME_MODE_LAST = uint8_t(GameMode::Arena);
// Arena PvP: mapa pequeno, so herois (sem tropas, castelos, bandeiras, chefe nem bots); vence quem fizer ARENA_KILLS abates
constexpr int ARENA_KILLS = 10;
constexpr float ARENA_RESPAWN = 3.0f;
enum class Difficulty : uint8_t { Easy, Normal, Hard };
const char* modeKey(GameMode m);       // chave de texto
const char* modeMapTag(GameMode m);    // etiqueta usada em map.modes

enum Btn : uint16_t {
    BTN_JUMP = 1, BTN_ATTACK = 2, BTN_SKILL1 = 4, BTN_SKILL2 = 8, BTN_SPECIAL = 16, BTN_DEFEND = 32, BTN_INTERACT = 64,
    BTN_DASH = 128
};

struct InputCmd {
    uint32_t seq = 0;
    int8_t mx = 0, my = 0;   // -1..1 (direcional)
    uint16_t buttons = 0;
};

enum class ActionType : uint8_t { None, Build, ChangeClass, SpawnPoint, Buy, Sell };
enum class TroopOrder : uint8_t { Attack, Defend, Follow, Regroup };
struct ActionCmd { ActionType type = ActionType::None; uint8_t arg = 0; uint8_t arg2 = 0; };

struct Body {
    Vec2 pos;          // pes (centro inferior)
    Vec2 vel;
    float w = 10, h = 18;
    bool onGround = false;
    float coyote = 0, jumpBuffer = 0;
    float dropTimer = 0, downHold = 0;   // atravessando plataforma
    float launch = 0;      // lancado por um geiser: sem controle horizontal por um instante
    float portalCd = 0;    // espera para usar outro portal
    float wallTime = 0;    // tempo agarrado na parede neste salto
    float wallCoyote = 0;  // ainda pode pular da parede logo depois de solta-la
    int8_t wallDir = 0;    // lado da parede agarrada (-1 esquerda, 1 direita)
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
    uint8_t slot = 0, team = 0, cls = CL_ELYEL;
    char name[16] = {0};
    uint8_t cosmetic = 0;
    Body body;
    int8_t facing = 1;
    float hp = 100, maxHp = 100;
    HeroState state = HeroState::Alive;
    float respawn = 0, invuln = 0, stun = 0, stunImmune = 0, freeze = 0, barrier = 0, barrierMult = 0;
    float siegeBoost = 0;
    float buffEmber = 0, buffSap = 0;   // Brasa Rubra e Seiva Viva (monstros da selva)
    float hitstop = 0, hurtFlash = 0;   // parada de impacto (congela acao e movimento) e clarao de dano
    bool upPressed = false;             // CIMA acabou de ser apertado neste passo (portais)
    bool actAir = false;                // a acao atual comecou no ar (nao freia o heroi, nem ao pousar)
    bool blocking = false;
    float blockTime = 0;                // ha quanto tempo a guarda esta erguida (limite: duration da classe)
    uint16_t pressLatch = 0;            // botoes apertados durante o hitstop, entregues no primeiro passo livre
    float dashTime = 0, dashCd = 0, dashIframes = 0;
    int8_t airDashLeft = 1, dashDir = 1;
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
    // ---- poderes v2 (powers.cpp): estados e cargas ----
    float slow = 0, slowAmt = 0;        // lentidao (fracao 0..1 da velocidade perdida)
    float poison = 0, poisonDps = 0;    // veneno: segundos restantes e dano por segundo
    int8_t poisonSrc = -1;
    float berserk = 0;                  // Furia do Berserker (Brunor)
    float roar = 0;                     // Rugido do Rei (aliados do Leonhart)
    float stealth = 0;                  // invisivel (Vithur)
    float taunt = 0;                    // provocado: causa menos dano
    float armor = 0, armorAmt = 0;      // reducao de dano recebido
    float markT = 0, chillT = 0;        // duracao das marcas do Elyel e das cargas de Gelado do Yohann
    uint8_t marks = 0, chill = 0;       // cargas no alvo (0..3)
    uint8_t fury = 0;                   // Furia do Brunor (0..100)
    uint8_t wind = 0;                   // cargas de vento da Carolyna (0..3)
    bool critNext = false;              // proximo golpe e critico (Vithur)
    bool hidden = false;                // fora de cena (salto da ultimate): nao desenha, nao colide, nao toma dano
    float ultX = 0, ultY = 0;           // alvo da ultimate (retícula / ponto de queda)
    uint8_t ultStep = 0, ultN = 0;      // ultimates em sequencia (Eclipse, Mil Picadas)
    int8_t ultTgt[6] = {-1, -1, -1, -1, -1, -1};
    int8_t tauntSrc = -1;               // quem provocou (bots miram nele)
    uint8_t items[ITEM_SLOTS] = {NO_ITEM, NO_ITEM, NO_ITEM, NO_ITEM};   // loja
    float itemSpeed = 0;                // velocidade extra dos itens (o cliente preve com ela)
    float fightT = 0;                   // segundos ate contar como fora de combate (loja da Arena)
    float goldEarned = 0;               // ouro ganho na partida (medidas)
    float defT = 0;                     // recarga interna dos efeitos da defesa (aparo, rugido)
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
    float hitstop = 0, hurtFlash = 0;
    int targetKind = 0;           // 0 nenhum, 1 heroi, 2 unidade, 3 estrutura, 4 boss, 5 monstro
    int8_t lane = -1;             // rota do mapa (-1 = sem rotas)
    int8_t laneStep = -1;         // proximo ponto da rota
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
    float bossBuff = 0;        // Bencao do Colosso (segundos restantes)
    float abyssBuff = 0;       // Folego do Abismo (Serpe Abissal)
    int laneNext = 0;          // proxima rota das ondas
    float coreAlarm = 0;
    bool dominanceAnnounced = false;
};

enum EventType : uint8_t {
    EV_HIT, EV_BLOCK, EV_CRIT, EV_HERO_DIE, EV_UNIT_DIE, EV_STRUCT_DIE, EV_CAPTURE, EV_NEUTRAL, EV_BUILD_DONE,
    EV_FIRE, EV_EXPLODE, EV_HEAL, EV_LEVELUP, EV_RESPAWN, EV_SWING, EV_JUMP, EV_ITEM, EV_BUILD_START,
    EV_FREEZE, EV_CORE_ALARM, EV_DODGE, EV_BARRIER, EV_MATCH_END, EV_KILLFEED,
    EV_PLAYER_LEFT, EV_PLAYER_BACK, EV_DOMINATION, EV_FINAL_PHASE,
    EV_BOSS_WARN,    // feed: v = segundos ate despertar
    EV_BOSS_SPAWN,   // feed: Colosso despertou
    EV_BOSS_KILL,    // feed: a = equipe que deu o golpe final, b = heroi (255 = tropa), v = segundos de bencao
    EV_BOSS_CAST,    // efeito: a = BossCast
    EV_BOSS_BUFF_END,// feed: a = equipe
    EV_CAMP_KILL,    // feed: a = equipe, b = heroi (255 = tropa), c = tipo de monstro
    EV_CAMP_SPAWN,   // feed: c = tipo (so monstros grandes)
    EV_PORTAL,       // efeito: (x,y) = saida, v = x da entrada, c = linha da entrada/16... (a = 0 heroi, 1 tropa)
    EV_LAUNCH,       // efeito: geiser disparou
    EV_TRAP,         // efeito: a = alcapao, b = 1 abriu / 0 fechou
    EV_CAMP_ATTACK,  // efeito: a = monstro
    EV_NINA,         // efeito + feed: Nina, a curandeira, curou todos os herois
    EV_SLASH,        // efeito: golpe corpo a corpo ativo; a = heroi, b = estilo (0 leve,1 pesado,2 estocada,3 giro), c = classe, v = largura
    EV_DASH,         // efeito: dash universal; a = heroi, b = 1 se no ar
    EV_ULT,          // efeito: ultimate comecou (cena); a = heroi, b = classe, c = equipe
    EV_POWER         // efeito: poder v2; a = heroi, b = codigo (PowerFx), c = fase/param, v = param, (x,y) = ponto
};
// tipo de impacto visual (GameEvent.c de EV_HIT = tipo + 1)
enum ImpactFx : uint8_t { IFX_CUT, IFX_BLUNT, IFX_ICE, IFX_FIRE, IFX_ARCANE, IFX_HEAL };

// ---------------------------------------------------------------- monstros da selva
constexpr uint8_t CREATURE_TEAM = 253;
constexpr uint16_t CREATURE_HIT_BASE = 64900;   // + indice (abaixo de BOSS_HIT_ID)
constexpr int MAX_CREATURES = 24;
constexpr int MAX_TRAPS = 8;
struct Creature {
    bool active = false;          // existe (vivo); camp guarda o tempo de volta
    int8_t camp = -1;
    uint8_t type = 0;
    Body body;
    Vec2 home;
    int8_t facing = 1;
    float hp = 0, maxHp = 0;
    float atkCd = 0, windup = 0, hurtFlash = 0, calm = 0, think = 0;
    uint8_t angryTeam = NO_TEAM;  // quem mexeu com ele
    int8_t tgtKind = 0, tgtIdx = -1;   // 1 heroi, 2 unidade
    bool resetting = false;
    uint8_t anim = 0;             // 0 parado, 1 andando, 2 atacando
    float animTime = 0;
    float lastHitTeamT = 0;
    uint8_t lastTeam = NO_TEAM; int8_t lastHero = -1;
    Rect rect() const { return body.rect(); }
};
struct CampState { float respawnAt = 0; bool alive = false; bool announced = false; };
struct TrapState { float open = 0, cd = 0; };

// ---------------------------------------------------------------- boss neutro (Colosso de Basalto)
constexpr uint8_t BOSS_TEAM = 254;          // "equipe" do boss: inimigo de todos, nunca indice de TeamState
constexpr uint16_t BOSS_HIT_ID = 64990;     // id nas listas de acerto unico (abaixo de HERO_HIT_BASE)
enum BossPhase : uint8_t { BP_OFF, BP_WAITING, BP_ALIVE, BP_DEAD };
enum BossCast : uint8_t { BC_NONE, BC_PUNCH, BC_SLAM, BC_RAIN };
constexpr int BOSS_MAX_MARKS = 3;
struct Boss {
    uint8_t phase = BP_OFF;
    Vec2 home, pos;
    float hp = 0, maxHp = 0;
    float nextSpawn = -1;        // tempo da partida em que (re)nasce; -1 = nao volta
    bool warned = false;
    int8_t facing = -1;
    uint8_t cast = BC_NONE, nextAbility = 0;
    float castLeft = 0, castTotal = 0;
    Vec2 marks[BOSS_MAX_MARKS];
    uint8_t numMarks = 0;
    float punchCd = 0, abilityCd = 0;
    float idle = 0;              // segundos sem inimigo na arena
    bool resetting = false;      // puxado para longe: volta ao centro da arena e se cura
    float engaged[MAX_TEAMS] = {0, 0, 0, 0};   // equipes que bateram nele ha pouco (tropas entram na luta)
    float hurtFlash = 0;
    uint8_t kills = 0;
    float w = 36, h = 46;
    bool alive() const { return phase == BP_ALIVE; }
    Rect rect() const { return Rect(pos.x - w * 0.5f, pos.y - h, w, h); }
};

// Cerco final: comeca em 60% do tempo da partida (10 min sem limite). O nucleo de quem tem menos bandeiras queima.
constexpr float SIEGE_FRAC = 0.6f, SIEGE_UNLIMITED = 600.f, SIEGE_BURN = 0.32f;
inline float siegeStartOf(float limitSec) { return limitSec > 0.f ? limitSec * SIEGE_FRAC : SIEGE_UNLIMITED; }

// Regra das bandeiras (estilo torres do LoL): uma bandeira capturada nunca muda de dono, e a
// equipe so captura a bandeira neutra que esta na sua frente de avanco (todas as bandeiras
// entre o seu castelo e ela, do mesmo lado, ja sao suas).
// band > 0: so conta bandeiras na mesma faixa de altura (mapas com rotas em camadas)
bool flagCapturable(int flag, int team, const uint8_t* owners, const float* xs, const float* ys, int numFlags, float castleX, float band = 0);
bool flagRetakeable(int flag, int team, const uint8_t* owners, const float* xs, const float* ys, int numFlags, float castleX, float band = 0);
struct GameEvent { uint8_t type = 0, a = 0, b = 0, c = 0; int16_t x = 0, y = 0; uint16_t v = 0; };

enum class MatchState : uint8_t { Playing, SuddenDeath, Ended };

struct SlotConfig {
    bool used = false;
    bool bot = false;
    uint8_t team = 0, cls = CL_ELYEL;
    std::string name;
    uint8_t cosmetic = 0;
};

struct MatchSettings {
    GameMode mode = GameMode::CastleWar;
    Difficulty difficulty = Difficulty::Normal;
    std::string mapId = "vale";
    int timeLimitMin = 10;        // 0 = sem limite
    SlotConfig slots[MAX_HEROES];
    int unitCapOverride = 0;
    bool freeWaves = true;
};

// zonas persistentes dos poderes (so no servidor; o cliente desenha pelo evento EV_POWER)
enum ZoneType : uint8_t { ZN_NONE, ZN_POISON, ZN_TORNADO, ZN_BOMB, ZN_TURRET, ZN_ICEWALL, ZN_PILLARS, ZN_CLONE, ZN_WOODWALL };
struct Zone {
    bool active = false;
    uint8_t type = ZN_NONE, team = 0;
    int8_t owner = -1, dir = 1;
    float x = 0, y = 0, r = 0, life = 0, t = 0, tick = 0, dmg = 0;
    int step = 0;
};
constexpr int MAX_ZONES = 24;

struct World {
    const Map* map = nullptr;
    const Balance* bal = nullptr;
    MatchSettings settings;
    uint32_t tick = 0;
    Zone zones[MAX_ZONES];
    uint8_t debugForceUlt = 0;
    int8_t debugForceSlot = AB_SPECIAL;   // desenvolvimento: qual habilidade o debugForceUlt solta   // desenvolvimento: mascara de herois que soltam a ultimate no proximo passo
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
    Boss boss;
    Creature creatures[MAX_CREATURES];
    CampState camps[MAX_CREATURES];
    TrapState traps[MAX_TRAPS];
    uint8_t trapOpen[MAX_TRAPS] = {0};   // 1 = aberto (lido pela fisica via Map::trapOpen)
    float ninaNext = -1;                 // quando a Nina, a gata curandeira, aparece de novo (-1 = nunca)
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
