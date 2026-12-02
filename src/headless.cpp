#include "headless.h"

#include <chrono>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <string>
#include <thread>

#include "core/json.h"
#include "core/log.h"
#include "core/paths.h"
#include "net/online.h"
#include "net/session.h"

namespace {

struct Args {
    std::string role, mode = "castle", map = "vale", connect = "127.0.0.1", name = "Bot", result, data, difficulty = "normal";
    std::string online, roomCreate, roomJoin;
    int port = PW_DEFAULT_PORT, discPort = PW_DISCOVERY_PORT, wait = 0, timeLimit = 10;
    double maxSeconds = 0, quitAfter = 0, startDelay = 0;
    uint32_t seed = 1234, token = 0;
    bool autoplay = true, discover = false, trace = false, ownerStart = false;
};

const char* argVal(int& i, int argc, char** argv) { return i + 1 < argc ? argv[++i] : ""; }

GameMode parseMode(const std::string& s) {
    if (s == "duel") return GameMode::Duel;
    if (s == "arena") return GameMode::Arena;
    if (s == "ffa") return GameMode::FourKingdoms;
    if (s == "coop") return GameMode::Coop;
    if (s == "training") return GameMode::Training;
    return GameMode::CastleWar;
}
Difficulty parseDiff(const std::string& s) {
    if (s == "easy") return Difficulty::Easy;
    if (s == "hard") return Difficulty::Hard;
    return Difficulty::Normal;
}

bool masterTarget(const std::string& s, std::string& host, uint16_t& port) {
    size_t sep = s.rfind(':');
    if (!parseHostPort(s, host, port)) return false;
    if (sep == std::string::npos) port = PW_MASTER_PORT;
    return true;
}

Json statusJson(const MasterStatus& st) {
    Json j = Json::object();
    j.set("version", Json::string(st.version));
    j.set("motd", Json::string(st.motd));
    j.set("rooms", Json::number(st.rooms));
    j.set("players", Json::number(st.players));
    return j;
}

Json roomJson(const RoomInfo& r) {
    Json j = Json::object();
    j.set("address", Json::string(r.address)); j.set("port", Json::number(r.port));
    j.set("roomName", Json::string(r.roomName)); j.set("hostName", Json::string(r.hostName));
    j.set("mapId", Json::string(r.mapId)); j.set("mode", Json::number(r.mode));
    j.set("players", Json::number(r.players)); j.set("maxPlayers", Json::number(r.maxPlayers));
    j.set("inMatch", Json::boolean(r.inMatch != 0)); j.set("protocol", Json::number(r.protocol));
    j.set("pingMs", Json::number(r.pingMs));
    return j;
}

// Piloto automatico simples baseado apenas no que o cliente enxerga (retrato)
struct AutoPilot {
    Rng rng{77};
    float jumpT = 0, skillT = 0, shopT = 3;
    void drive(Session& s, LocalInput& in, double dt) {
        in.mx = 0; in.my = 0; in.held = 0;
        if (s.phase != Session::Phase::Match || !s.map) return;
        const Snapshot& v = s.view();
        const SnapHero& me = v.heroes[s.localSlot];
        if (!me.active || me.state != 0) return;
        float bestD = 1e9f, tx = me.x;
        for (auto& h : v.heroes)
            if (h.active && h.state == 0 && h.team != me.team) { float d = absf(h.x - me.x); if (d < bestD) { bestD = d; tx = h.x; } }
        for (auto& u : v.units)
            if (u.team != me.team) { float d = absf(u.x - me.x); if (d < bestD) { bestD = d; tx = u.x; } }
        if (bestD > 200) {
            // avanca rumo ao castelo inimigo mais proximo
            float cx = me.x, cd = 1e9f;
            for (auto& c : s.map->castles)
                if (c.team != me.team && c.team < v.numTeams && !v.teams[c.team].eliminated) {
                    float x = (c.x1 + c.x2) * 0.5f;
                    if (absf(x - me.x) < cd) { cd = absf(x - me.x); cx = x; }
                }
            tx = cx;
        }
        if (absf(tx - me.x) > 14) in.mx = int8_t(tx > me.x ? 1 : -1);
        if (bestD < 40) { in.latched |= BTN_ATTACK; }
        jumpT -= float(dt);
        if (jumpT <= 0) { jumpT = rng.range(0.8f, 2.2f); in.latched |= BTN_JUMP; }
        skillT -= float(dt);
        if (skillT <= 0 && bestD < 120) {
            skillT = rng.range(1.f, 3.f);
            static const uint16_t sk[] = {BTN_SKILL1, BTN_SKILL2, BTN_SPECIAL, BTN_DEFEND};
            in.latched |= sk[rng.irange(0, 3)];
        }
        shopT -= float(dt);
        if (shopT <= 0) { shopT = rng.range(4.f, 8.f); s.sendAction({ActionType::Buy, uint8_t(rng.irange(0, ITEM_COUNT - 1)), 0}); }
    }
};

void writeResult(const Args& a, const Json& j) {
    std::string text = j.dump(2);
    if (!a.result.empty()) writeTextFileAtomic(a.result, text);
    std::printf("RESULT %s\n", j.dump(0).c_str());
    std::fflush(stdout);
}

Json heroesJson(const Snapshot& s) {
    Json arr = Json::array();
    for (auto& h : s.heroes) {
        if (!h.active) continue;
        Json o = Json::object();
        o.set("slot", Json::number(h.slot)); o.set("team", Json::number(h.team)); o.set("cls", Json::number(h.cls));
        o.set("name", Json::string(h.name)); o.set("kills", Json::number(h.stats.kills)); o.set("deaths", Json::number(h.stats.deaths));
        o.set("captures", Json::number(h.stats.captures)); o.set("level", Json::number(h.level)); o.set("bot", Json::boolean((h.flags & SH_BOT) != 0));
        { Json ia = Json::array(); for (uint8_t it : h.items) if (it != NO_ITEM) ia.push(Json::number(it)); o.set("items", ia); o.set("gold", Json::number(h.gold)); }
        o.set("x", Json::number(h.x)); o.set("y", Json::number(h.y));
        arr.push(o);
    }
    return arr;
}

int runLocal(const Args& a, const Content& content) {
    // partida inteira so com bots, o mais rapido possivel (teste de jogabilidade e desempenho)
    MatchSettings ms;
    ms.mode = parseMode(a.mode);
    ms.mapId = a.map;
    ms.difficulty = parseDiff(a.difficulty);
    ms.timeLimitMin = a.timeLimit;
    // medicao de equilibrio: bit 0 troca as composicoes, bit 1 troca a equipe dos slots
    const int swapBits = std::getenv("PW_SWAP") ? std::atoi(std::getenv("PW_SWAP")) : 0;
    int teams = ms.mode == GameMode::FourKingdoms ? 4 : 2;
    for (int i = 0; i < MAX_HEROES; i++) {
        if (ms.mode == GameMode::Duel && i >= 2) break;
        SlotConfig& c = ms.slots[i];
        c.used = true; c.bot = true; c.cls = uint8_t((((swapBits & 1) ? (i ^ 2) : i) * 3 + a.seed) % CL_COUNT);
        c.team = uint8_t(ms.mode == GameMode::FourKingdoms ? i : (ms.mode == GameMode::Duel ? i : (i < 2 ? 0 : 1)));
        if ((swapBits & 2) && ms.mode == GameMode::CastleWar) { c.team = uint8_t(1 - c.team); }
        c.name = "Bot" + std::to_string(i);
    }
    (void)teams;
    const Map* m = content.find(a.map);
    if (!m) { logError("mapa inexistente: %s", a.map.c_str()); return 2; }
    Sim sim;
    std::string err;
    if (!sim.init(ms, m, &content.bal, a.seed, err)) { logError("init: %s", err.c_str()); return 2; }
    double maxSim = a.maxSeconds > 0 ? a.maxSeconds : 1e9;
    auto t0 = std::chrono::steady_clock::now();
    double worstMs = 0;
    int maxUnits = 0, maxProj = 0;
    size_t maxSnap = 0;
    Snapshot snap;
    Json castleKills = Json::array(), bossKills = Json::array(), bossSpawns = Json::array(), campKills = Json::array();
    while (!sim.ended() && sim.w.time < maxSim) {
        auto s0 = std::chrono::steady_clock::now();
        sim.step();
        double ms1 = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - s0).count();
        if (ms1 > worstMs) worstMs = ms1;
        for (auto& fe : sim.w.feed)   // estruturas do castelo derrubadas (medicao de balanceamento)
            if (fe.type == EV_STRUCT_DIE && fe.a < ST_FIRST_BUILDABLE) {
                Json k = Json::object();
                k.set("t", Json::number(int(sim.w.time))); k.set("type", Json::number(fe.a)); k.set("team", Json::number(fe.b));
                castleKills.push(k);
            } else if (fe.type == EV_BOSS_KILL || fe.type == EV_BOSS_SPAWN) {
                Json k = Json::object();
                k.set("t", Json::number(int(sim.w.time))); k.set("team", Json::number(fe.type == EV_BOSS_KILL ? fe.a : 255));
                (fe.type == EV_BOSS_KILL ? bossKills : bossSpawns).push(k);
            } else if (fe.type == EV_CAMP_KILL) {
                Json k = Json::object();
                k.set("t", Json::number(int(sim.w.time))); k.set("team", Json::number(fe.a)); k.set("type", Json::number(fe.c));
                campKills.push(k);
            }
        sim.w.feed.clear();
        int nu = 0, np = 0;
        for (auto& u : sim.w.units) nu += u.active;
        for (auto& p : sim.w.projs) np += p.active;
        if (nu > maxUnits) maxUnits = nu;
        if (np > maxProj) maxProj = np;
        if (a.trace && sim.w.tick % (30 * 60) == 0) {
            std::string line = "t=" + std::to_string(int(sim.w.time)) + " flags=";
            for (int f = 0; f < sim.w.numFlags; f++) line += std::to_string(sim.w.flags[f].owner == NO_TEAM ? -1 : sim.w.flags[f].owner) + ",";
            for (int t = 0; t < sim.w.numTeams; t++) {
                int gateHp = 0, coreHp = 0;
                for (auto& st : sim.w.structs) {
                    if (!st.active || st.team != t) continue;
                    if (st.type == ST_GATE) gateHp += int(st.hp);
                    if (st.type == ST_CORE) coreHp = int(st.hp);
                }
                int units = sim.w.teamUnits(t), alive = 0, sieges = 0;
                float hx = 0, front = t == 0 ? 0.f : 1e9f;
                for (auto& u : sim.w.units) {
                    if (!u.active || u.team != t) continue;
                    if (u.type == UT_SIEGE) sieges++;
                    front = t == 0 ? std::max(front, u.body.pos.x) : std::min(front, u.body.pos.x);
                }
                line += " sieges=" + std::to_string(sieges) + " front=" + std::to_string(int(front));
                for (auto& h : sim.w.heroes) if (h.active && h.team == t && h.state == HeroState::Alive) { alive++; hx += h.body.pos.x; }
                line += " | T" + std::to_string(t) + " gate=" + std::to_string(gateHp) + " core=" + std::to_string(coreHp) +
                        " units=" + std::to_string(units) + " sup=" + std::to_string(int(sim.w.teams[t].supplies)) +
                        " heroX=" + std::to_string(alive ? int(hx / alive) : -1);
            }
            int built = 0;
            for (auto& st : sim.w.structs) if (st.active && st.type >= ST_FIRST_BUILDABLE) built++;
            line += " | estruturas=" + std::to_string(built) + " goals=" + std::to_string(sim.brains[0].goalKind) + std::to_string(sim.brains[1].goalKind) + std::to_string(sim.brains[2].goalKind) + std::to_string(sim.brains[3].goalKind) + " boss=" + std::to_string(sim.w.boss.phase) + ":" + std::to_string(int(sim.w.boss.hp)) + "@" + std::to_string(int(sim.w.boss.pos.x));
            std::printf("%s\n", line.c_str());
        }
        if (sim.w.tick % 30 == 0) {
            buildSnapshot(sim.w, snap, true);
            ByteWriter w; writeSnapshot(snap, w);
            if (w.size() > maxSnap) maxSnap = w.size();
        }
    }
    double wall = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    buildSnapshot(sim.w, snap, false);
    Json j = Json::object();
    j.set("role", Json::string("local"));
    j.set("mode", Json::string(a.mode)); j.set("map", Json::string(a.map));
    j.set("ticks", Json::number(sim.w.tick)); j.set("simSeconds", Json::number(sim.w.time));
    j.set("wallSeconds", Json::number(wall));
    j.set("avgTickMs", Json::number(sim.w.tick ? wall * 1000.0 / sim.w.tick : 0));
    j.set("worstTickMs", Json::number(worstMs));
    j.set("ended", Json::boolean(sim.ended()));
    j.set("winner", Json::number(sim.w.winner));
    j.set("maxUnits", Json::number(maxUnits)); j.set("maxProjectiles", Json::number(maxProj));
    j.set("maxSnapshotBytes", Json::number(double(maxSnap)));
    Json flags = Json::array();
    for (int f = 0; f < sim.w.numFlags; f++) flags.push(Json::number(sim.w.flags[f].owner));
    j.set("flags", flags);
    Json cores = Json::array();
    for (int t = 0; t < sim.w.numTeams; t++) {
        int ci = sim.w.teams[t].coreStruct;
        cores.push(Json::number(ci >= 0 && sim.w.structs[ci].active ? sim.w.structs[ci].hp : 0));
    }
    j.set("coreHp", cores);
    j.set("castleKills", castleKills);
    j.set("bossKills", bossKills); j.set("bossSpawns", bossSpawns); j.set("campKills", campKills);
    j.set("heroes", heroesJson(snap));
    writeResult(a, j);
    return 0;
}

