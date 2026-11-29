#include "online.h"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <ctime>

#include <enet/enet.h>

#include "../core/json.h"
#include "../core/log.h"
#include "../core/paths.h"

static constexpr uint32_t DISC_ASK = 0x44515750u;    // PWQD
static constexpr uint32_t DISC_REPLY = 0x52515750u;  // PWQR
static constexpr uint32_t DISC_CREATE = 0x43515750u; // PWQC
static constexpr uint32_t DISC_ERROR = 0x58515750u;  // PWQX
static constexpr uint32_t DISC_STATUS = 0x53515750u; // PWQS
static constexpr uint32_t DISC_STATUS_REPLY = 0x41515750u; // PWQA

bool masterWriteDiscover(ByteWriter& w, uint16_t protocol, uint32_t nonce) {
    w.buf.clear();
    w.u32(DISC_ASK); w.u16(protocol); w.u32(nonce);
    return true;
}

bool masterWriteCreate(ByteWriter& w, uint16_t protocol, uint32_t nonce, const std::string& roomName, const std::string& playerName, uint8_t mode, const std::string& mapId, uint8_t timeLimit, uint8_t difficulty) {
    w.buf.clear();
    w.u32(DISC_CREATE); w.u16(protocol); w.u32(nonce);
    w.str(roomName); w.str(playerName); w.u8(mode); w.str(mapId);
    w.u8(timeLimit); w.u8(difficulty);
    return true;
}

bool masterWriteStatus(ByteWriter& w, uint16_t protocol, uint32_t nonce) {
    w.buf.clear();
    w.u32(DISC_STATUS); w.u16(protocol); w.u32(nonce);
    return true;
}

static bool readRoomReply(ByteReader& r, RoomInfo& out, uint16_t expectedProtocol) {
    uint32_t magic = r.u32();
    if (magic != DISC_REPLY) return false;
    out.protocol = r.u16();
    uint32_t nonce = r.u32();
    (void)nonce;
    out.roomName = r.str(32);
    out.hostName = r.str(32);
    out.mapId = r.str(32);
    out.players = r.u8();
    out.maxPlayers = r.u8();
    out.mode = r.u8();
    out.inMatch = r.u8();
    out.port = r.u16();
    if (!r.ok || !r.atEnd()) return false;
    if (expectedProtocol != 0 && out.protocol != expectedProtocol) return false;
    return true;
}

bool masterParseReply(const uint8_t* data, size_t len, RoomInfo& out, uint16_t expectedProtocol) {
    ByteReader r(data, len);
    return readRoomReply(r, out, expectedProtocol);
}

bool masterParseError(const uint8_t* data, size_t len, uint8_t& reason, std::string& msg) {
    ByteReader r(data, len);
    if (r.u32() != DISC_ERROR) return false;
    uint16_t proto = r.u16();
    (void)proto;
    uint32_t nonce = r.u32();
    (void)nonce;
    reason = r.u8();
    msg = r.str(64);
    return r.ok && r.atEnd();
}

bool masterParseStatus(const uint8_t* data, size_t len, MasterStatus& out) {
    ByteReader r(data, len);
    if (r.u32() != DISC_STATUS_REPLY) return false;
    uint16_t proto = r.u16();
    (void)proto;
    uint32_t nonce = r.u32();
    (void)nonce;
    out.version = r.str(32);
    out.rooms = r.u16();
    out.players = r.u16();
    out.motd = r.str(128);
    return r.ok && r.atEnd();
}

static bool isControlChar(unsigned char c) {
    return c < 32 || c == 127;
}

std::string sanitizeName(const std::string& s, const std::vector<std::string>& badWords) {
    std::string out;
    out.reserve(s.size());
    for (unsigned char c : s) {
        if (isControlChar(c)) continue;
        out.push_back(char(c));
        if (out.size() >= 20) break;
    }
    size_t b = out.find_first_not_of(" \t\r\n");
    size_t e = out.find_last_not_of(" \t\r\n");
    if (b == std::string::npos) return {};
    out = out.substr(b, e - b + 1);
    std::string low = out;
    for (char& c : low) c = char(std::tolower(static_cast<unsigned char>(c)));
    for (const std::string& bad : badWords) {
        if (bad.empty()) continue;
        std::string bl = bad;
        for (char& c : bl) c = char(std::tolower(static_cast<unsigned char>(c)));
        if (low.find(bl) != std::string::npos) return {};
    }
    return out;
}

