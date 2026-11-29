#include "server.h"

#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <ctime>

#include "../core/json.h"
#include "../core/log.h"
#include "../core/paths.h"

static constexpr uint32_t DISC_ASK = 0x44515750u;
static constexpr uint32_t DISC_REPLY = 0x52515750u;
static constexpr uint32_t DISC_CREATE = 0x43515750u;
static constexpr uint32_t DISC_ERROR = 0x58515750u;
static constexpr uint32_t DISC_STATUS = 0x53515750u;
static constexpr uint32_t DISC_STATUS_REPLY = 0x41515750u;
static constexpr size_t LOG_MAX_BYTES = 1024 * 1024;

static std::string ipToString(uint32_t ipHostOrder) {
    char buf[64] = {0};
    ENetAddress a;
    a.host = ipHostOrder;
    a.port = 0;
    enet_address_get_host_ip(&a, buf, sizeof buf);
    return buf[0] ? std::string(buf) : std::string("0.0.0.0");
}

RoomServer::~RoomServer() { shutdown(); }

int RoomServer::roomCount() const {
    int n = 0;
    for (auto& r : rooms_) if (r.host) n++;
    return n;
}

int RoomServer::playerCount() const {
    int n = 0;
    for (auto& r : rooms_) if (r.host) n += r.host->lobby.playerCount();
    return n;
}

void RoomServer::rotateLogIfNeeded() {
    if (!log_ || logBytes_ < LOG_MAX_BYTES) return;
    std::fclose(log_);
    log_ = nullptr;
    std::string path = cfg_.logFile;
    std::string old = path + ".1";
    std::remove(old.c_str());
    std::rename(path.c_str(), old.c_str());
    log_ = std::fopen(path.c_str(), "ab");
    logBytes_ = 0;
}

void RoomServer::logLine(const char* fmt, ...) {
    char msg[1024];
    va_list ap;
    va_start(ap, fmt);
    std::vsnprintf(msg, sizeof msg, fmt, ap);
    va_end(ap);
    std::time_t t = std::time(nullptr);
    std::tm tm{};
#ifdef _WIN32
    localtime_s(&tm, &t);
#else
    localtime_r(&t, &tm);
#endif
    char ts[64];
    std::strftime(ts, sizeof ts, "%Y-%m-%d %H:%M:%S", &tm);
    std::printf("[%s] %s\n", ts, msg);
    std::fflush(stdout);
    if (log_) {
        int n = std::fprintf(log_, "[%s] %s\n", ts, msg);
        if (n > 0) logBytes_ += size_t(n);
        std::fflush(log_);
        rotateLogIfNeeded();
    }
}

bool RoomServer::openMaster(std::string& err) {
    ENetSocket s = enet_socket_create(ENET_SOCKET_TYPE_DATAGRAM);
    if (s == ENET_SOCKET_NULL) { err = "falha ao criar socket mestre"; return false; }
    enet_socket_set_option(s, ENET_SOCKOPT_NONBLOCK, 1);
    enet_socket_set_option(s, ENET_SOCKOPT_REUSEADDR, 1);
    ENetAddress addr;
    addr.host = ENET_HOST_ANY;
    addr.port = cfg_.masterPort;
    if (enet_socket_bind(s, &addr) != 0) {
        enet_socket_destroy(s);
        err = "porta mestre indisponivel";
        return false;
    }
    masterSock_ = intptr_t(s);
    return true;
}

void RoomServer::closeMaster() {
    if (masterSock_ >= 0) enet_socket_destroy(ENetSocket(masterSock_));
    masterSock_ = -1;
}

void RoomServer::sendDatagram(const ENetAddress& to, const uint8_t* data, size_t len) {
    if (masterSock_ < 0) return;
    ENetBuffer b;
    b.data = const_cast<uint8_t*>(data);
    b.dataLength = len;
    enet_socket_send(ENetSocket(masterSock_), &to, &b, 1);
}

void RoomServer::sendReply(const ENetAddress& from, const RoomInfo& info, uint32_t nonce) {
    ByteWriter w;
    w.u32(DISC_REPLY); w.u16(PW_PROTOCOL); w.u32(nonce);
    w.str(info.roomName); w.str(info.hostName); w.str(info.mapId);
    w.u8(info.players); w.u8(info.maxPlayers); w.u8(info.mode); w.u8(info.inMatch); w.u16(info.port);
    sendDatagram(from, w.buf.data(), w.buf.size());
}