void sleepMs(int ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }

int runHost(const Args& a, const Content& content) {
    HostSession host;
    std::string err;
    if (!host.init(&content, "Sala de teste", a.name, 0, true, uint16_t(a.port), uint16_t(a.discPort), err)) {
        logError("host: %s", err.c_str());
        return 3;
    }
    host.configure(parseMode(a.mode), a.map, a.timeLimit, parseDiff(a.difficulty));
    LocalInput in;
    AutoPilot pilot;
    double last = nowSeconds(), waitStart = last;
    bool started = false;
    double simLimit = a.maxSeconds > 0 ? a.maxSeconds : 1e9;
    int minDisconnects = 0;
    Json events = Json::array();
    while (true) {
        double now = nowSeconds();
        double dt = now - last;
        last = now;
        if (!started) {
            host.update(dt, in);
            int humans = host.lobby.playerCount();
            std::string why;
            if (humans >= a.wait + 1 && host.canStart(why) && now - waitStart > a.startDelay) {
                if (!host.startMatch(a.seed, err)) { logError("host: %s", err.c_str()); return 3; }
                started = true;
            } else if (now - waitStart > 60) {
                logError("host: tempo esgotado esperando %d clientes (%d conectados)", a.wait, humans - 1);
                return 4;
            }
        } else {
            pilot.drive(host, in, dt);
            host.update(dt, in);
            for (auto& e : host.feed) {
                if (e.type == EV_PLAYER_LEFT) minDisconnects++;
                if (e.type == EV_PLAYER_LEFT || e.type == EV_PLAYER_BACK || e.type == EV_MATCH_END) {
                    Json o = Json::object();
                    o.set("type", Json::string(e.type == EV_PLAYER_LEFT ? "left" : e.type == EV_PLAYER_BACK ? "back" : "end"));
                    o.set("slot", Json::number(e.a)); o.set("t", Json::number(host.sim.w.time));
                    events.push(o);
                }
            }
            host.feed.clear();
            host.fx.clear();
            if (host.sim.ended() || host.sim.w.time >= simLimit) break;
        }
        sleepMs(4);
    }
    // da tempo do ultimo snapshot chegar aos clientes
    for (int k = 0; k < 50; k++) { host.update(0.01, in); sleepMs(10); }
    Json j = Json::object();
    j.set("role", Json::string("host"));
    j.set("ticks", Json::number(host.sim.w.tick)); j.set("simSeconds", Json::number(host.sim.w.time));
    j.set("ended", Json::boolean(host.sim.ended())); j.set("winner", Json::number(host.sim.w.winner));
    j.set("snapshotBytes", Json::number(host.snapshotBytes));
    j.set("disconnects", Json::number(minDisconnects));
    j.set("events", events);
    Json slots = Json::array();
    for (auto& s : host.lobby.slots) {
        Json o = Json::object();
        o.set("kind", Json::number(int(s.kind))); o.set("name", Json::string(s.name)); o.set("team", Json::number(s.team));
        o.set("connected", Json::boolean(s.connected && s.peer >= 0)); o.set("ping", Json::number(s.ping));
        slots.push(o);
    }
    j.set("slots", slots);
    j.set("heroes", heroesJson(host.latest()));
    writeResult(a, j);
    return 0;
}

