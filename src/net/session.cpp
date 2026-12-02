// Sessoes: host autoritativo (offline ou LAN) e cliente com predicao, interpolacao e reconciliacao
#include "session.h"

#include <cmath>
#include <cstring>

#include "../core/log.h"
#include "../core/paths.h"

// ---------------------------------------------------------------- conteudo

bool Content::load(const std::string& baseDir, std::string& err) {
    if (!loadBalance(baseDir, bal, err)) return false;
    maps.clear();
    for (auto& path : listMapFiles(baseDir)) {
        Map m;
        std::string e;
        if (!loadMap(path, m, e)) { err = e; return false; }
        maps.push_back(std::move(m));
    }
    if (maps.empty()) { err = "nenhum mapa em data/maps"; return false; }
    return true;
}

const Map* Content::find(const std::string& id) const {
    for (auto& m : maps) if (m.id == id) return &m;
    return nullptr;
}

int LobbyState::playerCount() const {
    int n = 0;
    for (auto& s : slots) if (s.kind == SlotKind::Human) n++;
    return n;
}

// ---------------------------------------------------------------- serializacao de lobby/configuracao

void writeSettings(const MatchSettings& s, ByteWriter& w) {
    w.u8(uint8_t(s.mode)); w.u8(uint8_t(s.difficulty)); w.str(s.mapId); w.u8(uint8_t(s.timeLimitMin));
    w.u8(uint8_t(s.unitCapOverride)); w.u8(s.freeWaves ? 1 : 0);
    for (auto& sl : s.slots) {
        w.u8(uint8_t((sl.used ? 1 : 0) | (sl.bot ? 2 : 0)));
        w.u8(sl.team); w.u8(sl.cls); w.u8(sl.cosmetic); w.str(sl.name);
    }
}

bool readSettings(ByteReader& r, MatchSettings& s) {
    uint8_t mode = r.u8(), diff = r.u8();
    if (mode > GAME_MODE_LAST || diff > 2) return false;
    s.mode = GameMode(mode); s.difficulty = Difficulty(diff);
    s.mapId = r.str(32); s.timeLimitMin = r.u8(); s.unitCapOverride = r.u8(); s.freeWaves = r.u8() != 0;
    for (auto& sl : s.slots) {
        uint8_t f = r.u8();
        sl.used = f & 1; sl.bot = (f & 2) != 0;
        sl.team = r.u8(); sl.cls = r.u8(); sl.cosmetic = r.u8(); sl.name = r.str(15);
        if (sl.team >= MAX_TEAMS || sl.cls >= CL_COUNT) return false;
    }
    return r.ok;
}

void writeLobby(const LobbyState& l, ByteWriter& w) {
    w.str(l.roomName); w.u8(uint8_t(l.mode)); w.str(l.mapId); w.u8(uint8_t(l.timeLimit));     w.u8(uint8_t(l.difficulty));
    w.u8(l.inMatch ? 1 : 0);
    w.u8(l.owner);
    for (auto& s : l.slots) {
        w.u8(uint8_t(s.kind)); w.str(s.name); w.u8(s.team); w.u8(s.cls); w.u8(s.ready); w.u8(s.cosmetic); w.u16(s.ping);
        w.u8(s.connected ? 1 : 0);
    }
}

bool readLobby(ByteReader& r, LobbyState& l) {
    l.roomName = r.str(32);
    uint8_t mode = r.u8();
    if (mode > GAME_MODE_LAST) return false;
    l.mode = GameMode(mode); l.mapId = r.str(32); l.timeLimit = r.u8();
    uint8_t d = r.u8();
    if (d > 2) return false;
    l.difficulty = Difficulty(d);
    l.inMatch = r.u8() != 0;
    uint8_t owner = r.u8();
    if (owner >= MAX_HEROES && owner != PW_NO_OWNER) return false;
    l.owner = owner;
    for (auto& s : l.slots) {
        uint8_t k = r.u8();
        if (k > uint8_t(SlotKind::Closed)) return false;
        s.kind = SlotKind(k); s.name = r.str(15); s.team = r.u8(); s.cls = r.u8(); s.ready = r.u8(); s.cosmetic = r.u8();
        s.ping = r.u16(); s.connected = r.u8() != 0;
        if (s.team >= MAX_TEAMS || s.cls >= CL_COUNT) return false;
    }
    return r.ok;
}

static void writeFeed(const std::vector<GameEvent>& evs, ByteWriter& w) {
    w.u8(MSG_FEED);
    size_t n = std::min<size_t>(evs.size(), 64);
    w.u8(uint8_t(n));
    for (size_t i = 0; i < n; i++) {
        const GameEvent& e = evs[i];
        w.u8(e.type); w.u8(e.a); w.u8(e.b); w.u8(e.c); w.i16(e.x); w.i16(e.y); w.u16(e.v);
    }
}

// ---------------------------------------------------------------- host

HostSession::~HostSession() { shutdown(); }

void HostSession::shutdown() {
    if (net_) { server_.stop(); disc_.stop(); netShutdown(); net_ = false; }
    phase = Phase::Closed;
}

std::string HostSession::botName(int slot) const {
    static const char* names[] = {"Aldric", "Brunilda", "Cedrico", "Dalva", "Edmar", "Fiora", "Gaspar", "Hilda"};
    return std::string("Bot ") + names[(slot * 3 + int(seed_)) % 8];
}

