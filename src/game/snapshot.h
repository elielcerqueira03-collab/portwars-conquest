// PortWars: Conquest - retrato do estado enviado aos clientes (e usado pelo renderizador)
#pragma once
#include <cstdint>
#include <vector>

#include "../core/bytes.h"
#include "world.h"

enum SnapHeroFlags : uint8_t {
    SH_GROUND = 1, SH_BLOCK = 2, SH_INVULN = 4, SH_STUN = 8, SH_FROZEN = 16, SH_BARRIER = 32, SH_JUMPHELD = 64, SH_BOT = 128
};

// estados dos poderes v2 (SnapHero.status)
enum SnapHeroStatus : uint16_t {
    SS_SLOW = 1, SS_POISON = 2, SS_BERSERK = 4, SS_ROAR = 8, SS_STEALTH = 16, SS_TAUNT = 32, SS_ARMOR = 64,
    SS_HIDDEN = 128, SS_CRITNEXT = 256
};

struct SnapHero {
    bool active = false;
    uint8_t slot = 0, team = 0, cls = 0, state = 0, level = 1, flags = 0, cosmetic = 0, order = 0;
    int8_t facing = 1, act = -1;
    float x = 0, y = 0, vx = 0, vy = 0;
    float actTime = 0, coyote = 0, jumpBuffer = 0, dropTimer = 0;
    uint16_t hp = 0, maxHp = 0, gold = 0, xp = 0;
    uint8_t cd[AB_COUNT] = {0, 0, 0, 0, 0};   // fracao restante 0..255
    uint8_t respawn10 = 0;                    // segundos * 10
    uint8_t buffEmber = 0, buffSap = 0, launch = 0;   // segundos (launch em 1/60 s)
    uint8_t fxFlags = 0;                      // 1 ferido agora, 2 em parada de impacto, 4 agarrado na parede, 8 parede a direita
    uint8_t comboStep = 0, pendingClass = 255, spawnChoice = 0;
    uint16_t status = 0;                      // SnapHeroStatus
    uint8_t marks = 0, chill = 0, wind = 0, fury = 0;   // cargas (poderes v2)
    uint32_t lastSeq = 0;
    uint8_t items[ITEM_SLOTS] = {NO_ITEM, NO_ITEM, NO_ITEM, NO_ITEM};
    uint8_t itemSpeed = 0;                    // 1/200
    uint8_t shop = 0;                         // 1 = pode comprar agora
    HeroStats stats;
    char name[16] = {0};
};

struct SnapUnit { uint16_t id; uint8_t type, team, anim, flags, hpPct; int8_t facing, owner; float x, y; };
struct SnapStruct { uint16_t id; uint8_t type, team, built, progress, flags; int8_t spot; float x, y; uint16_t hp, maxHp; };
struct SnapProj { uint16_t id; uint8_t type, team; float x, y, vx, vy; };
struct SnapFlag { uint8_t owner = NO_TEAM, capTeam = NO_TEAM, progress = 0, contested = 0; float x = 0, y = 0; };
struct SnapTeam { uint8_t active = 0, eliminated = 0, ai = 0, flags = 0, alarm = 0, bossBuff = 0, abyssBuff = 0; uint16_t supplies = 0; int8_t castle = -1; };
struct SnapCreature { uint8_t camp = 0, type = 0, anim = 0, flags = 0, hpPct = 0; int8_t facing = 1; float x = 0, y = 0; float animTime = 0; };  // flags: 1 ferido, 2 voltando, 4 preparando golpe, 8 bravo
struct SnapBoss {
    uint8_t phase = BP_OFF, cast = BC_NONE, castPct = 0, hpPct = 0, flags = 0, numMarks = 0;   // flags: 1 ferido, 2 voltando
    int8_t facing = -1;
    float x = 0, y = 0, homeX = 0, homeY = 0;
    uint16_t hp = 0, maxHp = 0, spawnIn = 0;   // spawnIn: segundos ate despertar (0 = sem previsao)
    float mx[BOSS_MAX_MARKS] = {0, 0, 0}, my[BOSS_MAX_MARKS] = {0, 0, 0};
};

struct Snapshot {
    uint32_t tick = 0;
    float time = 0, timeLeft = -1, suddenLeft = 0;
    uint8_t state = 0, winner = NO_TEAM, numTeams = 2, numFlags = 0, unitCap = 12;
    SnapHero heroes[MAX_HEROES];
    std::vector<SnapUnit> units;
    std::vector<SnapStruct> structs;
    std::vector<SnapProj> projs;
    SnapFlag flags[MAX_FLAGS];
    SnapTeam teams[MAX_TEAMS];
    SnapBoss boss;
    std::vector<SnapCreature> creatures;
    uint8_t trapOpen[MAX_TRAPS] = {0};
    std::vector<GameEvent> events;
};

void buildSnapshot(const World& w, Snapshot& s, bool withEvents);
void writeSnapshot(const Snapshot& s, ByteWriter& out);
bool readSnapshot(ByteReader& in, Snapshot& s);
// Interpola posicoes entre dois retratos (t em 0..1), mantendo o restante de 'b'
void interpolateSnapshot(const Snapshot& a, const Snapshot& b, float t, Snapshot& out);
// Copia o estado de movimento do retrato para um Hero (predicao no cliente)
void heroFromSnap(const SnapHero& sh, Hero& h);
// Monta a lista de respawn (castelo, quarteis, bandeiras) a partir do retrato
int snapRespawnOptions(const Snapshot& s, const Map& m, int team, Vec2* out, int maxOut);
