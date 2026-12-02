// PortWars: Conquest - servidor dedicado (porta mestre + salas HostSession)
#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include <enet/enet.h>

#include "../net/online.h"
#include "../net/session.h"

struct ServerConfig {
    uint16_t masterPort = PW_MASTER_PORT;
    uint16_t firstRoomPort = PW_SERVER_FIRST_PORT;
    int maxRooms = PW_SERVER_ROOMS;
    std::string motd = "PortWars: Conquest";
    std::string badWordsFile = "data/server/badwords.txt";
    std::string logFile = "server.log";
    struct FixedRoom {
        std::string name, mapId = "vale";
        uint8_t mode = 0, timeLimit = 10, difficulty = 1;
    };
    std::vector<FixedRoom> fixedRooms;
};

struct ServerRoom {
    std::unique_ptr<HostSession> host;
    uint16_t port = 0;
    std::string creator;
    double emptySince = -1;
    bool fixed = false;
    ServerConfig::FixedRoom fixedCfg;
};

class RoomServer {
public:
    ~RoomServer();
    bool init(const std::string& baseDir, const ServerConfig& cfg, std::string& err);
    void poll();
    void update(double dt);
    void shutdown();
    int roomCount() const;
    int playerCount() const;

private:
    struct IpLimit {
        double windowStart = 0;   // janela de 60 s: criacoes/conexoes
        double secondStart = 0;   // janela de 1 s: pacotes
        int packets = 0;
        int creates = 0;
        int connects = 0;
    };

    bool openMaster(std::string& err);
    void closeMaster();
    void pollMaster();
    void handlePacket(const uint8_t* data, size_t len, const ENetAddress& from);
    void sendDatagram(const ENetAddress& to, const uint8_t* data, size_t len);
    void sendReply(const ENetAddress& from, const RoomInfo& info, uint32_t nonce);
    void sendError(const ENetAddress& from, uint8_t reason, const std::string& msg, uint32_t nonce);
    void sendStatus(const ENetAddress& from, uint32_t nonce);
    bool allowPacket(uint32_t ip);
    bool allowCreate(uint32_t ip);
    void noteConnect(uint32_t ip);
    IpLimit& limitFor(uint32_t ip);
    RoomInfo roomInfo(const ServerRoom& r) const;
    ServerRoom* findFreeRoom();
    bool createRoom(const std::string& roomName, const std::string& playerName, uint8_t mode, const std::string& mapId, uint8_t timeLimit, uint8_t difficulty, RoomInfo& out, uint8_t& reason, std::string& msg, bool fixed, const ServerConfig::FixedRoom* fixedCfg = nullptr);
    void ensureFixedRooms();
    void logLine(const char* fmt, ...);
    void rotateLogIfNeeded();

    std::string baseDir_;
    ServerConfig cfg_;
    Content content_;
    std::vector<std::string> badWords_;
    std::vector<ServerRoom> rooms_;
    std::unordered_map<uint32_t, IpLimit> limits_;
    intptr_t masterSock_ = -1;
    FILE* log_ = nullptr;
    size_t logBytes_ = 0;
    double now_ = 0;
};

int runServer(int argc, char** argv);