bool HostSession::init(const Content* c, const std::string& roomName, const std::string& hostName, uint8_t cosmetic,
                       bool networked, uint16_t port, uint16_t discoveryPort, std::string& err) {
    content = c;
    net_ = networked;
    port_ = port;
    hostName_ = hostName;
    phase = Phase::Lobby;
    lobby = LobbyState();
    lobby.roomName = roomName;
    seed_ = uint32_t(nowSeconds() * 1000.0) ^ 0xA5A5u;
    localSlot = 0;
    lobby.slots[0].kind = SlotKind::Human;
    lobby.slots[0].name = hostName;
    lobby.slots[0].cosmetic = cosmetic;
    lobby.slots[0].ready = 1;
    if (net_) {
        if (!netInit()) { err = "net.init_failed"; return false; }
        if (!server_.start(port, MAX_HEROES + 2, err)) { netShutdown(); net_ = false; return false; }
        disc_.start(discoveryPort);
        logInfo("host: sala '%s' na porta %u", roomName.c_str(), unsigned(port));
    }
    configure(GameMode::CastleWar, "vale", 10, Difficulty::Normal);
    return true;
}

bool HostSession::initDedicated(const Content* c, const std::string& roomName, uint16_t port, uint16_t discoveryPort, std::string& err) {
    content = c;
    dedicated_ = true;
    net_ = true;
    port_ = port;
    hostName_ = "Servidor";
    phase = Phase::Lobby;
    lobby = LobbyState();
    lobby.roomName = roomName;
    lobby.owner = PW_NO_OWNER;
    localSlot = -1;
    seed_ = uint32_t(nowSeconds() * 1000.0) ^ 0x5A5Au;
    if (!netInit()) { err = "net.init_failed"; return false; }
    if (!server_.start(port, MAX_HEROES + 4, err)) { netShutdown(); net_ = false; return false; }
    if (discoveryPort != 0) disc_.start(discoveryPort);
    configure(GameMode::CastleWar, "vale", 10, Difficulty::Normal);
    logInfo("host dedicado: sala '%s' na porta %u", roomName.c_str(), unsigned(port));
    return true;
}

int HostSession::maxPlayers() const {
    return lobby.mode == GameMode::Duel ? 2 : MAX_HEROES;
}

void HostSession::configure(GameMode mode, const std::string& mapId, int timeLimit, Difficulty d) {
    lobby.mode = mode;
    lobby.mapId = mapId;
    lobby.timeLimit = timeLimit;
    lobby.difficulty = d;
    int maxP = maxPlayers();
    for (int i = 0; i < MAX_HEROES; i++) {
        LobbySlot& s = lobby.slots[i];
        if (i >= maxP) {
            if (s.kind == SlotKind::Human && s.peer >= 0) { server_.disconnect(s.peer); s.peer = -1; }
            s.kind = SlotKind::Closed;
            continue;
        }
        if (dedicated_) {
            if (s.kind == SlotKind::Human && s.peer < 0) { s.kind = SlotKind::Empty; s.name.clear(); s.ready = 0; s.token = 0; }
            if (s.kind == SlotKind::Closed) { s.kind = SlotKind::Empty; s.name.clear(); s.ready = 0; }
        } else if (mode == GameMode::Arena && !allowArenaBots) {
            // arena e so entre jogadores: vagas ficam abertas, sem bots
            if (s.kind == SlotKind::Bot || s.kind == SlotKind::Closed) { s.kind = SlotKind::Empty; s.name.clear(); s.ready = 0; }
        } else if (s.kind == SlotKind::Closed || s.kind == SlotKind::Empty) {
            s.kind = SlotKind::Bot; s.name = botName(i); s.cls = uint8_t((i + 1) % CL_COUNT);
        }
        switch (mode) {
            case GameMode::CastleWar: case GameMode::Training: s.team = uint8_t(i < 2 ? 0 : 1); break;
            case GameMode::Duel: s.team = uint8_t(i); break;
            case GameMode::FourKingdoms: case GameMode::Arena: s.team = uint8_t(i); break;
            case GameMode::Coop: s.team = uint8_t(s.kind == SlotKind::Human ? 0 : (i < 2 ? 0 : 1)); break;
        }
        if (s.kind == SlotKind::Bot) s.ready = 1;
        else if (dedicated_ && s.kind != SlotKind::Human) s.ready = 0;
    }
    if (mode == GameMode::Coop) for (auto& s : lobby.slots) if (s.kind == SlotKind::Human) s.team = 0;
    if (dedicated_ && (mode == GameMode::CastleWar || mode == GameMode::Training)) {
        // servidor: vagas vazias nao viram bots, entao os jogadores se alternam entre os times
        int n = 0;
        for (int i = 0; i < MAX_HEROES; i++)
            if (lobby.slots[i].kind == SlotKind::Human || lobby.slots[i].kind == SlotKind::Bot) lobby.slots[i].team = uint8_t(n++ % 2);
    }
    lobbyTimer_ = 0;
}

// Ninguem fica esperando sozinho no servidor: depois de 20 s com uma pessoa so, as vagas abertas viram bots
// (quem chegar depois ainda toma o lugar de um bot enquanto a partida nao comeca).
void HostSession::fillWhenAlone(double dt) {
    if (!dedicated_ || phase != Phase::Lobby) { aloneT_ = 0; return; }
    int humans = 0, bots = 0;
    for (int i = 0; i < maxPlayers(); i++) {
        if (lobby.slots[i].kind == SlotKind::Human) humans++;
        if (lobby.slots[i].kind == SlotKind::Bot) bots++;
    }
    if (humans != 1 || bots > 0) { aloneT_ = 0; return; }
    aloneT_ += dt;
    if (aloneT_ < 20.0) return;
    aloneT_ = 0;
    for (int i = 0; i < maxPlayers(); i++) {
        LobbySlot& s = lobby.slots[i];
        if (s.kind != SlotKind::Empty) continue;
        s.cls = uint8_t((i * 3 + 1) % CL_COUNT);
        if (lobby.mode == GameMode::CastleWar || lobby.mode == GameMode::Training) s.team = uint8_t(smallerTeam(i));
        setSlotKind(i, SlotKind::Bot);
    }
    sendLobby();
}

