// Telas de menu: titulo, principal, jogar, configuracao de partida, LAN, lobby, treino, estatisticas, ajustes, controles, creditos
#include <algorithm>
#include <cmath>

#include "../app.h"
#include "../core/loc.h"
#include "../core/log.h"
#include "../net/online.h"

static const int kTimes[] = {5, 10, 15, 20, 0};
static const char* kDiffKeys[] = {"diff.easy", "diff.normal", "diff.hard"};
static const char* kClassKeys[] = {"class.elyel", "class.yohann", "class.pedragon", "class.leonhart", "class.brunor", "class.vithur", "class.danyel"};
static const GameMode kLanModes[] = {GameMode::CastleWar, GameMode::Duel, GameMode::FourKingdoms, GameMode::Coop};

static std::string timeLabel(int minutes) {
    return minutes == 0 ? std::string(T("time.unlimited")) : std::to_string(minutes) + " min";
}

static std::string buttonName(int raw) {
    switch (raw) {
        case 0: return "A"; case 1: return "B"; case 2: return "X"; case 3: return "Y"; case 4: return "SELECT"; case 6: return "START";
        case 7: return "L3"; case 8: return "R3"; case 9: return "L1"; case 10: return "R1"; case 100: return "L2"; case 101: return "R2";
        default: return "#" + std::to_string(raw);
    }
}

std::vector<std::string> App::mapsFor(GameMode m) const {
    std::vector<std::string> out;
    for (auto& mp : content.maps) if (mp.supportsMode(modeMapTag(m))) out.push_back(mp.id);
    return out;
}

bool App::listNav(int& sel, int count) {
    if (count <= 0) return false;
    if (input.repeat(P_UP)) { sel = (sel + count - 1) % count; audio.play("menu_move", 0.7f); }
    if (input.repeat(P_DOWN)) { sel = (sel + 1) % count; audio.play("menu_move", 0.7f); }
    if (input.pressed(P_A)) { audio.play("menu_select", 0.8f); return true; }
    return false;
}

void App::hint(const std::string& s) {
    gfx.fill(0, UI_H - 26, UI_W, 26, rgba(10, 8, 20, 200));
    gfx.text(UI_W / 2, UI_H - 18, s, 1, rgba(210, 210, 230), Align::Center);
}

void App::drawList(const std::vector<std::string>& items, int sel, int x, int y, int w, const std::vector<std::string>* values, int rowH) {
    gfx.panel(x - 12, y - 14, w + 24, int(items.size()) * rowH + 22);
    for (size_t i = 0; i < items.size(); i++) {
        int ry = y + int(i) * rowH;
        bool s = int(i) == sel;
        if (s) {
            gfx.fill(x - 4, ry - 6, w + 8, rowH - 4, rgba(250, 200, 90, 230));
            gfx.icon(IC_SWORD, x - 2, ry - 4, 1);
        }
        Color c = s ? rgba(30, 20, 30) : rgba(240, 236, 220);
        gfx.text(x + 22, ry + 2, items[i], 2, c, Align::Left, !s);
        if (values && i < values->size() && !(*values)[i].empty()) {
            // valor longo (ex.: "Ruinas dos Quatro Reis") nao pode invadir o rotulo: cai para a fonte menor
            std::string v = "< " + (*values)[i] + " >";
            int room = w - 8 - 22 - gfx.textWidth(items[i], 2) - 10;
            int sc = gfx.textWidth(v, 2) <= room ? 2 : 1;
            gfx.text(x + w - 8, ry + (sc == 2 ? 2 : 6), v, sc, s ? rgba(60, 30, 20) : rgba(250, 210, 120), Align::Right, !s);
        }
    }
}

// fundo animado: vale com castelo, bandeiras e parallax
void App::drawBackdrop(float dt) {
    gfx.beginWorld();
    float cam = time_ * 18.f;
    static const float fac[4] = {0.f, 0.2f, 0.45f, 0.8f};
    for (int l = 0; l < 4; l++) {
        int ox = -int(std::fmod(cam * fac[l], float(VIEW_W)));
        for (int k = 0; k < 2; k++) gfx.sprite(gfx.bg[0][l], 0, 0, VIEW_W, VIEW_H, ox + k * VIEW_W, 0);
    }
    int groundY = 208;
    for (int x = 0; x < VIEW_W / 16 + 1; x++)
        for (int y = 0; y < 3; y++) gfx.sprite(gfx.tiles, (y == 0 ? 0 : 1) * 16, 0, 16, 16, x * 16, groundY + y * 16);
    if (screen_ == Screen::Title || screen_ == Screen::Main) {
        // castelo azul a esquerda e vermelho a direita
        gfx.sprite(gfx.structs, 2 * 48, 0, 48, 64, 18, groundY - 64);
        gfx.sprite(gfx.structs, 0 * 48, 0, 48, 64, 46, groundY - 64);
        gfx.sprite(gfx.structs, 1 * 48, 0, 48, 64, 6, groundY - 64);
        gfx.sprite(gfx.structs, 2 * 48, 3 * 64, 48, 64, VIEW_W - 66, groundY - 64);
        gfx.sprite(gfx.structs, 0 * 48, 3 * 64, 48, 64, VIEW_W - 94, groundY - 64);
        for (int k = 0; k < 3; k++) {
            int team = k == 1 ? 4 : (k == 0 ? 0 : 1);
            gfx.sprite(gfx.flags, (int(time_ * 6 + k) % 4) * 16, team * 32, 16, 32, 110 + k * 50, groundY - 32);
        }
        // pequena escaramuca animada
        for (int k = 0; k < 2; k++) {
            int dir = k == 0 ? 1 : -1;
            float px = VIEW_W / 2 - dir * (14 + std::sin(time_ * 1.3f) * 4);
            int f = (int(time_ * 4) % 3) + HF_ATK0;
            gfx.sprite(gfx.heroes, f * 24, (k * CL_COUNT + k) * 24, 24, 24, int(px) - 12, groundY - 24, dir < 0);
        }
    }
    gfx.endWorld(0, 0);
    if (screen_ != Screen::Title) gfx.fill(0, 0, UI_W, UI_H, rgba(10, 8, 24, 110));
    (void)dt;
}

