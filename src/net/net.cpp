#include "net.h"

#include <enet/enet.h>

#include <cstdlib>
#include <cstring>

#ifdef _WIN32
#include <ws2tcpip.h>
#elif defined(__SWITCH__)
#include <arpa/inet.h>
#include <netinet/in.h>
#include <unistd.h>
#else
#include <arpa/inet.h>
#include <ifaddrs.h>
#include <netinet/in.h>
#endif

#include "../core/bytes.h"
#include "../core/log.h"

static int gNetRefs = 0;

bool netInit() {
    if (gNetRefs++ > 0) return true;
    if (enet_initialize() != 0) { gNetRefs = 0; logError("rede: falha ao iniciar ENet"); return false; }
    return true;
}
void netShutdown() {
    if (gNetRefs > 0 && --gNetRefs == 0) enet_deinitialize();
}

static ENetPacket* makePacket(const std::vector<uint8_t>& d, bool reliable, uint8_t channel) {
    enet_uint32 flags = reliable ? ENET_PACKET_FLAG_RELIABLE : (channel == CH_UNRELIABLE ? ENET_PACKET_FLAG_UNRELIABLE_FRAGMENT : 0);
    return enet_packet_create(d.data(), d.size(), flags);
}

// ---------------------------------------------------------------- servidor

NetServer::~NetServer() { stop(); }

bool NetServer::start(uint16_t port, int maxClients, std::string& err) {
    stop();
    ENetAddress addr;
    addr.host = ENET_HOST_ANY;
    addr.port = port;
    ENetHost* h = enet_host_create(&addr, size_t(maxClients), CH_COUNT, 0, 0);
    if (!h) { err = "porta " + std::to_string(port) + " indisponivel"; return false; }
    enet_host_compress_with_range_coder(h);
    host_ = h;
    peers_.assign(size_t(maxClients), nullptr);
    return true;
}

void NetServer::stop() {
    if (!host_) return;
    ENetHost* h = static_cast<ENetHost*>(host_);
    for (auto* p : peers_) if (p) enet_peer_disconnect_now(static_cast<ENetPeer*>(p), 0);
    enet_host_flush(h);
    enet_host_destroy(h);
    host_ = nullptr;
    peers_.clear();
}

void NetServer::service(std::vector<NetEvent>& out) {
    if (!host_) return;
    ENetHost* h = static_cast<ENetHost*>(host_);
    ENetEvent ev;
    int guard = 0;
    while (guard++ < 512 && enet_host_service(h, &ev, 0) > 0) {
        NetEvent ne;
        switch (ev.type) {
            case ENET_EVENT_TYPE_CONNECT: {
                int idx = -1;
                for (size_t i = 0; i < peers_.size(); i++) if (!peers_[i]) { idx = int(i); break; }
                if (idx < 0) { enet_peer_disconnect_now(ev.peer, RJ_FULL); break; }
                peers_[size_t(idx)] = ev.peer;
                ev.peer->data = reinterpret_cast<void*>(intptr_t(idx + 1));
                enet_peer_timeout(ev.peer, 0, 4000, 8000);
                ne.type = NetEvent::Connect; ne.peer = idx;
                out.push_back(std::move(ne));
                break;
            }
            case ENET_EVENT_TYPE_DISCONNECT: {
                int idx = int(reinterpret_cast<intptr_t>(ev.peer->data)) - 1;
                if (idx >= 0 && idx < int(peers_.size())) {
                    peers_[size_t(idx)] = nullptr;
                    ne.type = NetEvent::Disconnect; ne.peer = idx;
                    out.push_back(std::move(ne));
                }
                ev.peer->data = nullptr;
                break;
            }
            case ENET_EVENT_TYPE_RECEIVE: {
                int idx = int(reinterpret_cast<intptr_t>(ev.peer->data)) - 1;
                if (idx >= 0 && ev.packet->dataLength <= PW_MAX_PACKET) {
                    ne.type = NetEvent::Data; ne.peer = idx; ne.channel = ev.channelID;
                    ne.data.assign(ev.packet->data, ev.packet->data + ev.packet->dataLength);
                    out.push_back(std::move(ne));
                }
                enet_packet_destroy(ev.packet);
                break;
            }
            default: break;
        }
    }
}