int HostSession::smallerTeam(int except) const {
    int count[2] = {0, 0};
    for (int i = 0; i < MAX_HEROES; i++) {
        const LobbySlot& s = lobby.slots[i];
        if (i != except && (s.kind == SlotKind::Human || s.kind == SlotKind::Bot) && s.team < 2) count[s.team]++;
    }
    return count[1] < count[0] ? 1 : 0;
}

void HostSession::setSlotKind(int slot, SlotKind k) {
    if ((dedicated_ ? slot < 0 : slot <= 0) || slot >= maxPlayers()) return;
    if (dedicated_ && slot == ownerSlot()) return;
    LobbySlot& s = lobby.slots[slot];
    if (s.kind == SlotKind::Closed || s.kind == SlotKind::Human) return;
    s.kind = k;
    if (k == SlotKind::Bot) { s.name = botName(slot); s.ready = 1; }
    else { s.name.clear(); s.ready = 0; }
    lobbyTimer_ = 0;
}

void HostSession::setSlotTeam(int slot, int team) {
    if (slot < 0 || slot >= MAX_HEROES) return;
    int maxTeam = lobby.mode == GameMode::FourKingdoms ? 3 : 1;
    if (lobby.mode == GameMode::Coop && lobby.slots[slot].kind == SlotKind::Human) team = 0;
    lobby.slots[slot].team = uint8_t(clampi(team, 0, maxTeam));
    lobbyTimer_ = 0;
}

void HostSession::setSlotClass(int slot, int cls) {
    if (slot < 0 || slot >= MAX_HEROES) return;
    lobby.slots[slot].cls = uint8_t(((cls % CL_COUNT) + CL_COUNT) % CL_COUNT);
    lobbyTimer_ = 0;
}

void HostSession::setLobbyChoice(int team, int cls, bool ready) {
    if (localSlot < 0) return;
    setSlotTeam(localSlot, team);
    setSlotClass(localSlot, cls);
    lobby.slots[localSlot].ready = ready ? 1 : 0;
}

bool lobbyCanStart(const LobbyState& lobby, const Content* content, std::string& why, int assumeReadySlot) {
    const Map* m = content ? content->find(lobby.mapId) : nullptr;
    if (!m) { why = "lobby.err_map"; return false; }
    if (!m->supportsMode(modeMapTag(lobby.mode))) { why = "lobby.err_mode_map"; return false; }
    int count[MAX_TEAMS] = {0, 0, 0, 0};
    for (int i = 0; i < MAX_HEROES; i++) {
        const LobbySlot& s = lobby.slots[i];
        if (s.kind == SlotKind::Human && !s.ready && i != assumeReadySlot) { why = "lobby.err_ready"; return false; }
        if ((s.kind == SlotKind::Human || s.kind == SlotKind::Bot) && s.team < MAX_TEAMS) count[s.team]++;
    }
    if (lobby.mode == GameMode::Arena) {
        // arena: cada um por si, com pelo menos 2 jogadores
        int total = 0;
        for (int t = 0; t < 4; t++) { total += count[t]; if (count[t] > 1) { why = "lobby.err_ffa_teams"; return false; } }
        if (total < 2) { why = "lobby.err_arena_players"; return false; }
    } else if (lobby.mode == GameMode::FourKingdoms) {
        for (int t = 0; t < 4; t++) if (count[t] > 1) { why = "lobby.err_ffa_teams"; return false; }
    } else if (lobby.mode != GameMode::Coop) {
        if (count[0] == 0 || count[1] == 0) { why = "lobby.err_teams"; return false; }
    }
    return true;
}

bool HostSession::canStart(std::string& why) const {
    return lobbyCanStart(lobby, content, why);
}

bool HostSession::startMatch(uint32_t seed, std::string& err) {
    std::string why;
    if (!canStart(why)) { err = why; return false; }
    map = content->find(lobby.mapId);
    settings = MatchSettings();
    settings.mode = lobby.mode;
    settings.difficulty = lobby.difficulty;
    settings.mapId = lobby.mapId;
    settings.timeLimitMin = lobby.timeLimit;
    for (int i = 0; i < MAX_HEROES; i++) {
        const LobbySlot& s = lobby.slots[i];
        SlotConfig& c = settings.slots[i];
        c.used = s.kind == SlotKind::Human || s.kind == SlotKind::Bot;
        c.bot = s.kind == SlotKind::Bot || (s.kind == SlotKind::Human && !s.connected);
        if (lobby.mode == GameMode::Arena && s.kind == SlotKind::Human) c.bot = false;   // arena: quem cai fica parado, nao vira bot
        c.team = s.team; c.cls = s.cls; c.name = s.name; c.cosmetic = s.cosmetic;
    }
    seed_ = seed;
    if (!sim.init(settings, map, &content->bal, seed, err)) return false;
    for (int i = 0; i < MAX_HEROES; i++) { inq_[i].clear(); lastIn_[i] = InputCmd(); lastQueued_[i] = 0; }
    acc_ = 0;
    tickCount_ = 0;
    netEvents_.clear();
    endBroadcast_ = false;
    endTimer_ = -1;
    buildSnapshot(sim.w, cur_, false);
    prev_ = cur_;
    view_ = cur_;
    latest_ = cur_;
    phase = Phase::Match;
    lobby.inMatch = true;
    matchStarted = true;
    if (net_) {
        for (int i = 0; i < MAX_HEROES; i++) if (lobby.slots[i].peer >= 0) sendStart(lobby.slots[i].peer);
        sendLobby();
    }
    logInfo("host: partida iniciada (modo %d, mapa %s, seed %u)", int(settings.mode), settings.mapId.c_str(), seed);
    return true;
}

