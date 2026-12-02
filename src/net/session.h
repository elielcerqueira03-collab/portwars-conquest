// PortWars: Conquest - sessoes de jogo: host autoritativo (tambem usado offline) e cliente LAN
#pragma once
#include <deque>
#include <string>
#include <vector>

#include "../game/sim.h"
#include "../game/snapshot.h"
#include "net.h"

struct Content {
    Balance bal;
    std::vector<Map> maps;
    bool load(const std::string& baseDir, std::string& err);
    const Map* find(const std::string& id) const;
};

enum class SlotKind : uint8_t { Empty, Human, Bot, Closed };

struct LobbySlot {
    SlotKind kind = SlotKind::Empty;
    std::string name;
    uint8_t team = 0, cls = CL_ELYEL, ready = 0, cosmetic = 0;
    uint16_t ping = 0;
    int peer = -1;          // apenas no host
    uint32_t token = 0;     // apenas no host
    bool connected = true;
};

struct LobbyState {
    std::string roomName;
    GameMode mode = GameMode::CastleWar;
    std::string mapId = "vale";
    int timeLimit = 10;
    Difficulty difficulty = Difficulty::Normal;
    LobbySlot slots[MAX_HEROES];
    bool inMatch = false;
    uint8_t owner = 0;
    int playerCount() const;
};

// Estado de entrada local: botoes segurados + pressionados desde o ultimo tick
struct LocalInput {
    int8_t mx = 0, my = 0;
    uint16_t held = 0, latched = 0;
    InputCmd take(uint32_t seq) {
        InputCmd c; c.seq = seq; c.mx = mx; c.my = my; c.buttons = uint16_t(held | latched); latched = 0; return c;
    }
};

// Regras para iniciar a partida (mapa, prontos, equipes). assumeReadySlot conta esse slot como pronto.
bool lobbyCanStart(const LobbyState& lobby, const Content* content, std::string& whyKey, int assumeReadySlot = -1);

class Session {
public:
    enum class Phase { Connecting, Lobby, Match, Closed };
    virtual ~Session() = default;
    virtual void update(double dt, LocalInput& in) = 0;
    virtual void sendAction(const ActionCmd& a) = 0;
    virtual void setLobbyChoice(int team, int cls, bool ready) = 0;
    virtual bool isHost() const = 0;
    virtual bool networked() const = 0;
    virtual bool isOwner() const = 0;
    virtual void configureRoom(GameMode mode, const std::string& mapId, int timeLimit, Difficulty d) { (void)mode; (void)mapId; (void)timeLimit; (void)d; }
    virtual void setSlotKindRequest(int slot, SlotKind kind) { (void)slot; (void)kind; }
    virtual void requestStart() {}
    virtual void kickPlayer(int slot) { (void)slot; }

    Phase phase = Phase::Lobby;
    std::string closeReason;      // chave de texto
    LobbyState lobby;
    int localSlot = 0;
    const Content* content = nullptr;
    const Map* map = nullptr;
    MatchSettings settings;
    std::vector<GameEvent> fx;    // efeitos a tocar (consumidos pelo app)
    std::vector<GameEvent> feed;  // eventos importantes (abates, capturas, fim)
    bool matchStarted = false;    // sinal: partida comecou (o app troca de tela)
    bool backToLobby = false;     // sinal: host voltou ao lobby (revanche)
    int pingMs = 0;
    const Snapshot& view() const { return view_; }
    const Snapshot& latest() const { return latest_; }

protected:
    Snapshot view_, latest_;
};