void App::startLocalMatch(GameMode mode, const std::string& mapId, Difficulty diff, int timeLimit, int cls, bool tutorial) {
    leaveSession();
    auto h = std::make_unique<HostSession>();
    std::string err;
    if (!h->init(&content, "Local", playerName(), uint8_t(settings.cosmetic), false, 0, 0, err)) { toast(err); return; }
    h->configure(mode, mapId, timeLimit, diff);
    h->setSlotClass(0, cls);
    if (tutorial) { h->setSlotKind(1, SlotKind::Empty); h->setSlotKind(3, SlotKind::Empty); }
    if (mode == GameMode::Training && !tutorial) {
        for (int i = 1; i < MAX_HEROES; i++) h->setSlotClass(i, (i + 1) % CL_COUNT);
    }
    tutorial_ = tutorial;
    session = std::move(h);
    if (!host()->startMatch(uint32_t(SDL_GetTicks() * 2654435761u), err)) {
        toast(T(err.c_str()));
        leaveSession();
        return;
    }
    host()->matchStarted = false;
    enterGame();
}

void App::createLanRoom() {
    leaveSession();
    auto h = std::make_unique<HostSession>();
    std::string err;
    std::string room = std::string(T("lobby.room_of")) + " " + playerName();
    if (!h->init(&content, room, playerName(), uint8_t(settings.cosmetic), true, uint16_t(settings.gamePort),
                 uint16_t(settings.discoveryPort), err)) {
        toast(std::string(T("net.host_failed")) + " (" + err + ")", 4);
        return;
    }
    auto maps = mapsFor(setupMode_);
    std::string mapId = maps.empty() ? "vale" : maps[size_t(setupMap_) % maps.size()];
    h->configure(setupMode_, mapId, kTimes[setupTime_], Difficulty(setupDiff_));
    h->setSlotClass(0, setupClass_);
    session = std::move(h);
    localTeam_ = host()->lobby.slots[0].team;
    localClass_ = setupClass_;
    localReady_ = true;
    lobbySel_ = 0;
    go(Screen::Lobby);
}

bool App::joinRoom(const std::string& addr, uint16_t port) {
    leaveSession();
    auto c = std::make_unique<ClientSession>();
    std::string err;
    uint32_t token = (settings.lastHost == addr + ":" + std::to_string(port)) ? settings.lastToken : 0;
    if (!c->connect(&content, addr, port, playerName(), uint8_t(settings.cosmetic), token, err)) {
        toast(std::string(T("net.connect_failed")) + " (" + err + ")", 4);
        return false;
    }
    session = std::move(c);
    localReady_ = false;
    localClass_ = settings.prefClass;
    go(Screen::Connecting);
    return true;
}

void App::createOnlineRoom() {
    std::string host; uint16_t port = PW_MASTER_PORT;
    if (!onlineTarget(host, port)) { toast(T("online.no_server"), 4); return; }
    auto maps = mapsFor(setupMode_);
    if (maps.empty()) { toast(T("lobby.err_mode_map"), 4); return; }
    std::string mapId = maps[size_t(setupMap_) % maps.size()];
    MasterClient mc;
    RoomInfo out;
    uint8_t reason = 0;
    std::string msg, err;
    bool ok = mc.createRoom(host, port, PW_PROTOCOL, onlineRoomName_, playerName(), uint8_t(setupMode_), mapId,
                            uint8_t(kTimes[setupTime_]), uint8_t(setupDiff_), out, reason, msg, err);
    if (!ok) {
        const char* key = "online.err_create";
        if (reason == ME_FULL) key = "online.err_full";
        else if (reason == ME_VERSION) key = "online.err_version";
        else if (reason == ME_NAME) key = "online.err_name";
        else if (reason == ME_LIMIT) key = "online.err_limit";
        else if (reason == ME_BAD) key = "online.err_bad";
        std::string text = T(key);
        if (!msg.empty()) text += " (" + msg + ")";
        toast(text, 4);
        return;
    }
    if (joinRoom(out.address, out.port)) onlineFlow_ = true;
}