void RoomServer::sendError(const ENetAddress& from, uint8_t reason, const std::string& msg, uint32_t nonce) {
    ByteWriter w;
    w.u32(DISC_ERROR); w.u16(PW_PROTOCOL); w.u32(nonce); w.u8(reason); w.str(msg);
    sendDatagram(from, w.buf.data(), w.buf.size());
}

void RoomServer::sendStatus(const ENetAddress& from, uint32_t nonce) {
    ByteWriter w;
    w.u32(DISC_STATUS_REPLY); w.u16(PW_PROTOCOL); w.u32(nonce);
    w.str(PW_SERVER_VERSION);
    w.u16(uint16_t(roomCount()));
    w.u16(uint16_t(playerCount()));
    w.str(cfg_.motd);
    sendDatagram(from, w.buf.data(), w.buf.size());
}

RoomServer::IpLimit& RoomServer::limitFor(uint32_t ip) {
    IpLimit& l = limits_[ip];
    if (l.windowStart <= 0 || now_ - l.windowStart >= 60.0) {
        l.windowStart = now_;
        l.creates = 0;
        l.connects = 0;
    }
    return l;
}

bool RoomServer::allowPacket(uint32_t ip) {
    // 80 pacotes por SEGUNDO por IP (antes contava por minuto e bloqueava quem so
    // estava com o menu Online aberto: 2 pacotes a cada 2 s por aparelho).
    IpLimit& l = limitFor(ip);
    if (l.secondStart <= 0 || now_ - l.secondStart >= 1.0) { l.secondStart = now_; l.packets = 0; }
    l.packets++;
    return l.packets <= 80;
}

bool RoomServer::allowCreate(uint32_t ip) {
    IpLimit& l = limitFor(ip);
    if (l.creates >= 4 || l.connects >= 8) return false;
    l.creates++;
    l.connects++;
    return true;
}

void RoomServer::noteConnect(uint32_t ip) {
    IpLimit& l = limitFor(ip);
    l.connects++;
}

RoomInfo RoomServer::roomInfo(const ServerRoom& r) const {
    RoomInfo info;
    info.port = r.port;
    info.protocol = PW_PROTOCOL;
    if (r.host) {
        info.roomName = r.host->lobby.roomName;
        info.hostName = r.host->isDedicated() ? (r.creator.empty() ? "Servidor" : r.creator) : r.host->lobby.slots[0].name;
        info.mapId = r.host->lobby.mapId;
        info.players = uint8_t(r.host->lobby.playerCount());
        info.maxPlayers = uint8_t(r.host->maxPlayers());
        info.mode = uint8_t(r.host->lobby.mode);
        info.inMatch = r.host->phase == Session::Phase::Match ? 1 : 0;
    } else if (r.fixed) {
        info.roomName = r.fixedCfg.name;
        info.hostName = "Servidor";
        info.mapId = r.fixedCfg.mapId;
        info.maxPlayers = r.fixedCfg.mode == uint8_t(GameMode::Duel) ? 2 : 4;
        info.mode = r.fixedCfg.mode;
    }
    return info;
}

ServerRoom* RoomServer::findFreeRoom() {
    for (auto& r : rooms_) if (!r.host) return &r;
    return nullptr;
}