class HostSession : public Session {
public:
    bool allowArenaBots = false;   // so desenvolvimento (capturas da arena com --demo arena)
    ~HostSession() override;
    void shutdown();   // fecha a sala (clientes sao avisados pela desconexao)
    bool init(const Content* c, const std::string& roomName, const std::string& hostName, uint8_t cosmetic,
              bool networked, uint16_t port, uint16_t discoveryPort, std::string& err);
    bool initDedicated(const Content* c, const std::string& roomName, uint16_t port, uint16_t discoveryPort, std::string& err);
    bool isDedicated() const { return dedicated_; }
    int ownerSlot() const { return lobby.owner < MAX_HEROES ? int(lobby.owner) : -1; }
    void configure(GameMode mode, const std::string& mapId, int timeLimit, Difficulty d);
    void configureRoom(GameMode mode, const std::string& mapId, int timeLimit, Difficulty d) override { configure(mode, mapId, timeLimit, d); }
    void setSlotKindRequest(int slot, SlotKind kind) override { setSlotKind(slot, kind); }
    void requestStart() override;
    void kickPlayer(int slot) override;
    void setSlotKind(int slot, SlotKind k);
    void setSlotTeam(int slot, int team);
    void setSlotClass(int slot, int cls);
    bool canStart(std::string& whyKey) const;
    bool startMatch(uint32_t seed, std::string& err);
    void returnToLobby();
    void update(double dt, LocalInput& in) override;
    void sendAction(const ActionCmd& a) override { sim.action(localSlot, a); }
    void setLobbyChoice(int team, int cls, bool ready) override;
    bool isHost() const override { return true; }
    bool networked() const override { return net_; }
    bool isOwner() const override { return !dedicated_ || ownerSlot() == localSlot; }
    int maxPlayers() const;
    void fillWhenAlone(double dt);
    int smallerTeam(int except) const;   // time (0/1) com menos herois, sem contar a vaga 'except'
    Sim sim;
    uint16_t port() const { return port_; }
    int snapshotBytes = 0;

private:
    void handle(NetEvent& ev);
    void sendLobby();
    void sendStart(int peer);
    void broadcastFeed(const std::vector<GameEvent>& evs);
    int slotOfPeer(int peer) const;
    void transferOwnerIfNeeded(int leftSlot);
    std::string botName(int slot) const;

    NetServer server_;
    DiscoveryResponder disc_;
    bool net_ = false;
    bool dedicated_ = false;
    uint16_t port_ = PW_DEFAULT_PORT;
    std::string hostName_;
    double acc_ = 0, lobbyTimer_ = 0, endTimer_ = -1;
    double aloneT_ = 0;   // servidor: ha quanto tempo so ha uma pessoa na sala
    Snapshot prev_, cur_;
    std::vector<GameEvent> netEvents_;
    std::deque<InputCmd> inq_[MAX_HEROES];
    InputCmd lastIn_[MAX_HEROES];
    uint32_t lastQueued_[MAX_HEROES] = {0, 0, 0, 0};
    uint32_t seqLocal_ = 0;
    uint32_t seed_ = 1;
    uint32_t tokenGen_ = 0x5A17u;
    int tickCount_ = 0;
    int peerMsgs_[64] = {0};
    double rateWindow_ = 0;
    bool endBroadcast_ = false;
};

class ClientSession : public Session {
public:
    ~ClientSession() override;
    bool connect(const Content* c, const std::string& host, uint16_t port, const std::string& name, uint8_t cosmetic,
                 uint32_t token, std::string& err);
    void update(double dt, LocalInput& in) override;
    void sendAction(const ActionCmd& a) override;
    void setLobbyChoice(int team, int cls, bool ready) override;
    bool isHost() const override { return false; }
    bool networked() const override { return true; }
    bool isOwner() const override { return lobby.owner < MAX_HEROES && int(lobby.owner) == localSlot; }
    void configureRoom(GameMode mode, const std::string& mapId, int timeLimit, Difficulty d) override;
    void setSlotKindRequest(int slot, SlotKind kind) override;
    void requestStart() override;
    void kickPlayer(int slot) override;
    uint32_t token() const { return token_; }
    std::string hostAddr;
    uint16_t hostPort = PW_DEFAULT_PORT;
    int snapshotsReceived = 0, snapshotsDropped = 0;
    float predictionError = 0;

private:
    void handle(NetEvent& ev);
    void onSnapshot(Snapshot&& s);
    void predictStep(const InputCmd& cmd);
    void rebuildBlockers();

    NetClient client_;
    std::string name_;
    uint8_t cosmetic_ = 0;
    uint32_t token_ = 0;
    double acc_ = 0, connectTimer_ = 0;
    uint32_t seq_ = 0;
    std::deque<InputCmd> pending_;
    std::deque<Snapshot> buffer_;
    uint32_t newestTick_ = 0;
    uint32_t playedTick_ = 0;
    double renderTick_ = 0;
    bool haveSnap_ = false;
    Hero pred_;
    bool predValid_ = false;
    Vec2 smooth_;
    std::vector<Blocker> blockers_;
    uint32_t lastActSeq_[AB_COUNT] = {0, 0, 0, 0, 0};
};

// mensagens auxiliares compartilhadas com os testes
void writeSettings(const MatchSettings& s, ByteWriter& w);
bool readSettings(ByteReader& r, MatchSettings& s);
void writeLobby(const LobbyState& l, ByteWriter& w);
bool readLobby(ByteReader& r, LobbyState& l);