void App::updateMenus(float dt) {
    (void)dt;
    switch (screen_) {
        case Screen::Title:
            if (input.pressed(P_A) || input.pressed(P_START)) {
                audio.play("menu_select");
                if (settings.name == "Jogador" && stats.matches == 0) { vk_.open(T("menu.name"), "", 15, false); go(Screen::NameEntry); prevScreen_ = Screen::Main; }
                else go(Screen::Main);
            }
            break;
        case Screen::Main:
            if (listNav(sel_, 8)) {
                switch (sel_) {
                    case 0: go(Screen::Play); break;
                    case 1: go(Screen::Lan); break;
                    case 2: go(Screen::Online); break;
                    case 3: go(Screen::Training); break;
                    case 4: go(Screen::Stats); break;
                    case 5: go(Screen::Settings); break;
                    case 6: go(Screen::Credits); break;
                    case 7: running_ = false; break;
                }
            }
            if (input.pressed(P_B)) { go(Screen::Title); audio.play("menu_back"); }
            break;
        case Screen::Play:
            if (listNav(sel_, 6)) {
                switch (sel_) {
                    case 0: startLocalMatch(GameMode::CastleWar, "vale", Difficulty::Normal, 15, settings.prefClass, false); break;
                    case 1: setupMode_ = GameMode::CastleWar; break;
                    case 2: setupMode_ = GameMode::Duel; break;
                    case 3: setupMode_ = GameMode::FourKingdoms; break;
                    case 4: setupMode_ = GameMode::Coop; break;
                    case 5: go(Screen::Main); break;
                }
                if (sel_ >= 1 && sel_ <= 4) {
                    setupForLan_ = false; setupForOnline_ = false;
                    setupMap_ = 0; setupClass_ = settings.prefClass; setupDiff_ = settings.prefDiff;
                    go(Screen::Setup);
                }
            }
            if (input.pressed(P_B)) { go(Screen::Main); audio.play("menu_back"); }
            break;
        case Screen::Setup: {
            bool setupRoom = setupForLan_ || setupForOnline_;
            int rows = setupRoom ? 7 : 6;   // [modo] mapa tempo dificuldade classe iniciar voltar
            int off = setupRoom ? 1 : 0;
            bool act = listNav(sel_, rows);
            int dx = input.repeat(P_RIGHT) ? 1 : input.repeat(P_LEFT) ? -1 : 0;
            if (dx) {
                audio.play("menu_move", 0.6f);
                int r = sel_ - off;
                if (setupRoom && sel_ == 0) {
                    int mi = 0;
                    for (int k = 0; k < 4; k++) if (kLanModes[k] == setupMode_) mi = k;
                    setupMode_ = kLanModes[(mi + dx + 4) % 4];
                    setupMap_ = 0;
                } else if (r == 0) { int n = std::max<int>(1, int(mapsFor(setupMode_).size())); setupMap_ = (setupMap_ + dx + n) % n; }
                else if (r == 1) setupTime_ = (setupTime_ + dx + 5) % 5;
                else if (r == 2) setupDiff_ = (setupDiff_ + dx + 3) % 3;
                else if (r == 3) setupClass_ = (setupClass_ + dx + CL_COUNT) % CL_COUNT;
            }
            if (act) {
                int r = sel_ - off;
                if (r == 4) {
                    settings.prefClass = setupClass_; settings.prefDiff = setupDiff_;
                    auto maps = mapsFor(setupMode_);
                    if (maps.empty()) { toast(T("lobby.err_mode_map")); break; }
                    std::string mp = maps[size_t(setupMap_) % maps.size()];
                    if (setupForOnline_) createOnlineRoom();
                    else if (setupForLan_) createLanRoom();
                    else startLocalMatch(setupMode_, mp, Difficulty(setupDiff_), kTimes[setupTime_], setupClass_, false);
                } else if (r == 5) go(setupForLan_ ? Screen::Lan : setupForOnline_ ? Screen::Online : Screen::Play);
            }
            if (input.pressed(P_B)) { go(setupForLan_ ? Screen::Lan : setupForOnline_ ? Screen::Online : Screen::Play); audio.play("menu_back"); }
            break;
        }
        case Screen::Lan:
            if (listNav(sel_, 5)) {
                switch (sel_) {
                    case 0: setupForLan_ = true; setupForOnline_ = false; setupMode_ = GameMode::CastleWar; setupMap_ = 0; setupClass_ = settings.prefClass; go(Screen::Setup); break;
                    case 1: go(Screen::Browse); break;
                    case 2: vk_.open(T("lan.ip_title"), settings.lastIp, 21, true); go(Screen::IpEntry); break;
                    case 3: vk_.open(T("menu.name"), settings.name, 15, false); go(Screen::NameEntry); break;
                    case 4: go(Screen::Main); break;
                }
            }
            if (input.pressed(P_B)) { go(Screen::Main); audio.play("menu_back"); }
            break;
        case Screen::Online: {
            std::string h; uint16_t p = PW_MASTER_PORT;
            bool configured = onlineTarget(h, p);
            discPing_ -= 1.0 / 60.0;
            if (!configured) discPing_ = 0;
            else if (discPing_ <= 0) {
                MasterClient mc;
                MasterStatus st;
                std::string err;
                // so mostra "offline" apos 2 falhas seguidas (um pacote UDP perdido nao derruba a tela)
                if (mc.status(h, p, PW_PROTOCOL, st, err, 0.5)) { onlineMisses_ = 0; onlineOffline_ = false; }
                else if (++onlineMisses_ >= 2) onlineOffline_ = true;
                disc_.ping();
                discPing_ = 2.0;
            }
            disc_.poll();
            int n = configured ? int(disc_.rooms.size()) : 0;
            if (n > 0 && listNav(sel_, n)) {
                const RoomInfo& r = disc_.rooms[size_t(sel_)];
                if (r.inMatch) toast(T("net.rej_in_match"), 4);
                else if (r.protocol != PW_PROTOCOL) toast(T("net.rej_version"), 4);
                else if (joinRoom(r.address, r.port)) onlineFlow_ = true;
            }
            if (sel_ >= n) sel_ = 0;
            if (input.pressed(P_Y) && configured) { disc_.rooms.clear(); disc_.ping(); }
            if (input.pressed(P_X) && configured) {
                setupForOnline_ = true; setupForLan_ = false;
                setupMode_ = GameMode::CastleWar; setupMap_ = 0;
                setupClass_ = settings.prefClass; setupDiff_ = settings.prefDiff;
                vk_.open(T("online.room_title"), "", 24, false);
                go(Screen::OnlineName);
            }
            if (input.pressed(P_B)) { go(Screen::Main); audio.play("menu_back"); }
            break;
        }
        case Screen::OnlineName:
            vk_.update(input, audio);
            if (vk_.cancelled) { go(Screen::Online); audio.play("menu_back"); }
            else if (vk_.done) {
                std::string nm = sanitizeName(vk_.text, loadBadWords(paths.base));
                if (nm.empty()) { toast(T("online.err_name"), 4); vk_.done = false; vk_.text.clear(); }
                else { onlineRoomName_ = nm; go(Screen::Setup); }
            }
            break;
        case Screen::ServerEntry:
            vk_.update(input, audio);
            if (vk_.cancelled) { go(Screen::Settings); audio.play("menu_back"); }
            else if (vk_.done) {
                std::string s = vk_.text;
                while (!s.empty() && s.back() == ' ') s.pop_back();
                if (!s.empty()) {
                    std::string h; uint16_t p;
                    if (!parseHostPort(s, h, p)) { toast(T("online.server_invalid"), 4); vk_.done = false; break; }
                    settings.onlineServer = s.substr(0, 128);
                    toast(T("online.server_saved"), 2);
                } else settings.onlineServer.clear();
                saveAll();
                go(Screen::Settings);
            }
            break;
        case Screen::Browse: {
            discPing_ -= 1.0 / 60.0;
            if (discPing_ <= 0) { disc_.ping(); discPing_ = 1.0; }
            disc_.poll();
            int n = int(disc_.rooms.size());
            if (n > 0 && listNav(sel_, n)) {
                const RoomInfo& r = disc_.rooms[size_t(sel_)];
                if (r.protocol != PW_PROTOCOL) toast(T("net.rej_version"));
                else joinRoom(r.address, r.port);
            }
            if (sel_ >= n) sel_ = 0;
            if (input.pressed(P_Y)) { disc_.rooms.clear(); disc_.ping(); }
            if (input.pressed(P_B)) { go(Screen::Lan); audio.play("menu_back"); }
            break;
        }
        case Screen::IpEntry:
        case Screen::NameEntry:
            vk_.update(input, audio);
            if (vk_.cancelled) go(screen_ == Screen::IpEntry ? Screen::Lan : (prevScreen_ == Screen::Main ? Screen::Main : Screen::Lan));
            else if (vk_.done) {
                if (screen_ == Screen::IpEntry) {
                    std::string h; uint16_t p;
                    if (!parseHostPort(vk_.text, h, p)) { toast(T("lan.ip_invalid")); vk_.done = false; break; }
                    settings.lastIp = vk_.text;
                    saveAll();
                    joinRoom(h, p);
                } else {
                    std::string nm = vk_.text;
                    while (!nm.empty() && nm.back() == ' ') nm.pop_back();
                    if (!nm.empty()) settings.name = nm;
                    saveAll();
                    go(prevScreen_ == Screen::Title || prevScreen_ == Screen::Main ? Screen::Main : Screen::Lan);
                }
            }
            break;
        case Screen::Connecting:
            if (session && session->phase == Session::Phase::Lobby) {
                if (ClientSession* c = client()) {
                    settings.lastHost = c->hostAddr + ":" + std::to_string(c->hostPort);
                    settings.lastToken = c->token();
                }
                localTeam_ = session->lobby.slots[session->localSlot].team;
                go(Screen::Lobby);
                session->setLobbyChoice(localTeam_, localClass_, false);
            }
            if (input.pressed(P_B)) {
                bool online = onlineFlow_;
                leaveSession();
                go(online ? Screen::Online : Screen::Lan);
                audio.play("menu_back");
            }
            break;
        case Screen::Lobby: {
            if (!session) { go(Screen::Main); break; }
            if (ClientSession* c = client()) { settings.lastToken = c->token(); }
            HostSession* h = host();
            LobbyState& L = session->lobby;
            int me = session->localSlot;
            bool owner = session->isOwner();
            if (owner) {
                int rows = 9;  // 0 modo 1 mapa 2 tempo 3 dificuldade 4-7 vagas 8 iniciar
                if (input.repeat(P_UP)) { lobbySel_ = (lobbySel_ + rows - 1) % rows; audio.play("menu_move", 0.6f); }
                if (input.repeat(P_DOWN)) { lobbySel_ = (lobbySel_ + 1) % rows; audio.play("menu_move", 0.6f); }
                int dx = input.repeat(P_RIGHT) ? 1 : input.repeat(P_LEFT) ? -1 : 0;
                if (dx) {
                    audio.play("menu_move", 0.6f);
                    auto maps = mapsFor(L.mode);
                    int mi = 0;
                    for (size_t k = 0; k < maps.size(); k++) if (maps[k] == L.mapId) mi = int(k);
                    int ti = 2;
                    for (int k = 0; k < 5; k++) if (kTimes[k] == L.timeLimit) ti = k;
                    if (lobbySel_ == 0) {
                        int m = 0;
                        for (int k = 0; k < 4; k++) if (kLanModes[k] == L.mode) m = k;
                        GameMode nm = kLanModes[(m + dx + 4) % 4];
                        auto nmaps = mapsFor(nm);
                        session->configureRoom(nm, nmaps.empty() ? L.mapId : nmaps[0], L.timeLimit, L.difficulty);
                    } else if (lobbySel_ == 1 && !maps.empty()) session->configureRoom(L.mode, maps[size_t((mi + dx + int(maps.size())) % int(maps.size()))], L.timeLimit, L.difficulty);
                    else if (lobbySel_ == 2) session->configureRoom(L.mode, L.mapId, kTimes[(ti + dx + 5) % 5], L.difficulty);
                    else if (lobbySel_ == 3) session->configureRoom(L.mode, L.mapId, L.timeLimit, Difficulty((int(L.difficulty) + dx + 3) % 3));
                    else if (lobbySel_ >= 4 && lobbySel_ <= 7 && h) {
                        int s = lobbySel_ - 4;
                        h->setSlotTeam(s, L.slots[s].team + dx);
                    }
                }
                if (lobbySel_ >= 4 && lobbySel_ <= 7) {
                    int s = lobbySel_ - 4;
                    if (input.pressed(P_X)) {
                        if (h) h->setSlotClass(s, (L.slots[s].cls + 1) % CL_COUNT);
                        else if (s == me) session->setLobbyChoice(L.slots[me].team, (L.slots[me].cls + 1) % CL_COUNT, L.slots[me].ready);
                    }
                    if (input.pressed(P_Y) && s != me && L.slots[s].kind != SlotKind::Human && L.slots[s].kind != SlotKind::Closed)
                        session->setSlotKindRequest(s, L.slots[s].kind == SlotKind::Bot ? SlotKind::Empty : SlotKind::Bot);
                }
                if ((input.pressed(P_A) && lobbySel_ == 8) || input.pressed(P_START)) {
                    if (h) {
                        std::string err, why;
                        if (!h->canStart(why)) { toast(T(why.c_str())); audio.play("error"); }
                        else if (!h->startMatch(uint32_t(SDL_GetTicks() * 2246822519u + 7u), err)) toast(T(err.c_str()));
                        else { h->matchStarted = false; enterGame(); }
                    } else {
                        // sala online: so o dono inicia; confere as regras aqui para mostrar o motivo,
                        // porque o servidor recusa em silencio
                        std::string why;
                        if (int(L.owner) != me) { toast(T("lobby.err_owner")); audio.play("error"); }
                        else if (!lobbyCanStart(L, &content, why, me)) { toast(T(why.c_str())); audio.play("error"); }
                        else {
                            if (!L.slots[me].ready) { localReady_ = true; session->setLobbyChoice(L.slots[me].team, L.slots[me].cls, true); }
                            session->requestStart();
                            audio.play("menu_select");
                        }
                    }
                } else if (input.pressed(P_A) && !h) {
                    localReady_ = !localReady_;
                    session->setLobbyChoice(L.slots[me].team, L.slots[me].cls, localReady_);
                    audio.play("menu_select");
                }
            } else {
                int dx = input.repeat(P_RIGHT) ? 1 : input.repeat(P_LEFT) ? -1 : 0;
                int maxTeam = L.mode == GameMode::FourKingdoms ? 3 : 1;
                if (dx && L.mode != GameMode::Coop) { localTeam_ = clampi(L.slots[me].team + dx, 0, maxTeam); session->setLobbyChoice(localTeam_, localClass_, localReady_); audio.play("menu_move", 0.6f); }
                if (input.pressed(P_X)) { localClass_ = (L.slots[me].cls + 1) % CL_COUNT; session->setLobbyChoice(L.slots[me].team, localClass_, localReady_); audio.play("menu_move", 0.6f); }
                if (input.pressed(P_A)) { localReady_ = !localReady_; session->setLobbyChoice(L.slots[me].team, L.slots[me].cls, localReady_); audio.play("menu_select"); }
            }
            if (input.pressed(P_B)) {
                bool online = onlineFlow_;
                leaveSession();
                go(online ? Screen::Online : Screen::Lan);
                audio.play("menu_back");
            }
            break;
        }
        case Screen::Training:
            if (listNav(sel_, 3)) {
                if (sel_ == 0) startLocalMatch(GameMode::Training, "vale", Difficulty::Easy, 0, CL_ELYEL, true);
                else if (sel_ == 1) startLocalMatch(GameMode::Training, "vale", Difficulty::Easy, 10, settings.prefClass, false);
                else go(Screen::Main);
            }
            if (input.pressed(P_B)) { go(Screen::Main); audio.play("menu_back"); }
            break;
        case Screen::Stats:
            if (input.repeat(P_LEFT) || input.repeat(P_RIGHT)) {
                int dir = input.repeat(P_RIGHT) ? 1 : -1;
                for (int k = 1; k <= 4; k++) {
                    int c = (settings.cosmetic + dir * k + 8) % 4;
                    if (cosmeticUnlocked(stats, c)) { settings.cosmetic = c; audio.play("menu_move"); break; }
                }
            }
            if (input.pressed(P_B) || input.pressed(P_A)) { saveAll(); go(Screen::Main); audio.play("menu_back"); }
            break;
        case Screen::Settings: {
            int rows = 12;
            bool act = listNav(sel_, rows);
            int dx = input.repeat(P_RIGHT) ? 1 : input.repeat(P_LEFT) ? -1 : 0;
            if (dx) {
                audio.play("menu_move", 0.6f);
                switch (sel_) {
                    case 0: settings.lang = settings.lang == "pt_BR" ? "en" : "pt_BR"; gLoc.load(paths.base, settings.lang); break;
                    case 1: settings.musicVol = clampi(settings.musicVol + dx * 10, 0, 100); break;
                    case 2: settings.sfxVol = clampi(settings.sfxVol + dx * 10, 0, 100); break;
                    case 3: settings.lowQuality = !settings.lowQuality; break;
                    case 4: settings.particles = !settings.particles; break;
                    case 5: settings.parallax = !settings.parallax; break;
                    case 6: settings.fps = settings.fps == 60 ? 30 : 60; break;
                    case 7: settings.shake = !settings.shake; break;
                    case 8: for (int k = 1; k <= 4; k++) { int c = (settings.cosmetic + dx * k + 8) % 4; if (cosmeticUnlocked(stats, c)) { settings.cosmetic = c; break; } } break;
                }
                applySettings();
            }
            if (act && sel_ == 9) {
                vk_.open(T("set.server_title"), settings.onlineServer, 128, true, true);
                go(Screen::ServerEntry);
            }
            if (act && sel_ == 10) { remapIndex_ = -1; go(Screen::Controls); }
            if ((act && sel_ == 11) || input.pressed(P_B)) { saveAll(); go(Screen::Main); audio.play("menu_back"); }
            break;
        }
        case Screen::Controls: {
            if (remapIndex_ >= 0) {
                int raw = input.lastRawButton();
                if (raw >= 0 && raw != 11 && raw != 12 && raw != 13 && raw != 14) {
                    settings.buttons[remapIndex_] = raw;
                    remapIndex_ = -1;
                    input.clearRaw();
                    audio.play("menu_select");
                } else if (screenTime_ > 8) remapIndex_ = -1;
                break;
            }
            int rows = GA_COUNT + 2;
            if (listNav(sel_, rows)) {
                if (sel_ < GA_COUNT) { remapIndex_ = sel_; input.clearRaw(); screenTime_ = 0; }
                else if (sel_ == GA_COUNT) settings.resetButtons();
                else { saveAll(); go(Screen::Settings); }
            }
            if (input.pressed(P_B)) { saveAll(); go(Screen::Settings); audio.play("menu_back"); }
            break;
        }
        case Screen::Credits:
            if (input.pressed(P_B) || input.pressed(P_A)) { go(Screen::Main); audio.play("menu_back"); }
            break;
        default: break;
    }
}