void HostSession::returnToLobby() {
    phase = Phase::Lobby;
    lobby.inMatch = false;
    endTimer_ = -1;
    for (auto& s : lobby.slots) if (s.kind == SlotKind::Human) s.ready = 0;
    if (localSlot >= 0 && lobby.slots[localSlot].kind == SlotKind::Human) lobby.slots[localSlot].ready = 1;
    // quem caiu durante a partida libera a vaga
    for (int i = 0; i < MAX_HEROES; i++) {
        if (lobby.slots[i].kind != SlotKind::Human) continue;
        if (lobby.slots[i].peer >= 0 || i == localSlot) continue;
        if (dedicated_) {
            lobby.slots[i].kind = SlotKind::Empty; lobby.slots[i].name.clear(); lobby.slots[i].ready = 0;
            lobby.slots[i].token = 0; lobby.slots[i].connected = false;
        } else {
            lobby.slots[i].kind = SlotKind::Bot; lobby.slots[i].name = botName(i); lobby.slots[i].ready = 1; lobby.slots[i].connected = true;
        }
    }
    transferOwnerIfNeeded(-1);
    if (net_) {
        ByteWriter w; w.u8(MSG_TO_LOBBY);
        server_.broadcast(CH_RELIABLE, w.buf, true);
        sendLobby();
    }
}

int HostSession::slotOfPeer(int peer) const {
    for (int i = 0; i < MAX_HEROES; i++) if (lobby.slots[i].peer == peer && lobby.slots[i].kind == SlotKind::Human) return i;
    return -1;
}

void HostSession::transferOwnerIfNeeded(int leftSlot) {
    if (!dedicated_) return;
    int owner = ownerSlot();
    if (owner >= 0 && owner != leftSlot && lobby.slots[owner].kind == SlotKind::Human &&
        lobby.slots[owner].peer >= 0 && lobby.slots[owner].connected) return;
    int next = -1;
    for (int i = 0; i < MAX_HEROES; i++) {
        const LobbySlot& s = lobby.slots[i];
        if (s.kind == SlotKind::Human && s.peer >= 0 && s.connected) { next = i; break; }
    }
    lobby.owner = next < 0 ? uint8_t(PW_NO_OWNER) : uint8_t(next);
    if (next >= 0) logInfo("host dedicado: novo dono '%s' no slot %d", lobby.slots[next].name.c_str(), next);
    lobbyTimer_ = 0;
}

void HostSession::requestStart() {
    if (!dedicated_ || phase != Phase::Lobby || ownerSlot() != localSlot) return;
    std::string err;
    startMatch(uint32_t(nowSeconds() * 1000.0) ^ 0x1357u, err);
}

void HostSession::kickPlayer(int slot) {
    if (!dedicated_ || phase != Phase::Lobby || slot < 0 || slot >= MAX_HEROES) return;
    if (slot == ownerSlot()) return;
    LobbySlot& s = lobby.slots[slot];
    if (s.kind != SlotKind::Human || s.peer < 0) return;
    server_.disconnect(s.peer);
    s.peer = -1;
    s.kind = SlotKind::Empty;
    s.name.clear();
    s.ready = 0;
    s.token = 0;
    sendLobby();
}

void HostSession::sendLobby() {
    if (!net_) return;
    ByteWriter w;
    w.u8(MSG_LOBBY);
    writeLobby(lobby, w);
    server_.broadcast(CH_RELIABLE, w.buf, true);
}

void HostSession::sendStart(int peer) {
    ByteWriter w;
    w.u8(MSG_START);
    w.u32(seed_);
    writeSettings(settings, w);
    server_.send(peer, CH_RELIABLE, w.buf, true);
}

void HostSession::broadcastFeed(const std::vector<GameEvent>& evs) {
    if (!net_ || evs.empty()) return;
    ByteWriter w;
    writeFeed(evs, w);
    server_.broadcast(CH_RELIABLE, w.buf, true);
}

