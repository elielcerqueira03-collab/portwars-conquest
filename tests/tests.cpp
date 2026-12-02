// PortWars: Conquest - testes automatizados (unidade + integracao, incluindo rede real em loopback)
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <cstring>
#include <functional>
#include <iterator>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#include "core/json.h"
#include "core/log.h"
#include "core/paths.h"
#include "game/sim.h"
#include "game/snapshot.h"
#include "net/online.h"
#include "net/session.h"
#include "save/save.h"
#include "server/server.h"

static int gPass = 0, gFail = 0;
static std::string gCurrent;
static std::vector<std::string> gFailures;

#define CHECK(cond)                                                                                  \
    do {                                                                                             \
        if (!(cond)) {                                                                               \
            char _b[512];                                                                            \
            std::snprintf(_b, sizeof _b, "%s: falhou '%s' (linha %d)", gCurrent.c_str(), #cond, __LINE__); \
            gFailures.push_back(_b);                                                                 \
            ok = false;                                                                              \
        }                                                                                            \
    } while (0)

static Content gContent;
static std::string gBase;

struct TestCase { const char* name; std::function<bool()> fn; };
static std::vector<TestCase>& registry() { static std::vector<TestCase> r; return r; }
struct Reg { Reg(const char* n, std::function<bool()> f) { registry().push_back({n, std::move(f)}); } };
#define TEST(name) static bool test_##name(); static Reg reg_##name(#name, test_##name); static bool test_##name()

static MatchSettings botSettings(GameMode mode, const std::string& map, int humans = 0) {
    MatchSettings ms;
    ms.mode = mode; ms.mapId = map; ms.timeLimitMin = 15;
    for (int i = 0; i < MAX_HEROES; i++) {
        if (mode == GameMode::Duel && i >= 2) break;
        SlotConfig& c = ms.slots[i];
        c.used = true; c.bot = i >= humans; c.cls = uint8_t(i % CL_COUNT);
        c.team = uint8_t(mode == GameMode::FourKingdoms || mode == GameMode::Duel ? i : (i < 2 ? 0 : 1));
        if (mode == GameMode::Coop) c.team = uint8_t(i < 2 ? 0 : 1);
        c.name = "T" + std::to_string(i);
    }
    return ms;
}

static bool initSim(Sim& s, GameMode mode, const std::string& map, int humans = 0, uint32_t seed = 7) {
    std::string err;
    const Map* m = gContent.find(map);
    if (!m) return false;
    bool r = s.init(botSettings(mode, map, humans), m, &gContent.bal, seed, err);
    if (!r) std::printf("  init: %s\n", err.c_str());
    return r;
}

static void stepN(Sim& s, int n) { for (int i = 0; i < n; i++) { s.step(); s.w.feed.clear(); } }

// ------------------------------------------------------------------ dados e formato

TEST(json_roundtrip) {
    bool ok = true;
    Json j;
    std::string err;
    CHECK(Json::parse("{\"a\": [1, 2.5, true, null, \"ç\\u00e3o\"], \"b\": {\"c\": -3}} // comentario", j, err));
    CHECK(j["a"].size() == 5);
    CHECK(j["a"].at(1).asNumber() == 2.5);
    CHECK(j["a"].at(4).asString() == "ç\xc3\xa3o");
    CHECK(j["b"].num("c") == -3);
    Json k;
    CHECK(Json::parse(j.dump(2), k, err));
    CHECK(k.dump(0) == j.dump(0));
    CHECK(!Json::parse("{\"a\": [1, 2", k, err));
    CHECK(!Json::parse("{\"a\": 1} lixo", k, err));
    return ok;
}

TEST(balance_loaded) {
    bool ok = true;
    const Balance& b = gContent.bal;
    CHECK(CL_COUNT == 8);
    // identidade (os numeros exatos saem da arena de balanceamento: tools/balance_arena.py)
    for (int c = 0; c < CL_COUNT; c++) {
        CHECK(b.classes[c].hp >= 55 && b.classes[c].hp <= 200 && b.classes[c].attack >= 10 && b.classes[c].attack <= 30);
        CHECK(b.classes[CL_YOHANN].hp <= b.classes[c].hp);                 // o mago e o mais fragil
        CHECK(b.classes[CL_PEDRAGON].defense >= b.classes[c].defense);     // o tanque tem a maior defesa
    }
    CHECK(b.classes[CL_CAROLYNA].speed > 90 && b.classes[CL_VITHUR].speed >= b.classes[CL_CAROLYNA].speed);
    for (int c = 0; c < CL_COUNT; c++) {
        CHECK(std::string(heroKey(c)).rfind("class.", 0) == 0);
        CHECK(!b.classes[c].id.empty());
        for (int a = 0; a < AB_COUNT; a++) CHECK(!b.classes[c].ab[a].id.empty());
    }
    CHECK(b.classes[CL_DANYEL].buildSpeed > 2.f && b.classes[CL_BRUNOR].buildSpeed < 1.f);
    CHECK(b.classes[CL_YOHANN].ab[AB_BASIC].kind == AbKind::Projectile);
    CHECK(b.classes[CL_DANYEL].ab[AB_SKILL1].kind == AbKind::Power);
    CHECK(b.classes[CL_CAROLYNA].ab[AB_BASIC].kind == AbKind::Melee && b.classes[CL_CAROLYNA].ab[AB_BASIC].combo == 3);
    CHECK(b.classes[CL_CAROLYNA].ab[AB_SKILL1].kind == AbKind::Power);
    CHECK(b.classes[CL_CAROLYNA].ab[AB_SKILL2].kind == AbKind::Power);
    for (int c = 0; c < CL_COUNT; c++) CHECK(b.classes[c].ab[AB_SPECIAL].kind == AbKind::Ultimate && b.classes[c].ab[AB_SPECIAL].cooldown >= 40.f);
    CHECK(b.classes[CL_CAROLYNA].ab[AB_SPECIAL].kind == AbKind::Ultimate);
    CHECK(b.classes[CL_CAROLYNA].ab[AB_DEFENSE].kind == AbKind::Dodge);
    CHECK(b.units[UT_SOLDIER].cost == 35 && b.units[UT_SIEGE].cost == 180 && b.units[UT_KNIGHT].hp == 140);
    CHECK(b.structs[ST_GATE].hp == 1200 && b.structs[ST_CORE].hp == 2500 && b.structs[ST_CTOWER].hp == 350);
    CHECK(b.respawnTime == 7 && b.captureTime == 6 && b.unitCap == 14);
    CHECK(b.boss.enabled && b.boss.buffTime == 90 && b.fortifyUntil == 150);
    CHECK(b.goldPerSec > 0 && b.goldKillHero > b.goldKillUnit && b.items.cost[2] > b.items.cost[1]);
    CHECK(b.hash != 0);
    return ok;
}

TEST(ability_kind_keys) {
    bool ok = true;
    const AbKind kinds[] = {AbKind::Melee, AbKind::Slam, AbKind::Projectile, AbKind::Dash, AbKind::Block, AbKind::Dodge,
                            AbKind::Spin, AbKind::Rain, AbKind::Explosion, AbKind::Barrier, AbKind::Repair,
                            AbKind::Turret, AbKind::SiegeBoost};
    for (AbKind k : kinds) {
        const char* key = abilityKindKey(k);
        CHECK(key != nullptr);
        CHECK(std::string(key).rfind("ab.kind.", 0) == 0);
    }
    return ok;
}

TEST(hero_asset_layout) {
    bool ok = true;
    std::ifstream f(joinPath(gBase, "assets/manifest.json"), std::ios::binary);
    std::string text((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    Json m;
    std::string err;
    CHECK(Json::parse(text, m, err));
    CHECK(m["heroFrames"].size() == 18);
    CHECK(m["icons"].size() == 128);
    CHECK(m["icons"].at(64).asString() == "hero_elyel");
    CHECK(m["icons"].at(70).asString() == "hero_danyel");
    CHECK(m["icons"].at(71).asString() == "hero_carolyna");
    CHECK(m["icons"].at(72).asString() == "ab_elyel_0");
    CHECK(m["icons"].at(106).asString() == "ab_danyel_4");
    CHECK(m["icons"].at(107).asString() == "ab_carolyna_0");
    CHECK(m["icons"].at(111).asString() == "ab_carolyna_4");
    CHECK(m["icons"].at(8).asString() == "cls0");
    CHECK(m["icons"].at(57).asString() == "shield");
    CHECK(MAX_TEAMS == 4 && CL_COUNT == 8);
    return ok;
}

TEST(maps_loaded_and_navigable) {
    bool ok = true;
    CHECK(gContent.maps.size() >= 3);
    for (auto& m : gContent.maps) {
        CHECK(!m.segs.empty());
        // de cada nascimento deve existir caminho ate cada bandeira e ate cada portao inimigo
        for (auto& c : m.castles) {
            int from = m.segmentBelow(c.spawn.x, c.spawn.y - 8);
            if (from < 0) { std::printf("  %s: nascimento da equipe %d fora do piso\n", m.id.c_str(), c.team); ok = false; continue; }
            for (size_t f = 0; f < m.flags.size(); f++) {
                int to = m.segmentBelow(m.flags[f].x, m.flags[f].y - 8);
                bool reach = to >= 0 && (to == from || m.pathCost(from, to) < 1e9f);
                if (!reach) { std::printf("  %s: equipe %d nao alcanca bandeira %zu\n", m.id.c_str(), c.team, f); ok = false; }
            }
            for (auto& o : m.castles) {
                if (o.team == c.team) continue;
                for (auto& g : o.gates) {
                    float gx = g.x - o.facing * 20.f;  // ponto em frente ao portao
                    int to = m.segmentBelow(gx, g.y - 8);
                    bool reach = to >= 0 && (to == from || m.pathCost(from, to) < 1e9f);
                    if (!reach) { std::printf("  %s: equipe %d nao alcanca o portao da equipe %d\n", m.id.c_str(), c.team, o.team); ok = false; }
                }
            }
        }
        for (auto& s : m.spots) CHECK(m.supportAt(int(s.pos.x) / TILE, int(s.pos.y) / TILE));
        for (auto& f : m.flags) CHECK(m.supportAt(int(f.x) / TILE, int(f.y) / TILE));
    }
    return ok;
}

TEST(nav_same_for_both_sides) {
    // mapas espelhados: o caminho de A ate B custa o mesmo que o caminho espelhado (nenhum lado leva vantagem)
    bool ok = true;
    for (auto& m : gContent.maps) {
        bool mirrored = true;
        for (int y = 0; y < m.h && mirrored; y++)
            for (int x = 0; x < m.w; x++) if (m.at(x, y) != m.at(m.w - 1 - x, y)) { mirrored = false; break; }
        if (!mirrored) continue;
        int n = int(m.segs.size());
        std::vector<int> mir(size_t(n), -1);
        for (int a = 0; a < n; a++)
            for (int b = 0; b < n; b++)
                if (m.segs[a].row == m.segs[b].row && m.segs[a].x0 == m.w - 1 - m.segs[b].x1) mir[a] = b;
        int bad = 0;
        float W = float(m.w * TILE);
        for (int a = 0; a < n; a++)
            for (int b = 0; b < n; b++) {
                if (a == b) continue;
                if (mir[a] < 0 || mir[b] < 0) { bad++; continue; }
                float x = float(m.segs[a].x0 * TILE) + float((m.segs[a].x1 - m.segs[a].x0 + 1) * TILE) * 0.3f;
                float g = float(m.segs[b].x0 * TILE) + 8.f, c1 = 0, c2 = 0;
                m.nextEdge(a, b, x, g, &c1);
                m.nextEdge(mir[a], mir[b], W - x, W - g, &c2);
                if (absf(c1 - c2) > 1.f) bad++;
            }
        std::printf("  %s: %d de %d", m.id.c_str(), bad, n * n);
        if (bad * 50 < n * n) bad = 0;   // ate 2% de empates
        if (bad) { std::printf("  %s: %d caminhos diferentes de %d\n", m.id.c_str(), bad, n * n); ok = false; }
    }
    CHECK(ok);
    return ok;
}

TEST(map_rejects_invalid) {
    bool ok = true;
    std::string path = joinPath(gBase, "builds/test_bad_map.json");
    makeDirs(joinPath(gBase, "builds"));
    writeTextFileAtomic(path, "{\"id\":\"x\",\"rows\":[\"....\",\"##\"]}");
    Map m; std::string err;
    CHECK(!loadMap(path, m, err));
    CHECK(!err.empty());
    std::remove(path.c_str());
    return ok;
}

// ------------------------------------------------------------------ fisica e movimento

TEST(movement_jump_gravity) {
    bool ok = true;
    Sim s;
    CHECK(initSim(s, GameMode::CastleWar, "vale", 1));
    Hero& h = s.w.heroes[0];
    h.invuln = 0;
    stepN(s, 30);  // cai e assenta no chao
    CHECK(h.body.onGround);
    float y0 = h.body.pos.y, x0 = h.body.pos.x;
    InputCmd in; in.mx = 1;
    for (int i = 0; i < 30; i++) { in.seq++; s.setInput(0, in); s.step(); }
    CHECK(h.body.pos.x > x0 + 40);  // andou para a direita
    in.buttons = BTN_JUMP;
    in.seq++; s.setInput(0, in); s.step();
    CHECK(h.body.vel.y < 0);
    float minY = h.body.pos.y;
    in.mx = 0;   // solta a direcao: segurar contra uma colina agora agarra na parede (escorrega devagar)
    for (int i = 0; i < 60; i++) { in.seq++; s.setInput(0, in); s.step(); minY = std::min(minY, h.body.pos.y); }
    CHECK(y0 - minY > 30);  // pulo alcanca altura
    CHECK(h.body.onGround);
    return ok;
}

TEST(coyote_time_and_jump_buffer) {
    bool ok = true;
    const Map* m = gContent.find("vale");
    const Balance& b = gContent.bal;
    std::vector<Blocker> bl;
    Hero h; h.active = true; h.cls = CL_ELYEL; h.body.w = 10; h.body.h = 20;
    // borda da plataforma em (41..45, linha 16)
    h.body.pos = Vec2(45 * TILE + 14.f, 16 * TILE);
    h.body.onGround = true;
    h.input.mx = 1;
    simx::heroMove(h, b.classes[CL_ELYEL], b, *m, bl, SIM_DT, 1.f, nullptr);
    h.prevInput = h.input;
    for (int i = 0; i < 3 && h.body.onGround; i++) { simx::heroMove(h, b.classes[CL_ELYEL], b, *m, bl, SIM_DT, 1.f, nullptr); h.prevInput = h.input; }
    CHECK(!h.body.onGround);
    // ainda dentro do coyote time: o pulo deve sair
    h.input.buttons = BTN_JUMP;
    bool jumped = false;
    simx::heroMove(h, b.classes[CL_ELYEL], b, *m, bl, SIM_DT, 1.f, &jumped);
    CHECK(jumped);
    // jump buffer: apertar pouco antes de tocar o chao
    Hero g = h; g.body.pos = Vec2(30 * TILE, 18 * TILE - 6.f); g.body.vel = Vec2(0, 200); g.body.onGround = false; g.body.coyote = 0;
    g.input = InputCmd(); g.input.buttons = BTN_JUMP; g.prevInput = InputCmd();
    bool j2 = false;
    simx::heroMove(g, b.classes[CL_ELYEL], b, *m, bl, SIM_DT, 1.f, &j2);
    g.prevInput = g.input;
    for (int i = 0; i < 3 && !j2; i++) simx::heroMove(g, b.classes[CL_ELYEL], b, *m, bl, SIM_DT, 1.f, &j2);
    CHECK(j2);
    return ok;
}

TEST(gate_blocks_enemies_not_allies) {
    bool ok = true;
    Sim s;
    CHECK(initSim(s, GameMode::CastleWar, "vale", 4));
    const CastleDef& c0 = s.w.map->castles[0];
    Vec2 gate = c0.gates[0];
    Hero& enemy = s.w.heroes[2];
    enemy.body.pos = Vec2(gate.x + 30, gate.y); enemy.invuln = 0;
    Hero& ally = s.w.heroes[0];
    ally.body.pos = Vec2(gate.x - 30, gate.y);
    InputCmd ein; ein.mx = -1;
    InputCmd ain; ain.mx = 1;
    for (int i = 0; i < 60; i++) {
        ein.seq++; ain.seq++;
        s.setInput(2, ein); s.setInput(0, ain);
        s.step(); s.w.feed.clear();
    }
    CHECK(enemy.body.pos.x > gate.x);       // inimigo nao atravessou
    CHECK(ally.body.pos.x > gate.x + 10);   // aliado passou
    return ok;
}

// ------------------------------------------------------------------ combate

TEST(melee_damage_knockback_and_block) {
    bool ok = true;
    Sim s;
    CHECK(initSim(s, GameMode::CastleWar, "vale", 4));
    for (auto& h : s.w.heroes) h.invuln = 0;
    Hero& a = s.w.heroes[0];
    Hero& d = s.w.heroes[2];
    a.cls = CL_ELYEL;
    d.cls = CL_ELYEL;
    a.body.pos = Vec2(60 * TILE, 20 * TILE); a.facing = 1;
    d.body.pos = Vec2(60 * TILE + 14, 20 * TILE); d.facing = -1;
    stepN(s, 2);
    float hp0 = d.hp;
    InputCmd atk; atk.buttons = BTN_ATTACK; atk.seq = 1;
    s.setInput(0, atk); s.step();
    InputCmd none; none.seq = 2;
    for (int i = 0; i < 8; i++) { none.seq++; s.setInput(0, none); s.step(); }
    CHECK(d.hp < hp0);
    CHECK(d.body.pos.x > 60 * TILE + 14);  // empurrado para longe
    // bloqueio frontal reduz o dano
    stepN(s, 30);
    d.body.pos = Vec2(60 * TILE + 14, 20 * TILE); d.facing = -1; a.body.pos = Vec2(60 * TILE, 20 * TILE); a.facing = 1;
    d.stunImmune = 0; a.cd[AB_BASIC] = 0; a.comboWindow = 0;
    float hp1 = d.hp;
    InputCmd blk; blk.buttons = BTN_DEFEND;
    for (int i = 0; i < 3; i++) { blk.seq++; s.setInput(2, blk); s.step(); }
    CHECK(d.blocking);
    atk.seq = 100; s.setInput(0, atk); blk.seq++; s.setInput(2, blk); s.step();
    for (int i = 0; i < 8; i++) { none.seq++; blk.seq++; s.setInput(0, none); s.setInput(2, blk); s.step(); }
    float blockedDmg = hp1 - d.hp;
    CHECK(blockedDmg > 0 && blockedDmg < (hp0 - hp1 > 0 ? 20.f : 20.f) * 0.6f);
    return ok;
}

TEST(stun_lock_prevented) {
    bool ok = true;
    Sim s;
    CHECK(initSim(s, GameMode::CastleWar, "vale", 4));
    Hero& d = s.w.heroes[2];
    d.invuln = 0;
    simx::DmgInfo di; di.amount = 1; di.team = 0; di.srcHero = 0; di.srcX = d.body.pos.x - 5; di.stun = 1.0f;
    simx::damageHero(s.w, 2, di);
    float st1 = d.stun;
    CHECK(st1 > 0.9f);
    simx::damageHero(s.w, 2, di);  // imune enquanto atordoado + 1 s
    CHECK(d.stun <= st1);
    return ok;
}

TEST(barrier_divides_damage) {
    bool ok = true;
    Sim s;
    CHECK(initSim(s, GameMode::CastleWar, "vale", 4));
    Hero& d = s.w.heroes[2];
    d.invuln = 0;
    simx::DmgInfo di; di.amount = 40; di.team = 0; di.srcHero = 0; di.srcX = d.body.pos.x + d.facing * 5.f;
    float hp0 = d.hp;
    simx::damageHero(s.w, 2, di);
    float plain = hp0 - d.hp;
    d.hitstop = 0; d.barrier = 2.f; d.barrierMult = 2.f;
    float hp1 = d.hp;
    simx::damageHero(s.w, 2, di);
    float shielded = hp1 - d.hp;
    // a barreira 2.0 corta pela metade; antes do conserto o dano caia para 1
    CHECK(shielded > plain * 0.4f && shielded < plain * 0.6f);
    return ok;
}

TEST(freeze_lands_with_stun) {
    bool ok = true;
    Sim s;
    CHECK(initSim(s, GameMode::CastleWar, "vale", 4));
    Hero& d = s.w.heroes[2];
    d.invuln = 0; d.stunImmune = 0;
    simx::DmgInfo di; di.amount = 5; di.team = 0; di.srcHero = 0; di.srcX = d.body.pos.x + d.facing * 5.f;
    di.stun = 0.15f; di.freeze = 0.4f;   // como o frost_bolt do Yohann
    simx::damageHero(s.w, 2, di);
    CHECK(d.freeze > 0.35f);
    return ok;
}

TEST(block_has_time_limit) {
    bool ok = true;
    Sim s;
    CHECK(initSim(s, GameMode::CastleWar, "vale", 4));
    Hero& d = s.w.heroes[2];
    d.cls = CL_ELYEL;   // sem "duration": usa blockMaxHold
    d.invuln = 0;
    InputCmd blk; blk.buttons = BTN_DEFEND;
    for (int i = 0; i < 3; i++) { blk.seq++; s.setInput(2, blk); s.step(); s.w.feed.clear(); }
    CHECK(d.blocking);
    int frames = int((gContent.bal.blockMaxHold + 0.3f) * SIM_HZ);
    for (int i = 0; i < frames; i++) { blk.seq++; s.setInput(2, blk); s.step(); s.w.feed.clear(); }
    CHECK(!d.blocking);
    CHECK(d.cd[AB_DEFENSE] > 0.f);
    return ok;
}

TEST(press_during_hitstop_not_lost) {
    bool ok = true;
    Sim s;
    CHECK(initSim(s, GameMode::CastleWar, "vale", 4));
    Hero& a = s.w.heroes[0];
    stepN(s, 2);
    a.cd[AB_BASIC] = 0; a.act = -1; a.hitstop = 0.1f;
    InputCmd atk; atk.buttons = BTN_ATTACK; atk.seq = 50;
    s.setInput(0, atk); s.step();               // toque curto dentro do hitstop...
    InputCmd none; none.seq = 51;
    bool acted = false;
    for (int i = 0; i < 8; i++) { none.seq++; s.setInput(0, none); s.step(); s.w.feed.clear(); if (a.act == AB_BASIC) acted = true; }
    CHECK(acted);                               // ...vira golpe quando o hitstop acaba
    return ok;
}

TEST(reinforced_gate_keeps_castle_closed) {
    bool ok = true;
    Sim s;
    CHECK(initSim(s, GameMode::CastleWar, "vale", 4));
    int spare = -1;
    for (int i = 0; i < MAX_STRUCTS; i++) {
        Structure& st = s.w.structs[i];
        if (st.active && st.team == 1 && st.type == ST_GATE) { st.active = false; spare = i; }
    }
    CHECK(spare >= 0);
    CHECK(simx::gatesDown(s.w, 1));
    s.w.structs[spare].active = true;
    s.w.structs[spare].type = ST_REINFGATE;
    CHECK(!simx::gatesDown(s.w, 1));
    return ok;
}

TEST(dash_distance_iframes_and_cooldown) {
    bool ok = true;
    Sim s;
    CHECK(initSim(s, GameMode::CastleWar, "vale", 4));
    Hero& h = s.w.heroes[0];
    h.invuln = 0;
    stepN(s, 30);
    CHECK(h.body.onGround);
    float x0 = h.body.pos.x;
    InputCmd d; d.mx = 1; d.buttons = BTN_DASH; d.seq = 10;
    s.setInput(0, d); s.step(); s.w.feed.clear();
    CHECK(h.dashTime > 0.f && h.dashIframes > 0.f);
    // invencivel no comeco do dash
    simx::DmgInfo di; di.amount = 30; di.team = 1; di.srcHero = 2; di.srcX = h.body.pos.x + 5;
    CHECK(!simx::damageHero(s.w, 0, di));
    InputCmd none; none.seq = 11;
    for (int i = 0; i < 8; i++) { none.seq++; s.setInput(0, none); s.step(); s.w.feed.clear(); }
    float moved = h.body.pos.x - x0;
    CHECK(moved > 25.f);   // ~300 px/s por 0,16 s (menos se bater em parede)
    // recarga: apertar de novo logo em seguida nao faz nada
    d.seq = 30; s.setInput(0, d); s.step(); s.w.feed.clear();
    CHECK(h.dashTime <= 0.f);
    return ok;
}

TEST(air_dash_limit_per_jump) {
    bool ok = true;
    Sim s;
    CHECK(initSim(s, GameMode::CastleWar, "vale", 4));
    Hero& h = s.w.heroes[0];
    stepN(s, 30);
    CHECK(s.w.bal->dash.airDashes == 2);   // 2 dashes por pulo
    h.body.onGround = false; h.body.pos.y -= 60; h.body.vel.y = -100; h.airDashLeft = 1; h.dashCd = 0;   // ultimo que restava
    InputCmd d; d.mx = 1; d.buttons = BTN_DASH; d.seq = 5;
    s.setInput(0, d); s.step(); s.w.feed.clear();
    CHECK(h.airDashLeft == 0);
    h.dashCd = 0; h.dashTime = 0;      // sem recarga: acabaram os dashes deste pulo
    InputCmd none; none.seq = 6; s.setInput(0, none); s.step(); s.w.feed.clear();
    if (!h.body.onGround) {
        d.seq = 7; s.setInput(0, d); s.step(); s.w.feed.clear();
        CHECK(h.dashTime <= 0.f);
    }
    return ok;
}

TEST(fall_faster_than_rise) {
    bool ok = true;
    Sim s;
    CHECK(initSim(s, GameMode::CastleWar, "vale", 1));
    Hero& h = s.w.heroes[0];
    stepN(s, 30);
    CHECK(h.body.onGround);
    InputCmd j; j.buttons = BTN_JUMP; j.seq = 1;
    s.setInput(0, j); s.step();
    InputCmd hold; hold.buttons = BTN_JUMP; hold.seq = 2;   // segura o pulo (pulo completo)
    int rise = 0, fall = 0;
    bool falling = false;
    for (int i = 0; i < 90 && !(falling && h.body.onGround); i++) {
        hold.seq++; s.setInput(0, hold); s.step(); s.w.feed.clear();
        if (h.body.vel.y > 0) falling = true;
        if (!h.body.onGround) (falling ? fall : rise)++;
    }
    CHECK(fall < rise);
    return ok;
}

TEST(light_hitstun_skips_immunity) {
    bool ok = true;
    Sim s;
    CHECK(initSim(s, GameMode::CastleWar, "vale", 4));
    Hero& d = s.w.heroes[2];
    d.invuln = 0; d.stunImmune = 0;
    simx::DmgInfo di; di.amount = 1; di.team = 0; di.srcHero = 0; di.srcX = d.body.pos.x + d.facing * 5.f; di.stun = 0.2f;
    simx::damageHero(s.w, 2, di);
    CHECK(d.stun > 0.15f);
    CHECK(d.stunImmune <= 0.f);          // golpe leve nao gasta a imunidade
    d.hitstop = 0; d.stun = 0;
    di.stun = 0.6f;                        // controle pesado logo depois ainda pega
    simx::damageHero(s.w, 2, di);
    CHECK(d.stun > 0.5f && d.stunImmune > 0.5f);
    return ok;
}

TEST(hitstop_symmetric_melee) {
    bool ok = true;
    Sim s;
    CHECK(initSim(s, GameMode::CastleWar, "vale", 4));
    Hero& a = s.w.heroes[0];
    Hero& d = s.w.heroes[2];
    d.invuln = 0; a.hitstop = 0; d.hitstop = 0;
    simx::DmgInfo di; di.amount = 20; di.team = a.team; di.srcHero = 0; di.srcX = d.body.pos.x + d.facing * 5.f;
    simx::damageHero(s.w, 2, di);
    CHECK(d.hitstop > 0.f && absf(a.hitstop - d.hitstop) < 0.001f);
    a.hitstop = d.hitstop = 0; di.projectile = true;
    simx::damageHero(s.w, 2, di);
    CHECK(d.hitstop > 0.f && a.hitstop == 0.f);   // projetil: quem atirou nao congela
    return ok;
}

TEST(comeback_retake_flag) {
    bool ok = true;
    Sim s;
    CHECK(initSim(s, GameMode::CastleWar, "vale", 4));
    CHECK(s.w.numFlags >= 2);
    // equipe 0 domina todas as bandeiras; equipe 1 esta atras depois dos 8 min
    for (int f = 0; f < s.w.numFlags; f++) { s.w.flags[f].owner = 0; s.w.flags[f].capTeam = 0; s.w.flags[f].progress = 1.f; }
    s.w.time = gContent.bal.comebackAfter + 5.f;
    int target = -1;
    for (int f = 0; f < s.w.numFlags; f++) if (simx::canRetake(s.w, f, 1)) { target = f; break; }
    CHECK(target >= 0);
    // heroi da equipe 1 parado na bandeira retomavel: ela volta a ser neutra
    for (int i = 0; i < MAX_HEROES; i++) if (s.w.heroes[i].team == 0) s.w.heroes[i].body.pos = Vec2(0, 0);
    Hero& h = s.w.heroes[2];
    InputCmd none;
    bool neutral = false;
    for (int i = 0; i < 300 && !neutral; i++) {
        h.body.pos = s.w.flags[target].pos; h.body.vel = Vec2(0, 0); h.invuln = 5.f;
        none.seq++; s.setInput(2, none); s.step(); s.w.feed.clear();
        if (s.w.flags[target].owner == NO_TEAM || s.w.flags[target].owner == 1) neutral = true;
    }
    CHECK(neutral);
    return ok;
}

TEST(projectiles_hit_and_cap) {
    bool ok = true;
    Sim s;
    CHECK(initSim(s, GameMode::CastleWar, "vale", 4));
    for (auto& h : s.w.heroes) h.invuln = 0;
    Hero& d = s.w.heroes[2];
    d.body.pos = Vec2(50 * TILE, 20 * TILE);
    float hp0 = d.hp;
    simx::spawnProjectile(s.w, PJ_BOLT, 0, 0, Vec2(50 * TILE - 60, 20 * TILE - 10), Vec2(260, 0), 20);
    stepN(s, 20);
    CHECK(d.hp < hp0);
    int n = 0;
    for (int i = 0; i < MAX_PROJ + 20; i++) if (simx::spawnProjectile(s.w, PJ_ARROW, 1, -1, Vec2(10, 10), Vec2(0, 0), 1) >= 0) n++;
    CHECK(n <= MAX_PROJ);  // pool limitado
    return ok;
}

TEST(death_respawn_and_class_change) {
    bool ok = true;
    Sim s;
    CHECK(initSim(s, GameMode::CastleWar, "vale", 4));
    Hero& h = s.w.heroes[1];
    h.invuln = 0;
    int killerGold = int(s.w.heroes[2].gold);
    simx::killHero(s.w, 1, 2);
    CHECK(h.state == HeroState::Dead);
    CHECK(h.respawn > 6.5f && h.respawn <= 7.01f);
    CHECK(int(s.w.heroes[2].gold) >= killerGold + 50);
    CHECK(s.w.heroes[2].stats.kills == 1);
    s.action(1, {ActionType::ChangeClass, CL_DANYEL, 0});
    stepN(s, int(7.2f * SIM_HZ));
    CHECK(h.state == HeroState::Alive);
    CHECK(h.cls == CL_DANYEL);
    CHECK(h.hp == h.maxHp);
    CHECK(h.invuln > 0);
    return ok;
}

TEST(level_up_progression) {
    bool ok = true;
    Sim s;
    CHECK(initSim(s, GameMode::CastleWar, "vale", 4));
    Hero& h = s.w.heroes[0];
    float hp0 = h.maxHp;
    simx::grantXp(s.w, h, 5000);
    CHECK(h.level == 5);
    CHECK(h.maxHp > hp0);
    CHECK(simx::heroCooldownMult(s.w, h) < 1.f);
    return ok;
}

// ------------------------------------------------------------------ territorio, economia, tropas e construcao

TEST(capture_flag_six_seconds) {
    bool ok = true;
    Sim s;
    CHECK(initSim(s, GameMode::CastleWar, "vale", 4));
    s.w.settings.freeWaves = false;
    Hero& h = s.w.heroes[0];
    for (int i = 1; i < 4; i++) s.w.heroes[i].body.pos = Vec2(5 * TILE, 20 * TILE);  // longe
    s.w.heroes[2].body.pos = s.w.map->castles[1].spawn; s.w.heroes[3].body.pos = s.w.map->castles[1].spawn;
    Vec2 f = s.w.flags[0].pos;
    h.body.pos = f;
    float gold0 = h.gold;
    stepN(s, int(5.5f * SIM_HZ));
    CHECK(s.w.flags[0].owner == NO_TEAM);
    stepN(s, int(1.0f * SIM_HZ));
    CHECK(s.w.flags[0].owner == 0);
    CHECK(h.stats.captures == 1);
    CHECK(h.gold >= gold0 + 40);
    // bandeira capturada fica travada: o inimigo nao retoma nem disputa
    Hero& e = s.w.heroes[2];
    e.body.pos = f; e.invuln = 30;
    h.body.pos = Vec2(5 * TILE, 20 * TILE);
    stepN(s, 30 * 15);
    CHECK(!s.w.flags[0].contested);
    CHECK(s.w.flags[0].owner == 0);
    // a bandeira do centro so pode ser capturada por quem ja tem a bandeira anterior da linha
    CHECK(simx::canCapture(s.w, 1, 0));
    CHECK(!simx::canCapture(s.w, 1, 1));
    CHECK(simx::canCapture(s.w, 2, 1));
    return ok;
}

TEST(economy_income) {
    bool ok = true;
    Sim s;
    CHECK(initSim(s, GameMode::CastleWar, "vale", 4));
    float g0 = s.w.heroes[0].gold, s0 = s.w.teams[0].supplies;
    stepN(s, 30 * 10);
    float g1 = s.w.heroes[0].gold, s1 = s.w.teams[0].supplies;
    CHECK(absf(g1 - g0 - 10.f * s.w.bal->goldPerSec) < 0.6f);  // 2/s sem territorios
    CHECK(s1 - s0 >= 9.5f && s1 - s0 <= 10.5f);   // 1/s na base
    s.w.flags[0].owner = 0;
    float g2 = s.w.heroes[0].gold;
    stepN(s, 30 * 10);
    CHECK(s.w.heroes[0].gold - g2 >= 10.f * (s.w.bal->goldPerSec + s.w.bal->goldPerFlag) - 0.6f);        // +1/s por posto
    return ok;
}

TEST(shop_rules) {
    bool ok = true;
    Sim s;
    CHECK(initSim(s, GameMode::CastleWar, "vale", 4));
    Hero& h = s.w.heroes[0];
    const Balance& b = *s.w.bal;
    h.body.pos = s.w.map->castles[0].spawn;
    const int sword = IL_SWORD * 3, shield = IL_SHIELD * 3;
    h.gold = 100;
    CHECK(!simx::buyItem(s.w, 0, sword));                    // sem ouro
    h.gold = float(b.items.cost[2]);
    float atk = simx::heroAttack(s.w, h);
    CHECK(simx::buyItem(s.w, 0, sword));
    CHECK(simx::heroAttack(s.w, h) > atk * 1.05f);
    CHECK(!simx::buyItem(s.w, 0, sword));                    // ja tem
    CHECK(simx::buyItem(s.w, 0, sword + 2));                 // sobe de nivel pagando a diferenca
    CHECK(h.gold == 0 && h.items[0] == sword + 2 && h.items[1] == NO_ITEM);
    CHECK(simx::sellItem(s.w, 0, 0) && absf(h.gold - float(b.items.cost[2]) * b.items.sell) < 0.1f);
    h.gold = 5000;
    float hp = h.maxHp;
    CHECK(simx::buyItem(s.w, 0, shield + 2) && h.maxHp > hp + 40.f);
    CHECK(simx::buyItem(s.w, 0, sword) && simx::buyItem(s.w, 0, IL_ORB * 3) && simx::buyItem(s.w, 0, IL_BOOTS * 3 + 1));
    CHECK(!simx::buyItem(s.w, 0, IL_DAGGER * 3));            // mochila cheia
    CHECK(simx::buyItem(s.w, 0, sword + 1));                 // mas subir de nivel cabe
    h.body.pos = s.w.map->castles[1].spawn;
    CHECK(!simx::buyItem(s.w, 0, sword + 2));                // longe do castelo
    h.state = HeroState::Dead;
    CHECK(simx::buyItem(s.w, 0, sword + 2));                 // morto pode comprar
    for (int c = 0; c < CL_COUNT; c++) {                     // a lista recomendada sempre termina com 4 itens no topo
        uint8_t it[ITEM_SLOTS] = {NO_ITEM, NO_ITEM, NO_ITEM, NO_ITEM};
        for (int k = 0; k < 40; k++) {
            int n = simx::nextItem(b, GameMode::CastleWar, c, it);
            if (n < 0) break;
            int sl = simx::itemSlotOfLine(it, n / 3);
            for (int i = 0; sl < 0 && i < ITEM_SLOTS; i++) if (it[i] == NO_ITEM) sl = i;
            it[sl] = uint8_t(n);
        }
        for (uint8_t x : it) CHECK(x != NO_ITEM && x % 3 == 2);
    }
    return ok;
}

TEST(troops_advance_and_fight) {
    bool ok = true;
    Sim s;
    CHECK(initSim(s, GameMode::CastleWar, "vale", 4));
    s.w.settings.freeWaves = false;
    for (auto& h : s.w.heroes) h.body.pos = Vec2(4 * TILE, 20 * TILE);
    for (int t = 2; t < 4; t++) s.w.heroes[t].body.pos = s.w.map->castles[1].spawn;
    simx::spawnUnit(s.w, UT_KNIGHT, 0, -1, s.w.map->castles[0].barracks);
    float x0 = 0;
    for (auto& u : s.w.units) if (u.active) x0 = u.body.pos.x;
    stepN(s, 30 * 12);
    float x1 = 0;
    for (auto& u : s.w.units) if (u.active && u.team == 0) x1 = std::max(x1, u.body.pos.x);
    CHECK(x1 > x0 + 300);  // avancou pelo mapa
    return ok;
}

// Sem herois em campo, uma tropa de cada equipe deve atravessar o mapa ate o portao inimigo
static bool unitReachesGate(const std::string& map, GameMode mode, int team, int type) {
    Sim s;
    if (!initSim(s, mode, map, 0, 9)) return false;
    s.w.settings.freeWaves = false;
    for (auto& h : s.w.heroes) h.active = false;
    for (auto& st : s.w.structs) if (st.active && st.type == ST_CTOWER) st.active = false;
    int u = simx::spawnUnit(s.w, type, team, -1, s.w.map->castles[size_t(s.w.teams[team].castle)].barracks);
    int et = simx::enemyTargetTeam(s.w, team, s.w.units[u].body.pos.x);
    // as bandeiras do caminho ja sao da equipe, para ir direto ao portao
    for (int f = 0; f < s.w.numFlags; f++) s.w.flags[f].owner = uint8_t(team);
    float best = 1e9f;
    Vec2 gate;
    for (auto& st : s.w.structs) if (st.active && st.team == et && st.type == ST_GATE) gate = st.pos;
    int ticks = 0;
    for (; ticks < 30 * 120; ticks++) {
        s.step(); s.w.feed.clear();
        if (!s.w.units[u].active) break;
        // castelo do meio tem dois portoes: vale qualquer um
        for (auto& st : s.w.structs)
            if (st.active && st.team == et && st.type == ST_GATE)
                best = std::min(best, absf(s.w.units[u].body.pos.x - st.pos.x) + absf(s.w.units[u].body.pos.y - st.pos.y));
        if (best < 40) break;
    }
    if (best >= 40)
        std::printf("  %s: tropa %d da equipe %d parou em (%.0f,%.0f); portao em (%.0f,%.0f)\n", map.c_str(), type, team,
                    s.w.units[u].body.pos.x, s.w.units[u].body.pos.y, gate.x, gate.y);
    return best < 40;
}

TEST(units_reach_enemy_gates) {
    bool ok = true;
    for (int t = 0; t < 2; t++) {
        CHECK(unitReachesGate("vale", GameMode::CastleWar, t, UT_KNIGHT));
        CHECK(unitReachesGate("floresta", GameMode::CastleWar, t, UT_SOLDIER));
    }
    for (int t = 0; t < 4; t++) CHECK(unitReachesGate("ruinas", GameMode::FourKingdoms, t, UT_SOLDIER));
    return ok;
}

TEST(build_rules_and_completion) {
    bool ok = true;
    Sim s;
    CHECK(initSim(s, GameMode::CastleWar, "vale", 4));
    Hero& h = s.w.heroes[0];
    const Map& m = *s.w.map;
    int flagSpot = -1, castleSpot = -1;
    for (size_t i = 0; i < m.spots.size(); i++) {
        if (m.spots[i].flag == 0 && flagSpot < 0) flagSpot = int(i);
        if (m.spots[i].castle && m.spots[i].team == 0 && castleSpot < 0) castleSpot = int(i);
    }
    CHECK(flagSpot >= 0 && castleSpot >= 0);
    h.body.pos = m.spots[size_t(flagSpot)].pos;
    int fail = 0;
    CHECK(!simx::buildAt(s.w, 0, ST_ARCHERTOWER, &fail));
    CHECK(fail == BF_TERRITORY);  // bandeira ainda neutra
    s.w.flags[0].owner = 0;
    s.w.teams[0].supplies = 10;
    CHECK(!simx::buildAt(s.w, 0, ST_ARCHERTOWER, &fail));
    CHECK(fail == BF_SUPPLIES);
    s.w.teams[0].supplies = 500;
    CHECK(!simx::buildAt(s.w, 0, ST_REINFGATE, &fail));
    CHECK(fail == BF_CASTLE_ONLY);
    CHECK(simx::buildAt(s.w, 0, ST_ARCHERTOWER, &fail));
    CHECK(!simx::buildAt(s.w, 0, ST_BARRICADE, &fail));
    CHECK(fail == BF_OCCUPIED);
    int si = simx::spotStructure(s.w, flagSpot);
    CHECK(si >= 0 && !s.w.structs[si].built);
    stepN(s, int(9 * SIM_HZ));
    CHECK(s.w.structs[si].built);
    CHECK(h.stats.builds == 1);
    // engenheiro constroi mais rapido
    h.cls = CL_DANYEL;
    h.body.pos = m.spots[size_t(castleSpot)].pos;
    CHECK(simx::buildAt(s.w, 0, ST_REINFGATE, &fail));
    int ri = simx::spotStructure(s.w, castleSpot);
    stepN(s, int(7 * SIM_HZ));
    CHECK(ri >= 0 && s.w.structs[ri].built);  // 12 s / 2 = 6 s
    return ok;
}

TEST(structure_destroy_and_repair) {
    bool ok = true;
    Sim s;
    CHECK(initSim(s, GameMode::CastleWar, "vale", 4));
    int gate = -1;
    for (int i = 0; i < MAX_STRUCTS; i++) if (s.w.structs[i].active && s.w.structs[i].type == ST_GATE && s.w.structs[i].team == 1) gate = i;
    CHECK(gate >= 0);
    simx::DmgInfo d; d.amount = 400; d.team = 0; d.srcHero = 0; d.srcX = s.w.structs[gate].pos.x;
    simx::damageStruct(s.w, gate, d);
    // inicio da partida: castelo fortificado recebe so fortifyMult do dano
    CHECK(absf(s.w.structs[gate].hp - (gContent.bal.gateHp - 400.f * gContent.bal.fortifyMult)) < 0.5f);
    // reparo: heroi da equipe 1 segurando L1 ao lado
    Hero& r = s.w.heroes[2];
    r.body.pos = Vec2(s.w.structs[gate].pos.x - 14, s.w.structs[gate].pos.y);
    InputCmd hold; hold.buttons = BTN_INTERACT;
    float beforeRepair = s.w.structs[gate].hp;
    for (int i = 0; i < 60; i++) { hold.seq++; s.setInput(2, hold); s.step(); s.w.feed.clear(); }
    CHECK(s.w.structs[gate].hp > beforeRepair + 20.f);
    d.amount = 5000;
    simx::damageStruct(s.w, gate, d);
    CHECK(!s.w.structs[gate].active);
    CHECK(s.w.heroes[0].stats.destroys == 1);
    return ok;
}

TEST(victory_by_core) {
    bool ok = true;
    Sim s;
    CHECK(initSim(s, GameMode::CastleWar, "vale", 4));
    int core = s.w.teams[1].coreStruct;
    simx::DmgInfo d; d.amount = 99999; d.team = 0; d.srcHero = 0;
    simx::damageStruct(s.w, core, d);
    s.step();
    CHECK(s.ended());
    CHECK(s.w.winner == 0);
    return ok;
}

TEST(ffa_last_core_wins) {
    bool ok = true;
    Sim s;
    CHECK(initSim(s, GameMode::FourKingdoms, "ruinas", 4));
    for (int t : {1, 2}) {
        simx::DmgInfo d; d.amount = 99999; d.team = 3; d.srcHero = 3;
        simx::damageStruct(s.w, s.w.teams[t].coreStruct, d);
    }
    s.step();
    CHECK(!s.ended());
    CHECK(s.w.teams[1].eliminated && s.w.teams[2].eliminated);
    CHECK(s.w.heroes[1].state == HeroState::Eliminated);
    simx::DmgInfo d; d.amount = 99999; d.team = 3; d.srcHero = 3;
    simx::damageStruct(s.w, s.w.teams[0].coreStruct, d);
    s.step();
    CHECK(s.ended() && s.w.winner == 3);
    return ok;
}

TEST(timeout_score_and_sudden_death) {
    bool ok = true;
    Sim s;
    MatchSettings ms = botSettings(GameMode::CastleWar, "vale", 4);
    ms.timeLimitMin = 5;
    std::string err;
    CHECK(s.init(ms, gContent.find("vale"), &gContent.bal, 3, err));
    s.w.timeLeft = 0.05f;
    stepN(s, 3);
    CHECK(s.w.state == MatchState::SuddenDeath);  // empate exato
    s.w.flags[0].owner = 1;
    s.w.teams[1].flags = 1;
    stepN(s, 2);
    CHECK(s.ended() && s.w.winner == 1);
    return ok;
}

// ------------------------------------------------------------------ partidas completas com IA

static bool fullMatch(GameMode mode, const std::string& map, int minutes, Difficulty diff, uint32_t seed, double* simSec, uint8_t* winner) {
    Sim s;
    MatchSettings ms = botSettings(mode, map, 0);
    ms.difficulty = diff;
    ms.timeLimitMin = minutes;
    std::string err;
    if (!s.init(ms, gContent.find(map), &gContent.bal, seed, err)) { std::printf("  %s\n", err.c_str()); return false; }
    int maxTicks = int((minutes * 60 + 130) * SIM_HZ);
    for (int i = 0; i < maxTicks && !s.ended(); i++) { s.step(); s.w.feed.clear(); }
    *simSec = s.w.time;
    *winner = s.w.winner;
    int caps = 0;
    for (auto& h : s.w.heroes) caps += h.stats.captures;
    if (caps == 0) std::printf("  aviso: nenhuma captura em %s/%s\n", map.c_str(), modeMapTag(mode));
    return s.ended();
}

TEST(full_match_castle_vale) {
    bool ok = true;
    double t; uint8_t w;
    CHECK(fullMatch(GameMode::CastleWar, "vale", 15, Difficulty::Normal, 11, &t, &w));
    std::printf("  vencedor %d em %.0f s\n", w, t);
    return ok;
}
TEST(full_match_duel_floresta) {
    bool ok = true;
    double t; uint8_t w;
    CHECK(fullMatch(GameMode::Duel, "floresta", 10, Difficulty::Hard, 12, &t, &w));
    std::printf("  vencedor %d em %.0f s\n", w, t);
    return ok;
}
TEST(full_match_ffa_ruinas) {
    bool ok = true;
    double t; uint8_t w;
    CHECK(fullMatch(GameMode::FourKingdoms, "ruinas", 15, Difficulty::Normal, 13, &t, &w));
    std::printf("  vencedor %d em %.0f s\n", w, t);
    return ok;
}
TEST(full_match_coop_easy) {
    bool ok = true;
    double t; uint8_t w;
    CHECK(fullMatch(GameMode::Coop, "vale", 10, Difficulty::Easy, 14, &t, &w));
    std::printf("  vencedor %d em %.0f s\n", w, t);
    return ok;
}

TEST(sim_performance_budget) {
    bool ok = true;
    Sim s;
    CHECK(initSim(s, GameMode::FourKingdoms, "ruinas", 0, 21));
    for (auto& h : s.w.heroes) h.gold = 999;
    auto t0 = std::chrono::steady_clock::now();
    int ticks = 30 * 120;
    int maxUnits = 0;
    for (int i = 0; i < ticks; i++) {
        s.step(); s.w.feed.clear();
        int n = 0; for (auto& u : s.w.units) n += u.active;
        maxUnits = std::max(maxUnits, n);
    }
    double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count() / ticks;
    std::printf("  %.3f ms por tick no PC (max %d tropas)\n", ms, maxUnits);
    CHECK(ms < 2.0);  // folga ampla para o RK3326 (orcamento de 33 ms)
    return ok;
}

// ------------------------------------------------------------------ snapshot e protocolo

TEST(snapshot_roundtrip) {
    bool ok = true;
    Sim s;
    CHECK(initSim(s, GameMode::CastleWar, "vale", 0, 5));
    stepN(s, 30 * 60);
    Snapshot a;
    buildSnapshot(s.w, a, true);
    ByteWriter w;
    writeSnapshot(a, w);
    Snapshot b;
    ByteReader r(w.buf.data(), w.buf.size());
    CHECK(readSnapshot(r, b));
    CHECK(b.tick == a.tick && b.units.size() == a.units.size() && b.structs.size() == a.structs.size());
    for (int i = 0; i < MAX_HEROES; i++) {
        CHECK(b.heroes[i].active == a.heroes[i].active);
        CHECK(absf(b.heroes[i].x - a.heroes[i].x) < 0.01f);
        CHECK(b.heroes[i].hp == a.heroes[i].hp);
    }
    for (size_t i = 0; i < a.units.size(); i++) CHECK(absf(a.units[i].x - b.units[i].x) <= 0.25f);
    std::printf("  snapshot com %zu tropas e %zu estruturas: %zu bytes\n", a.units.size(), a.structs.size(), w.size());
    CHECK(w.size() < 4000);
    return ok;
}

TEST(snapshot_rejects_garbage) {
    bool ok = true;
    Rng rng(99);
    int accepted = 0;
    for (int k = 0; k < 2000; k++) {
        std::vector<uint8_t> junk(size_t(rng.irange(0, 600)));
        for (auto& c : junk) c = uint8_t(rng.next());
        ByteReader r(junk.data(), junk.size());
        Snapshot s;
        if (readSnapshot(r, s)) accepted++;
    }
    CHECK(accepted == 0);
    // truncado
    Sim sim;
    CHECK(initSim(sim, GameMode::CastleWar, "vale", 0, 5));
    Snapshot a; buildSnapshot(sim.w, a, false);
    ByteWriter w; writeSnapshot(a, w);
    for (size_t cut : {size_t(1), w.size() / 2, w.size() - 1}) {
        ByteReader r(w.buf.data(), cut);
        Snapshot s;
        CHECK(!readSnapshot(r, s));
    }
    if (w.size() > 73) {
        auto badCls = w.buf;
        badCls[23] = uint8_t(CL_COUNT);
        ByteReader rc(badCls.data(), badCls.size());
        Snapshot sc;
        CHECK(!readSnapshot(rc, sc));
        auto badPending = w.buf;
        badPending[71] = uint8_t(CL_COUNT);   // +5 bytes: actTime u16, estados e cargas (protocolo 7)
        ByteReader rp(badPending.data(), badPending.size());
        Snapshot sp;
        CHECK(!readSnapshot(rp, sp));
    }
    return ok;
}

// ------------------------------------------------------------------ boss neutro (Colosso de Basalto)

static bool feedHas(const std::vector<GameEvent>& f, uint8_t type) {
    for (auto& e : f) if (e.type == type) return true;
    return false;
}

TEST(boss_colossus_event) {
    bool ok = true;
    const auto& bd = gContent.bal.boss;
    Sim s;
    CHECK(initSim(s, GameMode::CastleWar, "vale", 0, 11));
    World& w = s.w;
    // nasce proporcional a duracao: 8 min em 15; 160 s em 5 min; sem limite usa o valor fixo
    CHECK(w.map->hasBoss);
    CHECK(w.boss.phase == BP_WAITING && absf(w.boss.nextSpawn - 480.f) < 1.f);
    int saved = w.settings.timeLimitMin;
    w.settings.timeLimitMin = 5;  CHECK(absf(simx::bossSpawnTime(w) - 160.f) < 1.f);
    w.settings.timeLimitMin = 10; CHECK(absf(simx::bossSpawnTime(w) - 320.f) < 1.f);
    w.settings.timeLimitMin = 0;  CHECK(absf(simx::bossSpawnTime(w) - bd.unlimitedSpawn) < 1.f);
    w.settings.timeLimitMin = saved;
    // aviso e despertar
    w.boss.nextSpawn = w.time + bd.warn + 0.5f;
    std::vector<GameEvent> fe;
    for (int i = 0; i < int((bd.warn + 1.f) * 30); i++) { s.step(); fe.insert(fe.end(), w.feed.begin(), w.feed.end()); w.feed.clear(); }
    CHECK(feedHas(fe, EV_BOSS_WARN) && feedHas(fe, EV_BOSS_SPAWN));
    CHECK(w.boss.alive() && w.boss.maxHp >= bd.hp);
    // estado vai no snapshot (online)
    Snapshot a; buildSnapshot(w, a, false);
    ByteWriter bw; writeSnapshot(a, bw);
    Snapshot b; ByteReader br(bw.buf.data(), bw.buf.size());
    CHECK(readSnapshot(br, b));
    CHECK(b.boss.phase == BP_ALIVE && b.boss.maxHp == a.boss.maxHp && absf(b.boss.x - w.boss.pos.x) <= 0.25f);
    // abandonado na arena: volta a se curar
    for (auto& h : w.heroes) if (h.active) { h.state = HeroState::Dead; h.respawn = 1000; }
    for (auto& u : w.units) u.active = false;
    simx::DmgInfo d; d.team = 1; d.amount = w.boss.maxHp * 0.5f;
    CHECK(simx::damageBoss(w, d));
    float hurt = w.boss.hp;
    stepN(s, int((bd.resetDelay + 3.f) * 30));
    CHECK(w.boss.hp > hurt + 1.f);
    // golpe final: bencao para a equipe de quem matou
    int gate = -1;
    for (int i = 0; i < MAX_STRUCTS; i++) if (w.structs[i].active && w.structs[i].type == ST_GATE && w.structs[i].team == 1) gate = i;
    CHECK(gate >= 0);
    simx::DmgInfo g; g.team = 0; g.amount = 50;
    float h0 = w.structs[gate].hp; simx::damageStruct(w, gate, g); float plain = h0 - w.structs[gate].hp;
    w.boss.resetting = false;
    d.team = 0; d.srcHero = 0; d.amount = w.boss.hp + 10;
    CHECK(simx::damageBoss(w, d));
    CHECK(w.boss.phase == BP_DEAD && feedHas(w.feed, EV_BOSS_KILL));
    CHECK(absf(w.teams[0].bossBuff - bd.buffTime) < 0.01f && w.teams[1].bossBuff <= 0);
    CHECK(w.boss.nextSpawn > w.time);   // ainda ha partida: volta mais tarde
    h0 = w.structs[gate].hp; simx::damageStruct(w, gate, g); float buffed = h0 - w.structs[gate].hp;
    CHECK(absf(buffed - plain * bd.buffStructMult) < 0.5f);
    w.feed.clear();
    stepN(s, int((bd.buffTime + 1.f) * 30));
    CHECK(w.teams[0].bossBuff <= 0);
    // treino nao tem boss
    Sim t;
    CHECK(initSim(t, GameMode::Training, "vale", 1, 3));
    CHECK(t.w.boss.phase == BP_OFF);
    return ok;
}

TEST(boss_bots_contest) {
    // a simulacao e caotica: um ajuste pequeno (ex.: recarga do dash) muda o rumo de uma partida.
    // Por isso olha 3 sementes e exige que os bots machuquem o chefe na maioria delas.
    bool ok = true;
    int good = 0;
    for (uint32_t seed : {4u, 5u, 6u}) {
        Sim s;
        CHECK(initSim(s, GameMode::CastleWar, "vale", 0, seed));
        stepN(s, 30 * 60);
        s.w.boss.nextSpawn = s.w.time + 0.1f;
        float minHp = 1e9f;
        for (int i = 0; i < 30 * 150 && s.w.boss.phase != BP_DEAD; i++) {
            s.step(); s.w.feed.clear();
            if (s.w.boss.alive()) minHp = std::min(minHp, s.w.boss.hp / s.w.boss.maxHp);
        }
        std::printf("  boss (semente %u): fase %d, menor vida %.0f%%\n", seed, s.w.boss.phase, s.w.boss.phase == BP_DEAD ? 0.f : minHp * 100.f);
        if (s.w.boss.phase == BP_DEAD || minHp < 0.8f) good++;
    }
    CHECK(good >= 2);
    return ok;
}

TEST(settings_lobby_serialization) {
    bool ok = true;
    MatchSettings ms = botSettings(GameMode::FourKingdoms, "ruinas", 2);
    ByteWriter w; writeSettings(ms, w);
    MatchSettings back;
    ByteReader r(w.buf.data(), w.buf.size());
    CHECK(readSettings(r, back));
    CHECK(back.mode == GameMode::FourKingdoms && back.mapId == "ruinas" && back.slots[3].team == 3 && back.slots[1].name == "T1");
    LobbyState l; l.roomName = "Sala"; l.slots[0].kind = SlotKind::Human; l.slots[0].name = "Ana"; l.slots[2].kind = SlotKind::Bot;
    ByteWriter w2; writeLobby(l, w2);
    LobbyState l2; ByteReader r2(w2.buf.data(), w2.buf.size());
    CHECK(readLobby(r2, l2));
    CHECK(l2.roomName == "Sala" && l2.slots[0].name == "Ana" && l2.slots[2].kind == SlotKind::Bot);
    w2.buf[w2.buf.size() - 7] = 9;  // equipe invalida no ultimo slot
    LobbyState l3; ByteReader r3(w2.buf.data(), w2.buf.size());
    CHECK(!readLobby(r3, l3));
    return ok;
}

// ------------------------------------------------------------------ online (mestre + sala dedicada)

TEST(online_master_packets) {
    bool ok = true;
    const uint32_t nonce = 0x12345678u;

    ByteWriter ask;
    CHECK(masterWriteDiscover(ask, PW_PROTOCOL, nonce));
    ByteReader ra(ask.buf.data(), ask.buf.size());
    CHECK(ra.u32() == 0x44515750u);
    CHECK(ra.u16() == PW_PROTOCOL);
    CHECK(ra.u32() == nonce);
    CHECK(ra.ok && ra.atEnd());

    ByteWriter cr;
    CHECK(masterWriteCreate(cr, PW_PROTOCOL, nonce, "Sala Online", "Ana", uint8_t(GameMode::CastleWar), "vale", 15, 1));
    ByteReader rc(cr.buf.data(), cr.buf.size());
    CHECK(rc.u32() == 0x43515750u);
    CHECK(rc.u16() == PW_PROTOCOL);
    CHECK(rc.u32() == nonce);
    CHECK(rc.str(32) == "Sala Online");
    CHECK(rc.str(32) == "Ana");
    CHECK(rc.u8() == uint8_t(GameMode::CastleWar));
    CHECK(rc.str(32) == "vale");
    CHECK(rc.u8() == 15);
    CHECK(rc.u8() == 1);
    CHECK(rc.ok && rc.atEnd());

    ByteWriter rep;
    rep.u32(0x52515750u); rep.u16(PW_PROTOCOL); rep.u32(nonce);
    rep.str("Sala Online"); rep.str("Ana"); rep.str("vale");
    rep.u8(2); rep.u8(4); rep.u8(uint8_t(GameMode::CastleWar)); rep.u8(0); rep.u16(48201);
    RoomInfo info;
    CHECK(masterParseReply(rep.buf.data(), rep.buf.size(), info, PW_PROTOCOL));
    CHECK(info.roomName == "Sala Online" && info.hostName == "Ana" && info.mapId == "vale");
    CHECK(info.players == 2 && info.maxPlayers == 4 && info.port == 48201 && info.inMatch == 0);
    std::vector<uint8_t> trunc(rep.buf.begin(), rep.buf.end() - 1);
    RoomInfo badInfo;
    CHECK(!masterParseReply(trunc.data(), trunc.size(), badInfo, PW_PROTOCOL));
    CHECK(!masterParseReply(rep.buf.data(), rep.buf.size(), badInfo, PW_PROTOCOL + 1));

    ByteWriter er;
    er.u32(0x58515750u); er.u16(PW_PROTOCOL); er.u32(nonce); er.u8(ME_FULL); er.str("servidor cheio");
    uint8_t reason = 0; std::string msg;
    CHECK(masterParseError(er.buf.data(), er.buf.size(), reason, msg));
    CHECK(reason == ME_FULL && msg == "servidor cheio");
    trunc.assign(er.buf.begin(), er.buf.end() - 1);
    CHECK(!masterParseError(trunc.data(), trunc.size(), reason, msg));

    ByteWriter stat;
    stat.u32(0x41515750u); stat.u16(PW_PROTOCOL); stat.u32(nonce);
    stat.str(PW_SERVER_VERSION); stat.u16(3); stat.u16(7); stat.str("Servidor de teste");
    MasterStatus st;
    CHECK(masterParseStatus(stat.buf.data(), stat.buf.size(), st));
    CHECK(st.version == PW_SERVER_VERSION && st.rooms == 3 && st.players == 7 && st.motd == "Servidor de teste");
    trunc.assign(stat.buf.begin(), stat.buf.end() - 1);
    CHECK(!masterParseStatus(trunc.data(), trunc.size(), st));

    std::vector<std::string> badWords = {"palavra"};
    CHECK(sanitizeName("  Sala Limpa ", badWords) == "Sala Limpa");
    CHECK(sanitizeName("PALAVRA ruim", badWords).empty());
    CHECK(sanitizeName(std::string(40, 'x'), badWords).size() == 20);
    return ok;
}

TEST(online_server_create_list_and_limit) {
    bool ok = true;
    std::string logPath = joinPath(gBase, "builds/test_online_server.log");
    makeDirs(joinPath(gBase, "builds"));
    std::remove(logPath.c_str());

    ServerConfig cfg;
    cfg.masterPort = 48200;
    cfg.firstRoomPort = 48201;
    cfg.maxRooms = 4;
    cfg.motd = "Servidor de teste";
    cfg.logFile = logPath;
    RoomServer server;
    std::string err;
    CHECK(server.init(gBase, cfg, err));
    if (!server.roomCount()) return ok;

    MasterClient mc;
    RoomInfo room;
    uint8_t reason = 0;
    std::string msg, netErr;
    CHECK(mc.createRoom("127.0.0.1", cfg.masterPort, PW_PROTOCOL, "Sala Online", "Ana",
                        uint8_t(GameMode::CastleWar), "vale", 15, 1, room, reason, msg, netErr, 1.0));
    CHECK(room.port == cfg.firstRoomPort && room.roomName == "Sala Online" && room.hostName == "Ana");
    CHECK(server.roomCount() == 1);
    CHECK(server.playerCount() == 0);

    CHECK(!mc.createRoom("127.0.0.1", cfg.masterPort, PW_PROTOCOL, "", "Ana",
                         uint8_t(GameMode::CastleWar), "vale", 15, 1, room, reason, msg, netErr, 1.0));
    CHECK(reason == ME_NAME);

    DiscoveryClient dc;
    CHECK(dc.startTarget("127.0.0.1", cfg.masterPort));
    bool listed = false;
    for (int i = 0; i < 30 && !listed; i++) {
        if (i % 10 == 0) dc.ping();
        server.poll();
        dc.poll();
        for (auto& r : dc.rooms) if (r.roomName == "Sala Online" && r.port == cfg.firstRoomPort) listed = true;
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    CHECK(listed);

    MasterStatus st;
    CHECK(mc.status("127.0.0.1", cfg.masterPort, PW_PROTOCOL, st, netErr, 1.0));
    CHECK(st.version == PW_SERVER_VERSION && st.rooms == 1 && st.motd == "Servidor de teste");

    for (int i = 0; i < 2; i++) {
        std::string name = "Sala " + std::to_string(i + 2);
        CHECK(mc.createRoom("127.0.0.1", cfg.masterPort, PW_PROTOCOL, name, "Ana",
                            uint8_t(GameMode::CastleWar), "vale", 15, 1, room, reason, msg, netErr, 1.0));
    }
    CHECK(server.roomCount() == 3);
    CHECK(!mc.createRoom("127.0.0.1", cfg.masterPort, PW_PROTOCOL, "Quarta Sala", "Ana",
                         uint8_t(GameMode::CastleWar), "vale", 15, 1, room, reason, msg, netErr, 1.0));
    CHECK(reason == ME_LIMIT);
    CHECK(!mc.createRoom("127.0.0.1", cfg.masterPort, PW_PROTOCOL + 1, "Sala Versao", "Ana",
                         uint8_t(GameMode::CastleWar), "vale", 15, 1, room, reason, msg, netErr, 1.0));
    CHECK(reason == ME_VERSION);
    server.shutdown();
    return ok;
}

TEST(online_alone_gets_bots) {
    // uma pessoa sozinha na sala do servidor: depois de 20 s as vagas viram bots e da para comecar, ate na Arena
    bool ok = true;
    for (GameMode m : {GameMode::Arena, GameMode::CastleWar}) {
        HostSession host;
        std::string err;
        CHECK(host.initDedicated(&gContent, "Sala", 48231, 0, err));
        host.configure(m, m == GameMode::Arena ? "arena" : "vale", 10, Difficulty::Normal);
        ClientSession a;
        CHECK(a.connect(&gContent, "127.0.0.1", 48231, "Ana", 0, 0, err));
        LocalInput empty;
        auto pump = [&](int n, double hostDt) {
            for (int i = 0; i < n; i++) {
                host.update(hostDt, empty);
                a.update(0.01, empty);
                std::this_thread::sleep_for(std::chrono::milliseconds(10));
            }
        };
        pump(100, 0.01);
        CHECK(host.lobby.playerCount() == 1);
        pump(20, 0.5);   // 10 s: ainda esperando gente
        int bots = 0;
        for (auto& s : host.lobby.slots) bots += s.kind == SlotKind::Bot;
        CHECK(bots == 0);
        pump(25, 0.5);
        pump(20, 0.01);
        bots = 0;
        int team[4] = {0, 0, 0, 0};
        for (auto& s : host.lobby.slots) { bots += s.kind == SlotKind::Bot; if (s.team < 4) team[s.team]++; }
        CHECK(bots == 3);
        if (m == GameMode::CastleWar) CHECK(team[0] == 2 && team[1] == 2);
        a.setLobbyChoice(a.lobby.slots[a.localSlot].team, CL_ELYEL, true);
        a.requestStart();
        pump(60, 0.01);
        CHECK(host.phase == Session::Phase::Match);
    }
    return ok;
}

TEST(online_dedicated_owner_and_return) {
    bool ok = true;
    HostSession host;
    std::string err;
    CHECK(host.initDedicated(&gContent, "Sala Online", 48220, 0, err));
    CHECK(host.localSlot == -1 && host.ownerSlot() == -1);

    LocalInput empty;
    auto a = std::make_unique<ClientSession>();
    auto b = std::make_unique<ClientSession>();
    std::unique_ptr<ClientSession> c;
    CHECK(a->connect(&gContent, "127.0.0.1", 48220, "Ana", 0, 0, err));
    CHECK(b->connect(&gContent, "127.0.0.1", 48220, "Bruno", 0, 0, err));
    auto pump = [&](double sec) {
        double t = 0;
        while (t < sec) {
            host.update(0.01, empty);
            if (a) a->update(0.01, empty);
            if (b) b->update(0.01, empty);
            if (c) c->update(0.01, empty);
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
            t += 0.01;
        }
    };
    pump(1.5);
    CHECK(host.lobby.playerCount() == 2);
    CHECK(host.ownerSlot() == 0);
    CHECK(a->isOwner() && !b->isOwner());

    a.reset();
    pump(2.0);
    CHECK(host.ownerSlot() == 1);
    CHECK(b->isOwner());

    c = std::make_unique<ClientSession>();
    CHECK(c->connect(&gContent, "127.0.0.1", 48220, "Carlos", 0, 0, err));
    pump(1.0);
    CHECK(host.lobby.playerCount() == 2);
    CHECK(c->localSlot == 0);

    c->configureRoom(GameMode::CastleWar, "vale", 20, Difficulty::Hard);
    pump(0.5);
    CHECK(host.lobby.timeLimit == 10);
    b->configureRoom(GameMode::CastleWar, "vale", 10, Difficulty::Easy);
    pump(0.5);
    CHECK(host.lobby.timeLimit == 10 && host.lobby.difficulty == Difficulty::Easy);

    int cslot = c->localSlot;
    b->kickPlayer(cslot);
    pump(1.0);
    CHECK(host.lobby.slots[cslot].kind == SlotKind::Empty);

    b->setSlotKindRequest(0, SlotKind::Bot);
    b->setLobbyChoice(1, CL_YOHANN, true);
    pump(0.8);
    std::string why;
    CHECK(host.canStart(why));
    b->requestStart();
    pump(1.0);
    CHECK(host.phase == Session::Phase::Match && b->phase == Session::Phase::Match);

    host.sim.w.state = MatchState::Ended;
    for (int i = 0; i < 45; i++) {
        host.update(0.5, empty);
        b->update(0.5, empty);
    }
    CHECK(host.phase == Session::Phase::Lobby);
    CHECK(b->backToLobby || b->phase == Session::Phase::Lobby);
    CHECK(host.lobby.slots[0].kind == SlotKind::Bot);
    CHECK(host.lobby.slots[1].ready == 0);

    host.shutdown();
    return ok;
}

// ------------------------------------------------------------------ salvamento

TEST(daily_and_skins) {
    bool ok = true;
    Stats s;
    dailyRefresh(s, 20261231);
    DailyMatch big;
    big.won = big.arena = big.castle = true;
    big.kills = big.assists = big.destroys = big.captures = big.builds = 50;
    int xp = 0, mask = 0, total = 0;
    for (int n = 0; n < 24; n++) { big.hero = n % 8; mask |= dailyAdd(s, big, xp); total += xp; }
    CHECK(mask == 15 && s.dailyStreak == 1 && s.dailyTotal == 3);
    CHECK(total == 3 * DAILY_XP + DAILY_BONUS_XP);
    CHECK(dailyAdd(s, big, xp) == 0 && xp == 0);   // nao paga duas vezes
    dailyRefresh(s, 20270101);                     // virada de ano ainda e "dia seguinte"
    CHECK(s.dailyStreak == 1 && !dailyDone(s, 0) && !dailyDone(s, 1) && !dailyDone(s, 2));
    for (int n = 0; n < 24; n++) { big.hero = n % 8; dailyAdd(s, big, xp); }
    CHECK(s.dailyStreak == 2);
    dailyRefresh(s, 20270105);                     // pulou dias: zera a sequencia
    CHECK(s.dailyStreak == 0);
    CHECK(skinUnlocked(s, 0, 0) && !skinUnlocked(s, 0, 1));
    s.heroXp[0] = masteryNeed(10);
    CHECK(skinUnlocked(s, 0, 5) && !skinUnlocked(s, 1, 1) && !skinUnlocked(s, 0, 6));
    return ok;
}

TEST(save_roundtrip_and_corruption) {
    bool ok = true;
    std::string dir = joinPath(gBase, "builds/test_save");
    makeDirs(dir);
    Settings st; st.name = "Murilo"; st.musicVol = 33; st.lang = "en"; st.buttons[GA_JUMP] = 3;
    Stats ss; ss.matches = 4; ss.wins = 2; ss.achievements = 5;
    CHECK(saveSettings(dir, st));
    CHECK(saveStats(dir, ss));
    Settings st2; Stats ss2; std::string warn;
    CHECK(loadSave(dir, st2, ss2, warn));
    CHECK(st2.name == "Murilo" && st2.musicVol == 33 && st2.lang == "en" && st2.buttons[GA_JUMP] == 3);
    CHECK(ss2.matches == 4 && ss2.wins == 2 && ss2.achievements == 5);
    writeTextFileAtomic(joinPath(dir, "config.json"), "{ \"name\": \"Mur");  // corrompido
    Settings st3; Stats ss3; warn.clear();
    CHECK(loadSave(dir, st3, ss3, warn));
    CHECK(!warn.empty());
    CHECK(st3.name == "Jogador");  // padroes
    CHECK(fileExists(joinPath(dir, "config.json.corrompido")));
    return ok;
}

TEST(settings_v2_fields_and_old_config) {
    bool ok = true;
    std::string dir = joinPath(gBase, "builds/test_save_v2");
    makeDirs(dir);
    Settings st;
    st.scaleFill = !st.scaleFill; st.rumble = false; st.bigText = true; st.reduceFlashes = true; st.hudHints = false;
    st.firstRunDone = true; st.buttons[GA_DASH] = 9;
    Stats ss;
    CHECK(saveSettings(dir, st));
    Settings st2; Stats ss2; std::string warn;
    CHECK(loadSave(dir, st2, ss2, warn));
    CHECK(st2.scaleFill == st.scaleFill && !st2.rumble && st2.bigText && st2.reduceFlashes && !st2.hudHints);
    CHECK(st2.firstRunDone && st2.buttons[GA_DASH] == 9);
    // config.json da 0.14: sem os campos novos e com 10 botoes (sem GA_DASH) -> padroes seguros
    writeTextFileAtomic(joinPath(dir, "config.json"),
        "{ \"name\": \"Antigo\", \"buttons\": [0, 1, 2, 3, 10, 101, 9, 100, 6, 4] }");
    Settings st3, def; Stats ss3; warn.clear();
    CHECK(loadSave(dir, st3, ss3, warn));
    CHECK(st3.name == "Antigo" && st3.buttons[GA_JUMP] == 0 && st3.buttons[GA_MAP] == 4);
    CHECK(st3.buttons[GA_DASH] == def.buttons[GA_DASH]);
    CHECK(st3.rumble == def.rumble && st3.scaleFill == def.scaleFill && !st3.firstRunDone);
    return ok;
}

// ------------------------------------------------------------------ rede real (loopback, mesmo processo)

struct NetRig {
    HostSession host;
    std::vector<std::unique_ptr<ClientSession>> clients;
    LocalInput hin;
    std::vector<LocalInput> cin;
    void pump(double seconds, std::function<void()> each = nullptr) {
        double t = 0;
        while (t < seconds) {
            host.update(0.01, hin);
            for (size_t i = 0; i < clients.size(); i++) if (clients[i]) clients[i]->update(0.01, cin[i]);
            if (each) each();
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
            t += 0.01;
        }
    }
};

TEST(lan_four_players_loopback) {
    bool ok = true;
    NetRig rig;
    std::string err;
    uint16_t port = 47920;
    CHECK(rig.host.init(&gContent, "Teste", "Host", 0, true, port, 47921, err));
    rig.host.configure(GameMode::CastleWar, "vale", 15, Difficulty::Normal);
    for (int i = 0; i < 3; i++) {
        auto c = std::make_unique<ClientSession>();
        CHECK(c->connect(&gContent, "127.0.0.1", port, "Cli" + std::to_string(i), 0, 0, err));
        rig.clients.push_back(std::move(c));
        rig.cin.push_back(LocalInput());
    }
    rig.pump(1.5);
    CHECK(rig.host.lobby.playerCount() == 4);
    for (auto& c : rig.clients) {
        CHECK(c->phase == Session::Phase::Lobby);
        const LobbySlot& me = c->lobby.slots[c->localSlot];
        c->setLobbyChoice(me.team, CL_YOHANN, true);
    }
    rig.pump(0.8);
    std::string why;
    CHECK(rig.host.canStart(why));
    CHECK(rig.host.startMatch(42, err));
    // clientes andam para a direita/esquerda; verificamos que o host recebeu as entradas
    for (auto& in : rig.cin) in.mx = 1;
    float x0[4];
    rig.pump(0.5);
    for (int i = 0; i < 4; i++) x0[i] = rig.host.sim.w.heroes[i].body.pos.x;
    rig.pump(3.0);
    for (auto& c : rig.clients) {
        CHECK(c->phase == Session::Phase::Match);
        CHECK(c->snapshotsReceived > 30);
        int slot = c->localSlot;
        const Hero& hh = rig.host.sim.w.heroes[slot];
        CHECK(hh.body.pos.x != x0[slot]);                         // host aplicou as entradas
        CHECK(absf(c->view().heroes[slot].x - hh.body.pos.x) < 40); // predicao proxima do host
        int seen = 0;
        for (auto& h : c->view().heroes) seen += h.active;
        CHECK(seen == 4);
        CHECK(c->view().heroes[slot].cls == CL_YOHANN);
    }
    // acao confiavel (comprar) chega ao host e volta no retrato
    rig.host.sim.w.heroes[rig.clients[0]->localSlot].body.pos = rig.host.sim.w.map->castles[rig.host.sim.w.teams[rig.host.sim.w.heroes[rig.clients[0]->localSlot].team].castle].spawn;
    rig.host.sim.w.heroes[rig.clients[0]->localSlot].gold = 500;
    rig.clients[0]->sendAction({ActionType::Buy, IL_BOOTS * 3, 0});
    rig.pump(0.5);
    CHECK(rig.clients[0]->view().heroes[rig.clients[0]->localSlot].items[0] == IL_BOOTS * 3);
    CHECK(rig.clients[0]->view().heroes[rig.clients[0]->localSlot].itemSpeed > 0);
    // desconexao: cliente cai, vira bot; reconecta com o token e retoma a vaga
    int slot1 = rig.clients[1]->localSlot;
    uint32_t tok = rig.clients[1]->token();
    rig.clients[1].reset();
    rig.pump(1.0);
    CHECK(rig.host.sim.w.heroes[slot1].bot);
    auto again = std::make_unique<ClientSession>();
    CHECK(again->connect(&gContent, "127.0.0.1", port, "Cli1", 0, tok, err));
    rig.clients[1] = std::move(again);
    rig.pump(2.0);
    CHECK(rig.clients[1]->localSlot == slot1);
    CHECK(rig.clients[1]->phase == Session::Phase::Match);
    CHECK(!rig.host.sim.w.heroes[slot1].bot);
    CHECK(rig.clients[1]->snapshotsReceived > 5);
    // revanche: volta ao lobby sem recriar a sala
    rig.host.returnToLobby();
    rig.pump(0.5);
    for (auto& c : rig.clients) CHECK(c->phase == Session::Phase::Lobby);
    // host encerra: clientes sao avisados
    rig.host.shutdown();
    rig.pump(1.0);
    for (auto& c : rig.clients) CHECK(c->phase == Session::Phase::Closed && c->closeReason == "net.host_lost");
    return ok;
}

TEST(lan_rejects_wrong_data_version) {
    bool ok = true;
    HostSession host;
    std::string err;
    uint16_t port = 47930;
    CHECK(host.init(&gContent, "T", "Host", 0, true, port, 47931, err));
    Content other = gContent;
    other.bal.hash ^= 0xFFFF;
    ClientSession c;
    CHECK(c.connect(&other, "127.0.0.1", port, "X", 0, 0, err));
    LocalInput a, b;
    for (int i = 0; i < 150 && c.phase != Session::Phase::Closed; i++) {
        host.update(0.01, a); c.update(0.01, b);
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    CHECK(c.phase == Session::Phase::Closed);
    CHECK(c.closeReason == "net.rej_data");
    return ok;
}

TEST(lan_discovery_broadcast) {
    bool ok = true;
    HostSession host;
    std::string err;
    CHECK(host.init(&gContent, "Sala Descoberta", "Host", 0, true, 47940, 47941, err));
    DiscoveryClient dc;
    CHECK(dc.start(47941));
    LocalInput in;
    bool found = false;
    for (int i = 0; i < 100 && !found; i++) {
        if (i % 20 == 0) dc.ping();
        host.update(0.01, in);
        dc.poll();
        for (auto& r : dc.rooms) if (r.roomName == "Sala Descoberta" && r.port == 47940) found = true;
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    CHECK(found);
    std::string h; uint16_t p;
    CHECK(parseHostPort("192.168.0.7:5000", h, p) && h == "192.168.0.7" && p == 5000);
    CHECK(parseHostPort("10.0.0.1", h, p) && p == PW_DEFAULT_PORT);
    CHECK(!parseHostPort("10.0.0.1:99999", h, p));
    return ok;
}


// ------------------------------------------------------------------ poderes v2

// dois herois frente a frente num ponto livre do mapa; devolve false se nao houver chao
static void duelSetup(Sim& s, int clsA, int clsD) {
    for (auto& h : s.w.heroes) { h.invuln = 0; h.cd[AB_SPECIAL] = 0; }
    Hero& a = s.w.heroes[0]; Hero& d = s.w.heroes[2];
    a.cls = uint8_t(clsA); d.cls = uint8_t(clsD);
    a.body.pos = Vec2(60 * TILE, 20 * TILE); a.facing = 1;
    d.body.pos = Vec2(60 * TILE + 30, 20 * TILE); d.facing = -1;
    stepN(s, 4);
}
static void pressFor(Sim& s, int slot, uint16_t btn, int frames) {
    InputCmd in; in.buttons = btn; in.seq = 1000;
    s.setInput(slot, in); s.step(); s.w.feed.clear();
    InputCmd none; none.seq = 1001;
    for (int i = 0; i < frames; i++) { none.seq++; s.setInput(slot, none); s.step(); s.w.feed.clear(); }
}

TEST(power_elyel_marks_burst) {
    bool ok = true;
    Sim s; CHECK(initSim(s, GameMode::CastleWar, "vale", 4));
    duelSetup(s, CL_ELYEL, CL_PEDRAGON);
    Hero& d = s.w.heroes[2];
    d.marks = 2; d.markT = 3.f;
    simx::DmgInfo x; x.amount = 5; x.team = s.w.heroes[0].team; x.srcHero = 0; x.srcX = s.w.heroes[0].body.pos.x;
    float hp0 = d.hp;
    CHECK(simx::damageHero(s.w, 2, x));
    CHECK(d.marks == 0 && d.slow > 0);          // 3a marca explodiu e deixou lento
    CHECK(hp0 - d.hp > 6.f);                    // dano extra da explosao
    return ok;
}

TEST(power_yohann_chill_freezes) {
    bool ok = true;
    Sim s; CHECK(initSim(s, GameMode::CastleWar, "vale", 4));
    duelSetup(s, CL_YOHANN, CL_ELYEL);
    Hero& d = s.w.heroes[2];
    d.stunImmune = 0;
    simx::DmgInfo x; x.amount = 3; x.team = s.w.heroes[0].team; x.srcHero = 0; x.projectile = true;
    for (int k = 0; k < 3; k++) { simx::damageHero(s.w, 2, x); d.hitstop = 0; }
    CHECK(d.freeze > 0.5f);
    return ok;
}

TEST(power_vithur_step_backstab) {
    bool ok = true;
    Sim s; CHECK(initSim(s, GameMode::CastleWar, "vale", 4));
    duelSetup(s, CL_VITHUR, CL_ELYEL);
    Hero& a = s.w.heroes[0]; Hero& d = s.w.heroes[2];
    pressFor(s, 0, BTN_SKILL2, 4);
    CHECK(a.critNext || a.act >= 0);
    CHECK((a.body.pos.x - d.body.pos.x) * float(d.facing) < 0);   // apareceu nas costas do alvo
    return ok;
}

TEST(power_tornado_lifts) {
    bool ok = true;
    Sim s; CHECK(initSim(s, GameMode::CastleWar, "vale", 4));
    duelSetup(s, CL_CAROLYNA, CL_ELYEL);
    Hero& d = s.w.heroes[2];
    d.body.pos.x = s.w.heroes[0].body.pos.x + 28;
    float y0 = d.body.pos.y;
    pressFor(s, 0, BTN_SKILL2, 20);
    CHECK(d.body.pos.y < y0 - 4.f);   // segurado no ar
    return ok;
}

TEST(power_ultimates_hit) {
    bool ok = true;
    for (int c = 0; c < CL_COUNT; c++) {
        Sim s; CHECK(initSim(s, GameMode::CastleWar, "vale", 4));
        duelSetup(s, c, CL_PEDRAGON);
        Hero& d = s.w.heroes[2];
        d.hp = d.maxHp = 5000;
        float hp0 = d.hp;
        bool sawUlt = false;
        InputCmd in; in.buttons = BTN_SPECIAL; in.seq = 2000;
        s.setInput(0, in); s.step();
        for (auto& e : s.w.events) if (e.type == EV_ULT) sawUlt = true;
        InputCmd none; none.seq = 2001;
        for (int i = 0; i < 100; i++) { none.seq++; s.setInput(0, none); s.step(); s.w.feed.clear(); }
        if (!sawUlt || d.hp >= hp0) std::printf("  ultimate %d: cena %d, dano %.0f\n", c, sawUlt, hp0 - d.hp);
        CHECK(sawUlt);
        if (c != CL_BRUNOR) CHECK(d.hp < hp0);   // Brunor: a ultimate e um reforco (a onda pode nao alcancar)
        CHECK(!s.w.heroes[0].hidden);
    }
    return ok;
}


TEST(power_elyel_perfect_parry) {
    bool ok = true;
    Sim s; CHECK(initSim(s, GameMode::CastleWar, "vale", 4));
    duelSetup(s, CL_BRUNOR, CL_ELYEL);
    Hero& a = s.w.heroes[0]; Hero& d = s.w.heroes[2];
    d.body.pos.x = a.body.pos.x + 14; d.facing = -1;
    d.blocking = true; d.blockTime = 0.05f; d.defT = 0;
    simx::DmgInfo x; x.amount = 20; x.team = a.team; x.srcHero = 0; x.srcX = a.body.pos.x;
    float hpA = a.hp;
    simx::damageHero(s.w, 2, x);
    CHECK(a.hp < hpA);                                            // contra-ataque acertou
    CHECK((d.body.pos.x - a.body.pos.x) * float(a.facing) < 0);   // Elyel foi para as costas
    return ok;
}

TEST(power_pedragon_bastion_reflects) {
    bool ok = true;
    Sim s; CHECK(initSim(s, GameMode::CastleWar, "vale", 4));
    duelSetup(s, CL_PEDRAGON, CL_YOHANN);
    Hero& a = s.w.heroes[0];
    pressFor(s, 0, BTN_DEFEND, 4);
    int p = simx::spawnProjectile(s.w, PJ_ICE, s.w.heroes[2].team, 2, Vec2(a.body.pos.x + 20, a.body.pos.y - 10), Vec2(-200, 0), 10);
    CHECK(p >= 0);
    float hp0 = a.hp;
    for (int i = 0; i < 6; i++) { s.step(); s.w.feed.clear(); }
    CHECK(a.hp >= hp0);                                           // nao tomou dano
    CHECK(!s.w.projs[p].active || s.w.projs[p].team == a.team);   // devolvido (ou ja acertou do outro lado)
    return ok;
}

TEST(power_vithur_veil_stealth) {
    bool ok = true;
    Sim s; CHECK(initSim(s, GameMode::CastleWar, "vale", 4));
    duelSetup(s, CL_VITHUR, CL_ELYEL);
    pressFor(s, 0, BTN_DEFEND, 3);
    CHECK(s.w.heroes[0].stealth > 1.f);
    Snapshot snap; buildSnapshot(s.w, snap, false);
    CHECK((snap.heroes[0].status & SS_STEALTH) != 0);
    return ok;
}


// Arena de balanceamento (so com PW_BALANCE=1): duelo de bots, cada par de herois, varias sementes.
// Imprime a matriz de vitorias e a taxa de cada heroi.
static int arenaDuel(int clsA, int clsB, uint32_t seed, float* secs) {
    MatchSettings ms = botSettings(GameMode::CastleWar, "vale", 0);
    ms.slots[0].cls = uint8_t(clsA); ms.slots[2].cls = uint8_t(clsB);
    Sim s;
    std::string err;
    if (!s.init(ms, gContent.find("vale"), &gContent.bal, seed, err)) return -1;
    World& w = s.w;
    w.heroes[1].active = false; w.heroes[3].active = false;
    float cx = float(w.map->pixelW()) * 0.5f;
    float gy = w.map->groundBelow(cx, 40.f);
    for (int i = 0; i < MAX_UNITS; i++) w.units[i].active = false;
    Hero& a = w.heroes[0]; Hero& b = w.heroes[2];
    const float half = 25.f + float(seed % 5) * 18.f;
    a.body.pos = Vec2(cx - half, gy); b.body.pos = Vec2(cx + half, gy);
    a.invuln = b.invuln = 0;
    a.level = b.level = 4; a.maxHp = a.hp = simx::heroMaxHp(w, a); b.maxHp = b.hp = simx::heroMaxHp(w, b);
    a.cd[AB_SPECIAL] = b.cd[AB_SPECIAL] = 8.f;
    for (int t = 0; t < 30 * 90; t++) {
        for (auto& tm : w.teams) tm.waveTimer = 999.f;
        for (int i = 0; i < MAX_UNITS; i++) w.units[i].active = false;
        s.step(); w.feed.clear();
        if (a.state != HeroState::Alive || b.state != HeroState::Alive) {
            if (secs) *secs = float(t) / 30.f;
            if (a.state != HeroState::Alive && b.state != HeroState::Alive) return 2;
            return a.state == HeroState::Alive ? 0 : 1;
        }
        // mantem os dois no centro (nao fogem para o castelo)
        if (absf(a.body.pos.x - cx) > 220.f || absf(b.body.pos.x - cx) > 220.f) {
            a.body.pos = Vec2(cx - 40.f, gy); b.body.pos = Vec2(cx + 40.f, gy);
        }
    }
    if (secs) *secs = 90.f;
    return a.hp / a.maxHp >= b.hp / b.maxHp ? 0 : 1;   // tempo esgotado: quem tem mais vida
}

TEST(balance_arena) {
    bool ok = true;
    if (!std::getenv("PW_BALANCE")) return ok;
    int wins[CL_COUNT] = {}, games[CL_COUNT] = {};
    int mat[CL_COUNT][CL_COUNT] = {};
    float total = 0; int n = 0;
    const int seeds = std::getenv("PW_BALANCE_SEEDS") ? std::atoi(std::getenv("PW_BALANCE_SEEDS")) : 6;
    for (int x = 0; x < CL_COUNT; x++)
        for (int y = 0; y < CL_COUNT; y++) {
            if (x == y) continue;
            for (int k = 0; k < seeds; k++) {
                float sec = 0;
                int r = arenaDuel(x, y, uint32_t(100 + k * 31 + x * 7 + y), &sec);
                if (r < 0 || r == 2) continue;
                int win = r == 0 ? x : y;
                wins[win]++; games[x]++; games[y]++;
                if (r == 0) mat[x][y]++;
                total += sec; n++;
            }
        }
    static const char* nm[CL_COUNT] = {"Elyel", "Yohann", "Pedragon", "Leonhart", "Brunor", "Vithur", "Danyel", "Carolyna"};
    std::printf("  arena: %d duelos, duracao media %.1f s\n", n, n ? total / n : 0.f);
    for (int c = 0; c < CL_COUNT; c++)
        std::printf("  %-9s %5.1f%% (%d/%d)\n", nm[c], games[c] ? 100.f * wins[c] / games[c] : 0.f, wins[c], games[c]);
    std::printf("  matriz (linha venceu coluna, jogando a esquerda):\n");
    for (int x = 0; x < CL_COUNT; x++) {
        std::printf("  %-9s", nm[x]);
        for (int y = 0; y < CL_COUNT; y++) std::printf(" %2d", x == y ? -1 : mat[x][y]);
        std::printf("\n");
    }
    return ok;
}


// ------------------------------------------------------------------ arena PvP

TEST(arena_pvp_mode) {
    bool ok = true;
    MatchSettings ms;
    ms.mode = GameMode::Arena; ms.mapId = "arena"; ms.timeLimitMin = 6;
    for (int i = 0; i < 3; i++) {
        SlotConfig& c = ms.slots[i];
        c.used = true; c.bot = false; c.cls = uint8_t(i); c.team = uint8_t(i); c.name = "P" + std::to_string(i);
    }
    const Map* m = gContent.find("arena");
    CHECK(m != nullptr);
    if (!m) return ok;
    CHECK(m->supportsMode("arena"));
    Sim s; std::string err;
    CHECK(s.init(ms, m, &gContent.bal, 5, err));
    World& w = s.w;
    CHECK(w.numFlags == 0 && w.teams[0].active && w.teams[2].active && !w.teams[3].active);
    for (int i = 0; i < 3; i++) {   // cada um nasce no seu ponto, no chao/plataforma (nao no canto de cima)
        Vec2 sp = m->castles[size_t(w.teams[w.heroes[i].team].castle)].spawn;
        CHECK(absf(w.heroes[i].body.pos.x - sp.x) < 24.f && absf(w.heroes[i].body.pos.y - sp.y) < 4.f);
    }
    for (int i = 0; i < 30 * 40; i++) { s.step(); w.feed.clear(); }
    int units = 0, structs = 0;
    for (auto& u : w.units) if (u.active) units++;
    for (auto& st : w.structs) if (st.active) structs++;
    CHECK(units == 0 && structs == 0);                 // sem tropas, castelos ou torres
    CHECK(w.state == MatchState::Playing);
    // renascimento rapido
    simx::killHero(w, 1, 0);
    CHECK(w.heroes[1].state == HeroState::Dead && w.heroes[1].respawn <= ARENA_RESPAWN + 0.01f);
    // primeiro a ARENA_KILLS abates vence
    w.heroes[0].stats.kills = ARENA_KILLS;
    s.step();
    CHECK(w.state == MatchState::Ended && w.winner == w.heroes[0].team);
    return ok;
}


// arena com 4 bots: mede abates em 3 minutos (bots precisam cacar, nao ficar parados)
TEST(arena_bots_fight) {
    bool ok = true;
    int totalKills = 0, finished = 0;
    float totalTime = 0;
    for (uint32_t seed = 1; seed <= 4; seed++) {
        MatchSettings ms;
        ms.mode = GameMode::Arena; ms.mapId = "arena"; ms.timeLimitMin = 6;
        for (int i = 0; i < 4; i++) {
            SlotConfig& c = ms.slots[i];
            c.used = true; c.bot = true; c.cls = uint8_t((i * 3 + seed) % CL_COUNT); c.team = uint8_t(i); c.name = "B" + std::to_string(i);
        }
        Sim s; std::string err;
        CHECK(s.init(ms, gContent.find("arena"), &gContent.bal, seed, err));
        int t = 0;
        for (; t < 30 * 180 && s.w.state != MatchState::Ended; t++) { s.step(); s.w.feed.clear(); }
        int k = 0;
        for (auto& h : s.w.heroes) if (h.active) k += h.stats.kills;
        totalKills += k; totalTime += float(t) / 30.f;
        if (s.w.state == MatchState::Ended) finished++;
    }
    std::printf("  arena bots: %d abates em %.0f s (4 partidas), %d terminaram\n", totalKills, totalTime, finished);
    CHECK(totalKills >= 20);   // bots ativos: pelo menos ~5 abates por partida de 3 minutos
    return ok;
}


// duelo de IA na arena (so com PW_AI_DUEL=1): cerebro novo (slot 0) contra o slot 1 (antigo se PW_OLD_ARENA_BOT=2)
TEST(arena_ai_duel) {
    bool ok = true;
    if (!std::getenv("PW_AI_DUEL")) return ok;
    int w0 = 0, w1 = 0, draws = 0;
    for (int c = 0; c < CL_COUNT; c++)
        for (uint32_t seed = 1; seed <= 6; seed++) {
            MatchSettings ms;
            ms.mode = GameMode::Arena; ms.mapId = "arena"; ms.timeLimitMin = 3;
            for (int i = 0; i < 2; i++) {
                SlotConfig& sc = ms.slots[i];
                sc.used = true; sc.bot = true; sc.cls = uint8_t(c); sc.team = uint8_t(i); sc.name = "D" + std::to_string(i);
            }
            Sim s; std::string err;
            if (!s.init(ms, gContent.find("arena"), &gContent.bal, seed * 97 + c, err)) continue;
            for (int t = 0; t < 30 * 200 && s.w.state != MatchState::Ended; t++) { s.step(); s.w.feed.clear(); }
            int k0 = s.w.heroes[0].stats.kills, k1 = s.w.heroes[1].stats.kills;
            if (k0 > k1) w0++; else if (k1 > k0) w1++; else draws++;
            if (std::getenv("PW_AI_PER")) std::printf("    cls %d semente %u: %d x %d\n", c, seed, k0, k1);
        }
    std::printf("  duelo de IA (mesmo heroi, 8x6): slot0 venceu %d, slot1 venceu %d, empates %d\n", w0, w1, draws);
    return ok;
}


// diagnostico do duelo (so com PW_AI_DBG=1)
TEST(arena_ai_dbg) {
    bool ok = true;
    if (!std::getenv("PW_AI_DBG")) return ok;
    for (int c = 0; c < CL_COUNT; c++) {
        MatchSettings ms;
        ms.mode = GameMode::Arena; ms.mapId = "arena"; ms.timeLimitMin = 3;
        for (int i = 0; i < 2; i++) {
            SlotConfig& sc = ms.slots[i];
            sc.used = true; sc.bot = true; sc.cls = uint8_t(c); sc.team = uint8_t(i); sc.name = "D" + std::to_string(i);
        }
        Sim s; std::string err;
        if (!s.init(ms, gContent.find("arena"), &gContent.bal, 11 + c, err)) continue;
        double sumDx = 0, sumDy = 0; int n = 0, acts = 0, closeN = 0, hits = 0, blocks = 0;
        for (int t = 0; t < 30 * 200 && s.w.state != MatchState::Ended; t++) {
            s.step();
            for (auto& e : s.w.events) { if (e.type == EV_HIT && e.b == 1) hits++; if (e.type == EV_BLOCK) blocks++; if (e.type == EV_SWING || e.type == EV_SLASH) acts++; }
            s.w.feed.clear();
            const Hero& a = s.w.heroes[0]; const Hero& b = s.w.heroes[1];
            if (std::getenv("PW_AI_TRACE") && c == std::atoi(std::getenv("PW_AI_TRACE")) && t % 90 == 0 && t < 900)
                std::printf("    t=%3d  A(%4.0f,%4.0f) act%2d  B(%4.0f,%4.0f) act%2d\n", t / 30, a.body.pos.x, a.body.pos.y, a.act, b.body.pos.x, b.body.pos.y, b.act);
            if (a.state == HeroState::Alive && b.state == HeroState::Alive) {
                float dx = absf(a.body.pos.x - b.body.pos.x), dy = absf(a.body.pos.y - b.body.pos.y);
                sumDx += dx; sumDy += dy; n++;
                if (dx < 40 && dy < 20) closeN++;
            }
        }
        std::printf("  cls %d: abates %d x %d | dist media %.0f / %.0f | perto %.0f%% | golpes %d acertos %d bloqueios %d\n", c,
                    s.w.heroes[0].stats.kills, s.w.heroes[1].stats.kills, n ? sumDx / n : 0, n ? sumDy / n : 0, n ? 100.0 * closeN / n : 0, acts, hits, blocks);
    }
    return ok;
}

int main(int argc, char** argv) {
    // uso: pwtests [--data <pasta>] [filtro]
    std::string filter, dataArg;
    for (int i = 1; i < argc; i++) {
        std::string a = argv[i];
        if (a == "--data" && i + 1 < argc) dataArg = argv[++i];
        else filter = a;
    }
    Paths p = resolvePaths(dataArg, "");
    gBase = p.base;
    std::string err;
    if (!gContent.load(gBase, err)) { std::printf("ERRO ao carregar dados: %s\n", err.c_str()); return 2; }
    if (!netInit()) { std::printf("ERRO: ENet\n"); return 2; }
    std::printf("PortWars: Conquest - testes (%zu)\n", registry().size());
    for (auto& t : registry()) {
        if (!filter.empty() && std::string(t.name).find(filter) == std::string::npos) continue;
        gCurrent = t.name;
        auto t0 = std::chrono::steady_clock::now();
        bool r = t.fn();
        double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        std::printf("[%s] %-36s %8.1f ms\n", r ? " OK " : "FALHA", t.name, ms);
        std::fflush(stdout);
        (r ? gPass : gFail)++;
    }
    for (auto& f : gFailures) std::printf("  - %s\n", f.c_str());
    std::printf("\nAprovados: %d  Reprovados: %d\n", gPass, gFail);
    netShutdown();
    // nenhum teste rodou (filtro errado): nao e sucesso
    if (gPass + gFail == 0) { std::printf("ERRO: nenhum teste corresponde ao filtro \"%s\"\n", filter.c_str()); return 3; }
    return gFail == 0 ? 0 : 1;
}