int runClient(const Args& a, const Content& content) {
    std::string hostName = a.connect;
    uint16_t port = uint16_t(a.port);
    if (a.discover) {
        // procura a sala por broadcast antes de conectar
        if (!netInit()) return 5;
        DiscoveryClient dc;
        dc.start(uint16_t(a.discPort));
        double t0 = nowSeconds();
        bool found = false;
        while (nowSeconds() - t0 < 6 && !found) {
            dc.ping();
            for (int k = 0; k < 20 && !found; k++) {
                dc.poll();
                if (!dc.rooms.empty()) { hostName = dc.rooms[0].address; port = dc.rooms[0].port; found = true; }
                sleepMs(25);
            }
        }
        dc.stop();
        netShutdown();
        if (!found) { logError("cliente: nenhuma sala encontrada"); Json j = Json::object(); j.set("role", Json::string("client")); j.set("discovered", Json::boolean(false)); writeResult(a, j); return 6; }
        logInfo("cliente: sala encontrada em %s:%u", hostName.c_str(), unsigned(port));
    } else {
        std::string h; uint16_t p;
        if (parseHostPort(a.connect, h, p)) { hostName = h; port = a.connect.find(':') != std::string::npos ? p : uint16_t(a.port); }
    }
    ClientSession cl;
    std::string err;
    if (!cl.connect(&content, hostName, port, a.name, 0, a.token, err)) { logError("cliente: %s", err.c_str()); return 5; }
    LocalInput in;
    AutoPilot pilot;
    pilot.rng = Rng(uint32_t(std::hash<std::string>()(a.name)));
    double last = nowSeconds(), t0 = last, matchStart = 0;
    bool readySent = false, sawEnd = false, startRequested = false;
    int heroesSeen = 0, samples = 0, pingMax = 0;
    double lastSample = 0, pingSum = 0, errSum = 0, errMax = 0;
    while (true) {
        double now = nowSeconds();
        double dt = now - last;
        last = now;
        if (cl.phase == Session::Phase::Lobby && !readySent) {
            const LobbySlot& me = cl.lobby.slots[cl.localSlot];
            if (me.kind == SlotKind::Human) { cl.setLobbyChoice(me.team, (cl.localSlot + 1) % CL_COUNT, true); readySent = true; }
        }
        if (cl.phase == Session::Phase::Lobby && a.ownerStart && cl.isOwner() && !startRequested && now - t0 >= a.startDelay) {
            bool allReady = true;
            for (auto& sl : cl.lobby.slots) if (sl.kind == SlotKind::Human && !sl.ready) allReady = false;
            if (allReady) { cl.requestStart(); startRequested = true; }
        }
        if (cl.backToLobby) { cl.backToLobby = false; readySent = false; startRequested = false; }
        if (a.autoplay) pilot.drive(cl, in, dt);
        cl.update(dt, in);
        if (cl.matchStarted) { cl.matchStarted = false; matchStart = now; }
        for (auto& e : cl.feed) if (e.type == EV_MATCH_END) sawEnd = true;
        cl.feed.clear();
        cl.fx.clear();
        if (cl.phase == Session::Phase::Match && now - lastSample > 0.5 && cl.snapshotsReceived > 10) {
            lastSample = now;
            pingSum += cl.pingMs; pingMax = std::max(pingMax, cl.pingMs);
            errSum += cl.predictionError; errMax = std::max(errMax, double(cl.predictionError));
            samples++;
        }
        if (cl.phase == Session::Phase::Match) {
            int n = 0;
            for (auto& h : cl.view().heroes) n += h.active;
            if (n > heroesSeen) heroesSeen = n;
        }
        if (cl.phase == Session::Phase::Closed) break;
        if (sawEnd && cl.latest().state == uint8_t(MatchState::Ended)) { sleepMs(200); break; }
        if (a.quitAfter > 0 && matchStart > 0 && now - matchStart > a.quitAfter) break;
        if (now - t0 > 1800) break;
        sleepMs(4);
    }
    Json j = Json::object();
    j.set("role", Json::string("client"));
    j.set("name", Json::string(a.name));
    j.set("slot", Json::number(cl.localSlot));
    j.set("token", Json::number(double(cl.token())));
    j.set("closed", Json::boolean(cl.phase == Session::Phase::Closed));
    j.set("closeReason", Json::string(cl.closeReason));
    j.set("snapshots", Json::number(cl.snapshotsReceived));
    j.set("dropped", Json::number(cl.snapshotsDropped));
    j.set("predictionError", Json::number(cl.predictionError));
    j.set("pingMs", Json::number(samples ? pingSum / samples : 0));
    j.set("pingMax", Json::number(pingMax));
    j.set("predErrAvg", Json::number(samples ? errSum / samples : 0));
    j.set("predErrMax", Json::number(errMax));
    j.set("sawEnd", Json::boolean(sawEnd));
    j.set("heroesSeen", Json::number(heroesSeen));
    j.set("lastTick", Json::number(cl.latest().tick));
    j.set("winner", Json::number(cl.latest().winner));
    j.set("heroes", heroesJson(cl.latest()));
    writeResult(a, j);
    return 0;
}