bool RoomServer::createRoom(const std::string& roomName, const std::string& playerName, uint8_t mode, const std::string& mapId, uint8_t timeLimit, uint8_t difficulty, RoomInfo& out, uint8_t& reason, std::string& msg, bool fixed, const ServerConfig::FixedRoom* fixedCfg) {
    reason = ME_BAD; msg = "erro interno";
    if (roomCount() >= cfg_.maxRooms) { reason = ME_FULL; msg = "servidor cheio"; return false; }
    std::string cleanRoom = sanitizeName(roomName, badWords_);
    std::string cleanPlayer = sanitizeName(playerName, badWords_);
    if (cleanRoom.empty() || cleanPlayer.empty()) { reason = ME_NAME; msg = "nome invalido"; return false; }
    if (mode > uint8_t(GameMode::Training)) { reason = ME_BAD; msg = "modo invalido"; return false; }
    if (difficulty > 2) { reason = ME_BAD; msg = "dificuldade invalida"; return false; }
    if (!(timeLimit == 0 || (timeLimit >= 5 && timeLimit <= 20))) { reason = ME_BAD; msg = "tempo invalido"; return false; }
    const Map* m = content_.find(mapId);
    if (!m) { reason = ME_BAD; msg = "mapa invalido"; return false; }
    if (!m->supportsMode(modeMapTag(GameMode(mode)))) { reason = ME_BAD; msg = "mapa nao suporta modo"; return false; }

    ServerRoom* slot = findFreeRoom();
    if (!slot) { reason = ME_FULL; msg = "servidor cheio"; return false; }
    std::unique_ptr<HostSession> host(new HostSession());
    std::string err;
    if (!host->initDedicated(&content_, cleanRoom, slot->port, 0, err)) {
        logLine("erro: initDedicated falhou na porta %u: %s", unsigned(slot->port), err.c_str());
        reason = ME_BAD; msg = "falha ao abrir sala";
        return false;
    }
    host->configure(GameMode(mode), mapId, timeLimit, Difficulty(difficulty));
    slot->host = std::move(host);
    slot->creator = cleanPlayer;
    slot->emptySince = -1;
    slot->fixed = fixed;
    if (fixedCfg) slot->fixedCfg = *fixedCfg;
    out = roomInfo(*slot);
    logLine("sala criada: '%s' porta %u mapa %s modo %u", cleanRoom.c_str(), unsigned(slot->port), mapId.c_str(), unsigned(mode));
    return true;
}

void RoomServer::ensureFixedRooms() {
    for (const auto& fr : cfg_.fixedRooms) {
        bool exists = false;
        for (auto& r : rooms_) if (r.host && r.host->lobby.roomName == fr.name) { exists = true; break; }
        if (exists) continue;
        RoomInfo out; uint8_t reason = 0; std::string msg;
        ServerConfig::FixedRoom cfg = fr;
        if (createRoom(fr.name, "Servidor", fr.mode, fr.mapId, fr.timeLimit, fr.difficulty, out, reason, msg, true, &cfg)) {
            logLine("sala fixa pronta: '%s' porta %u", out.roomName.c_str(), unsigned(out.port));
        } else {
            logLine("erro: sala fixa '%s': %s", fr.name.c_str(), msg.c_str());
        }
    }
}

bool RoomServer::init(const std::string& baseDir, const ServerConfig& cfg, std::string& err) {
    shutdown();
    baseDir_ = baseDir;
    cfg_ = cfg;
    now_ = nowSeconds();
    if (!netInit()) { err = "falha ao iniciar rede"; return false; }
    if (!content_.load(baseDir_, err)) return false;
    {
        std::string bw = cfg_.badWordsFile;
        if (!bw.empty() && bw.find(':') == std::string::npos && bw[0] != '/' && bw[0] != '\\') {
            std::string direct = joinPath(baseDir_, bw);
            if (fileExists(direct)) bw = direct;
            else if (bw.find('/') != std::string::npos || bw.find('\\') != std::string::npos) bw = joinPath(baseDir_, "data/" + bw);
            else bw = joinPath(baseDir_, "data/server/" + bw);
        }
        badWords_.clear();
        std::string text;
        if (readTextFile(bw, text)) {
            std::string cur;
            for (char c : text) {
                if (c == '\r' || c == '\n') { if (!cur.empty() && cur[0] != '#') badWords_.push_back(cur); cur.clear(); }
                else cur.push_back(c);
            }
            if (!cur.empty() && cur[0] != '#') badWords_.push_back(cur);
        }
    }
    cfg_.logFile = cfg_.logFile.empty() ? "server.log" : cfg_.logFile;
    log_ = std::fopen(cfg_.logFile.c_str(), "ab");
    logBytes_ = log_ ? std::ftell(log_) : 0;
    if (cfg_.maxRooms < 1) cfg_.maxRooms = 1;
    if (cfg_.maxRooms > PW_SERVER_ROOMS) cfg_.maxRooms = PW_SERVER_ROOMS;
    rooms_.clear();
    rooms_.resize(size_t(cfg_.maxRooms));
    for (int i = 0; i < cfg_.maxRooms; i++) rooms_[size_t(i)].port = uint16_t(cfg_.firstRoomPort + i);
    if (!openMaster(err)) return false;
    logLine("servidor iniciado: mestre %u, salas %u..%u", unsigned(cfg_.masterPort), unsigned(cfg_.firstRoomPort), unsigned(cfg_.firstRoomPort + cfg_.maxRooms - 1));
    ensureFixedRooms();
    return true;
}