void NetServer::send(int peer, uint8_t channel, const std::vector<uint8_t>& data, bool reliable) {
    if (!host_ || peer < 0 || peer >= int(peers_.size()) || !peers_[size_t(peer)]) return;
    enet_peer_send(static_cast<ENetPeer*>(peers_[size_t(peer)]), channel, makePacket(data, reliable, channel));
}

void NetServer::broadcast(uint8_t channel, const std::vector<uint8_t>& data, bool reliable) {
    if (!host_) return;
    enet_host_broadcast(static_cast<ENetHost*>(host_), channel, makePacket(data, reliable, channel));
}

void NetServer::disconnect(int peer) {
    if (!host_ || peer < 0 || peer >= int(peers_.size()) || !peers_[size_t(peer)]) return;
    enet_peer_disconnect_later(static_cast<ENetPeer*>(peers_[size_t(peer)]), 0);
}

uint32_t NetServer::rtt(int peer) const {
    if (!host_ || peer < 0 || peer >= int(peers_.size()) || !peers_[size_t(peer)]) return 0;
    return static_cast<ENetPeer*>(peers_[size_t(peer)])->roundTripTime;
}

std::string NetServer::address(int peer) const {
    if (!host_ || peer < 0 || peer >= int(peers_.size()) || !peers_[size_t(peer)]) return {};
    char buf[64] = {0};
    enet_address_get_host_ip(&static_cast<ENetPeer*>(peers_[size_t(peer)])->address, buf, sizeof buf);
    return buf;
}

void NetServer::flush() { if (host_) enet_host_flush(static_cast<ENetHost*>(host_)); }

// ---------------------------------------------------------------- cliente

NetClient::~NetClient() { close(); }

bool NetClient::connect(const std::string& hostName, uint16_t port, std::string& err) {
    close();
    ENetHost* h = enet_host_create(nullptr, 1, CH_COUNT, 0, 0);
    if (!h) { err = "nao foi possivel criar o socket"; return false; }
    enet_host_compress_with_range_coder(h);
    ENetAddress addr;
    if (enet_address_set_host(&addr, hostName.c_str()) != 0) { enet_host_destroy(h); err = "endereco invalido"; return false; }
    addr.port = port;
    ENetPeer* p = enet_host_connect(h, &addr, CH_COUNT, PW_MAGIC);
    if (!p) { enet_host_destroy(h); err = "falha ao conectar"; return false; }
    enet_peer_timeout(p, 0, 4000, 8000);
    host_ = h; peer_ = p; connected_ = false;
    return true;
}

void NetClient::close() {
    if (!host_) return;
    ENetHost* h = static_cast<ENetHost*>(host_);
    if (peer_) {
        enet_peer_disconnect_now(static_cast<ENetPeer*>(peer_), 0);
        enet_host_flush(h);
    }
    enet_host_destroy(h);
    host_ = nullptr; peer_ = nullptr; connected_ = false;
}

void NetClient::service(std::vector<NetEvent>& out) {
    if (!host_) return;
    ENetHost* h = static_cast<ENetHost*>(host_);
    ENetEvent ev;
    int guard = 0;
    while (guard++ < 512 && host_ && enet_host_service(h, &ev, 0) > 0) {
        NetEvent ne;
        switch (ev.type) {
            case ENET_EVENT_TYPE_CONNECT:
                connected_ = true;
                ne.type = NetEvent::Connect; ne.peer = 0;
                out.push_back(std::move(ne));
                break;
            case ENET_EVENT_TYPE_DISCONNECT:
                connected_ = false;
                peer_ = nullptr;
                ne.type = NetEvent::Disconnect; ne.peer = 0;
                ne.data.push_back(uint8_t(ev.data));
                out.push_back(std::move(ne));
                break;
            case ENET_EVENT_TYPE_RECEIVE:
                if (ev.packet->dataLength <= PW_MAX_PACKET) {
                    ne.type = NetEvent::Data; ne.peer = 0; ne.channel = ev.channelID;
                    ne.data.assign(ev.packet->data, ev.packet->data + ev.packet->dataLength);
                    out.push_back(std::move(ne));
                }
                enet_packet_destroy(ev.packet);
                break;
            default: break;
        }
    }
}

void NetClient::send(uint8_t channel, const std::vector<uint8_t>& data, bool reliable) {
    if (!host_ || !peer_ || !connected_) return;
    enet_peer_send(static_cast<ENetPeer*>(peer_), channel, makePacket(data, reliable, channel));
}