int runOnline(const Args& a, const Content& content) {
    std::string host; uint16_t port = PW_MASTER_PORT;
    if (!masterTarget(a.online, host, port)) {
        logError("online: endereco invalido: %s", a.online.c_str());
        Json j = Json::object();
        j.set("role", Json::string("online_list")); j.set("ok", Json::boolean(false));
        j.set("error", Json::string("invalid address"));
        writeResult(a, j);
        return 2;
    }
    if (!netInit()) { logError("online: falha ao iniciar a rede"); return 5; }
    MasterClient mc;
    MasterStatus st;
    std::string err;
    bool statusOk = mc.status(host, port, PW_PROTOCOL, st, err, 1.0);
    std::vector<RoomInfo> listed;
    if (statusOk) {
        DiscoveryClient dc;
        dc.startTarget(host, port);
        double t0 = nowSeconds();
        while (nowSeconds() - t0 < 2.0) {
            dc.ping();
            for (int k = 0; k < 20 && nowSeconds() - t0 < 2.0; k++) { dc.poll(); sleepMs(25); }
            if (!dc.rooms.empty()) break;
        }
        dc.poll();
        listed = dc.rooms;
        dc.stop();
    }
    Json j = Json::object();
    j.set("role", Json::string("online_list"));
    j.set("status", statusJson(st));
    Json rooms = Json::array();
    for (auto& r : listed) rooms.push(roomJson(r));
    j.set("rooms", rooms);
    j.set("ok", Json::boolean(statusOk));
    if (!statusOk) {
        if (err.empty()) err = "server offline";
        j.set("error", Json::string(err));
        logWarn("online: %s", err.c_str());
        writeResult(a, j);
        return 7;
    }
    writeResult(a, j);
    if (!a.roomCreate.empty()) {
        RoomInfo out;
        uint8_t reason = 0;
        std::string msg, createErr;
        bool ok = mc.createRoom(host, port, PW_PROTOCOL, a.roomCreate, a.name, uint8_t(parseMode(a.mode)), a.map,
                                uint8_t(a.timeLimit), uint8_t(parseDiff(a.difficulty)), out, reason, msg, createErr);
        if (!ok) {
            Json e = Json::object();
            e.set("role", Json::string("online_create")); e.set("ok", Json::boolean(false));
            e.set("reason", Json::number(reason)); e.set("message", Json::string(msg)); e.set("error", Json::string(createErr));
            writeResult(a, e);
            return 9;
        }
        Args ca = a;
        ca.connect = out.address + ":" + std::to_string(out.port);
        ca.discover = false;
        return runClient(ca, content);
    }
    if (!a.roomJoin.empty()) {
        const RoomInfo* found = nullptr;
        for (auto& r : listed) if (r.roomName == a.roomJoin) { found = &r; break; }
        if (!found || found->inMatch) {
            Json e = Json::object();
            e.set("role", Json::string("online_join")); e.set("ok", Json::boolean(false));
            e.set("error", Json::string(!found ? "room not found" : "room in match"));
            writeResult(a, e);
            return 8;
        }
        Args ca = a;
        ca.connect = found->address + ":" + std::to_string(found->port);
        ca.discover = false;
        return runClient(ca, content);
    }
    return 0;
}

}  // namespace