void RoomServer::handlePacket(const uint8_t* data, size_t len, const ENetAddress& from) {
    if (len < 10) return;
    if (!allowPacket(from.host)) return;
    ByteReader r(data, len);
    uint32_t magic = r.u32();
    uint16_t proto = r.u16();
    uint32_t nonce = r.u32();
    if (!r.ok) return;

    if (magic == DISC_ASK) {
        if (proto != PW_PROTOCOL) return;
        for (auto& room : rooms_) {
            if (!room.host) continue;
            sendReply(from, roomInfo(room), nonce);
        }
        return;
    }
    if (magic == DISC_STATUS) {
        if (proto != PW_PROTOCOL) return;
        sendStatus(from, nonce);
        return;
    }
    if (magic == DISC_CREATE) {
        std::string ip = ipToString(from.host);
        if (proto != PW_PROTOCOL) { sendError(from, ME_VERSION, "versao incompativel", nonce); logLine("erro: versao incompativel de %s", ip.c_str()); return; }
        std::string roomName = r.str(32);
        std::string playerName = r.str(32);
        uint8_t mode = r.u8();
        std::string mapId = r.str(32);
        uint8_t timeLimit = r.u8();
        uint8_t difficulty = r.u8();
        if (!r.ok || !r.atEnd()) { sendError(from, ME_BAD, "pedido invalido", nonce); return; }
        if (!allowCreate(from.host)) { sendError(from, ME_LIMIT, "limite de criacao", nonce); logLine("limite: criacao bloqueada de %s", ip.c_str()); return; }
        RoomInfo out; uint8_t reason = 0; std::string msg;
        if (createRoom(roomName, playerName, mode, mapId, timeLimit, difficulty, out, reason, msg, false)) {
            out.address = "";
            sendReply(from, out, nonce);
            logLine("criacao: ip=%s sala='%s' porta=%u", ip.c_str(), out.roomName.c_str(), unsigned(out.port));
        } else {
            sendError(from, reason, msg, nonce);
            logLine("erro criacao: ip=%s motivo=%u msg=%s", ip.c_str(), unsigned(reason), msg.c_str());
        }
        return;
    }
}

void RoomServer::pollMaster() {
    if (masterSock_ < 0) return;
    uint8_t buf[1400];
    for (int i = 0; i < 32; i++) {
        ENetAddress from;
        ENetBuffer b; b.data = buf; b.dataLength = sizeof buf;
        int n = enet_socket_receive(ENetSocket(masterSock_), &from, &b, 1);
        if (n <= 0) break;
        handlePacket(buf, size_t(n), from);
    }
}

void RoomServer::poll() {
    now_ = nowSeconds();
    pollMaster();
}

void RoomServer::update(double dt) {
    now_ = nowSeconds();
    LocalInput in;
    for (auto& room : rooms_) {
        if (!room.host) continue;
        bool hadHumans = room.host->lobby.playerCount() > 0;
        bool wasMatch = room.host->phase == Session::Phase::Match;
        room.host->update(dt, in);
        bool ended = wasMatch && room.host->phase != Session::Phase::Match;
        if (ended) logLine("partida encerrada: porta %u sala '%s'", unsigned(room.port), room.host->lobby.roomName.c_str());
        bool hasHumans = room.host->lobby.playerCount() > 0;
        if (hasHumans) room.emptySince = -1;
        else if (room.emptySince < 0) room.emptySince = now_;
        if (!hadHumans && hasHumans) logLine("sala ativa: porta %u", unsigned(room.port));
        if (room.emptySince >= 0 && now_ - room.emptySince >= 60.0) {
            logLine("sala fechada: porta %u sala '%s'", unsigned(room.port), room.host->lobby.roomName.c_str());
            room.host->shutdown();
            room.host.reset();
            room.emptySince = -1;
            if (room.fixed) {
                RoomInfo out; uint8_t reason = 0; std::string msg;
                ServerConfig::FixedRoom cfg = room.fixedCfg;
                createRoom(cfg.name, "Servidor", cfg.mode, cfg.mapId, cfg.timeLimit, cfg.difficulty, out, reason, msg, true, &cfg);
            }
        }
    }
}

