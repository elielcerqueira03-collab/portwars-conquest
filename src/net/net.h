// PortWars: Conquest - transporte (ENet) e descoberta de salas por broadcast UDP
#pragma once
#include <cstdint>
#include <string>
#include <vector>

constexpr uint32_t PW_MAGIC = 0x31515750u;     // "PWQ1"
constexpr uint16_t PW_PROTOCOL = 10;            // incrementar a cada mudanca incompatível
constexpr uint8_t PW_NO_OWNER = 255;
constexpr uint16_t PW_DEFAULT_PORT = 47820;    // partida (ENet/UDP)
constexpr uint16_t PW_DISCOVERY_PORT = 47821;  // descoberta (UDP broadcast)
constexpr size_t PW_MAX_PACKET = 16384;

enum NetChannel : uint8_t { CH_RELIABLE = 0, CH_UNRELIABLE = 1, CH_COUNT = 2 };

enum MsgType : uint8_t {
    MSG_HELLO = 1, MSG_WELCOME, MSG_REJECT, MSG_LOBBY, MSG_LOBBY_SET, MSG_START, MSG_INPUT, MSG_ACTION,
    MSG_SNAPSHOT, MSG_FEED, MSG_END, MSG_TO_LOBBY, MSG_PLAYER_STATUS, MSG_CHAT,
    MSG_ROOM_CONFIG, MSG_SLOT_KIND, MSG_START_REQUEST, MSG_KICK
};

enum RejectReason : uint8_t { RJ_FULL = 1, RJ_VERSION, RJ_DATA, RJ_IN_MATCH, RJ_BAD };

struct NetEvent {
    enum Type { Connect, Disconnect, Data } type = Data;
    int peer = -1;
    uint8_t channel = 0;
    std::vector<uint8_t> data;
};

bool netInit();       // inicializa ENet uma vez
void netShutdown();

class NetServer {
public:
    ~NetServer();
    bool start(uint16_t port, int maxClients, std::string& err);
    void stop();
    bool running() const { return host_ != nullptr; }
    void service(std::vector<NetEvent>& out);
    void send(int peer, uint8_t channel, const std::vector<uint8_t>& data, bool reliable);
    void broadcast(uint8_t channel, const std::vector<uint8_t>& data, bool reliable);
    void disconnect(int peer);
    uint32_t rtt(int peer) const;
    std::string address(int peer) const;
    void flush();
private:
    void* host_ = nullptr;
    std::vector<void*> peers_;
};

class NetClient {
public:
    ~NetClient();
    bool connect(const std::string& host, uint16_t port, std::string& err);
    void close();
    bool connected() const { return connected_; }
    bool active() const { return host_ != nullptr; }
    void service(std::vector<NetEvent>& out);
    void send(uint8_t channel, const std::vector<uint8_t>& data, bool reliable);
    uint32_t rtt() const;
    void flush();
private:
    void* host_ = nullptr;
    void* peer_ = nullptr;
    bool connected_ = false;
};

struct RoomInfo {
    std::string address;   // IP de quem respondeu
    uint16_t port = PW_DEFAULT_PORT;
    std::string roomName, hostName, mapId;
    uint8_t players = 0, maxPlayers = 4, mode = 0, inMatch = 0;
    uint16_t protocol = 0;
    double lastSeen = 0;
    int pingMs = 0;
};

// Lado do host: responde a pedidos de descoberta
class DiscoveryResponder {
public:
    ~DiscoveryResponder();
    bool start(uint16_t port);
    void stop();
    void poll(const RoomInfo& info);  // responde quem perguntou
private:
    intptr_t sock_ = -1;
};

// Lado do cliente: envia broadcast e coleta respostas
class DiscoveryClient {
public:
    ~DiscoveryClient();
    bool start(uint16_t discoveryPort);
    bool startTarget(const std::string& host, uint16_t port);
    void stop();
    void ping();      // envia pedido (broadcast + localhost, ou unicast quando ha alvo)
    void poll();
    std::vector<RoomInfo> rooms;
private:
    intptr_t sock_ = -1;
    std::string targetHost_;
    uint16_t port_ = PW_DISCOVERY_PORT;
    double lastPing_ = 0;
};

// Enderecos IPv4 desta maquina na rede local (para mostrar no lobby)
std::vector<std::string> localAddresses();

// Analisa "ip" ou "ip:porta"
bool parseHostPort(const std::string& s, std::string& host, uint16_t& port);
