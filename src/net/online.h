// PortWars: Conquest - protocolo da porta mestre e utilidades online
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "../core/bytes.h"
#include "net.h"
#include "portwars/version.h"

constexpr uint16_t PW_MASTER_PORT = 47900;
constexpr uint16_t PW_SERVER_ROOMS = 32;
constexpr uint16_t PW_SERVER_FIRST_PORT = 47901;
constexpr const char* PW_SERVER_VERSION = PORTWARS_VERSION;

enum MasterError : uint8_t { ME_FULL = 1, ME_VERSION, ME_NAME, ME_LIMIT, ME_BAD };

struct MasterStatus {
    std::string version, motd;
    uint16_t rooms = 0, players = 0;
};

bool masterWriteDiscover(ByteWriter& w, uint16_t protocol, uint32_t nonce);
bool masterWriteCreate(ByteWriter& w, uint16_t protocol, uint32_t nonce, const std::string& roomName, const std::string& playerName, uint8_t mode, const std::string& mapId, uint8_t timeLimit, uint8_t difficulty);
bool masterWriteStatus(ByteWriter& w, uint16_t protocol, uint32_t nonce);
bool masterParseReply(const uint8_t* data, size_t len, RoomInfo& out, uint16_t expectedProtocol);
bool masterParseError(const uint8_t* data, size_t len, uint8_t& reason, std::string& msg);
bool masterParseStatus(const uint8_t* data, size_t len, MasterStatus& out);
std::string sanitizeName(const std::string& s, const std::vector<std::string>& badWords);
std::vector<std::string> loadBadWords(const std::string& baseDir);
// Servidor online padrao do pacote (data/online.json, campo "defaultServer"); vazio se ausente/invalido.
std::string loadDefaultServer(const std::string& baseDir);

class MasterClient {
public:
    ~MasterClient();
    bool createRoom(const std::string& host, uint16_t port, uint16_t protocol, const std::string& roomName, const std::string& playerName, uint8_t mode, const std::string& mapId, uint8_t timeLimit, uint8_t difficulty, RoomInfo& out, uint8_t& reason, std::string& msg, std::string& err, double timeout = 2.0);
    bool status(const std::string& host, uint16_t port, uint16_t protocol, MasterStatus& out, std::string& err, double timeout = 1.0);

private:
    intptr_t sock_ = -1;
    bool request(const std::string& host, uint16_t port, const ByteWriter& w, std::vector<uint8_t>& reply, std::string& err, double timeout);
};