void RoomServer::shutdown() {
    for (auto& room : rooms_) {
        if (room.host) { room.host->shutdown(); room.host.reset(); }
    }
    rooms_.clear();
    closeMaster();
    if (log_) { std::fclose(log_); log_ = nullptr; }
    content_ = Content();
    limits_.clear();
    netShutdown();
}

#include <chrono>
#include <thread>

#include "../core/json.h"
#include "../core/log.h"
#include "../core/paths.h"

static const char* argVal(int& i, int argc, char** argv) { return i + 1 < argc ? argv[++i] : ""; }

static ServerConfig loadConfig(const std::string& baseDir, const std::string& configPath) {
    ServerConfig cfg;
    Json j;
    std::string err;
    std::string path = configPath.empty() ? joinPath(baseDir, "server/server.json") : configPath;
    if (loadJsonFile(path, j, err) && j.isObject()) {
        cfg.masterPort = uint16_t(j.num("masterPort", cfg.masterPort));
        cfg.firstRoomPort = uint16_t(j.num("firstRoomPort", cfg.firstRoomPort));
        cfg.maxRooms = int(j.num("maxRooms", cfg.maxRooms));
        cfg.motd = j.str("motd", cfg.motd);
        cfg.badWordsFile = j.str("badWords", cfg.badWordsFile);
        cfg.logFile = j.str("logFile", cfg.logFile);
        const Json& fixed = j["fixedRooms"];
        if (fixed.isArray()) {
            for (size_t i = 0; i < fixed.size(); i++) {
                const Json& r = fixed.at(i);
                if (!r.isObject()) continue;
                ServerConfig::FixedRoom fr;
                fr.name = r.str("name", "");
                fr.mapId = r.str("mapId", "vale");
                fr.mode = uint8_t(r.num("mode", 0));
                fr.timeLimit = uint8_t(r.num("timeLimit", 15));
                fr.difficulty = uint8_t(r.num("difficulty", 1));
                if (!fr.name.empty()) cfg.fixedRooms.push_back(fr);
            }
        }
    }
    if (cfg.maxRooms < 1) cfg.maxRooms = 1;
    if (cfg.maxRooms > PW_SERVER_ROOMS) cfg.maxRooms = PW_SERVER_ROOMS;
    return cfg;
}

int runServer(int argc, char** argv) {
    std::string dataArg, saveArg, configPath;
    uint16_t masterPort = 0, firstPort = 0;
    int maxRooms = -1;
    for (int i = 1; i < argc; i++) {
        std::string a = argv[i];
        if (a == "--data") dataArg = argVal(i, argc, argv);
        else if (a == "--save") saveArg = argVal(i, argc, argv);
        else if (a == "--config") configPath = argVal(i, argc, argv);
        else if (a == "--master-port") masterPort = uint16_t(std::atoi(argVal(i, argc, argv)));
        else if (a == "--first-port") firstPort = uint16_t(std::atoi(argVal(i, argc, argv)));
        else if (a == "--rooms") maxRooms = std::atoi(argVal(i, argc, argv));
    }
    Paths paths = resolvePaths(dataArg, saveArg);
    logInit(joinPath(paths.save, "server.log"));
    ServerConfig cfg = loadConfig(paths.base, configPath);
    if (masterPort) cfg.masterPort = masterPort;
    if (firstPort) cfg.firstRoomPort = firstPort;
    if (maxRooms > 0) cfg.maxRooms = maxRooms;
    if (cfg.logFile.find(':') == std::string::npos && cfg.logFile.find('/') == std::string::npos && cfg.logFile.find('\\') == std::string::npos)
        cfg.logFile = joinPath(paths.save, cfg.logFile);

    RoomServer server;
    std::string err;
    if (!server.init(paths.base, cfg, err)) {
        logError("servidor: %s", err.c_str());
        logShutdown();
        return 2;
    }
    logInfo("servidor pronto: mestre %u salas %d", unsigned(cfg.masterPort), cfg.maxRooms);
    using clock = std::chrono::steady_clock;
    auto last = clock::now();
    while (true) {
        auto now = clock::now();
        double dt = std::chrono::duration<double>(now - last).count();
        last = now;
        if (dt > 0.05) dt = 0.05;
        server.poll();
        server.update(dt);
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    server.shutdown();
    logShutdown();
    return 0;
}