void HostSession::handle(NetEvent& ev) {
    if (ev.type == NetEvent::Connect) { logInfo("host: conexao do peer %d (%s)", ev.peer, server_.address(ev.peer).c_str()); return; }
    if (ev.type == NetEvent::Disconnect) {
        int s = slotOfPeer(ev.peer);
        if (s < 0) return;
        LobbySlot& sl = lobby.slots[s];
        sl.peer = -1;
        logInfo("host: jogador '%s' (slot %d) desconectou", sl.name.c_str(), s);
        if (phase == Phase::Match) {
            sl.connected = false;
            sim.setBot(s, true);
            GameEvent fe; fe.type = EV_PLAYER_LEFT; fe.a = uint8_t(s);
            feed.push_back(fe);
            broadcastFeed({fe});
        } else if (dedicated_) {
            sl.kind = SlotKind::Empty; sl.name.clear(); sl.ready = 0; sl.token = 0; sl.connected = false;
        } else {
            sl.kind = SlotKind::Bot; sl.name = botName(s); sl.ready = 1; sl.token = 0;
        }
        transferOwnerIfNeeded(s);
        sendLobby();
        return;
    }
    if (ev.data.empty()) return;
    if (ev.peer >= 0 && ev.peer < 64 && ++peerMsgs_[ev.peer] > 200) return;  // limite de mensagens por segundo
    ByteReader r(ev.data.data(), ev.data.size());
    uint8_t type = r.u8();
    int slot = slotOfPeer(ev.peer);
    switch (type) {
        case MSG_HELLO: {
            uint32_t magic = r.u32();
            uint16_t proto = r.u16();
            uint32_t hash = r.u32();
            std::string name = r.str(15);
            uint32_t token = r.u32();
            uint8_t cosmetic = r.u8();
            auto reject = [&](uint8_t why) {
                ByteWriter w; w.u8(MSG_REJECT); w.u8(why);
                server_.send(ev.peer, CH_RELIABLE, w.buf, true);
                server_.flush();
                server_.disconnect(ev.peer);
            };
            if (!r.ok || magic != PW_MAGIC) { reject(RJ_BAD); return; }
            if (proto != PW_PROTOCOL) { reject(RJ_VERSION); return; }
            if (hash != content->bal.hash) { reject(RJ_DATA); return; }
            if (name.empty()) name = "Jogador";
            int target = -1;
            bool reconnect = false;
            if (token != 0)
                for (int i = 0; i < MAX_HEROES; i++)
                    if (lobby.slots[i].kind == SlotKind::Human && lobby.slots[i].token == token && lobby.slots[i].peer < 0) { target = i; reconnect = true; }
            if (target < 0) {
                if (phase == Phase::Match) { reject(RJ_IN_MATCH); return; }
                int first = dedicated_ ? 0 : 1;
                for (int i = first; i < maxPlayers() && target < 0; i++) if (lobby.slots[i].kind == SlotKind::Empty) target = i;
                for (int i = first; i < maxPlayers() && target < 0; i++) if (lobby.slots[i].kind == SlotKind::Bot) target = i;
            }
            if (target < 0) { reject(RJ_FULL); return; }
            LobbySlot& sl = lobby.slots[target];
            sl.kind = SlotKind::Human;
            sl.peer = ev.peer;
            sl.name = name;
            sl.cosmetic = cosmetic;
            sl.connected = true;
            if (!reconnect) { sl.ready = 0; sl.token = (tokenGen_ = tokenGen_ * 1103515245u + 12345u + uint32_t(target)) | 1u; }
            if (lobby.mode == GameMode::Coop) sl.team = 0;
            // quem chega vai para o time com menos herois (no servidor as vagas vazias nao tem bots,
            // e pela posicao da vaga os dois primeiros caiam no mesmo time)
            else if (!reconnect && (lobby.mode == GameMode::CastleWar || lobby.mode == GameMode::Training)) sl.team = uint8_t(smallerTeam(target));
            if (dedicated_ && ownerSlot() < 0) lobby.owner = uint8_t(target);
            ByteWriter w;
            w.u8(MSG_WELCOME); w.u8(uint8_t(target)); w.u32(sl.token); w.u8(reconnect ? 1 : 0);
            server_.send(ev.peer, CH_RELIABLE, w.buf, true);
            logInfo("host: '%s' entrou no slot %d%s", name.c_str(), target, reconnect ? " (reconexao)" : "");
            if (reconnect && phase == Phase::Match) {
                sim.setBot(target, false);
                inq_[target].clear();
                lastQueued_[target] = 0;
                sendStart(ev.peer);
                GameEvent fe; fe.type = EV_PLAYER_BACK; fe.a = uint8_t(target);
                feed.push_back(fe);
                broadcastFeed({fe});
            }
            sendLobby();
            break;
        }
        case MSG_LOBBY_SET: {
            if (slot < 0 || phase != Phase::Lobby) return;
            uint8_t team = r.u8(), cls = r.u8(), ready = r.u8();
            if (!r.ok) return;
            setSlotTeam(slot, team);
            setSlotClass(slot, cls);
            lobby.slots[slot].ready = ready ? 1 : 0;
            sendLobby();
            break;
        }
        case MSG_INPUT: {
            if (slot < 0 || phase != Phase::Match) return;
            uint8_t n = r.u8();
            if (n == 0 || n > 8) return;
            for (int k = 0; k < n; k++) {
                InputCmd c;
                c.seq = r.u32(); c.mx = r.i8(); c.my = r.i8(); c.buttons = r.u16();
                if (!r.ok) return;
                if (c.seq <= lastQueued_[slot]) continue;  // duplicata ou atrasado
                c.mx = int8_t(clampi(c.mx, -1, 1)); c.my = int8_t(clampi(c.my, -1, 1));
                lastQueued_[slot] = c.seq;
                inq_[slot].push_back(c);
                while (inq_[slot].size() > 16) inq_[slot].pop_front();
            }
            break;
        }
        case MSG_ACTION: {
            if (slot < 0 || phase != Phase::Match) return;
            ActionCmd a;
            uint8_t t = r.u8();
            a.arg = r.u8(); a.arg2 = r.u8();
            if (!r.ok || t > uint8_t(ActionType::SpawnPoint)) return;
            a.type = ActionType(t);
            sim.action(slot, a);
            break;
        }
        case MSG_ROOM_CONFIG: {
            if (!dedicated_ || phase != Phase::Lobby || slot != ownerSlot()) return;
            uint8_t mode = r.u8(), time = r.u8(), diff = r.u8();
            std::string mapId = r.str(32);
            if (!r.ok || !r.atEnd() || mode > GAME_MODE_LAST || diff > 2) return;
            if (!(time == 0 || (time >= 5 && time <= 20))) return;
            if (!content || !content->find(mapId)) return;
            configure(GameMode(mode), mapId, time, Difficulty(diff));
            sendLobby();
            break;
        }
        case MSG_SLOT_KIND: {
            if (!dedicated_ || phase != Phase::Lobby || slot != ownerSlot()) return;
            uint8_t target = r.u8(), kind = r.u8();
            if (!r.ok || !r.atEnd() || kind > uint8_t(SlotKind::Closed)) return;
            setSlotKind(target, SlotKind(kind));
            sendLobby();
            break;
        }
        case MSG_START_REQUEST: {
            if (!dedicated_ || phase != Phase::Lobby || slot != ownerSlot() || !r.atEnd()) return;
            // o dono pedir para iniciar ja significa que ele esta pronto (no host LAN o dono nasce pronto)
            lobby.slots[slot].ready = 1;
            std::string err;
            startMatch(uint32_t(nowSeconds() * 1000.0) ^ 0x2468u, err);
            break;
        }
        case MSG_KICK: {
            if (!dedicated_ || phase != Phase::Lobby || slot != ownerSlot()) return;
            uint8_t target = r.u8();
            if (!r.ok || !r.atEnd()) return;
            kickPlayer(target);
            break;
        }
        default: break;
    }
}

