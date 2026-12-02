// PortWars: Conquest - definicoes de balanceamento carregadas de data/*.json
#pragma once
#include <cstdint>
#include <string>
#include <vector>

enum ClassId : uint8_t { CL_ELYEL, CL_YOHANN, CL_PEDRAGON, CL_LEONHART, CL_BRUNOR, CL_VITHUR, CL_DANYEL, CL_CAROLYNA, CL_COUNT };
enum UnitType : uint8_t { UT_SOLDIER, UT_ARCHER, UT_SPEAR, UT_KNIGHT, UT_HEALER, UT_SIEGE, UT_COUNT };
enum StructType : uint8_t {
    ST_GATE, ST_CORE, ST_CTOWER, ST_TURRET,
    ST_BARRICADE, ST_ARCHERTOWER, ST_MAGICTOWER, ST_CATAPULT, ST_BALLISTA, ST_HEALPOST, ST_BARRACKS, ST_REINFGATE,
    ST_COUNT
};
constexpr int ST_FIRST_BUILDABLE = ST_BARRICADE;
constexpr int BUILDABLE_COUNT = ST_COUNT - ST_FIRST_BUILDABLE;

enum ProjType : uint8_t {
    PJ_ARROW, PJ_CHARGED, PJ_FIREBALL, PJ_ICE, PJ_BOLT, PJ_ROCK, PJ_BALLISTA, PJ_TOWERARROW, PJ_ORB, PJ_RAIN,
    PJ_WAVE, PJ_SHARD, PJ_DART, PJ_BOLTX, PJ_WINDBLADE,   // poderes v2 (desenho proprio em powers_fx)
    PJ_COUNT
};

enum class AbKind : uint8_t { Melee, Slam, Projectile, Dash, Block, Dodge, Spin, Rain, Explosion, Barrier, Repair, Turret, SiegeBoost, Ultimate, Power };

// chave de localizacao do tipo da habilidade (ex.: "ab.kind.melee")
const char* abilityKindKey(AbKind k);

enum AbilitySlot { AB_BASIC, AB_SKILL1, AB_SKILL2, AB_SPECIAL, AB_DEFENSE, AB_COUNT };

struct AbilityDef {
    std::string id;
    AbKind kind = AbKind::Melee;
    float cooldown = 0.4f, startup = 0.08f, active = 0.1f, recovery = 0.2f;
    float dmg = 1.0f;
    float hitW = 22, hitH = 18, hitX = 12, hitY = 10;  // caixa relativa aos pes (hitY = altura do centro)
    float knock = 110, knockUp = 50, stun = 0.2f;
    int proj = PJ_ARROW;
    float speed = 260, gravity = 0;
    int count = 1;
    float spread = 0;
    float radius = 0, duration = 0, value = 0, dashSpeed = 0;
    int combo = 1;
    float structMult = 1.0f;
    float moveMult = 0.35f;
    bool pierce = false;
};

struct ClassDef {
    std::string id;
    float hp = 100, attack = 15, speed = 85, defense = 15, jump = 310;
    float buildSpeed = 1.0f, buildCost = 1.0f;
    AbilityDef ab[AB_COUNT];
};

enum class UnitRole : uint8_t { Melee, Ranged, Reach, Heavy, Healer, Siege };

struct UnitDef {
    std::string id;
    UnitRole role = UnitRole::Melee;
    float hp = 70, attack = 9, range = 16, speed = 55, cooldown = 0.9f, windup = 0.25f;
    int cost = 35;
    float structMult = 1.0f, unitMult = 1.0f;
    int proj = PJ_ARROW;
    float projSpeed = 220;
    float w = 10, h = 16;
    float heal = 0;
};

enum class StructRole : uint8_t { Gate, Core, Tower, Blocker, MagicTower, Catapult, Ballista, HealPost, Barracks };

struct StructDef {
    std::string id;
    StructRole role = StructRole::Blocker;
    float hp = 400, buildTime = 5, w = 16, h = 16;
    int cost = 50;
    float range = 0, damage = 0, cooldown = 1, heal = 0, radius = 0, lifetime = 0;
    int proj = PJ_TOWERARROW;
    float projSpeed = 240;
    bool blocks = false;
    bool castleOnly = false;
};

// Itens da loja: linha * 3 + nivel
enum ItemStat : uint8_t { IS_ATTACK, IS_POWER, IS_HP, IS_DEFENSE, IS_CRIT, IS_LIFESTEAL, IS_HASTE, IS_REGEN, IS_SPEED, IS_SIEGE, IS_TROOPS, IS_THORNS, IS_SLOW, IS_COUNT };
enum ItemLineId : uint8_t { IL_SWORD, IL_SHIELD, IL_ORB, IL_DAGGER, IL_CHALICE, IL_HAMMER, IL_BOOTS, IL_COUNT };
constexpr int ITEM_TIERS = 3, ITEM_SLOTS = 4, ITEM_COUNT = int(IL_COUNT) * ITEM_TIERS;
constexpr uint8_t NO_ITEM = 255;
struct ItemLine { float stat[IS_COUNT][ITEM_TIERS] = {}; };
struct ItemMods { float v[IS_COUNT] = {}; };
const char* itemLineKey(int line);
const char* itemStatKey(int stat);