uint32_t NetClient::rtt() const { return peer_ ? static_cast<ENetPeer*>(peer_)->roundTripTime : 0; }
void NetClient::flush() { if (host_) enet_host_flush(static_cast<ENetHost*>(host_)); }

// ---------------------------------------------------------------- descoberta

static const uint32_t DISC_ASK = 0x44515750u;    // "PWQD"
static const uint32_t DISC_REPLY = 0x52515750u;  // "PWQR"

static intptr_t openUdp(uint16_t bindPort, bool broadcast) {
    ENetSocket s = enet_socket_create(ENET_SOCKET_TYPE_DATAGRAM);
    if (s == ENET_SOCKET_NULL) return -1;
    enet_socket_set_option(s, ENET_SOCKOPT_NONBLOCK, 1);
    enet_socket_set_option(s, ENET_SOCKOPT_REUSEADDR, 1);
    if (broadcast) enet_socket_set_option(s, ENET_SOCKOPT_BROADCAST, 1);
    ENetAddress a;
    a.host = ENET_HOST_ANY;
    a.port = bindPort;
    if (enet_socket_bind(s, &a) != 0) { enet_socket_destroy(s); return -1; }
    return intptr_t(s);
}

DiscoveryResponder::~DiscoveryResponder() { stop(); }
bool DiscoveryResponder::start(uint16_t port) {
    stop();
    sock_ = openUdp(port, true);
    if (sock_ < 0) logWarn("descoberta: porta %u em uso; a sala so aparece por IP", unsigned(port));
    return sock_ >= 0;
}
void DiscoveryResponder::stop() {
    if (sock_ >= 0) enet_socket_destroy(ENetSocket(sock_));
    sock_ = -1;
}
void DiscoveryResponder::poll(const RoomInfo& info) {
    if (sock_ < 0) return;
    uint8_t buf[512];
    for (int k = 0; k < 16; k++) {
        ENetAddress from;
        ENetBuffer b; b.data = buf; b.dataLength = sizeof buf;
        int n = enet_socket_receive(ENetSocket(sock_), &from, &b, 1);
        if (n <= 0) break;
        ByteReader r(buf, size_t(n));
        if (r.u32() != DISC_ASK) continue;
        uint16_t proto = r.u16();
        uint32_t nonce = r.u32();
        if (!r.ok) continue;
        ByteWriter w;
        w.u32(DISC_REPLY); w.u16(PW_PROTOCOL); w.u32(nonce);
        w.str(info.roomName); w.str(info.hostName); w.str(info.mapId);
        w.u8(info.players); w.u8(info.maxPlayers); w.u8(info.mode); w.u8(info.inMatch); w.u16(info.port);
        (void)proto;
        ENetBuffer ob; ob.data = w.buf.data(); ob.dataLength = w.buf.size();
        enet_socket_send(ENetSocket(sock_), &from, &ob, 1);
    }
}