void HostSession::update(double dt, LocalInput& in) {
    if (net_) {
        rateWindow_ += dt;
        if (rateWindow_ >= 1.0) { rateWindow_ = 0; std::memset(peerMsgs_, 0, sizeof peerMsgs_); }
        std::vector<NetEvent> evs;
        server_.service(evs);
        for (auto& e : evs) handle(e);
        RoomInfo ri;
        ri.roomName = lobby.roomName; ri.hostName = hostName_; ri.mapId = lobby.mapId;
        ri.players = uint8_t(lobby.playerCount()); ri.maxPlayers = uint8_t(maxPlayers());
        ri.mode = uint8_t(lobby.mode); ri.inMatch = phase == Phase::Match ? 1 : 0; ri.port = port_;
        disc_.poll(ri);
        fillWhenAlone(dt);
        lobbyTimer_ -= dt;
        if (lobbyTimer_ <= 0) {
            lobbyTimer_ = phase == Phase::Lobby ? 0.5 : 2.0;
            for (auto& s : lobby.slots) if (s.peer >= 0) s.ping = uint16_t(server_.rtt(s.peer));
            sendLobby();
        }
    }
    if (phase != Phase::Match) return;
    if (dedicated_ && sim.ended()) {
        if (endTimer_ < 0) endTimer_ = 20.0;
        endTimer_ -= dt;
        if (endTimer_ <= 0) { returnToLobby(); return; }
    }
    acc_ += dt;
    if (acc_ > 0.25) acc_ = 0.25;  // evita espiral se o aparelho travar
    while (acc_ >= SIM_DT) {
        acc_ -= SIM_DT;
        if (!dedicated_ && localSlot >= 0) {
            Hero& lh = sim.w.heroes[localSlot];
            if (lh.active && !lh.bot) sim.setInput(localSlot, in.take(++seqLocal_));
            else in.latched = 0;
        } else in.latched = 0;
        for (int i = 0; i < MAX_HEROES; i++) {
            if (i == localSlot || lobby.slots[i].kind != SlotKind::Human || lobby.slots[i].peer < 0) continue;
            auto& q = inq_[i];
            if (!q.empty()) {
                InputCmd c = q.front(); q.pop_front();
                // fila longa: junta entradas para recuperar o atraso sem perder toques
                while (q.size() > 4) { c.buttons |= q.front().buttons; c.mx = q.front().mx; c.my = q.front().my; c.seq = q.front().seq; q.pop_front(); }
                lastIn_[i] = c;
            }
            sim.setInput(i, lastIn_[i]);
        }
        prev_ = cur_;
        sim.step();
        buildSnapshot(sim.w, cur_, true);
        fx.insert(fx.end(), sim.w.events.begin(), sim.w.events.end());
        netEvents_.insert(netEvents_.end(), sim.w.events.begin(), sim.w.events.end());
        if (!sim.w.feed.empty()) {
            feed.insert(feed.end(), sim.w.feed.begin(), sim.w.feed.end());
            broadcastFeed(sim.w.feed);
            sim.w.feed.clear();
        }
        tickCount_++;
        if (net_ && (tickCount_ % 2 == 0 || sim.ended())) {
            Snapshot s = cur_;
            s.events.swap(netEvents_);
            if (s.events.size() > 200) s.events.resize(200);
            netEvents_.clear();
            ByteWriter w;
            w.u8(MSG_SNAPSHOT);
            writeSnapshot(s, w);
            snapshotBytes = int(w.size());
            server_.broadcast(CH_UNRELIABLE, w.buf, false);
        }
        if (sim.ended()) break;
    }
    latest_ = cur_;
    interpolateSnapshot(prev_, cur_, float(acc_ / SIM_DT), view_);
    if (net_) server_.flush();
}

// ---------------------------------------------------------------- cliente

ClientSession::~ClientSession() {
    client_.close();
    netShutdown();
}

bool ClientSession::connect(const Content* c, const std::string& host, uint16_t port, const std::string& name, uint8_t cosmetic,
                            uint32_t token, std::string& err) {
    content = c;
    name_ = name;
    cosmetic_ = cosmetic;
    token_ = token;
    hostAddr = host;
    hostPort = port;
    if (!netInit()) { err = "net.init_failed"; return false; }
    if (!client_.connect(host, port, err)) return false;
    phase = Phase::Connecting;
    connectTimer_ = 6.0;
    return true;
}

void ClientSession::sendAction(const ActionCmd& a) {
    ByteWriter w;
    w.u8(MSG_ACTION); w.u8(uint8_t(a.type)); w.u8(a.arg); w.u8(a.arg2);
    client_.send(CH_RELIABLE, w.buf, true);
}

void ClientSession::setLobbyChoice(int team, int cls, bool ready) {
    ByteWriter w;
    w.u8(MSG_LOBBY_SET); w.u8(uint8_t(team)); w.u8(uint8_t(cls)); w.u8(ready ? 1 : 0);
    client_.send(CH_RELIABLE, w.buf, true);
}

void ClientSession::configureRoom(GameMode mode, const std::string& mapId, int timeLimit, Difficulty d) {
    ByteWriter w;
    w.u8(MSG_ROOM_CONFIG); w.u8(uint8_t(mode)); w.u8(uint8_t(timeLimit)); w.u8(uint8_t(d)); w.str(mapId);
    client_.send(CH_RELIABLE, w.buf, true);
}