int runHeadless(int argc, char** argv) {
    Args a;
    for (int i = 1; i < argc; i++) {
        std::string k = argv[i];
        if (k == "--headless-host") a.role = "host";
        else if (k == "--headless-client") a.role = "client";
        else if (k == "--headless-local") a.role = "local";
        else if (k == "--online") { a.online = argVal(i, argc, argv); if (a.role.empty()) a.role = "online"; }
        else if (k == "--create-room") { a.roomCreate = argVal(i, argc, argv); if (a.role.empty()) a.role = "online"; }
        else if (k == "--join-room") { a.roomJoin = argVal(i, argc, argv); if (a.role.empty()) a.role = "online"; }
        else if (k == "--owner-start") { a.ownerStart = true; if (a.role.empty()) a.role = "online"; }
        else if (k == "--mode") a.mode = argVal(i, argc, argv);
        else if (k == "--map") a.map = argVal(i, argc, argv);
        else if (k == "--port") a.port = std::atoi(argVal(i, argc, argv));
        else if (k == "--disc-port") a.discPort = std::atoi(argVal(i, argc, argv));
        else if (k == "--wait") a.wait = std::atoi(argVal(i, argc, argv));
        else if (k == "--time-limit") a.timeLimit = std::atoi(argVal(i, argc, argv));
        else if (k == "--max-seconds") a.maxSeconds = std::atof(argVal(i, argc, argv));
        else if (k == "--quit-after") a.quitAfter = std::atof(argVal(i, argc, argv));
        else if (k == "--start-delay") a.startDelay = std::atof(argVal(i, argc, argv));
        else if (k == "--connect") a.connect = argVal(i, argc, argv);
        else if (k == "--discover") a.discover = true;
        else if (k == "--name") a.name = argVal(i, argc, argv);
        else if (k == "--token") a.token = uint32_t(std::strtoul(argVal(i, argc, argv), nullptr, 10));
        else if (k == "--seed") a.seed = uint32_t(std::strtoul(argVal(i, argc, argv), nullptr, 10));
        else if (k == "--difficulty") a.difficulty = argVal(i, argc, argv);
        else if (k == "--result") a.result = argVal(i, argc, argv);
        else if (k == "--data") a.data = argVal(i, argc, argv);
        else if (k == "--no-autoplay") a.autoplay = false;
        else if (k == "--trace") a.trace = true;
    }
    if (a.role.empty()) return -1;
    Paths p = resolvePaths(a.data, "");
    Content content;
    std::string err;
    if (!content.load(p.base, err)) { logError("dados: %s", err.c_str()); return 2; }
    if (a.role == "local") return runLocal(a, content);
    if (a.role == "host") return runHost(a, content);
    if (a.role == "online" || !a.online.empty() || !a.roomCreate.empty() || !a.roomJoin.empty()) return runOnline(a, content);
    return runClient(a, content);
}