DiscoveryClient::~DiscoveryClient() { stop(); }
bool DiscoveryClient::start(uint16_t discoveryPort) {
    stop();
    port_ = discoveryPort;
    sock_ = openUdp(0, true);
    rooms.clear();
    return sock_ >= 0;
}
bool DiscoveryClient::startTarget(const std::string& host, uint16_t port) {
    stop();
    if (host.empty()) return false;
    port_ = port;
    sock_ = openUdp(0, false);
    if (sock_ < 0) return false;
    targetHost_ = host;
    rooms.clear();
    return true;
}
void DiscoveryClient::stop() {
    if (sock_ >= 0) enet_socket_destroy(ENetSocket(sock_));
    sock_ = -1;
    targetHost_.clear();
}
void DiscoveryClient::ping() {
    if (sock_ < 0) return;
    lastPing_ = nowSeconds();
    ByteWriter w;
    w.u32(DISC_ASK); w.u16(PW_PROTOCOL); w.u32(uint32_t(lastPing_ * 1000.0));
    ENetBuffer b; b.data = w.buf.data(); b.dataLength = w.buf.size();
    ENetAddress a;
    a.port = port_;
    if (!targetHost_.empty()) {
        if (enet_address_set_host(&a, targetHost_.c_str()) != 0) return;
        enet_socket_send(ENetSocket(sock_), &a, &b, 1);
        return;
    }
    a.host = ENET_HOST_BROADCAST;
    enet_socket_send(ENetSocket(sock_), &a, &b, 1);
    enet_address_set_host_ip(&a, "127.0.0.1");
    enet_socket_send(ENetSocket(sock_), &a, &b, 1);
}
void DiscoveryClient::poll() {
    if (sock_ < 0) return;
    uint8_t buf[512];
    double now = nowSeconds();
    for (int k = 0; k < 32; k++) {
        ENetAddress from;
        ENetBuffer b; b.data = buf; b.dataLength = sizeof buf;
        int n = enet_socket_receive(ENetSocket(sock_), &from, &b, 1);
        if (n <= 0) break;
        ByteReader r(buf, size_t(n));
        if (r.u32() != DISC_REPLY) continue;
        RoomInfo ri;
        ri.protocol = r.u16();
        if (ri.protocol != PW_PROTOCOL) continue;
        uint32_t nonce = r.u32();
        ri.roomName = r.str(32); ri.hostName = r.str(32); ri.mapId = r.str(32);
        ri.players = r.u8(); ri.maxPlayers = r.u8(); ri.mode = r.u8(); ri.inMatch = r.u8(); ri.port = r.u16();
        if (!r.ok) continue;
        char ip[64] = {0};
        enet_address_get_host_ip(&from, ip, sizeof ip);
        ri.address = ip;
        ri.lastSeen = now;
        ri.pingMs = int(uint32_t(now * 1000.0) - nonce);
        if (ri.pingMs < 0 || ri.pingMs > 5000) ri.pingMs = 0;
        bool merged = false;
        for (auto& e : rooms) {
            // a mesma sala pode responder via broadcast e via localhost
            if (e.port == ri.port && e.roomName == ri.roomName && e.hostName == ri.hostName) {
                bool preferNew = e.address == "127.0.0.1" && ri.address != "127.0.0.1";
                if (e.address == ri.address || preferNew) { e = ri; }
                else e.lastSeen = now;
                merged = true; break;
            }
        }
        if (!merged) rooms.push_back(ri);
    }
    for (size_t i = 0; i < rooms.size();) {
        if (now - rooms[i].lastSeen > 4.0) rooms.erase(rooms.begin() + long(i));
        else i++;
    }
}

std::vector<std::string> localAddresses() {
    std::vector<std::string> out;
#ifdef _WIN32
    char name[256] = {0};
    if (gethostname(name, sizeof name) != 0) return out;
    addrinfo hints{};
    hints.ai_family = AF_INET;
    addrinfo* res = nullptr;
    if (getaddrinfo(name, nullptr, &hints, &res) != 0) return out;
    for (addrinfo* p = res; p; p = p->ai_next) {
        char ip[64] = {0};
        inet_ntop(AF_INET, &reinterpret_cast<sockaddr_in*>(p->ai_addr)->sin_addr, ip, sizeof ip);
        if (std::strncmp(ip, "127.", 4) != 0) out.push_back(ip);
    }
    freeaddrinfo(res);
#elif defined(__SWITCH__)
    // libnx: gethostid() devolve o IPv4 atual do console (ordem de rede)
    in_addr a;
    a.s_addr = in_addr_t(gethostid());
    char ip[64] = {0};
    if (a.s_addr != 0 && inet_ntop(AF_INET, &a, ip, sizeof ip) && std::strncmp(ip, "127.", 4) != 0) out.push_back(ip);
#else
    ifaddrs* ifs = nullptr;
    if (getifaddrs(&ifs) != 0) return out;
    for (ifaddrs* p = ifs; p; p = p->ifa_next) {
        if (!p->ifa_addr || p->ifa_addr->sa_family != AF_INET) continue;
        char ip[64] = {0};
        inet_ntop(AF_INET, &reinterpret_cast<sockaddr_in*>(p->ifa_addr)->sin_addr, ip, sizeof ip);
        if (std::strncmp(ip, "127.", 4) != 0) out.push_back(ip);
    }
    freeifaddrs(ifs);
#endif
    return out;
}

bool parseHostPort(const std::string& s, std::string& host, uint16_t& port) {
    size_t k = s.rfind(':');
    if (k == std::string::npos) { host = s; port = PW_DEFAULT_PORT; return !s.empty(); }
    host = s.substr(0, k);
    int p = std::atoi(s.c_str() + k + 1);
    if (p <= 0 || p > 65535) return false;
    port = uint16_t(p);
    return !host.empty();
}