void ClientSession::setSlotKindRequest(int slot, SlotKind kind) {
    ByteWriter w;
    w.u8(MSG_SLOT_KIND); w.u8(uint8_t(slot)); w.u8(uint8_t(kind));
    client_.send(CH_RELIABLE, w.buf, true);
}

void ClientSession::requestStart() {
    ByteWriter w;
    w.u8(MSG_START_REQUEST);
    client_.send(CH_RELIABLE, w.buf, true);
}

void ClientSession::kickPlayer(int slot) {
    ByteWriter w;
    w.u8(MSG_KICK); w.u8(uint8_t(slot));
    client_.send(CH_RELIABLE, w.buf, true);
}

void ClientSession::handle(NetEvent& ev) {
    if (ev.type == NetEvent::Connect) {
        ByteWriter w;
        w.u8(MSG_HELLO); w.u32(PW_MAGIC); w.u16(PW_PROTOCOL); w.u32(content->bal.hash); w.str(name_); w.u32(token_); w.u8(cosmetic_);
        client_.send(CH_RELIABLE, w.buf, true);
        return;
    }
    if (ev.type == NetEvent::Disconnect) {
        if (phase != Phase::Closed) {
            if (closeReason.empty()) closeReason = phase == Phase::Connecting ? "net.connect_failed" : "net.host_lost";
            phase = Phase::Closed;
            logWarn("cliente: desconectado (%s)", closeReason.c_str());
        }
        return;
    }
    if (ev.data.empty()) return;
    ByteReader r(ev.data.data(), ev.data.size());
    uint8_t type = r.u8();
    switch (type) {
        case MSG_WELCOME: {
            localSlot = r.u8();
            token_ = r.u32();
            uint8_t reconnect = r.u8();
            if (!r.ok || localSlot >= MAX_HEROES) return;
            if (phase == Phase::Connecting) phase = Phase::Lobby;
            logInfo("cliente: aceito no slot %d%s", localSlot, reconnect ? " (reconexao)" : "");
            break;
        }
        case MSG_REJECT: {
            uint8_t why = r.u8();
            closeReason = why == RJ_FULL ? "net.rej_full" : why == RJ_VERSION ? "net.rej_version" : why == RJ_DATA ? "net.rej_data"
                        : why == RJ_IN_MATCH ? "net.rej_in_match" : "net.rej_bad";
            break;
        }
        case MSG_LOBBY: {
            LobbyState l;
            if (readLobby(r, l)) lobby = l;
            break;
        }
        case MSG_START: {
            uint32_t seed = r.u32();
            MatchSettings s;
            if (!readSettings(r, s)) return;
            const Map* m = content->find(s.mapId);
            if (!m) { closeReason = "net.missing_map"; phase = Phase::Closed; client_.close(); return; }
            (void)seed;
            settings = s;
            map = m;
            buffer_.clear();
            pending_.clear();
            haveSnap_ = false;
            predValid_ = false;
            newestTick_ = playedTick_ = 0;
            renderTick_ = 0;
            smooth_ = Vec2();
            acc_ = 0;
            phase = Phase::Match;
            matchStarted = true;
            logInfo("cliente: partida iniciada (mapa %s)", s.mapId.c_str());
            break;
        }
        case MSG_SNAPSHOT: {
            if (phase != Phase::Match) return;
            Snapshot s;
            if (!readSnapshot(r, s)) { snapshotsDropped++; return; }
            onSnapshot(std::move(s));
            break;
        }
        case MSG_FEED: {
            uint8_t n = r.u8();
            for (int i = 0; i < n && r.ok; i++) {
                GameEvent e;
                e.type = r.u8(); e.a = r.u8(); e.b = r.u8(); e.c = r.u8(); e.x = r.i16(); e.y = r.i16(); e.v = r.u16();
                if (r.ok) feed.push_back(e);
            }
            break;
        }
        case MSG_TO_LOBBY:
            phase = Phase::Lobby;
            backToLobby = true;
            break;
        default: break;
    }
}

void ClientSession::rebuildBlockers() {
    blockers_.clear();
    if (!content) return;
    for (auto& s : latest_.structs) {
        if (!s.built || !content->bal.structs[s.type].blocks) continue;
        const StructDef& d = content->bal.structs[s.type];
        blockers_.push_back({Rect(s.x - d.w * 0.5f, s.y - d.h, d.w, d.h), s.team});
    }
}

void ClientSession::predictStep(const InputCmd& cmd) {
    const Balance& b = content->bal;
    const ClassDef& cd = b.classes[pred_.cls];
    pred_.input = cmd;
    // inicio previsto de habilidades que mexem no movimento (investida/esquiva) e da trava de golpes
    auto pressed = [&](uint16_t bt) { return (cmd.buttons & bt) && !(pred_.prevInput.buttons & bt); };
    if (pred_.act < 0 && pred_.stun <= 0 && pred_.freeze <= 0) {
        const SnapHero& sh = latest_.heroes[localSlot];
        int want = -1;
        if (pressed(BTN_ATTACK)) want = AB_BASIC;
        else if (pressed(BTN_SKILL1)) want = AB_SKILL1;
        else if (pressed(BTN_SKILL2)) want = AB_SKILL2;
        else if (pressed(BTN_SPECIAL)) want = AB_SPECIAL;
        else if (pressed(BTN_DEFEND) && cd.ab[AB_DEFENSE].kind != AbKind::Block) want = AB_DEFENSE;
        if (want >= 0 && sh.cd[want] == 0 && lastActSeq_[want] <= sh.lastSeq) {
            pred_.act = want; pred_.actTime = 0;
            lastActSeq_[want] = cmd.seq;
        }
    }
    if (cd.ab[AB_DEFENSE].kind == AbKind::Block)
        pred_.blocking = (cmd.buttons & BTN_DEFEND) && pred_.act < 0 && pred_.stun <= 0;
    simx::heroMove(pred_, cd, b, *map, blockers_, SIM_DT, 1.f, nullptr);
    if (pred_.act >= 0) {
        const AbilityDef& a = cd.ab[pred_.act];
        pred_.actTime += SIM_DT;
        if (pred_.actTime >= a.startup + a.active + a.recovery) pred_.act = -1;
    }
    pred_.prevInput = cmd;
}