std::string loadDefaultServer(const std::string& baseDir) {
    std::string path = joinPath(baseDir, "data/online.json");
    if (!fileExists(path)) path = joinPath(baseDir, "online.json");
    if (!fileExists(path)) return {};
    Json j; std::string err;
    if (!loadJsonFile(path, j, err) || !j.isObject()) return {};
    std::string s = j.str("defaultServer", "");
    while (!s.empty() && (s.back() == ' ' || s.back() == '\r' || s.back() == '\n')) s.pop_back();
    std::string h; uint16_t p = PW_MASTER_PORT;
    if (s.empty() || s.size() > 128 || !parseHostPort(s, h, p)) return {};
    return s;
}

std::vector<std::string> loadBadWords(const std::string& baseDir) {
    std::vector<std::string> out;
    std::string path = joinPath(baseDir, "data/server/badwords.txt");
    if (!fileExists(path)) path = joinPath(baseDir, "server/badwords.txt");
    std::string text;
    if (!readTextFile(path, text)) return out;
    std::string cur;
    for (char c : text) {
        if (c == '\r' || c == '\n') {
            if (!cur.empty() && cur[0] != '#') out.push_back(cur);
            cur.clear();
        } else {
            cur.push_back(c);
        }
    }
    if (!cur.empty() && cur[0] != '#') out.push_back(cur);
    return out;
}

MasterClient::~MasterClient() {
    if (sock_ >= 0) { enet_socket_destroy(ENetSocket(sock_)); sock_ = -1; }
}

bool MasterClient::request(const std::string& host, uint16_t port, const ByteWriter& w, std::vector<uint8_t>& reply, std::string& err, double timeout) {
    if (sock_ < 0) {
        ENetSocket s = enet_socket_create(ENET_SOCKET_TYPE_DATAGRAM);
        if (s == ENET_SOCKET_NULL) { err = "socket"; return false; }
        enet_socket_set_option(s, ENET_SOCKOPT_NONBLOCK, 1);
        sock_ = intptr_t(s);
    }
    ENetAddress addr;
    if (enet_address_set_host(&addr, host.c_str()) != 0) { err = "endereco invalido"; return false; }
    addr.port = port;
    ENetBuffer outb;
    outb.data = const_cast<uint8_t*>(w.buf.data());
    outb.dataLength = w.buf.size();
    if (enet_socket_send(ENetSocket(sock_), &addr, &outb, 1) < 0) { err = "envio"; return false; }
    double end = nowSeconds() + timeout;
    uint8_t buf[1400];
    while (nowSeconds() < end) {
        ENetAddress from;
        ENetBuffer inb; inb.data = buf; inb.dataLength = sizeof buf;
        int n = enet_socket_receive(ENetSocket(sock_), &from, &inb, 1);
        if (n > 0) { reply.assign(buf, buf + n); return true; }
        ENetSocketSet set;
        ENET_SOCKETSET_EMPTY(set);
        ENET_SOCKETSET_ADD(set, ENetSocket(sock_));
        enet_socketset_select(ENetSocket(sock_), &set, nullptr, 50);
    }
    err = "timeout";
    return false;
}

bool MasterClient::createRoom(const std::string& host, uint16_t port, uint16_t protocol, const std::string& roomName, const std::string& playerName, uint8_t mode, const std::string& mapId, uint8_t timeLimit, uint8_t difficulty, RoomInfo& out, uint8_t& reason, std::string& msg, std::string& err, double timeout) {
    reason = 0; msg.clear();
    uint32_t nonce = uint32_t(nowSeconds() * 1000.0) ^ 0xC0DEu;
    ByteWriter w;
    masterWriteCreate(w, protocol, nonce, roomName, playerName, mode, mapId, timeLimit, difficulty);
    std::vector<uint8_t> reply;
    if (!request(host, port, w, reply, err, timeout)) return false;
    if (masterParseReply(reply.data(), reply.size(), out, protocol)) {
        out.address = host;
        return true;
    }
    if (masterParseError(reply.data(), reply.size(), reason, msg)) {
        err = msg.empty() ? "erro do servidor" : msg;
        return false;
    }
    err = "resposta invalida";
    return false;
}

bool MasterClient::status(const std::string& host, uint16_t port, uint16_t protocol, MasterStatus& out, std::string& err, double timeout) {
    uint32_t nonce = uint32_t(nowSeconds() * 1000.0) ^ 0x51A7u;
    ByteWriter w;
    masterWriteStatus(w, protocol, nonce);
    std::vector<uint8_t> reply;
    if (!request(host, port, w, reply, err, timeout)) return false;
    if (!masterParseStatus(reply.data(), reply.size(), out)) { err = "resposta invalida"; return false; }
    (void)protocol;
    return true;
}
