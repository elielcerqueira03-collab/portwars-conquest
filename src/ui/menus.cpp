// Telas de menu: titulo, principal, jogar, configuracao de partida, LAN, lobby, treino, estatisticas, ajustes, controles, creditos
#include <algorithm>
#include <cmath>

#include "../app.h"
#include "../core/loc.h"
#include "../core/log.h"

static const int kTimes[] = {5, 10, 15, 20, 0};
static const char* kDiffKeys[] = {"diff.easy", "diff.normal", "diff.hard"};
static const char* kClassKeys[] = {"class.warrior", "class.archer", "class.mage", "class.engineer"};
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

void App::drawList(const std::vector<std::string>& items, int sel, int x, int y, int w, const std::vector<std::string>* values) {
    int rowH = 34;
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
        if (values && i < values->size() && !(*values)[i].empty())
            gfx.text(x + w - 8, ry + 2, "< " + (*values)[i] + " >", 2, s ? rgba(60, 30, 20) : rgba(250, 210, 120), Align::Right, !s);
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
            gfx.sprite(gfx.heroes, f * 24, (k * 4 + k) * 24, 24, 24, int(px) - 12, groundY - 24, dir < 0);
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

void App::joinRoom(const std::string& addr, uint16_t port) {
    leaveSession();
    auto c = std::make_unique<ClientSession>();
    std::string err;
    uint32_t token = (settings.lastHost == addr + ":" + std::to_string(port)) ? settings.lastToken : 0;
    if (!c->connect(&content, addr, port, playerName(), uint8_t(settings.cosmetic), token, err)) {
        toast(std::string(T("net.connect_failed")) + " (" + err + ")", 4);
        return;
    }
    session = std::move(c);
    localReady_ = false;
    localClass_ = settings.prefClass;
    go(Screen::Connecting);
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
            if (listNav(sel_, 7)) {
                switch (sel_) {
                    case 0: go(Screen::Play); break;
                    case 1: go(Screen::Lan); break;
                    case 2: go(Screen::Training); break;
                    case 3: go(Screen::Stats); break;
                    case 4: go(Screen::Settings); break;
                    case 5: go(Screen::Credits); break;
                    case 6: running_ = false; break;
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
                    setupForLan_ = false; setupMap_ = 0; setupClass_ = settings.prefClass; setupDiff_ = settings.prefDiff;
                    go(Screen::Setup);
                }
            }
            if (input.pressed(P_B)) { go(Screen::Main); audio.play("menu_back"); }
            break;
        case Screen::Setup: {
            int rows = setupForLan_ ? 7 : 6;   // [modo] mapa tempo dificuldade classe iniciar voltar
            int off = setupForLan_ ? 1 : 0;
            bool act = listNav(sel_, rows);
            int dx = input.repeat(P_RIGHT) ? 1 : input.repeat(P_LEFT) ? -1 : 0;
            if (dx) {
                audio.play("menu_move", 0.6f);
                int r = sel_ - off;
                if (setupForLan_ && sel_ == 0) {
                    int mi = 0;
                    for (int k = 0; k < 4; k++) if (kLanModes[k] == setupMode_) mi = k;
                    setupMode_ = kLanModes[(mi + dx + 4) % 4];
                    setupMap_ = 0;
                } else if (r == 0) { int n = std::max<int>(1, int(mapsFor(setupMode_).size())); setupMap_ = (setupMap_ + dx + n) % n; }
                else if (r == 1) setupTime_ = (setupTime_ + dx + 5) % 5;
                else if (r == 2) setupDiff_ = (setupDiff_ + dx + 3) % 3;
                else if (r == 3) setupClass_ = (setupClass_ + dx + 4) % 4;
            }
            if (act) {
                int r = sel_ - off;
                if (r == 4) {
                    settings.prefClass = setupClass_; settings.prefDiff = setupDiff_;
                    auto maps = mapsFor(setupMode_);
                    if (maps.empty()) { toast(T("lobby.err_mode_map")); break; }
                    std::string mp = maps[size_t(setupMap_) % maps.size()];
                    if (setupForLan_) createLanRoom();
                    else startLocalMatch(setupMode_, mp, Difficulty(setupDiff_), kTimes[setupTime_], setupClass_, false);
                } else if (r == 5) go(setupForLan_ ? Screen::Lan : Screen::Play);
            }
            if (input.pressed(P_B)) { go(setupForLan_ ? Screen::Lan : Screen::Play); audio.play("menu_back"); }
            break;
        }
        case Screen::Lan:
            if (listNav(sel_, 5)) {
                switch (sel_) {
                    case 0: setupForLan_ = true; setupMode_ = GameMode::CastleWar; setupMap_ = 0; setupClass_ = settings.prefClass; go(Screen::Setup); break;
                    case 1: go(Screen::Browse); break;
                    case 2: vk_.open(T("lan.ip_title"), settings.lastIp, 21, true); go(Screen::IpEntry); break;
                    case 3: vk_.open(T("menu.name"), settings.name, 15, false); go(Screen::NameEntry); break;
                    case 4: go(Screen::Main); break;
                }
            }
            if (input.pressed(P_B)) { go(Screen::Main); audio.play("menu_back"); }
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
            if (input.pressed(P_B)) { leaveSession(); go(Screen::Lan); audio.play("menu_back"); }
            break;
        case Screen::Lobby: {
            if (!session) { go(Screen::Main); break; }
            if (ClientSession* c = client()) { settings.lastToken = c->token(); }
            HostSession* h = host();
            LobbyState& L = session->lobby;
            int me = session->localSlot;
            if (h) {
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
                        h->configure(nm, nmaps.empty() ? L.mapId : nmaps[0], L.timeLimit, L.difficulty);
                    } else if (lobbySel_ == 1 && !maps.empty()) h->configure(L.mode, maps[size_t((mi + dx + int(maps.size())) % int(maps.size()))], L.timeLimit, L.difficulty);
                    else if (lobbySel_ == 2) h->configure(L.mode, L.mapId, kTimes[(ti + dx + 5) % 5], L.difficulty);
                    else if (lobbySel_ == 3) h->configure(L.mode, L.mapId, L.timeLimit, Difficulty((int(L.difficulty) + dx + 3) % 3));
                    else if (lobbySel_ >= 4 && lobbySel_ <= 7) {
                        int s = lobbySel_ - 4;
                        h->setSlotTeam(s, L.slots[s].team + dx);
                    }
                }
                if (lobbySel_ >= 4 && lobbySel_ <= 7) {
                    int s = lobbySel_ - 4;
                    if (input.pressed(P_X)) h->setSlotClass(s, L.slots[s].cls + 1);
                    if (input.pressed(P_Y) && s != me && L.slots[s].kind != SlotKind::Human && L.slots[s].kind != SlotKind::Closed)
                        h->setSlotKind(s, L.slots[s].kind == SlotKind::Bot ? SlotKind::Empty : SlotKind::Bot);
                }
                if ((input.pressed(P_A) && lobbySel_ == 8) || input.pressed(P_START)) {
                    std::string err, why;
                    if (!h->canStart(why)) { toast(T(why.c_str())); audio.play("error"); }
                    else if (!h->startMatch(uint32_t(SDL_GetTicks() * 2246822519u + 7u), err)) toast(T(err.c_str()));
                    else { h->matchStarted = false; enterGame(); }
                }
            } else {
                int dx = input.repeat(P_RIGHT) ? 1 : input.repeat(P_LEFT) ? -1 : 0;
                int maxTeam = L.mode == GameMode::FourKingdoms ? 3 : 1;
                if (dx && L.mode != GameMode::Coop) { localTeam_ = clampi(L.slots[me].team + dx, 0, maxTeam); session->setLobbyChoice(localTeam_, localClass_, localReady_); audio.play("menu_move", 0.6f); }
                if (input.pressed(P_X)) { localClass_ = (L.slots[me].cls + 1) % CL_COUNT; session->setLobbyChoice(L.slots[me].team, localClass_, localReady_); audio.play("menu_move", 0.6f); }
                if (input.pressed(P_A)) { localReady_ = !localReady_; session->setLobbyChoice(L.slots[me].team, L.slots[me].cls, localReady_); audio.play("menu_select"); }
            }
            if (input.pressed(P_B)) { leaveSession(); go(Screen::Lan); audio.play("menu_back"); }
            break;
        }
        case Screen::Training:
            if (listNav(sel_, 3)) {
                if (sel_ == 0) startLocalMatch(GameMode::Training, "vale", Difficulty::Easy, 0, CL_WARRIOR, true);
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
            int rows = 11;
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
            if (act && sel_ == 9) { remapIndex_ = -1; go(Screen::Controls); }
            if ((act && sel_ == 10) || input.pressed(P_B)) { saveAll(); go(Screen::Main); audio.play("menu_back"); }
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
            std::vector<std::string> it = {T("menu.play"), T("menu.lan"), T("menu.training"), T("menu.stats"), T("menu.settings"), T("menu.credits"), T("menu.quit")};
            drawList(it, sel_, UI_W / 2 - 150, 120, 300);
            gfx.text(UI_W / 2, 380, std::string(T("menu.player")) + ": " + playerName(), 1, rgba(220, 220, 240), Align::Center);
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
            gfx.text(UI_W / 2, 40, T(setupForLan_ ? "lan.create" : modeKey(setupMode_)), 3, rgba(250, 210, 90), Align::Center);
            auto maps = mapsFor(setupMode_);
            std::string mapName = maps.empty() ? "-" : T(content.find(maps[size_t(setupMap_) % maps.size()])->nameKey.c_str());
            std::vector<std::string> it, val;
            if (setupForLan_) { it.push_back(T("setup.mode")); val.push_back(T(modeKey(setupMode_))); }
            it.insert(it.end(), {T("setup.map"), T("setup.time"), T("setup.diff"), T("setup.class"), T(setupForLan_ ? "lan.create" : "setup.start"), T("menu.back")});
            val.insert(val.end(), {mapName, timeLabel(kTimes[setupTime_]), T(kDiffKeys[setupDiff_]), T(kClassKeys[setupClass_]), "", ""});
            drawList(it, sel_, UI_W / 2 - 230, 100, 460, &val);
            int cy = 100 + int(it.size()) * 34 + 20;
            gfx.icon(IC_CLASS0 + setupClass_, UI_W / 2 - 200, cy, 3);
            gfx.text(UI_W / 2 - 140, cy + 6, T((std::string("classdesc.") + std::to_string(setupClass_)).c_str()), 1, rgba(230, 230, 240));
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
            gfx.text(UI_W / 2, 18, L.roomName, 2, rgba(250, 210, 90), Align::Center);
            std::string ips;
            for (auto& ip : localIps_) ips += (ips.empty() ? "" : "  ") + ip;
            if (h) gfx.text(UI_W / 2, 40, std::string(T("lan.my_ip")) + ": " + (ips.empty() ? T("lan.no_network") : ips) + "  " + T("lan.port") + " " + std::to_string(h->port()), 1, rgba(220, 220, 240), Align::Center);
            const Map* mp = content.find(L.mapId);
            std::vector<std::pair<std::string, std::string>> rows = {
                {T("setup.mode"), T(modeKey(L.mode))}, {T("setup.map"), mp ? T(mp->nameKey.c_str()) : L.mapId},
                {T("setup.time"), timeLabel(L.timeLimit)}, {T("setup.diff"), T(kDiffKeys[int(L.difficulty)])}};
            gfx.panel(30, 58, UI_W - 60, 96);
            for (int i = 0; i < 4; i++) {
                int x = 44 + (i % 2) * 290, y = 70 + (i / 2) * 40;
                bool s = h && lobbySel_ == i;
                if (s) gfx.fill(x - 6, y - 6, 280, 34, rgba(250, 200, 90, 220));
                Color c = s ? rgba(30, 20, 30) : Color{};
                gfx.text(x, y, rows[size_t(i)].first, 1, c, Align::Left, !s);
                gfx.text(x, y + 12, (h ? "< " : "") + rows[size_t(i)].second + (h ? " >" : ""), 2, c, Align::Left, !s);
            }
            gfx.panel(30, 164, UI_W - 60, 200);
            for (int i = 0; i < MAX_HEROES; i++) {
                const LobbySlot& sl = L.slots[i];
                int y = 176 + i * 46;
                bool s = h ? lobbySel_ == 4 + i : i == session->localSlot;
                if (s) gfx.fill(40, y - 6, UI_W - 80, 42, rgba(250, 200, 90, h ? 220 : 90));
                Color c = (s && h) ? rgba(30, 20, 30) : Color{};
                if (sl.kind == SlotKind::Closed) { gfx.text(56, y + 6, T("lobby.closed"), 2, rgba(140, 140, 150)); continue; }
                if (sl.kind == SlotKind::Empty) { gfx.text(56, y + 6, T("lobby.empty"), 2, rgba(180, 180, 190)); continue; }
                gfx.fill(46, y - 2, 6, 34, teamColor(sl.team));
                gfx.icon(IC_CLASS0 + sl.cls, 58, y - 2, 2);
                gfx.text(96, y, sl.name + (i == session->localSlot ? std::string(" (") + T("lobby.you") + ")" : ""), 2, c, Align::Left, !(s && h));
                gfx.text(96, y + 18, std::string(T(kClassKeys[sl.cls])) + " - " + teamName(sl.team), 1, c, Align::Left, !(s && h));
                if (sl.kind == SlotKind::Bot) gfx.icon(IC_BOT, UI_W - 150, y, 2);
                else {
                    gfx.text(UI_W - 60, y + 4, sl.ready ? T("lobby.ready") : T("lobby.not_ready"), 1, sl.ready ? rgba(140, 255, 140) : rgba(255, 170, 120), Align::Right);
                    if (sl.ping) gfx.text(UI_W - 60, y + 18, std::to_string(sl.ping) + " ms", 1, c, Align::Right);
                    if (!sl.connected) gfx.text(UI_W - 160, y + 18, T("lobby.dropped"), 1, rgba(255, 140, 140), Align::Right);
                }
            }
            if (h) {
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
                                           T("set.fps"), T("set.shake"), T("set.cosmetic"), T("set.controls"), T("menu.back")};
            std::vector<std::string> val = {settings.lang == "pt_BR" ? "PortuguÃªs" : "English", std::to_string(settings.musicVol) + "%",
                                            std::to_string(settings.sfxVol) + "%", T(settings.lowQuality ? "set.low" : "set.normal"),
                                            onoff(settings.particles), onoff(settings.parallax), std::to_string(settings.fps), onoff(settings.shake),
                                            T(cosKeys[settings.cosmetic]), "", ""};
            drawList(it, sel_, UI_W / 2 - 240, 76, 480, &val);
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
            const char* lines[] = {"cred.1", "cred.2", "cred.3", "cred.4", "cred.5", "cred.6", "cred.7", "cred.8", "cred.9"};
            int y = 100;
            for (auto* l : lines) { gfx.text(UI_W / 2, y, T(l), 1, Color{}, Align::Center); y += 34; }
            hint(TK("hint.back"));
            break;
        }
        default: break;
    }
}
