// Telas de menu: abertura, principal, jogar, ajuste de partida, LAN, lobby, treino, estatisticas, ajustes, controles, creditos
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <sstream>

#include "../app.h"
#include "../core/loc.h"
#include "../core/log.h"
#include "../net/online.h"
#include "portwars/version.h"

static const int kTimes[] = {5, 10, 15, 20, 0};
static const char* kDiffKeys[] = {"diff.easy", "diff.normal", "diff.hard"};
static const char* kClassKeys[] = {"class.elyel", "class.yohann", "class.pedragon", "class.leonhart", "class.brunor", "class.vithur", "class.danyel", "class.carolyna"};
static const GameMode kLanModes[] = {GameMode::CastleWar, GameMode::Duel, GameMode::FourKingdoms, GameMode::Coop};

static const int kSetRows[4][6] = {{1, 2, 11, -1, -1, -1}, {3, 4, 5, 6, 7, 11}, {0, 8, 9, 11, -1, -1}, {10, 11, -1, -1, -1, -1}};
static const int kSetCount[4] = {3, 6, 4, 2};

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

static std::string fmt1(float v) {
    char b[16];
    std::snprintf(b, sizeof b, "%.1f", v);
    std::string s = b;
    if (s.size() >= 2 && s.compare(s.size() - 2, 2, ".0") == 0) s.erase(s.size() - 2);
    return s;
}