void ClientSession::onSnapshot(Snapshot&& s) {
    if (haveSnap_ && s.tick <= newestTick_) { snapshotsDropped++; return; }  // obsoleto ou duplicado
    snapshotsReceived++;
    bool first = !haveSnap_;
    newestTick_ = s.tick;
    haveSnap_ = true;
    latest_ = s;
    buffer_.push_back(std::move(s));
    while (buffer_.size() > 40) buffer_.pop_front();
    if (first) { renderTick_ = double(newestTick_) - 3.0; playedTick_ = newestTick_ > 3 ? newestTick_ - 3 : 0; }
    rebuildBlockers();
    // reconciliacao do heroi local
    const SnapHero& sh = latest_.heroes[localSlot];
    if (!sh.active || sh.state != uint8_t(HeroState::Alive)) { predValid_ = false; pending_.clear(); return; }
    Vec2 before = pred_.body.pos;
    bool hadPred = predValid_;
    InputCmd prevIn;
    for (auto& p : pending_) if (p.seq == sh.lastSeq) prevIn = p;
    while (!pending_.empty() && pending_.front().seq <= sh.lastSeq) { prevIn = pending_.front(); pending_.pop_front(); }
    heroFromSnap(sh, pred_);
    pred_.prevInput = prevIn;
    for (auto& p : pending_) predictStep(p);
    predValid_ = true;
    if (hadPred) {
        Vec2 err = before - pred_.body.pos;
        predictionError = err.len();
        if (predictionError < 48) smooth_ += err;
        else smooth_ = Vec2();
    }
}

void ClientSession::update(double dt, LocalInput& in) {
    std::vector<NetEvent> evs;
    client_.service(evs);
    for (auto& e : evs) handle(e);
    pingMs = int(client_.rtt());
    if (phase == Phase::Connecting) {
        connectTimer_ -= dt;
        if (connectTimer_ <= 0) { closeReason = "net.connect_failed"; phase = Phase::Closed; client_.close(); }
        return;
    }
    if (phase != Phase::Match) { in.latched = 0; client_.flush(); return; }
    acc_ += dt;
    if (acc_ > 0.25) acc_ = 0.25;
    while (acc_ >= SIM_DT) {
        acc_ -= SIM_DT;
        InputCmd cmd = in.take(++seq_);
        pending_.push_back(cmd);
        while (pending_.size() > 90) pending_.pop_front();
        ByteWriter w;
        w.u8(MSG_INPUT);
        size_t n = std::min<size_t>(pending_.size(), 4);
        w.u8(uint8_t(n));
        for (size_t k = pending_.size() - n; k < pending_.size(); k++) {
            const InputCmd& c = pending_[k];
            w.u32(c.seq); w.i8(c.mx); w.i8(c.my); w.u16(c.buttons);
        }
        client_.send(CH_UNRELIABLE, w.buf, false);
        if (predValid_ && map) predictStep(cmd);
    }
    client_.flush();
    if (!haveSnap_ || buffer_.empty()) return;

    // relogio de renderizacao ~100 ms atras do snapshot mais novo
    renderTick_ += dt * SIM_HZ;
    double target = double(newestTick_) - 3.0;
    double diff = target - renderTick_;
    if (diff > 12 || diff < -12) renderTick_ = target;
    else renderTick_ += diff * 0.05;

    const Snapshot* a = &buffer_.front();
    const Snapshot* b = a;
    for (size_t i = 0; i + 1 < buffer_.size(); i++) {
        if (double(buffer_[i].tick) <= renderTick_ && double(buffer_[i + 1].tick) > renderTick_) { a = &buffer_[i]; b = &buffer_[i + 1]; break; }
        if (double(buffer_[i + 1].tick) <= renderTick_) { a = &buffer_[i + 1]; b = a; }
    }
    float t = b->tick > a->tick ? float((renderTick_ - double(a->tick)) / double(b->tick - a->tick)) : 1.f;
    interpolateSnapshot(*a, *b, t, view_);
    // eventos dos retratos que o relogio ja passou
    for (auto& s : buffer_) {
        if (s.tick > playedTick_ && double(s.tick) <= renderTick_ + 0.5) {
            fx.insert(fx.end(), s.events.begin(), s.events.end());
            playedTick_ = s.tick;
        }
    }
    // dados do jogador local vem do retrato mais novo; posicao vem da predicao
    view_.heroes[localSlot] = latest_.heroes[localSlot];
    if (predValid_) {
        SnapHero& vh = view_.heroes[localSlot];
        float k = float(std::exp(-dt * 12.0));
        smooth_ = smooth_ * k;
        vh.x = pred_.body.pos.x + smooth_.x;
        vh.y = pred_.body.pos.y + smooth_.y;
        vh.vx = pred_.body.vel.x; vh.vy = pred_.body.vel.y;
        vh.facing = pred_.facing;
        if (pred_.act >= 0) { vh.act = int8_t(pred_.act); vh.actTime = pred_.actTime; }
        vh.flags = uint8_t((vh.flags & ~SH_GROUND) | (pred_.body.onGround ? SH_GROUND : 0));
    }
    view_.state = latest_.state;
    view_.winner = latest_.winner;
}