struct Balance {
    int version = 1;
    // fisica (pixels logicos e segundos)
    float gravity = 900, fallGravityMult = 1.7f, apexGravityMult = 0.55f, maxFall = 520, groundAccel = 1100, airAccel = 700, friction = 1400;
    float jumpCut = 0.45f, coyote = 0.1f, jumpBuffer = 0.12f;
    struct DashDef { float speed = 300, time = 0.16f, iframes = 0.10f, cooldown = 0.4f; int airDashes = 2; } dash;
    // combate
    float respawnTime = 7, spawnProtect = 2, stunImmunity = 1.0f, backstabMult = 1.25f;
    float critChance = 0.05f, critMult = 1.5f, assistWindow = 6, castleRegen = 12, blockReduction = 0.75f, maxStun = 1.2f;
    float defenseK = 60;
    float blockMaxHold = 1.5f;   // tempo maximo da guarda quando a classe nao define "duration"
    float botDamage[3] = {0.45f, 0.65f, 0.85f};   // multiplicador de dano dos herois-bot por dificuldade
    float unitVsHero = 0.45f;                       // tropas causam pouco dano em herois
    // captura
    float captureTime = 6, neutralizeTime = 4, captureMaxMult = 2.0f, capturePerExtra = 0.35f, captureDecay = 0.25f;
    float captureRadiusX = 36, captureRadiusY = 40, comebackAfter = 480;
    // economia
    float arenaGoldPerSec = 3, goldPerSec = 2, goldPerFlag = 1, suppliesBase = 1, suppliesPerFlag = 1;
    int goldKillUnit = 10, goldKillHero = 50, goldCapture = 40, goldAssist = 25, goldDestroy = 60, goldCastlePart = 150;
    int goldMax = 999, suppliesMax = 600, startGold = 100, startSupplies = 120;
    float comebackGold = 1, comebackSupplies = 1, repairCostPerHp = 0.05f, repairRate = 60;
    // progressao
    std::vector<int> levelXp = {0, 150, 400, 750, 1200};
    float lvlHp = 0.08f, lvlDmg = 0.06f, lvlCd = 0.05f, lvlDef = 4, lvlBuild = 0.10f;
    int xpKillHero = 100, xpAssist = 50, xpKillUnit = 15, xpCapture = 60, xpDefend = 20, xpBuild = 30, xpDestroy = 50;
    float xpRepairPer100 = 10, xpHealPer100 = 12;
    // castelo
    float gateHp = 1500, coreHp = 2500, towerHp = 500;
    float fortifyUntil = 0, fortifyMult = 1;   // castelo fortificado no inicio (dano recebido reduzido)
    // tropas
    int unitCap = 12;
    float aggroRange = 110, retreatHp = 0.25f, freeWaveInterval = 40;
    int freeWaveCount = 2;
    // partida
    float suddenDeath = 120;
    float respawnPerMin = 0;   // renascimento cresce com o tempo de partida (s por minuto)
    // boss neutro (Colosso de Basalto)
    struct BossDef {
        bool enabled = true;
        float spawnFraction = 0.5333f, minSpawn = 120, unlimitedSpawn = 480, warn = 30, respawn = 240, minLeft = 150;
        float hp = 3000, hpPerHero = 500;
        float punchDamage = 34, punchRange = 30, punchCd = 1.6f, punchWindup = 0.45f;
        float slamDamage = 70, slamRadius = 64, slamWindup = 1.2f, slamStun = 0.6f;
        float rainDamage = 45, rainRadius = 24, rainWindup = 1.0f;
        float abilityCd = 6.5f, aggroX = 150, aggroY = 56, leash = 200, roam = 56, speed = 26;
        float healPct = 0.10f, resetDelay = 4, vsUnitMult = 1.5f;
        float buffTime = 90, buffUnitDmg = 1.3f, buffUnitArmor = 0.75f, buffStructMult = 1.6f;
        int goldTeam = 120, xpTeam = 150;
    } boss;
    // monstros da selva (acampamentos dos mapas com selva)
    enum BuffKind : uint8_t { BUFF_NONE, BUFF_EMBER, BUFF_SAP, BUFF_ABYSS };
    struct CreatureDef {
        std::string id;
        float hp = 300, damage = 12, range = 14, cooldown = 1.3f, windup = 0.35f, area = 0, speed = 40;
        float w = 18, h = 14, leash = 110, respawn = 90, firstSpawn = 60, sprite = 0;
        int gold = 30, xp = 40;
        uint8_t buff = BUFF_NONE;
        float buffTime = 0;
        bool big = false;   // anuncia no feed
    };
    std::vector<CreatureDef> creatures;
    float emberDamage = 1.25f, sapCooldown = 0.75f, sapRegen = 0.012f, abyssSpeed = 1.15f, abyssArmor = 0.85f;
    int creatureIndex(const std::string& id) const {
        for (size_t i = 0; i < creatures.size(); i++) if (creatures[i].id == id) return int(i);
        return -1;
    }

    struct ItemsDef {
        int cost[3] = {150, 400, 900};
        float sell = 0.6f, fightDelay = 3.f;
        ItemLine lines[IL_COUNT];
        uint8_t build[CL_COUNT][4] = {};   // linhas recomendadas para cada heroi
    } items;

    ClassDef classes[CL_COUNT];
    UnitDef units[UT_COUNT];
    StructDef structs[ST_COUNT];

    uint32_t hash = 0;  // impressao digital dos dados (host e clientes devem coincidir)
};

bool loadBalance(const std::string& baseDir, Balance& out, std::string& err);
const char* classKey(int cls);
const char* heroKey(int cls);
const char* unitKey(int ut);
const char* structKey(int st);