void App::drawMenus() {
    switch (screen_) {
        case Screen::Title: {
            int bob = int(std::sin(time_ * 2) * 4);
            gfx.text(UI_W / 2 + 3, 70 + bob + 3, "PortWars", 8, rgba(20, 16, 40), Align::Center, false);
            gfx.text(UI_W / 2, 70 + bob, "PortWars", 8, rgba(250, 210, 90), Align::Center);
            gfx.text(UI_W / 2, 158 + bob, "CONQUEST", 4, rgba(255, 245, 230), Align::Center);
            if (int(time_ * 2) % 2 == 0) gfx.text(UI_W / 2, 250, T("title.press"), 2, Color{}, Align::Center);
            gfx.text(UI_W - 6, UI_H - 14, "v0.9", 1, rgba(220, 220, 240), Align::Right);
            break;
        }
        case Screen::Main: {
            gfx.text(UI_W / 2, 36, "PortWars: Conquest", 4, rgba(250, 210, 90), Align::Center);
            std::vector<std::string> it = {T("menu.play"), T("menu.lan"), T("menu.online"), T("menu.training"), T("menu.stats"),
                                           T("menu.settings"), T("menu.credits"), T("menu.quit")};
            drawList(it, sel_, UI_W / 2 - 150, 112, 300);
            gfx.text(UI_W / 2, 412, std::string(T("menu.player")) + ": " + playerName(), 1, rgba(220, 220, 240), Align::Center);
            hint(TK("hint.menu"));
            break;
        }
        case Screen::Play: {
            gfx.text(UI_W / 2, 40, T("menu.play"), 3, rgba(250, 210, 90), Align::Center);
            std::vector<std::string> it = {T("play.quick"), T("mode.castle"), T("mode.duel"), T("mode.ffa"), T("mode.coop"), T("menu.back")};
            drawList(it, sel_, UI_W / 2 - 180, 110, 360);
            static const char* desc[] = {"desc.quick", "desc.castle", "desc.duel", "desc.ffa", "desc.coop", ""};
            if (desc[sel_][0]) gfx.text(UI_W / 2, 350, T(desc[sel_]), 1, rgba(230, 230, 240), Align::Center);
            hint(TK("hint.menu"));
            break;
        }
        case Screen::Setup: {
            gfx.text(UI_W / 2, 40, T(setupForOnline_ ? "online.create" : setupForLan_ ? "lan.create" : modeKey(setupMode_)),
                     3, rgba(250, 210, 90), Align::Center);
            auto maps = mapsFor(setupMode_);
            std::string mapName = maps.empty() ? "-" : T(content.find(maps[size_t(setupMap_) % maps.size()])->nameKey.c_str());
            std::vector<std::string> it, val;
            if (setupForLan_ || setupForOnline_) { it.push_back(T("setup.mode")); val.push_back(T(modeKey(setupMode_))); }
            it.insert(it.end(), {T("setup.map"), T("setup.time"), T("setup.diff"), T("setup.class"),
                                 T(setupForOnline_ ? "online.create" : setupForLan_ ? "lan.create" : "setup.start"), T("menu.back")});
            val.insert(val.end(), {mapName, timeLabel(kTimes[setupTime_]), T(kDiffKeys[setupDiff_]), T(kClassKeys[setupClass_]), "", ""});
            drawList(it, sel_, 40, 90, 290, &val);
            gfx.panel(335, 86, 290, 270, rgba(18, 16, 34, 225), rgba(220, 200, 150));
            Color accent = heroColor(setupClass_, 1);
            if (gfx.portraits[setupClass_]) gfx.sprite(gfx.portraits[setupClass_], 0, 0, 96, 96, 350, 100, false, 255, Color{}, 0, 96, 96);
            else gfx.icon(IC_HERO0 + setupClass_, 350, 100, 6);
            int frame = HF_IDLE0 + (int(time_ * 3) % 2);
            gfx.sprite(gfx.heroes, frame * 24, setupClass_ * 24, 24, 24, 456, 108, false, 255, accent, 0, 72, 72);
            gfx.text(350, 204, T((std::string("hero.title.") + std::to_string(setupClass_)).c_str()), 2, accent);
            gfx.text(350, 226, T(heroKey(setupClass_)), 1, rgba(230, 230, 240));
            gfx.text(350, 244, T((std::string("hero.story.") + std::to_string(setupClass_)).c_str()), 1, rgba(210, 210, 230));
            static const char* powerButtons[AB_COUNT] = {"B", "X", "Y", "R1", "R2"};
            for (int a = 0; a < AB_COUNT; a++) {
                int x = 350 + a * 52;
                gfx.icon(IC_AB0 + setupClass_ * 5 + a, x, 268, 2);
                gfx.text(x + 16, 302, powerButtons[a], 1, rgba(230, 230, 240), Align::Center);
                gfx.text(x + 16, 318, T((std::string("hero.skill.") + std::to_string(setupClass_) + "." + std::to_string(a)).c_str()), 1, rgba(250, 220, 150), Align::Center);
            }
            for (int c = 0; c < CL_COUNT; c++)
                gfx.icon(IC_HERO0 + c, 350 + c * 36, 332, 1, c == setupClass_ ? 255 : 80,
                         c == setupClass_ ? heroColor(c, 1) : rgba(120, 120, 130));
            hint(TK("hint.setup"));
            break;
        }
        case Screen::Lan: {
            gfx.text(UI_W / 2, 40, T("menu.lan"), 3, rgba(250, 210, 90), Align::Center);
            std::vector<std::string> it = {T("lan.create"), T("lan.browse"), T("lan.ip"), T("menu.name"), T("menu.back")};
            drawList(it, sel_, UI_W / 2 - 170, 110, 340);
            gfx.text(UI_W / 2, 320, T("lan.tip1"), 1, rgba(220, 220, 240), Align::Center);
            gfx.text(UI_W / 2, 336, T("lan.tip2"), 1, rgba(220, 220, 240), Align::Center);
            std::string ips;
            for (auto& ip : localIps_) ips += (ips.empty() ? "" : "  ") + ip;
            gfx.text(UI_W / 2, 362, std::string(T("lan.my_ip")) + ": " + (ips.empty() ? T("lan.no_network") : ips), 1, rgba(250, 220, 150), Align::Center);
            hint(TK("hint.menu"));
            break;
        }
        case Screen::Online: {
            gfx.text(UI_W / 2, 28, T("menu.online"), 3, rgba(250, 210, 90), Align::Center);
            std::string h; uint16_t p = PW_MASTER_PORT;
            bool configured = onlineTarget(h, p);
            std::string server = configured ? onlineServerAddr() : T("online.not_set");
            gfx.text(UI_W / 2, 56, std::string(T("online.server")) + ": " + server.substr(0, 70), 1, rgba(220, 220, 240), Align::Center);
            gfx.panel(20, 74, UI_W - 40, 322);
            gfx.text(32, 86, T("online.col_name"), 1, rgba(250, 210, 120));
            gfx.text(182, 86, T("online.col_owner"), 1, rgba(250, 210, 120));
            gfx.text(300, 86, T("online.col_mode"), 1, rgba(250, 210, 120));
            gfx.text(390, 86, T("online.col_map"), 1, rgba(250, 210, 120));
            gfx.text(462, 86, T("online.col_players"), 1, rgba(250, 210, 120));
            gfx.text(526, 86, T("online.col_match"), 1, rgba(250, 210, 120));
            gfx.text(618, 86, T("online.col_ping"), 1, rgba(250, 210, 120), Align::Right);
            auto fit = [](const std::string& s, size_t n) { return s.size() > n ? s.substr(0, n - 1) + "." : s; };
            if (!configured) gfx.text(UI_W / 2, 220, T("online.no_server"), 2, rgba(255, 190, 130), Align::Center);
            else if (onlineOffline_) gfx.text(UI_W / 2, 220, T("online.offline"), 2, rgba(255, 140, 140), Align::Center);
            else if (disc_.rooms.empty()) gfx.text(UI_W / 2, 220, T("online.empty"), 2, Color{}, Align::Center);
            for (size_t i = 0; configured && !onlineOffline_ && i < disc_.rooms.size() && i < 8; i++) {
                const RoomInfo& r = disc_.rooms[i];
                int y = 110 + int(i) * 32;
                bool s = int(i) == sel_;
                if (s) gfx.fill(28, y - 6, UI_W - 56, 30, rgba(250, 200, 90, 220));
                Color c = s ? rgba(30, 20, 30) : Color{};
                const Map* mp = content.find(r.mapId);
                gfx.text(32, y, fit(r.roomName, 24), 1, c, Align::Left, !s);
                gfx.text(182, y, fit(r.hostName, 19), 1, c, Align::Left, !s);
                gfx.text(300, y, fit(T(modeKey(GameMode(r.mode))), 14), 1, c, Align::Left, !s);
                gfx.text(390, y, fit(mp ? T(mp->nameKey.c_str()) : r.mapId, 11), 1, c, Align::Left, !s);
                gfx.text(462, y, std::to_string(r.players) + "/" + std::to_string(r.maxPlayers), 1, c, Align::Left, !s);
                gfx.text(526, y, T(r.inMatch ? "online.yes" : "online.no"), 1, c, Align::Left, !s);
                gfx.text(618, y, std::to_string(r.pingMs) + " ms", 1, c, Align::Right, !s);
            }
            hint(TK("hint.online"));
            break;
        }
        case Screen::OnlineName:
            vk_.draw(gfx);
            hint(TK("hint.online_name"));
            break;
        case Screen::ServerEntry:
            vk_.draw(gfx);
            hint(TK("hint.server"));
            break;
        case Screen::Browse: {
            gfx.text(UI_W / 2, 40, T("lan.browse"), 3, rgba(250, 210, 90), Align::Center);
            gfx.panel(40, 90, UI_W - 80, 300);
            if (disc_.rooms.empty()) {
                std::string dots(size_t(int(time_ * 2) % 4), '.');
                gfx.text(UI_W / 2, 200, std::string(T("lan.searching")) + dots, 2, Color{}, Align::Center);
                gfx.text(UI_W / 2, 240, T("lan.tip2"), 1, rgba(220, 220, 240), Align::Center);
            }
            for (size_t i = 0; i < disc_.rooms.size() && i < 7; i++) {
                const RoomInfo& r = disc_.rooms[i];
                int y = 110 + int(i) * 40;
                bool s = int(i) == sel_;
                if (s) gfx.fill(50, y - 6, UI_W - 100, 36, rgba(250, 200, 90, 220));
                Color c = s ? rgba(30, 20, 30) : Color{};
                gfx.text(62, y, r.roomName, 2, c, Align::Left, !s);
                std::string info = std::string(T(modeKey(GameMode(r.mode)))) + " - " + std::to_string(r.players) + "/" + std::to_string(r.maxPlayers) +
                                   " - " + std::to_string(r.pingMs) + " ms" + (r.inMatch ? std::string(" - ") + T("lan.in_match") : "");
                gfx.text(62, y + 18, r.address + "  " + info, 1, c, Align::Left, !s);
            }
            hint(TK("hint.browse"));
            break;
        }
        case Screen::IpEntry:
        case Screen::NameEntry:
            vk_.draw(gfx);
            break;
        case Screen::Connecting: {
            std::string dots(size_t(int(time_ * 3) % 4), '.');
            gfx.panel(120, 180, UI_W - 240, 100);
            ClientSession* c = client();
            gfx.text(UI_W / 2, 206, std::string(T("lan.connecting")) + dots, 2, Color{}, Align::Center);
            if (c) gfx.text(UI_W / 2, 240, c->hostAddr + ":" + std::to_string(c->hostPort), 2, rgba(250, 220, 150), Align::Center);
            hint(TK("hint.cancel"));
            break;
        }
        case Screen::Lobby: {
            if (!session) break;
            const LobbyState& L = session->lobby;
            HostSession* h = host();
            bool owner = session->isOwner();
            gfx.text(UI_W / 2, 18, L.roomName, 2, rgba(250, 210, 90), Align::Center);
            std::string ips;
            for (auto& ip : localIps_) ips += (ips.empty() ? "" : "  ") + ip;
            if (h) gfx.text(UI_W / 2, 40, std::string(T("lan.my_ip")) + ": " + (ips.empty() ? T("lan.no_network") : ips) + "  " + T("lan.port") + " " + std::to_string(h->port()), 1, rgba(220, 220, 240), Align::Center);
            else if (L.owner < MAX_HEROES) gfx.text(UI_W / 2, 40, std::string(T("lobby.owner")) + ": " +
                     (int(L.owner) == session->localSlot ? T("lobby.you") : L.slots[L.owner].name), 1, rgba(220, 220, 240), Align::Center);
            const Map* mp = content.find(L.mapId);
            std::vector<std::pair<std::string, std::string>> rows = {
                {T("setup.mode"), T(modeKey(L.mode))}, {T("setup.map"), mp ? T(mp->nameKey.c_str()) : L.mapId},
                {T("setup.time"), timeLabel(L.timeLimit)}, {T("setup.diff"), T(kDiffKeys[int(L.difficulty)])}};
            gfx.panel(30, 58, UI_W - 60, 96);
            for (int i = 0; i < 4; i++) {
                int x = 44 + (i % 2) * 290, y = 70 + (i / 2) * 40;
                bool s = owner && lobbySel_ == i;
                if (s) gfx.fill(x - 6, y - 6, 280, 34, rgba(250, 200, 90, 220));
                Color c = s ? rgba(30, 20, 30) : Color{};
                gfx.text(x, y, rows[size_t(i)].first, 1, c, Align::Left, !s);
                gfx.text(x, y + 12, (owner ? "< " : "") + rows[size_t(i)].second + (owner ? " >" : ""), 2, c, Align::Left, !s);
            }
            gfx.panel(30, 164, UI_W - 60, 200);
            for (int i = 0; i < MAX_HEROES; i++) {
                const LobbySlot& sl = L.slots[i];
                int y = 176 + i * 46;
                bool s = owner ? lobbySel_ == 4 + i : i == session->localSlot;
                if (s) gfx.fill(40, y - 6, UI_W - 80, 42, rgba(250, 200, 90, owner ? 220 : 90));
                Color c = (s && owner) ? rgba(30, 20, 30) : Color{};
                if (sl.kind == SlotKind::Closed) { gfx.text(56, y + 6, T("lobby.closed"), 2, rgba(140, 140, 150)); continue; }
                if (sl.kind == SlotKind::Empty) { gfx.text(56, y + 6, T("lobby.empty"), 2, rgba(180, 180, 190)); continue; }
                gfx.fill(46, y - 2, 6, 34, teamColor(sl.team));
                gfx.icon(IC_HERO0 + sl.cls, 58, y - 2, 2, 255, heroColor(sl.cls, 1));
                gfx.text(96, y, sl.name + (i == session->localSlot ? std::string(" (") + T("lobby.you") + ")" : ""), 2, c, Align::Left, !(s && owner));
                gfx.text(96, y + 18, std::string(T(kClassKeys[sl.cls])) + " - " + teamName(sl.team), 1, c, Align::Left, !(s && owner));
                if (sl.kind == SlotKind::Bot) gfx.icon(IC_BOT, UI_W - 150, y, 2);
                else {
                    gfx.text(UI_W - 60, y + 4, sl.ready ? T("lobby.ready") : T("lobby.not_ready"), 1, sl.ready ? rgba(140, 255, 140) : rgba(255, 170, 120), Align::Right);
                    if (sl.ping) gfx.text(UI_W - 60, y + 18, std::to_string(sl.ping) + " ms", 1, c, Align::Right);
                    if (!sl.connected) gfx.text(UI_W - 160, y + 18, T("lobby.dropped"), 1, rgba(255, 140, 140), Align::Right);
                }
            }
            if (owner) {
                bool s = lobbySel_ == 8;
                gfx.fill(UI_W / 2 - 120, 374, 240, 32, s ? rgba(250, 200, 90) : rgba(60, 54, 90));
                gfx.text(UI_W / 2, 382, T("lobby.start"), 2, s ? rgba(30, 20, 30) : Color{}, Align::Center, !s);
                hint(TK("hint.lobby_host"));
            } else {
                if (L.inMatch) gfx.text(UI_W / 2, 382, T("lobby.wait_match"), 2, rgba(250, 220, 150), Align::Center);
                else gfx.text(UI_W / 2, 382, T("lobby.wait_host"), 2, rgba(250, 220, 150), Align::Center);
                hint(TK("hint.lobby_client"));
            }
            break;
        }
        case Screen::Training: {
            gfx.text(UI_W / 2, 40, T("menu.training"), 3, rgba(250, 210, 90), Align::Center);
            std::vector<std::string> it = {T("training.tutorial"), T("training.free"), T("menu.back")};
            drawList(it, sel_, UI_W / 2 - 170, 120, 340);
            gfx.text(UI_W / 2, 300, T(sel_ == 0 ? "desc.tutorial" : sel_ == 1 ? "desc.free" : ""), 1, rgba(230, 230, 240), Align::Center);
            hint(TK("hint.menu"));
            break;
        }
        case Screen::Stats: {
            gfx.text(UI_W / 2, 30, T("menu.stats"), 3, rgba(250, 210, 90), Align::Center);
            gfx.panel(30, 70, 280, 330);
            std::pair<const char*, int> rows[] = {{"stats.matches", stats.matches}, {"stats.wins", stats.wins}, {"stats.losses", stats.losses},
                                                  {"stats.kills", stats.kills}, {"stats.deaths", stats.deaths}, {"stats.assists", stats.assists},
                                                  {"stats.captures", stats.captures}, {"stats.builds", stats.builds}, {"stats.destroys", stats.destroys}};
            int y = 86;
            for (auto& r : rows) {
                gfx.text(46, y, T(r.first), 2);
                gfx.text(296, y, std::to_string(r.second), 2, rgba(250, 220, 150), Align::Right);
                y += 30;
            }
            gfx.text(46, y + 4, std::string(T("stats.time")) + ": " + std::to_string(int(stats.playSeconds / 60)) + " min", 1, rgba(220, 220, 240));
            gfx.panel(330, 70, UI_W - 360, 330);
            gfx.text(346, 84, T("stats.achievements"), 2, rgba(250, 210, 90));
            for (int a = 0; a < ACH_COUNT; a++) {
                int ay = 116 + a * 36;
                bool has = stats.has(a);
                gfx.icon(has ? IC_STAR : IC_LOCK, 346, ay - 4, 2, has ? 255 : 150);
                gfx.text(384, ay, T(achievementKey(a)), 1, has ? Color{} : rgba(150, 150, 160));
                gfx.text(384, ay + 12, T((std::string(achievementKey(a)) + "_d").c_str()), 1, rgba(180, 180, 200));
            }
            static const int cic[4] = {IC_SHIELD, IC_CROWN, IC_CAPE, IC_PLUME};
            gfx.text(346, 380, std::string(T("set.cosmetic")) + ":", 1, rgba(220, 220, 240));
            gfx.icon(cic[settings.cosmetic], 470, 372, 2);
            hint(TK("hint.stats"));
            break;
        }
        case Screen::Settings: {
            gfx.text(UI_W / 2, 30, T("menu.settings"), 3, rgba(250, 210, 90), Align::Center);
            auto onoff = [](bool b) { return std::string(T(b ? "set.on" : "set.off")); };
            static const char* cosKeys[4] = {"cos.none", "cos.crown", "cos.cape", "cos.plume"};
            std::vector<std::string> it = {T("set.lang"), T("set.music"), T("set.sfx"), T("set.quality"), T("set.particles"), T("set.parallax"),
                                           T("set.fps"), T("set.shake"), T("set.cosmetic"), T("set.online_server"), T("set.controls"), T("menu.back")};
            std::vector<std::string> val = {settings.lang == "pt_BR" ? "PortuguÃªs" : "English", std::to_string(settings.musicVol) + "%",
                                            std::to_string(settings.sfxVol) + "%", T(settings.lowQuality ? "set.low" : "set.normal"),
                                            onoff(settings.particles), onoff(settings.parallax), std::to_string(settings.fps), onoff(settings.shake),
                                            T(cosKeys[settings.cosmetic]), onlineServerAddr().empty() ? T("online.not_set") : onlineServerAddr().substr(0, 26), "", ""};
            drawList(it, sel_, UI_W / 2 - 240, 76, 480, &val, 28);
            hint(TK("hint.setup"));
            break;
        }
        case Screen::Controls: {
            gfx.text(UI_W / 2, 24, T("set.controls"), 3, rgba(250, 210, 90), Align::Center);
            static const char* acts[GA_COUNT] = {"act.jump", "act.attack", "act.skill1", "act.skill2", "act.special", "act.defend",
                                                 "act.interact", "act.menu", "act.pause", "act.map"};
            std::vector<std::string> it, val;
            for (int i = 0; i < GA_COUNT; i++) {
                it.push_back(T(acts[i]));
                val.push_back(remapIndex_ == i ? std::string(T("ctl.press")) : buttonName(settings.buttons[i]));
            }
            it.push_back(T("ctl.reset")); val.push_back("");
            it.push_back(T("menu.back")); val.push_back("");
            drawList(it, sel_, UI_W / 2 - 230, 60, 460, &val);
            gfx.text(UI_W / 2, 440, T("ctl.keyboard"), 1, rgba(210, 210, 230), Align::Center);
            hint(TK("hint.controls"));
            break;
        }
        case Screen::Credits: {
            gfx.text(UI_W / 2, 30, T("menu.credits"), 3, rgba(250, 210, 90), Align::Center);
            gfx.panel(40, 80, UI_W - 80, 330);
            const char* lines[] = {"cred.1", "cred.2", "cred.3", "cred.4", "cred.5", "cred.6", "cred.7",
                                   "cred.lord.0", "cred.lord.1", "cred.lord.2", "cred.lord.3", "cred.lord.4", "cred.lord.5", "cred.lord.6",
                                   "cred.8", "cred.9"};
            int y = 94;
            for (auto* l : lines) { gfx.text(UI_W / 2, y, T(l), 1, Color{}, Align::Center); y += 20; }
            hint(TK("hint.back"));
            break;
        }
        default: break;
    }
}