// resumo curto do que a habilidade faz, gerado dos campos reais da habilidade (data/classes/*.json)
static std::string describeAbility(const AbilityDef& a) {
    std::string s = T(abilityKindKey(a.kind));
    auto add = [&](const std::string& piece) { s += " · " + piece; };
    if (a.dmg > 0.f && a.kind != AbKind::Block && a.kind != AbKind::Barrier && a.kind != AbKind::Repair && a.kind != AbKind::Turret && a.kind != AbKind::SiegeBoost)
        add(fmt1(a.dmg) + "x " + T("ab.dmg"));
    if (a.cooldown > 0.f) add(fmt1(a.cooldown) + "s " + T("ab.cd"));
    if (a.startup > 0.04f) add(fmt1(a.startup) + "s " + T("ab.prep"));
    if (a.stun > 0.f) add(fmt1(a.stun) + "s " + T("ab.stun"));
    if (a.knock > 0.f) add(T("ab.knock"));
    if (a.combo > 1) add(std::to_string(a.combo) + " " + T("ab.combo"));
    if (a.kind == AbKind::Spin && a.radius > 0.f) add(fmt1(a.radius) + "px " + T("ab.area"));
    if (a.kind == AbKind::Rain || a.kind == AbKind::Explosion) { if (a.radius > 0.f) add(fmt1(a.radius) + "px " + T("ab.area")); }
    if (a.duration > 0.f) add(fmt1(a.duration) + "s " + T("ab.duration"));
    if (a.structMult > 1.01f) add(fmt1(a.structMult) + "x " + T("ab.struct"));
    if (a.pierce) add(T("ab.pierce"));
    return s;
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

float App::easeOut(float t) { t = std::max(0.f, std::min(1.f, t)); return 1.f - std::pow(1.f - t, 3.f); }
float App::easeIn(float t) { t = std::max(0.f, std::min(1.f, t)); return t * t * t; }
float App::easeOutBack(float t) {
    t = std::max(0.f, std::min(1.f, t));
    const float c = 1.70158f, u = t - 1.f;
    return 1.f + (c + 1.f) * u * u * u + c * u * u;
}

void App::uiPanel(int x, int y, int w, int h, Uint8 alpha, bool accent) {
    gfx.shadowRounded(x, y + 4, w, h, 6, 6, 78);
    gfx.fillRounded(x, y, w, h, 6, rgba(15, 11, 36, std::min<int>(210, alpha)));
    gfx.gradient(x + 2, y + 2, w - 4, 20, rgba(191, 244, 255, 24), rgba(191, 244, 255, 0));
    gfx.frameRounded(x, y, w, h, 6, 1, rgba(191, 244, 255, 55));
    gfx.fill(x + 6, y, std::min(74, w / 3), 2, rgba(accent ? 255 : 191, accent ? 179 : 244, accent ? 71 : 255, 215));
    gfx.fill(x, y + 6, 2, 16, rgba(191, 244, 255, 95));
    gfx.fill(x + w - 2, y + 6, 2, 16, rgba(255, 121, 168, 85));
}

void App::uiCard(int x, int y, int w, int h, Uint8 alpha, double angle) {
    if (gfx.glassCard) {
        gfx.sprite(gfx.glassCard, 0, 0, 280, 250, x, y, false, alpha, Color{}, angle, w, h);
        return;
    }
    gfx.fillRounded(x, y, w, h, 7, rgba(15, 11, 36, alpha));
    gfx.frameRounded(x, y, w, h, 7, 1, rgba(191, 244, 255, 90));
}

void App::uiBand(int x, int y, int w, int h, Color c) {
    gfx.glow(x + w / 2, y + h / 2, std::max(24, w / 3), c, 40);
    gfx.skewBar(x, y, w, h, -7, c);
    gfx.fill(x + 6, y, w - 12, 1, rgba(255, 244, 220, 205));
    gfx.fill(x, y + h - 1, w, 1, rgba(255, 106, 61, 160));
}

void App::uiListItem(int x, int y, int w, int h, const std::string& label, bool sel, int icon, bool compact) {
    if (sel) {
        uiBand(x - 8, y - 3, w + 12, h + 4);
        int bob = int(2.f * std::sin(time_ * 5.f));
        gfx.sprite(gfx.uiKitTex, (UK_MARKER % 8) * 48, (UK_MARKER / 8) * 48, 48, 48,
                   x - 12, y + h / 2 - 11 + bob, false, 255, Color{}, 0, 20, 20);
    }
    int tx = x + (sel ? 8 : 0);
    int size = compact ? 0 : 1;
    gfx.textUi(tx, y + (compact ? 2 : 3), label, size, sel ? rgba(255, 244, 230) : rgba(154, 147, 184, 225), Align::Left, !sel);
    if (icon >= 0) gfx.sprite(gfx.uiKitTex, (icon % 8) * 48, (icon / 8) * 48, 48, 48,
                              x + w - 30, y + (h - 24) / 2, false, sel ? 255 : 110, Color{}, 0, 24, 24);
}

void App::uiHeader(const std::string& kicker, const std::string& title) {
    gfx.textUi(44, 20, kicker, 0, rgba(95, 216, 255), Align::Left, false);
    gfx.textUi(42, 34, title, 1, rgba(255, 217, 119), Align::Left, false);
    gfx.fill(44, 63, 62, 2, rgba(255, 179, 71, 215));
    gfx.fill(110, 63, 164, 1, rgba(191, 244, 255, 95));
    int dot = 300 + int(5.f * (0.5f + 0.5f * std::sin(time_ * 1.6f)));
    gfx.fill(dot, 63, 4, 2, rgba(255, 121, 168, 180));
}

void App::uiFooter(const std::string& text) {
    gfx.gradient(0, UI_H - 34, UI_W, 34, rgba(10, 8, 24, 0), rgba(10, 8, 24, 175));
    gfx.fill(12, UI_H - 24, 14, 14, rgba(30, 24, 56, 235));
    gfx.frame(12, UI_H - 24, 14, 14, rgba(191, 244, 255, 150));
    gfx.textUi(19, UI_H - 23, "A", 0, rgba(255, 217, 119), Align::Center, false);
    gfx.textUi(34, UI_H - 23, text, 0, rgba(210, 206, 236), Align::Left, false);
}

void App::hint(const std::string& s) { uiFooter(s); }

static void wrapText(Gfx& g, const std::string& text, int x, int y, int maxW, int size, Color c, int maxLines = 3) {
    std::istringstream in(text);
    std::string word, line;
    int lines = 0;
    while (in >> word) {
        std::string test = line.empty() ? word : line + " " + word;
        if (!line.empty() && g.textUiWidth(test, size) > maxW) {
            g.textUi(x, y + lines * (size ? 20 : 13), line, size, c, Align::Left, false);
            if (++lines >= maxLines) return;
            line = word;
        } else line = test;
    }
    if (!line.empty() && lines < maxLines) g.textUi(x, y + lines * (size ? 20 : 13), line, size, c, Align::Left, false);
}

void App::drawList(const std::vector<std::string>& items, int sel, int x, int y, int w, const std::vector<std::string>* values, int rowH) {
    int ph = int(items.size()) * rowH;
    gfx.gradient(x - 18, y - 26, w + 36, ph + 52, rgba(10, 8, 24, 165), rgba(10, 8, 24, 100));
    gfx.fill(x - 18, y - 26, 2, ph + 52, rgba(95, 216, 255, 105));
    gfx.fill(x - 18, y - 26, 52, 2, rgba(255, 179, 71, 190));
    for (size_t i = 0; i < items.size(); i++) {
        int ry = y + int(i) * rowH;
        bool s = int(i) == sel;
        uiListItem(x, ry, w, rowH - 6, items[i], s, -1, rowH <= 30);
        if (values && i < values->size() && !(*values)[i].empty()) {
            std::string v = (*values)[i];
            int room = w - 40 - gfx.textUiWidth(items[i], 0);
            int size = gfx.textUiWidth(v, 0) <= room ? 0 : 0;
            (void)size;
            gfx.textUi(x + w - 10, ry + 2, v, 0, s ? rgba(255, 217, 119) : rgba(191, 244, 255, 190), Align::Right, !s);
        }
    }
}

// ---------------------------------------------------------------------------
// Fundo da abertura: camadas 640x480 geradas por tools/art/ui_art.py
// ---------------------------------------------------------------------------
void App::drawBackdrop(float dt) {
    (void)dt;
    if (!gfx.titleSky) {
        // fallback caso a arte nova nao esteja presente
        gfx.beginWorld();
        float cam = time_ * 18.f;
        static const float fac[4] = {0.f, 0.2f, 0.45f, 0.8f};
        for (int l = 0; l < 4; l++) {
            int ox = -int(std::fmod(cam * fac[l], float(VIEW_W)));
            for (int k = 0; k < 2; k++) gfx.sprite(gfx.bg[0][l], 0, 0, BG_W, BG_H, ox + k * VIEW_W, 0, false, 255, Color{}, 0, VIEW_W, VIEW_H);
        }
        gfx.endWorld(0, 0);
        return;
    }
    float p = screen_ == Screen::Title ? std::min(1.f, screenTime_ / 1.15f) : 1.f;
    float drift = settings.parallax ? std::sin(time_ * 0.22f) * 9.f : 0.f;
    auto layer = [&](SDL_Texture* t, float fac, float start, float dur, float slide, int extraX = 0) -> float {
        if (!t) return 0.f;
        float a = std::max(0.f, std::min(1.f, (p - start) / dur));
        if (a <= 0.f) return 0.f;
        float e = easeOut(a);
        int ox = -int(drift * fac) + extraX;
        int oy = int((1.f - e) * slide);
        for (int k = -1; k <= 1; k++)
            gfx.sprite(t, 0, 0, UI_W, UI_H, ox + k * UI_W, oy, false, Uint8(e * 255.f));
        return e;
    };
    auto fog = [&](int y, Uint8 alpha, float speed) {
        float off = std::fmod(time_ * speed + drift * 0.5f, 260.f);
        // nevoa: manchas largas e suaves (brilho esticado), deslizando devagar; nada de blocos
        if (!gfx.light) return;
        for (int band = 0; band < 4; band++) {
            int by = y + band * 12 - 20;
            int bx = int(std::fmod(off + float(band) * 173.f, 900.f)) - 300;
            gfx.sprite(gfx.light, 0, 0, 64, 64, bx, by, false, Uint8(alpha * 0.55f), rgba(150, 190, 255), 0, 360, 46);
        }
    };

    layer(gfx.titleSky, 0.08f, 0.f, 0.26f, 12.f);
    layer(gfx.titleMountains, 0.22f, 0.20f, 0.28f, 16.f);
    fog(268, 55, 6.f);
    float ce = layer(gfx.titleCastle, 0.42f, 0.40f, 0.28f, 20.f);
    if (gfx.titleWindows && ce > 0.f) {
        float pulse = 0.68f + 0.20f * std::sin(time_ * 0.85f) + 0.09f * std::sin(time_ * 2.3f);
        int ox = -int(drift * 0.42f);
        int oy = int((1.f - ce) * 20.f);
        for (int k = -1; k <= 1; k++)
            gfx.sprite(gfx.titleWindows, 0, 0, UI_W, UI_H, ox + k * UI_W, oy, false, Uint8(ce * pulse * 255.f));
    }
    fog(332, 68, 9.f);
    layer(gfx.titleForest, 0.70f, 0.56f, 0.28f, 24.f);
    fog(396, 82, 12.f);
    // nos menus os herois do primeiro plano ficam a direita, sob o cartao, longe da lista
    layer(gfx.titleForeground, 1.f, 0.72f, 0.28f, 28.f, screen_ == Screen::Title ? 0 : 330);

    float cyc = std::fmod(time_, 12.f);
    if (cyc < 1.1f) {
        int sx = 452 + int(cyc * 62.f), sy = 74 + int(cyc * 38.f);
        for (int i = 0; i < 18; i++)
            gfx.fill(sx - i, sy - int(i * 0.6f), 2, 1, rgba(191, 244, 255, Uint8(170 * (18 - i) / 18.f)));
        gfx.glow(sx, sy, 7, rgba(191, 244, 255), 80);
    }
    for (int i = 0; i < 34; i++) {
        float ph = float(i) * 0.618f;
        float x = 18.f + std::fmod(ph * 137.f + std::sin(time_ * 0.35f + ph) * 28.f + drift, float(UI_W - 36));
        float y = 420.f - std::fmod(time_ * (8.f + float(i % 5) * 3.f) + ph * 220.f, 410.f);
        int a = int(42.f + 72.f * (0.5f + 0.5f * std::sin(time_ * 2.f + ph * 5.f)));
        gfx.fill(int(x), int(y), i % 4 == 0 ? 2 : 1, i % 4 == 0 ? 2 : 1,
                 rgba(i % 3 == 0 ? 255 : 191, i % 3 == 0 ? 217 : 244, i % 3 == 0 ? 119 : 255, a));
    }
    if (screen_ != Screen::Title) {
        // faixa escura somente atras da coluna do menu: a cena continua visivel
        for (int x = 0; x < 336; x += 8) {
            int a = 208 - int(x * 0.42f);
            gfx.fill(x, 0, 8, UI_H, rgba(8, 6, 20, a));
        }
        gfx.gradient(0, 0, UI_W, 44, rgba(8, 6, 20, 95), rgba(8, 6, 20, 0));
        gfx.gradient(0, UI_H - 46, UI_W, 46, rgba(8, 6, 20, 0), rgba(8, 6, 20, 155));
    }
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
    beginLoading(mode, mapId);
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
    // mola da faixa de selecao e suavizacao do carrossel
    float f = (float(sel_) - uiSelPos_) * 110.f - uiSelVel_ * 16.f;
    uiSelVel_ += f * dt;
    uiSelPos_ += uiSelVel_ * dt;
    uiCardPos_ += (float(sel_) - uiCardPos_) * std::min(1.f, dt * 10.f);
    if (pauseAnim_ < 1.f) pauseAnim_ = std::min(1.f, pauseAnim_ + dt * 4.f);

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
        case Screen::Play: {
            int d = (input.repeat(P_RIGHT) ? 1 : input.repeat(P_LEFT) ? -1 : 0) +
                    (input.repeat(P_DOWN) ? 1 : input.repeat(P_UP) ? -1 : 0);
            if (d) { sel_ = (sel_ + d + 60) % 6; audio.play("menu_move", 0.7f); }
            if (input.pressed(P_A)) {
                audio.play("menu_select", 0.8f);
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
        }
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
                        else { h->matchStarted = false; beginLoading(L.mode, L.mapId); enterGame(); }
                    } else {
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
            if (input.pressed(P_L1)) { settingsTab_ = (settingsTab_ + 3) % 4; settingsRow_ = 0; uiSelVel_ = 0.f; audio.play("menu_move", 0.7f); }
            if (input.pressed(P_R1)) { settingsTab_ = (settingsTab_ + 1) % 4; settingsRow_ = 0; uiSelVel_ = 0.f; audio.play("menu_move", 0.7f); }
            int cnt = kSetCount[settingsTab_];
            if (input.repeat(P_UP)) { settingsRow_ = (settingsRow_ + cnt - 1) % cnt; audio.play("menu_move", 0.7f); }
            if (input.repeat(P_DOWN)) { settingsRow_ = (settingsRow_ + 1) % cnt; audio.play("menu_move", 0.7f); }
            sel_ = kSetRows[settingsTab_][settingsRow_];
            int dx = input.repeat(P_RIGHT) ? 1 : input.repeat(P_LEFT) ? -1 : 0;
            if (dx) {
                audio.play("menu_move", 0.6f);
                if (sel_ == 11) { settingsTab_ = (settingsTab_ + dx + 4) % 4; settingsRow_ = 0; uiSelVel_ = 0.f; }
                else {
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
            }
            if (input.pressed(P_A)) {
                if (sel_ == 9) { vk_.open(T("set.server_title"), settings.onlineServer, 128, true, true); go(Screen::ServerEntry); }
                else if (sel_ == 10) { remapIndex_ = -1; go(Screen::Controls); }
                else if (sel_ == 11) { saveAll(); go(Screen::Main); audio.play("menu_back"); }
                else audio.play("menu_select", 0.8f);
            }
            if (input.pressed(P_B)) { saveAll(); go(Screen::Main); audio.play("menu_back"); }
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

// ---------------------------------------------------------------------------
// Desenho das telas
// ---------------------------------------------------------------------------
static void mapThumb(Gfx& g, const Content& c, const std::string& id, int x, int y, int w, int h) {
    const Map* mp = c.find(id);
    if (!mp || mp->w <= 0 || mp->h <= 0) return;
    g.fill(x, y, w, h, rgba(12, 10, 28, 230));
    float sx = float(w) / float(mp->w), sy = float(h) / float(mp->h);
    for (int yy = 0; yy < mp->h; yy++) {
        for (int xx = 0; xx < mp->w; xx++) {
            uint8_t t = mp->tiles[size_t(xx + yy * mp->w)];
            if (!t) continue;
            int col = std::min(9, int(t) - 1);
            g.sprite(g.tiles, col * 16, 0, 16, 16, x + int(xx * sx), y + int(yy * sy), false, 210,
                     Color{}, 0, std::max(1, int(sx) + 1), std::max(1, int(sy) + 1));
        }
    }
    for (auto& cs : mp->castles)
        g.fill(x + int(cs.core.x / TILE * sx), y + int(cs.core.y / TILE * sy) - 3, 4, 4, teamColor(cs.team, 1));
    for (auto& fl : mp->flags)
        g.fill(x + int(fl.x / TILE * sx), y + int(fl.y / TILE * sy) - 2, 3, 3, rgba(255, 217, 119));
    g.frame(x, y, w, h, rgba(191, 244, 255, 90));
}

void App::drawTitleScene() {
    float t = std::min(1.f, screenTime_ / 1.25f);
    float drop = easeOutBack(std::max(0.f, std::min(1.f, (t - 0.42f) / 0.5f)));
    int cx = UI_W / 2;
    int ly = 58 + int((1.f - drop) * -90.f);
    if (gfx.logo) {
        gfx.glow(cx, ly + 74, 168, rgba(255, 121, 168), Uint8(38 + 18 * (0.5f + 0.5f * std::sin(time_ * 1.7f))));
        gfx.sprite(gfx.logo, 0, 0, 520, 190, cx - 260, ly, false, Uint8(easeOut(t) * 255));
    } else {
        gfx.textUi(cx, ly + 30, "PortWars", 1, rgba(255, 217, 119), Align::Center);
        gfx.textUi(cx, ly + 62, "CONQUEST", 0, rgba(255, 179, 71), Align::Center);
    }
    // brilho que respira sob a marca (sem linhas atravessando as letras)
    int aw = 116 + int(20 * (0.5f + 0.5f * std::sin(time_ * 1.6f)));
    gfx.gradient(cx - aw / 2, ly + 188, aw, 2, rgba(255, 179, 71, 0), rgba(255, 179, 71, 190));
    gfx.glow(cx, ly + 190, aw / 2, rgba(255, 179, 71), 42);
    // prompt pulsando, leve e flutuando sobre a cena
    if (screenTime_ > 0.95f) {
        std::string press = T("title.press");
        float pulse = 0.5f + 0.5f * std::sin(time_ * 3.f);
        int py = 320 + int(2.f * std::sin(time_ * 1.4f));
        int tw = gfx.textUiWidth(press, 0);
        uiBand(cx - tw / 2 - 22, py - 8, tw + 44, 26, rgba(255, 179, 71, Uint8(95 + 70 * pulse)));
        if (int(time_ * 2) % 2 == 0 || input.showKeyboard())
            gfx.textUi(cx, py, press, 0, rgba(255, 244, 230), Align::Center, false);
        gfx.textUi(cx, py + 22, "A  /  ENTER", 0, rgba(191, 244, 255, 190), Align::Center, false);
    }
    // selo de versao no canto
    std::string v = std::string("v") + PORTWARS_VERSION;
    int vw = gfx.textUiWidth(v, 0) + 16;
    int vx = UI_W - 10 - vw, vy = UI_H - 28;
    gfx.fillRounded(vx, vy, vw, 18, 5, rgba(12, 10, 24, 185));
    gfx.frameRounded(vx, vy, vw, 18, 5, 1, rgba(191, 244, 255, 80));
    gfx.textUi(vx + vw / 2, vy + 4, v, 0, rgba(200, 196, 226), Align::Center, false);
}

void App::drawLoading() {
    drawBackdrop(0.f);
    int cx = UI_W / 2;
    for (int i = 0; i < 24; i++) {
        float ph = float(i) * 1.77f;
        int x = int(std::fmod(ph * 91.f + time_ * 8.f, float(UI_W)));
        int y = int(std::fmod(ph * 53.f + time_ * 14.f, float(UI_H)));
        gfx.fill(x, y, 2, 2, rgba(191, 244, 255, 70));
    }
    uiCard(180, 84, 300, 320, 244, -2.5);
    gfx.textUi(cx, 102, T("ui.loading"), 1, rgba(255, 217, 119), Align::Center, false);
    gfx.fill(cx - 58, 132, 116, 2, rgba(255, 179, 71, 205));
    int frame = H2_RUN + (int(time_ * 9) % 6);
    if (gfx.heroes32)
        gfx.sprite(gfx.heroes32, (frame % 41) * 32, setupClass_ * 32, 32, 32, cx - 32, 152, false, 255, Color{}, 0, 64, 64);
    else
        gfx.icon(IC_HERO0 + setupClass_, cx - 24, 160, 3);
    for (int i = 0; i < 14; i++) {
        int x = cx - 120 + int(std::fmod(time_ * 90.f + float(i) * 24.f, 240.f));
        gfx.fill(x, 208 + (i % 3) * 5, 10, 2, rgba(95, 216, 255, 60 + (i % 4) * 25));
    }
    std::string mode = std::string(T("ui.loading.mode")) + ": " + loadingMode_;
    std::string map = std::string(T("ui.loading.map")) + ": " + loadingMap_;
    gfx.textUi(cx, 230, mode, 0, rgba(191, 244, 255), Align::Center, false);
    gfx.textUi(cx, 248, map, 0, rgba(255, 244, 230), Align::Center, false);
    wrapText(gfx, loadingTip_, cx - 116, 278, 232, 0, rgba(255, 217, 119), 3);
    float p = 1.f - std::max(0.f, loading_) / 0.65f;
    gfx.fillRounded(cx - 108, 360, 216, 8, 4, rgba(27, 22, 64, 235));
    gfx.fillRounded(cx - 108, 360, int(216 * p), 8, 4, rgba(255, 179, 71, 235));
    gfx.glow(cx - 108 + int(216 * p), 364, 13, rgba(255, 217, 119), 80);
}

void App::drawMenus() {
    switch (screen_) {
        case Screen::Title:
            drawTitleScene();
            break;
        case Screen::Main: {
            static const char* keys[] = {"main.desc.play", "main.desc.lan", "main.desc.online", "main.desc.training",
                                         "main.desc.stats", "main.desc.settings", "main.desc.credits", "main.desc.quit"};
            static const char* labels[] = {"menu.play", "menu.lan", "menu.online", "menu.training",
                                           "menu.stats", "menu.settings", "menu.credits", "menu.quit"};
            static const int icons[] = {UK_MODE_CASTLE, UK_MODE_DUEL, UK_MODE_FFA, UK_MODE_TRAINING,
                                        UK_SPARK, UK_SLIDER_KNOB, UK_CHECK, UK_LOCK};
            if (gfx.logo) gfx.sprite(gfx.logo, 0, 0, 520, 190, 48, 24, false, 244, Color{}, 0, 238, 87);
            else { gfx.textUi(60, 44, "PortWars", 1, rgba(255, 217, 119), Align::Left); gfx.textUi(60, 76, "CONQUEST", 0, rgba(95, 216, 255), Align::Left); }
            gfx.fill(58, 128, 46, 2, rgba(255, 179, 71, 215));   // o logotipo ja nomeia o jogo: so o friso
            for (int i = 0; i < 8; i++) {
                int y = 148 + i * 35;   // 8 itens cabem acima do rodape
                float dy = std::max(-1.f, std::min(1.f, float(i) - uiSelPos_));
                int shift = int(7.f * (1.f - std::abs(dy)));
                if (i == sel_) {
                    uiBand(40 + shift, y - 7, 292, 34);
                    int bob = int(2.f * std::sin(time_ * 5.f));
                    gfx.sprite(gfx.uiKitTex, (UK_MARKER % 8) * 48, (UK_MARKER / 8) * 48, 48, 48,
                               26, y - 5 + bob, false, 255, Color{}, 0, 22, 22);
                }
                gfx.textUi(58 + shift, y, T(labels[i]), 1,
                           i == sel_ ? rgba(255, 244, 230) : rgba(154, 147, 184, 215), Align::Left, i != sel_);
            }
            int k = std::max(0, std::min(7, sel_));
            uiCard(348, 112, 258, 296, 238, -3.0);
            int ic = icons[k];
            gfx.glow(390, 164, 46, k == 3 ? rgba(95, 216, 255) : rgba(255, 121, 168), 55);
            gfx.sprite(gfx.uiKitTex, (ic % 8) * 48, (ic / 8) * 48, 48, 48, 362, 126, false, 245, Color{}, 0, 76, 76);
            gfx.textUi(448, 146, T(labels[k]), 1, rgba(255, 217, 119), Align::Left, false);
            gfx.fill(366, 212, 208, 1, rgba(191, 244, 255, 75));
            wrapText(gfx, T(keys[k]), 366, 228, 214, 0, rgba(220, 216, 240), 5);
            gfx.fill(366, 356, 208, 1, rgba(255, 121, 168, 75));
            gfx.textUi(366, 370, std::string(T("menu.player")) + ": " + playerName(), 0, rgba(191, 244, 255), Align::Left, false);
            uiFooter(TK("hint.menu"));
            break;
        }
        case Screen::Play: {
            static const char* keys[] = {"play.quick", "mode.castle", "mode.duel", "mode.ffa", "mode.coop", "menu.back"};
            static const char* desc[] = {"desc.quick", "desc.castle", "desc.duel", "desc.ffa", "desc.coop", ""};
            static const int icons[] = {UK_SPARK, UK_MODE_CASTLE, UK_MODE_DUEL, UK_MODE_FFA, UK_MODE_COOP, UK_ARROW_L};
            uiHeader("PORTWARS · CONQUEST", T("ui.play.title"));
            for (int i = 0; i < 6; i++) {
                int y = 106 + i * 51;
                bool s = i == sel_;
                float dy = std::max(-1.f, std::min(1.f, float(i) - uiCardPos_));
                int shift = int(7.f * (1.f - std::abs(dy)));
                if (s) {
                    uiBand(36 + shift, y - 8, 290, 40);
                    int bob = int(2.f * std::sin(time_ * 5.f));
                    gfx.sprite(gfx.uiKitTex, (UK_MARKER % 8) * 48, (UK_MARKER / 8) * 48, 48, 48,
                               22, y - 4 + bob, false, 255, Color{}, 0, 20, 20);
                }
                gfx.textUi(56 + shift, y, T(keys[i]), 1, s ? rgba(255, 244, 230) : rgba(154, 147, 184, 225), Align::Left, !s);
            }
            int k = std::max(0, std::min(5, sel_));
            uiCard(354, 92, 256, 314, 238, -3.f);
            gfx.glow(414, 158, 54, k == 4 ? rgba(95, 216, 255) : rgba(255, 121, 168), 58);
            int ic = icons[k];
            gfx.sprite(gfx.uiKitTex, (ic % 8) * 48, (ic / 8) * 48, 48, 48, 376, 108, false, 245, Color{}, 0, 80, 80);
            gfx.textUi(466, 132, T(keys[k]), 1, rgba(255, 217, 119), Align::Left, false);
            gfx.fill(376, 192, 208, 1, rgba(191, 244, 255, 85));
            if (desc[k][0]) wrapText(gfx, T(desc[k]), 376, 210, 208, 0, rgba(220, 216, 240), 5);
            gfx.fill(376, 350, 208, 1, rgba(255, 121, 168, 85));
            gfx.textUi(376, 364, std::string(T("menu.player")) + ": " + playerName(), 0, rgba(191, 244, 255), Align::Left, false);
            for (int i = 0; i < 6; i++) gfx.fill(258 + i * 12, 416, i == sel_ ? 10 : 6, 3, i == sel_ ? rgba(255, 179, 71) : rgba(154, 147, 184, 130));
            uiFooter(TK("hint.menu"));
            break;
        }
        case Screen::Setup: {
            uiHeader(setupForOnline_ ? T("online.create") : setupForLan_ ? T("lan.create") : T("mode.castle"), T(modeKey(setupMode_)));
            auto maps = mapsFor(setupMode_);
            std::string mapName = maps.empty() ? "-" : T(content.find(maps[size_t(setupMap_) % maps.size()])->nameKey.c_str());
            std::vector<std::string> it, val;
            if (setupForLan_ || setupForOnline_) { it.push_back(T("setup.mode")); val.push_back(T(modeKey(setupMode_))); }
            it.insert(it.end(), {T("setup.map"), T("setup.time"), T("setup.diff"), T("setup.class"),
                                 T(setupForOnline_ ? "online.create" : setupForLan_ ? "lan.create" : "setup.start"), T("menu.back")});
            val.insert(val.end(), {mapName, timeLabel(kTimes[setupTime_]), T(kDiffKeys[setupDiff_]), T(kClassKeys[setupClass_]), "", ""});
            drawList(it, sel_, 40, 102, 292, &val, 40);
            uiCard(346, 86, 262, 334, 238, -3.f);
            if (!maps.empty()) mapThumb(gfx, content, maps[size_t(setupMap_) % maps.size()], 362, 102, 230, 86);
            Color accent = heroColor(setupClass_, 1);
            if (gfx.portraits[setupClass_]) gfx.sprite(gfx.portraits[setupClass_], 0, 0, 96, 96, 362, 200, false, 255, Color{}, 0, 68, 68);
            else gfx.icon(IC_HERO0 + setupClass_, 362, 200, 4);
            int frame = HF_IDLE0 + (int(time_ * 3) % 2);
            gfx.sprite(gfx.heroes, frame * 24, setupClass_ * 24, 24, 24, 452, 204, false, 255, accent, 0, 60, 60);
            gfx.textUi(362, 272, T((std::string("hero.title.") + std::to_string(setupClass_)).c_str()), 0, accent, Align::Left, false);
            gfx.textUi(362, 288, T(heroKey(setupClass_)), 1, rgba(255, 244, 230), Align::Left, false);
            wrapText(gfx, T((std::string("hero.story.") + std::to_string(setupClass_)).c_str()), 362, 310, 226, 0, rgba(200, 196, 226), 2);
            static const char* powerButtons[AB_COUNT] = {"B", "X", "Y", "R1", "R2"};
            for (int a = 0; a < AB_COUNT; a++) {
                int x = 362 + (a % 3) * 76, y = 346 + (a / 3) * 30;
                gfx.icon(IC_AB0 + setupClass_ * 5 + a, x, y, 1);
                gfx.textUi(x + 18, y + 1, powerButtons[a], 0, rgba(191, 244, 255), Align::Left, false);
                gfx.textUi(x + 36, y + 1, T((std::string("hero.skill.") + std::to_string(setupClass_) + "." + std::to_string(a)).c_str()),
                           0, rgba(255, 217, 119), Align::Left, false);
            }
            uiFooter(TK("hint.setup"));
            break;
        }
        case Screen::Lan: {
            uiHeader("PORTWARS · CONQUEST", T("menu.lan"));
            std::vector<std::string> it = {T("lan.create"), T("lan.browse"), T("lan.ip"), T("menu.name"), T("menu.back")};
            drawList(it, sel_, 46, 112, 350, nullptr, 44);
            uiCard(414, 104, 196, 272, 236, 3.5);
            gfx.glow(512, 158, 44, rgba(95, 216, 255), 52);
            gfx.uiKit(UK_MODE_COOP, 484, 120, 224);
            gfx.fill(432, 206, 156, 1, rgba(191, 244, 255, 80));
            wrapText(gfx, T("lan.tip1"), 432, 222, 156, 0, rgba(220, 216, 240), 3);
            wrapText(gfx, T("lan.tip2"), 432, 270, 156, 0, rgba(220, 216, 240), 3);
            std::string ips;
            for (auto& ip : localIps_) ips += (ips.empty() ? "" : "  ") + ip;
            int iw = gfx.textUiWidth(std::string(T("lan.my_ip")) + ": " + (ips.empty() ? T("lan.no_network") : ips), 0) + 28;
            uiBand(UI_W / 2 - iw / 2, 392, iw, 24, rgba(255, 179, 71, 150));
            gfx.textUi(UI_W / 2, 397, std::string(T("lan.my_ip")) + ": " + (ips.empty() ? T("lan.no_network") : ips), 0, rgba(15, 11, 36), Align::Center, false);
            uiFooter(TK("hint.menu"));
            break;
        }
        case Screen::Online: {
            uiHeader("PORTWARS · CONQUEST", T("menu.online"));
            std::string h; uint16_t p = PW_MASTER_PORT;
            bool configured = onlineTarget(h, p);
            std::string server = configured ? onlineServerAddr() : T("online.not_set");
            std::string serverLabel = std::string(T("online.server")) + ": " + server.substr(0, 70);
            int sw = gfx.textUiWidth(serverLabel, 0) + 30;
            uiBand(UI_W / 2 - sw / 2, 66, sw, 26, rgba(255, 179, 71, 155));
            gfx.textUi(UI_W / 2, 72, serverLabel, 0, rgba(15, 11, 36), Align::Center, false);
            const char* cols[] = {"online.col_name", "online.col_owner", "online.col_mode", "online.col_map", "online.col_players", "online.col_match", "online.col_ping"};
            int cx[] = {36, 170, 286, 370, 462, 522, 620};
            for (int c = 0; c < 7; c++) gfx.textUi(cx[c], 110, T(cols[c]), 0, rgba(95, 216, 255), c == 6 ? Align::Right : Align::Left, false);
            gfx.gradient(28, 130, UI_W - 56, 2, rgba(255, 179, 71, 180), rgba(255, 179, 71, 20));
            auto fit = [](const std::string& s, size_t n) { return s.size() > n ? s.substr(0, n - 1) + "." : s; };
            if (!configured) gfx.textUi(UI_W / 2, 230, T("online.no_server"), 1, rgba(255, 190, 130), Align::Center, false);
            else if (onlineOffline_) gfx.textUi(UI_W / 2, 230, T("online.offline"), 1, rgba(255, 140, 140), Align::Center, false);
            else if (disc_.rooms.empty()) gfx.textUi(UI_W / 2, 230, T("online.empty"), 1, Color{}, Align::Center, false);
            for (size_t i = 0; configured && !onlineOffline_ && i < disc_.rooms.size() && i < 8; i++) {
                const RoomInfo& r = disc_.rooms[i];
                int y = 140 + int(i) * 32;
                bool s = int(i) == sel_;
                if (s) uiBand(28, y - 5, UI_W - 56, 28);
                Color c = s ? rgba(15, 11, 36) : rgba(220, 216, 240);
                const Map* mp = content.find(r.mapId);
                gfx.textUi(cx[0], y, fit(r.roomName, 22), 0, c, Align::Left, !s);
                gfx.textUi(cx[1], y, fit(r.hostName, 20), 0, c, Align::Left, !s);
                gfx.textUi(cx[2], y, fit(T(modeKey(GameMode(r.mode))), 16), 0, c, Align::Left, !s);
                gfx.textUi(cx[3], y, fit(mp ? T(mp->nameKey.c_str()) : r.mapId, 14), 0, c, Align::Left, !s);
                gfx.textUi(cx[4], y, std::to_string(r.players) + "/" + std::to_string(r.maxPlayers), 0, c, Align::Left, !s);
                gfx.textUi(cx[5], y, T(r.inMatch ? "online.yes" : "online.no"), 0, c, Align::Left, !s);
                gfx.textUi(cx[6], y, std::to_string(r.pingMs) + " ms", 0, c, Align::Right, !s);
            }
            uiFooter(TK("hint.online"));
            break;
        }
        case Screen::OnlineName:
        case Screen::ServerEntry:
        case Screen::IpEntry:
        case Screen::NameEntry:
            vk_.draw(gfx);
            uiFooter(T(screen_ == Screen::OnlineName ? "hint.online_name" : screen_ == Screen::ServerEntry ? "hint.server" : "hint.cancel"));
            break;
        case Screen::Browse: {
            uiHeader("PORTWARS · CONQUEST", T("lan.browse"));
            gfx.gradient(34, 90, UI_W - 68, 324, rgba(10, 8, 24, 155), rgba(10, 8, 24, 55));
            gfx.fill(34, 90, 3, 324, rgba(95, 216, 255, 120));
            gfx.fill(34, 90, 62, 2, rgba(255, 179, 71, 200));
            if (disc_.rooms.empty()) {
                std::string dots(size_t(int(time_ * 2) % 4), '.');
                gfx.textUi(UI_W / 2, 200, std::string(T("lan.searching")) + dots, 1, Color{}, Align::Center, false);
                gfx.textUi(UI_W / 2, 236, T("lan.tip2"), 0, rgba(220, 216, 240), Align::Center, false);
            }
            for (size_t i = 0; i < disc_.rooms.size() && i < 7; i++) {
                const RoomInfo& r = disc_.rooms[i];
                int y = 110 + int(i) * 40;
                bool s = int(i) == sel_;
                if (s) uiBand(50, y - 6, UI_W - 100, 36);
                Color c = s ? rgba(15, 11, 36) : rgba(220, 216, 240);
                gfx.textUi(62, y, r.roomName, 0, c, Align::Left, !s);
                std::string info = std::string(T(modeKey(GameMode(r.mode)))) + " - " + std::to_string(r.players) + "/" + std::to_string(r.maxPlayers) +
                                   " - " + std::to_string(r.pingMs) + " ms" + (r.inMatch ? std::string(" - ") + T("lan.in_match") : "");
                gfx.textUi(62, y + 16, r.address + "  " + info, 0, c, Align::Left, !s);
            }
            uiFooter(TK("hint.browse"));
            break;
        }
        case Screen::Connecting: {
            std::string dots(size_t(int(time_ * 3) % 4), '.');
            uiCard(204, 164, 232, 132, 244, -3.f);
            ClientSession* c = client();
            gfx.textUi(UI_W / 2, 184, T("lan.connecting"), 1, rgba(255, 217, 119), Align::Center, false);
            gfx.fill(264, 212, 112, 2, rgba(255, 179, 71, 190));
            gfx.textUi(UI_W / 2, 226, std::string(T("lan.connecting")) + dots, 0, Color{}, Align::Center, false);
            if (c) gfx.textUi(UI_W / 2, 252, c->hostAddr + ":" + std::to_string(c->hostPort), 0, rgba(191, 244, 255), Align::Center, false);
            uiFooter(TK("hint.cancel"));
            break;
        }
        case Screen::Lobby: {
            if (!session) break;
            const LobbyState& L = session->lobby;
            HostSession* h = host();
            bool owner = session->isOwner();
            gfx.textUi(UI_W / 2, 18, T("menu.lan"), 1, rgba(255, 217, 119), Align::Center, false);
            gfx.textUi(UI_W / 2, 42, L.roomName, 0, rgba(191, 244, 255), Align::Center, false);
            gfx.gradient(30, 62, UI_W - 60, 100, rgba(10, 8, 24, 170), rgba(10, 8, 24, 65));
            gfx.fill(30, 62, 3, 100, rgba(95, 216, 255, 110));
            const char* rowKeys[] = {"setup.mode", "setup.map", "setup.time", "setup.diff"};
            const Map* mp = content.find(L.mapId);
            std::string vals[4] = {T(modeKey(L.mode)), mp ? T(mp->nameKey.c_str()) : L.mapId, timeLabel(L.timeLimit), T(kDiffKeys[int(L.difficulty)])};
            for (int i = 0; i < 4; i++) {
                int x = 48 + (i % 2) * 290, y = 76 + (i / 2) * 42;
                bool s = owner && lobbySel_ == i;
                if (s) uiBand(x - 6, y - 6, 280, 36);
                Color c = s ? rgba(15, 11, 36) : rgba(220, 216, 240);
                gfx.textUi(x, y, T(rowKeys[i]), 0, c, Align::Left, !s);
                gfx.textUi(x, y + 14, (owner ? "< " : "") + vals[i] + (owner ? " >" : ""), 0, s ? rgba(255, 217, 119) : rgba(255, 244, 230), Align::Left, !s);
            }
            gfx.gradient(30, 172, UI_W - 60, 198, rgba(10, 8, 24, 150), rgba(10, 8, 24, 55));
            gfx.fill(30, 172, 3, 198, rgba(255, 121, 168, 110));
            for (int i = 0; i < MAX_HEROES; i++) {
                const LobbySlot& sl = L.slots[i];
                int y = 184 + i * 42;
                bool s = owner ? lobbySel_ == 4 + i : i == session->localSlot;
                if (s) uiBand(40, y - 5, UI_W - 80, 38, owner ? rgba(255, 179, 71, 210) : rgba(95, 216, 255, 100));
                Color c = (s && owner) ? rgba(15, 11, 36) : rgba(220, 216, 240);
                if (sl.kind == SlotKind::Closed) { gfx.textUi(56, y + 6, T("lobby.closed"), 0, rgba(154, 147, 184)); continue; }
                if (sl.kind == SlotKind::Empty) { gfx.textUi(56, y + 6, T("lobby.empty"), 0, rgba(154, 147, 184)); continue; }
                gfx.fill(46, y - 2, 5, 32, teamColor(sl.team));
                gfx.icon(IC_HERO0 + sl.cls, 58, y - 2, 1, 255, heroColor(sl.cls, 1));
                gfx.textUi(80, y, sl.name + (i == session->localSlot ? std::string(" (") + T("lobby.you") + ")" : ""), 0, c, Align::Left, !(s && owner));
                gfx.textUi(80, y + 15, std::string(T(kClassKeys[sl.cls])) + " - " + teamName(sl.team), 0, c, Align::Left, !(s && owner));
                if (sl.kind == SlotKind::Bot) gfx.icon(IC_BOT, UI_W - 140, y, 1);
                else {
                    gfx.textUi(UI_W - 52, y + 2, sl.ready ? T("lobby.ready") : T("lobby.not_ready"), 0,
                               sl.ready ? rgba(140, 255, 140) : rgba(255, 170, 120), Align::Right, false);
                    if (sl.ping) gfx.textUi(UI_W - 52, y + 16, std::to_string(sl.ping) + " ms", 0, c, Align::Right, false);
                    if (!sl.connected) gfx.textUi(UI_W - 150, y + 16, T("lobby.dropped"), 0, rgba(255, 140, 140), Align::Right, false);
                }
            }
            if (owner) {
                bool s = lobbySel_ == 8;
                uiBand(UI_W / 2 - 110, 378, 220, 30, s ? rgba(255, 179, 71, 240) : rgba(74, 47, 132, 220));
                gfx.textUi(UI_W / 2, 383, T("lobby.start"), 0, s ? rgba(15, 11, 36) : rgba(255, 244, 230), Align::Center, !s);
                uiFooter(TK("hint.lobby_host"));
            } else {
                gfx.textUi(UI_W / 2, 384, T(L.inMatch ? "lobby.wait_match" : "lobby.wait_host"), 0, rgba(255, 217, 119), Align::Center, false);
                uiFooter(TK("hint.lobby_client"));
            }
            (void)h;
            break;
        }
        case Screen::Training: {
            uiHeader("PORTWARS · CONQUEST", T("menu.training"));
            std::vector<std::string> it = {T("training.tutorial"), T("training.free"), T("menu.back")};
            drawList(it, sel_, 50, 124, 360, nullptr, 46);
            uiCard(430, 112, 182, 220, 236, 3.f);
            gfx.glow(520, 166, 46, rgba(95, 216, 255), 55);
            gfx.sprite(gfx.uiKitTex, (UK_MODE_TRAINING % 8) * 48, (UK_MODE_TRAINING / 8) * 48, 48, 48, 484, 124, false, 245, Color{}, 0, 76, 76);
            gfx.fill(446, 208, 148, 1, rgba(191, 244, 255, 80));
            wrapText(gfx, T(sel_ == 0 ? "desc.tutorial" : sel_ == 1 ? "desc.free" : ""), 446, 224, 148, 0, rgba(220, 216, 240), 5);
            uiFooter(TK("hint.menu"));
            break;
        }
        case Screen::Stats: {
            uiHeader("PORTWARS · CONQUEST", T("menu.stats"));
            gfx.gradient(26, 78, 306, 348, rgba(10, 8, 24, 170), rgba(10, 8, 24, 60));
            gfx.fill(26, 78, 3, 348, rgba(95, 216, 255, 115));
            gfx.fill(26, 78, 58, 2, rgba(255, 179, 71, 205));
            std::pair<const char*, int> rows[] = {{"stats.matches", stats.matches}, {"stats.wins", stats.wins}, {"stats.losses", stats.losses},
                                                  {"stats.kills", stats.kills}, {"stats.deaths", stats.deaths}, {"stats.assists", stats.assists},
                                                  {"stats.captures", stats.captures}, {"stats.builds", stats.builds}, {"stats.destroys", stats.destroys}};
            int y = 96;
            for (auto& r : rows) {
                gfx.textUi(48, y, T(r.first), 0, rgba(220, 216, 240), Align::Left, false);
                gfx.textUi(312, y, std::to_string(r.second), 0, rgba(255, 217, 119), Align::Right, false);
                y += 30;
            }
            gfx.textUi(48, y + 4, std::string(T("stats.time")) + ": " + std::to_string(int(stats.playSeconds / 60)) + " min", 0, rgba(191, 244, 255), Align::Left, false);
            uiCard(350, 78, 258, 346, 238, -3.f);
            gfx.textUi(366, 94, T("stats.achievements"), 1, rgba(255, 217, 119), Align::Left, false);
            gfx.fill(366, 116, 226, 1, rgba(191, 244, 255, 80));
            for (int a = 0; a < ACH_COUNT; a++) {
                int ay = 132 + a * 30;
                bool has = stats.has(a);
                gfx.icon(has ? IC_STAR : IC_LOCK, 366, ay - 4, 1, has ? 255 : 140);
                gfx.textUi(388, ay, T(achievementKey(a)), 0, has ? rgba(255, 244, 230) : rgba(154, 147, 184), Align::Left, false);
            }
            static const int cic[4] = {IC_SHIELD, IC_CROWN, IC_CAPE, IC_PLUME};
            gfx.textUi(366, 398, std::string(T("set.cosmetic")) + ":", 0, rgba(191, 244, 255), Align::Left, false);
            gfx.icon(cic[settings.cosmetic], 500, 392, 1);
            uiFooter(TK("hint.stats"));
            break;
        }
        case Screen::Settings: {
            static const char* tabKeys[] = {"ui.tab.audio", "ui.tab.video", "ui.tab.game", "ui.tab.controls"};
            static const int tabIcons[] = {UK_KEY_A, UK_SLIDER_KNOB, UK_MODE_CASTLE, UK_KEY_L};
            uiHeader("PORTWARS · CONQUEST", T("menu.settings"));
            for (int i = 0; i < 4; i++) {
                int x = 36 + i * 146;
                bool s = i == settingsTab_;
                if (s) uiBand(x, 72, 138, 30, rgba(255, 179, 71, 225));
                else gfx.textUi(x + 69, 79, T(tabKeys[i]), 0, rgba(154, 147, 184, 220), Align::Center, false);
                if (s) gfx.textUi(x + 69, 79, T(tabKeys[i]), 0, rgba(15, 11, 36), Align::Center, false);
                (void)tabIcons;
            }
            gfx.gradient(32, 116, 332, 326, rgba(10, 8, 24, 165), rgba(10, 8, 24, 60));
            gfx.fill(32, 116, 3, 326, rgba(95, 216, 255, 115));
            gfx.fill(32, 116, 58, 2, rgba(255, 179, 71, 205));
            uiCard(382, 116, 220, 326, 238, 3.f);
            int cnt = kSetCount[settingsTab_];
            auto onoff = [](bool b) { return std::string(T(b ? "set.on" : "set.off")); };
            static const char* cosKeys[4] = {"cos.none", "cos.crown", "cos.cape", "cos.plume"};
            for (int r = 0; r < cnt; r++) {
                int row = kSetRows[settingsTab_][r];
                int y = 132 + r * 42;
                bool s = r == settingsRow_;
                std::string label = T(row == 0 ? "set.lang" : row == 1 ? "set.music" : row == 2 ? "set.sfx" : row == 3 ? "set.quality" :
                                      row == 4 ? "set.particles" : row == 5 ? "set.parallax" : row == 6 ? "set.fps" : row == 7 ? "set.shake" :
                                      row == 8 ? "set.cosmetic" : row == 9 ? "set.online_server" : row == 10 ? "set.controls" : "menu.back");
                std::string value;
                switch (row) {
                    case 0: value = settings.lang == "pt_BR" ? T("set.portuguese") : "English"; break;
                    case 1: value = std::to_string(settings.musicVol) + "%"; break;
                    case 2: value = std::to_string(settings.sfxVol) + "%"; break;
                    case 3: value = T(settings.lowQuality ? "set.low" : "set.normal"); break;
                    case 4: value = onoff(settings.particles); break;
                    case 5: value = onoff(settings.parallax); break;
                    case 6: value = std::to_string(settings.fps); break;
                    case 7: value = onoff(settings.shake); break;
                    case 8: value = T(cosKeys[settings.cosmetic]); break;
                    case 9: value = onlineServerAddr().empty() ? T("online.not_set") : onlineServerAddr().substr(0, 24); break;
                    default: break;
                }
                uiListItem(50, y, 296, 32, label, s, -1, false);
                if (!value.empty()) {
                    if (row == 1 || row == 2) {
                        int vx = 160, vw = 180, v = std::atoi(value.c_str());
                        gfx.fillRounded(vx, y + 14, vw, 7, 3, rgba(27, 22, 64, 255));
                        gfx.fillRounded(vx, y + 14, vw * v / 100, 7, 3, rgba(255, 179, 71, 235));
                        gfx.fill(vx + vw * v / 100 - 2, y + 12, 4, 11, rgba(255, 244, 230));
                        gfx.textUi(352, y + 2, value, 0, rgba(191, 244, 255), Align::Right, false);
                    } else if (row == 4 || row == 5 || row == 7) {
                        int ti = (row == 4 ? UK_TOGGLE_ON : row == 5 ? UK_TOGGLE_ON : UK_TOGGLE_ON) + (value == T("set.off") ? -1 : 0);
                        gfx.sprite(gfx.uiKitTex, (ti % 8) * 48, (ti / 8) * 48, 48, 48, 282, y - 4, false, 255, Color{}, 0, 40, 32);
                        gfx.textUi(352, y + 2, value, 0, rgba(191, 244, 255), Align::Right, false);
                    } else if (row == 6) {
                        gfx.textUi(282, y + 2, value, 0, rgba(191, 244, 255), Align::Center, false);
                        gfx.sprite(gfx.uiKitTex, (UK_ARROW_L % 8) * 48, 0, 48, 48, 310, y - 6, false, 200, Color{}, 0, 22, 22);
                        gfx.sprite(gfx.uiKitTex, (UK_ARROW_R % 8) * 48, 0, 48, 48, 334, y - 6, false, 200, Color{}, 0, 22, 22);
                    } else {
                        gfx.textUi(352, y + 2, value, 0, rgba(191, 244, 255), Align::Right, false);
                    }
                }
                if (s) {
                    gfx.fill(50, y + 30, 296, 1, rgba(255, 179, 71, 120));
                    gfx.sprite(gfx.uiKitTex, (UK_ARROW_L % 8) * 48, 0, 48, 48, 44, y + 4, false, 180, Color{}, 0, 16, 16);
                }
            }
            int ic = tabIcons[settingsTab_];
            gfx.sprite(gfx.uiKitTex, (ic % 8) * 48, (ic / 8) * 48, 48, 48, 466, 138, false, 230, Color{}, 0, 72, 72);
            wrapText(gfx, T(settingsTab_ == 0 ? "main.desc.settings" : settingsTab_ == 1 ? "desc.quick" :
                            settingsTab_ == 2 ? "main.desc.game" : "ctl.keyboard"), 398, 236, 188, 0, rgba(220, 216, 240), 4);
            gfx.textUi(398, 376, "L1 / R1", 0, rgba(255, 217, 119), Align::Left, false);
            uiFooter("L1/R1: abas · Setas: ajustar · B: salvar");
            break;
        }
        case Screen::Controls: {
            static const char* acts[GA_COUNT] = {"act.jump", "act.attack", "act.skill1", "act.skill2", "act.special", "act.defend",
                                                 "act.interact", "act.menu", "act.pause", "act.map"};
            uiHeader(T("set.controls"), T("set.controls"));
            gfx.gradient(32, 76, UI_W - 64, 356, rgba(10, 8, 24, 165), rgba(10, 8, 24, 60));
            gfx.fill(32, 76, 3, 356, rgba(95, 216, 255, 115));
            gfx.fill(32, 76, 58, 2, rgba(255, 179, 71, 205));
            for (int i = 0; i < GA_COUNT + 2; i++) {
                int y = 92 + i * 30;
                bool s = i == sel_;
                std::string label = i < GA_COUNT ? T(acts[i]) : T(i == GA_COUNT ? "ctl.reset" : "menu.back");
                std::string value = i < GA_COUNT ? (remapIndex_ == i ? std::string(T("ctl.press")) : buttonName(settings.buttons[i])) : "";
                uiListItem(54, y, 520, 26, label, s, -1, true);
                if (!value.empty()) gfx.textUi(556, y + 2, value, 0, s ? rgba(255, 217, 119) : rgba(191, 244, 255), Align::Right, !s);
            }
            uiFooter(TK("hint.controls"));
            break;
        }
        case Screen::Credits: {
            uiHeader("PORTWARS · CONQUEST", T("menu.credits"));
            gfx.gradient(150, 78, 340, 348, rgba(10, 8, 24, 175), rgba(10, 8, 24, 70));
            gfx.fill(318, 78, 4, 348, rgba(255, 121, 168, 105));
            gfx.fill(150, 78, 54, 2, rgba(255, 179, 71, 205));
            const char* lines[] = {"cred.1", "cred.2", "cred.3", "cred.4", "cred.5", "cred.6", "cred.7",
                                   "cred.lord.0", "cred.lord.1", "cred.lord.2", "cred.lord.3", "cred.lord.4", "cred.lord.5", "cred.lord.6", "cred.lord.7",
                                   "cred.8", "cred.9"};
            int y = 98;
            for (auto* l : lines) { gfx.textUi(UI_W / 2, y, T(l), 0, rgba(220, 216, 240), Align::Center, false); y += 19; }
            uiFooter(TK("hint.back"));
            break;
        }
        default: break;
    }
}
