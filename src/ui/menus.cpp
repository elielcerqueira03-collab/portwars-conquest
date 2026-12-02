// Telas de menu: abertura, principal, jogar, ajuste de partida, LAN, lobby, treino, estatisticas, ajustes, controles, creditos
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <sstream>

#include "../app.h"
#include "../core/loc.h"
#include "../core/log.h"
#include <algorithm>
#include <thread>

#include "../core/crash.h"
#include "../core/json.h"
#include "../core/paths.h"
#include "../net/online.h"
#include "portwars/version.h"

static const int kTimes[] = {5, 10, 15, 20, 0};
static const char* kDiffKeys[] = {"diff.easy", "diff.normal", "diff.hard"};
static const char* kClassKeys[] = {"class.elyel", "class.yohann", "class.pedragon", "class.leonhart", "class.brunor", "class.vithur", "class.danyel", "class.carolyna"};

// linhas de cada aba (ids): 0 idioma 1 musica 2 efeitos 3 qualidade 4 particulas 5 parallax 6 fps 7 tremor 8 visual
// 9 servidor 10 controles 11 voltar 12 escala 13 tela cheia 14 dicas 15 vibracao 16 texto maior 17 reduzir claroes 18 restaurar 19 WASD + mouse
static const int kSetRows[4][8] = {{1, 2, 11, -1, -1, -1, -1, -1}, {12, 13, 6, 3, 4, 5, 7, 11},
                                   {0, 19, 14, 15, 8, 9, 10, 11}, {16, 17, 18, 11, -1, -1, -1, -1}};
static const int kSetCount[4] = {3, 8, 8, 4};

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
    for (auto& mp : content.maps)
        if (mp.supportsMode(modeMapTag(m)) && std::find(hiddenMaps_.begin(), hiddenMaps_.end(), mp.id) == hiddenMaps_.end()) out.push_back(mp.id);
    return out;
}

void App::loadLaunchConfig() {
    Json j;
    std::string err;
    if (!loadJsonFile(joinPath(paths.base, "data/launch.json"), j, err)) return;
    for (auto& e : j["hiddenModes"].elements()) hiddenModes_.push_back(e.asString());
    for (auto& e : j["hiddenMaps"].elements()) hiddenMaps_.push_back(e.asString());
}

bool App::modeVisible(GameMode m) const {
    return std::find(hiddenModes_.begin(), hiddenModes_.end(), std::string(modeMapTag(m))) == hiddenModes_.end();
}

std::vector<GameMode> App::roomModes() const {
    std::vector<GameMode> out;
    for (GameMode m : {GameMode::CastleWar, GameMode::Arena, GameMode::Duel, GameMode::FourKingdoms, GameMode::Coop}) if (modeVisible(m)) out.push_back(m);
    return out;
}

std::vector<GameMode> App::customModes() const {
    std::vector<GameMode> out;
    for (GameMode m : {GameMode::CastleWar, GameMode::Duel, GameMode::FourKingdoms, GameMode::Coop}) if (modeVisible(m)) out.push_back(m);
    return out;
}

// itens dos menus por numero fixo (0 jogar ... 2 online ...); o Online sai da lista sem servidor no ar
std::vector<int> App::mainItems() const {
    std::vector<int> v;
    for (int i = 0; i < 9; i++) if (i != 2 || onlineShown_) v.push_back(i);
    return v;
}

std::vector<int> App::playItems() const {
    std::vector<int> v;
    for (int i = 0; i < 5; i++) if (i != 2 || onlineShown_) v.push_back(i);
    return v;
}

std::string App::skinName(int cls, int skin) const {
    if (skin <= 0) return T("skin.0");
    return T(("skin." + std::string(classKey(cls)) + "." + std::to_string(skin)).c_str());
}

std::string App::dailyText(int i) const {
    DailyGoal g = dailyGoal(stats.dailyDay, i);
    std::string s = T(("daily.k" + std::to_string(g.kind)).c_str());
    auto rep = [&](const std::string& a, const std::string& b) { size_t p = s.find(a); if (p != std::string::npos) s.replace(p, a.size(), b); };
    rep("%n", std::to_string(g.need));
    rep("%h", T(kClassKeys[g.hero % CL_COUNT]));
    return s;
}

// resumo dos desafios do dia no menu principal
void App::drawDaily(int x, int y, int w) {
    int done = 0;
    for (int i = 0; i < 3; i++) done += dailyDone(stats, i);
    gfx.fill(x, y, w, 1, rgba(255, 121, 168, 75));
    gfx.textUi(x, y + 8, T("daily.title"), 0, rgba(255, 217, 119), Align::Left, false);
    gfx.textUi(x + w, y + 8, std::to_string(done) + "/3", 0, rgba(255, 244, 230), Align::Right, false);
    for (int i = 0; i < 3; i++) {
        DailyGoal g = dailyGoal(stats.dailyDay, i);
        float fr = float(std::min(stats.dailyProg[i], g.need)) / float(g.need);
        int bw = (w - 16) / 3, bx = x + i * (bw + 8);
        gfx.fillRounded(bx, y + 28, bw, 6, 3, rgba(40, 33, 72));
        if (fr > 0.02f) gfx.fillRounded(bx, y + 28, std::max(6, int(bw * fr)), 6, 3, fr >= 1.f ? rgba(120, 230, 150) : rgba(95, 216, 255));
    }
}

void App::openCustom() {
    auto modes = customModes();
    if (modes.size() != 1) { go(Screen::Modes); return; }
    setupMode_ = modes[0];
    setupForLan_ = false; setupForOnline_ = false;
    setupMap_ = 0; setupClass_ = settings.prefClass; setupDiff_ = settings.prefDiff;
    go(Screen::Setup);
}

void App::checkOnline(float dt) {
    if ((screen_ == Screen::Main || screen_ == Screen::Play) && sel_ == 0) onlineShown_ = !settings.onlineServer.empty() || probe_->state == 1;
    if (session) return;
    probeT_ -= dt;
    if (probeT_ > 0 || probe_->busy) return;
    probeT_ = 20.f;
    std::string h; uint16_t p = PW_MASTER_PORT;
    if (!onlineTarget(h, p)) { probe_->state = 2; return; }
    probe_->busy = true;
    auto pr = probe_;
    std::thread([pr, h, p]() {
        MasterClient mc;
        MasterStatus st;
        std::string err;
        pr->state = mc.status(h, p, PW_PROTOCOL, st, err, 2.0) ? 1 : 2;
        pr->busy = false;
    }).detach();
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
    // painel reto e opaco (sistema de design v2): pixel art nunca gira nem estica; o fundo nao vaza no texto
    (void)angle;
    Uint8 a = std::max<Uint8>(alpha, 228);
    gfx.shadowRounded(x, y + 5, w, h, 8, 8, 90);
    gfx.glow(x + w / 2, y + h / 2, std::max(40, w / 2), rgba(95, 216, 255), 14);
    gfx.fillRounded(x, y, w, h, 7, rgba(15, 11, 36, a));
    gfx.gradient(x + 2, y + 2, w - 4, 28, rgba(191, 244, 255, 20), rgba(191, 244, 255, 0));
    gfx.frameRounded(x, y, w, h, 7, 1, rgba(191, 244, 255, 85));
    gfx.fill(x + 10, y, std::min(64, w / 4), 2, rgba(255, 179, 71, 220));
    gfx.fill(x + w - 2, y + 10, 2, 18, rgba(255, 121, 168, 110));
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

int App::drawButtonGlyph(int x, int y, const std::string& label) {
    // pilula com o nome do botao/tecla; devolve a largura usada
    int tw = gfx.textUiWidth(label, 0);
    int w = std::max(14, tw + 8);
    gfx.fillRounded(x, y, w, 15, 4, rgba(34, 27, 64, 240));
    gfx.frameRounded(x, y, w, 15, 4, 1, rgba(191, 244, 255, 170));
    gfx.textUi(x + w / 2, y + 1, label, 0, rgba(255, 217, 119), Align::Center, false);
    return w;
}

void App::uiFooter(const std::string& text) {
    gfx.gradient(0, UI_H - 36, UI_W, 36, rgba(10, 8, 24, 0), rgba(10, 8, 24, 200));
    // "TECLA: acao   TECLA: acao" vira pares {glifo, texto} lado a lado (antes um "A" fixo vinha sempre)
    std::vector<std::string> parts;
    size_t i = 0;
    while (i < text.size()) {
        size_t a = text.find("   ", i), b = text.find(" \xC2\xB7 ", i);   // separador: 3 espacos ou " · "
        size_t cut = std::min(a, b);
        parts.push_back(text.substr(i, cut == std::string::npos ? std::string::npos : cut - i));
        if (cut == std::string::npos) break;
        i = cut + (cut == b ? 4 : 3);
        while (i < text.size() && text[i] == ' ') i++;
    }
    int x = 12, y = UI_H - 25;
    for (auto& p : parts) {
        if (p.empty()) continue;
        size_t c = p.find(": ");
        if (c != std::string::npos && c <= 18) {
            std::string key = p.substr(0, c);
            int gw = drawButtonGlyph(x, y, key);
            std::string label = p.substr(c + 2);
            int pad = key == "A" || key == "Enter" ? P_A : key == "B" || key == "Esc" ? P_B : key == "X" || key == "C" ? P_X
                    : key == "Y" || key == "V" ? P_Y : key == "START" || key == "A/START" ? P_START : key == "SELECT" ? P_SELECT
                    : key == "L1/R1" || key == "1/2" ? P_R1 : -1;
            if (screen_ == Screen::Lobby && key == "Enter" && session && session->isOwner()) pad = P_START;
            if (vkScreen()) pad = pad == P_B ? P_SELECT : pad == P_A ? P_START : pad;   // teclado virtual: cancelar e confirmar
            if (pad >= 0) hotPad(x - 4, y - 6, gw + 14 + gfx.textUiWidth(label, 0), 30, Pad(pad));
            gfx.textUi(x + gw + 5, y + 1, label, 0, rgba(210, 206, 236), Align::Left, false);
            x += gw + 5 + gfx.textUiWidth(label, 0) + 14;
        } else {
            gfx.textUi(x, y + 1, p, 0, rgba(210, 206, 236), Align::Left, false);
            x += gfx.textUiWidth(p, 0) + 14;
        }
        if (x > UI_W - 20) break;
    }
}

void App::hint(const std::string& s) { uiFooter(s); }

static void wrapText(Gfx& g, const std::string& text, int x, int y, int maxW, int size, Color c, int maxLines = 3) {
    std::istringstream in(text);
    std::string word, line;
    int lines = 0;
    while (in >> word) {
        std::string test = line.empty() ? word : line + " " + word;
        if (!line.empty() && g.textUiWidth(test, size) > maxW) {
            // ultima linha disponivel e ainda sobra texto: termina com reticencias em vez de cortar a frase
            if (lines + 1 >= maxLines) {
                while (line.find(' ') != std::string::npos && g.textUiWidth(line + "...", size) > maxW) line.erase(line.rfind(' '));
                g.textUi(x, y + lines * (size ? 20 : 13), line + "...", size, c, Align::Left, false);
                return;
            }
            g.textUi(x, y + lines * (size ? 20 : 13), line, size, c, Align::Left, false);
            ++lines;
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
        if (values && i < values->size() && !(*values)[i].empty() && (*values)[i].back() != '>') hotValue(x - 10, ry - 3, w + 20, rowH - 1, &sel_, int(i));
        else hotItem(x - 10, ry - 3, w + 20, rowH - 1, &sel_, int(i));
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
            int ox = -int(std::fmod(cam * fac[l], float(BG_W)));
            for (int k = 0; k * BG_W + ox < VIEW_W; k++) gfx.sprite(gfx.bg[0][l], 0, 0, BG_W, BG_H, ox + k * BG_W, 0, false, 255, Color{}, 0, BG_W, VIEW_H);
        }
        gfx.endWorld(0, 0);
        return;
    }
    float p = screen_ == Screen::Title ? std::min(1.f, screenTime_ / 1.15f) : 1.f;
    float drift = settings.parallax ? std::sin(time_ * 0.22f) * 9.f : 0.f;
    // as artes da abertura tem 640x480: na tela larga ficam centralizadas; as camadas continuas (ceu, montanhas,
    // floresta) se repetem para cobrir as laterais, as com objeto unico (castelo, herois) nao
    const int AW = UI_BASE_W;
    auto layer = [&](SDL_Texture* t, float fac, float start, float dur, float slide, bool tile = true) -> float {
        if (!t) return 0.f;
        float a = std::max(0.f, std::min(1.f, (p - start) / dur));
        if (a <= 0.f) return 0.f;
        float e = easeOut(a);
        int ox = -int(drift * fac) + UI_OX;
        int oy = int((1.f - e) * slide);
        // na tela larga a copia da direita vai espelhada: a emenda continua e a lua/estrelas do canto
        // esquerdo da arte nao reaparecem na lateral direita
        for (int k = tile ? -1 : 0; k <= (tile ? 1 : 0); k++)
            gfx.sprite(t, 0, 0, AW, UI_H, ox + k * AW, oy, Gfx::wide() && k == 1, Uint8(e * 255.f));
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

    if (Gfx::wide() && gfx.titleSky) {
        // ceu na tela larga: a arte nao emenda nas bordas; as laterais esticam uma faixa fina da propria borda
        // (o degrade continua e a lua/estrelas nao se repetem)
        float a = std::max(0.f, std::min(1.f, p / 0.26f));
        if (a > 0.f) {
            float e = easeOut(a);
            int ox = -int(drift * 0.08f), oy = int((1.f - e) * 12.f);
            Uint8 al = Uint8(e * 255.f);
            SDL_Texture* side = gfx.skyStrip ? gfx.skyStrip : gfx.titleSky;
            int sw = gfx.skyStrip ? 1 : 12;
            gfx.sprite(side, 0, 0, sw, UI_H, 0, oy, false, al, Color{}, 0, UI_OX + ox + 2, UI_H);
            gfx.sprite(side, 0, 0, sw, UI_H, UI_OX + AW + ox - 2, oy, false, al, Color{}, 0, UI_W - (UI_OX + AW + ox) + 4, UI_H);
            gfx.sprite(gfx.titleSky, 0, 0, AW, UI_H, UI_OX + ox, oy, false, al);
            if (gfx.skyStrip) {
                // emendas suaves: a cor da faixa avanca sobre as bordas da arte, sumindo aos poucos
                const int F = 48, step = 4;
                for (int i = 0; i < F; i += step) {
                    Uint8 fa = Uint8(al * (1.f - float(i) / F));
                    gfx.sprite(gfx.skyStrip, 0, 0, 1, UI_H, UI_OX + ox + i, oy, false, fa, Color{}, 0, step, UI_H);
                    gfx.sprite(gfx.skyStrip, 0, 0, 1, UI_H, UI_OX + AW + ox - i - step, oy, false, fa, Color{}, 0, step, UI_H);
                }
            }
        }
    } else {
        layer(gfx.titleSky, 0.08f, 0.f, 0.26f, 12.f);
    }
    layer(gfx.titleMountains, 0.22f, 0.20f, 0.28f, 16.f);
    fog(268, 55, 6.f);
    float ce = layer(gfx.titleCastle, 0.42f, 0.40f, 0.28f, 20.f, !Gfx::wide());
    if (gfx.titleWindows && ce > 0.f) {
        float pulse = 0.68f + 0.20f * std::sin(time_ * 0.85f) + 0.09f * std::sin(time_ * 2.3f);
        int ox = -int(drift * 0.42f) + UI_OX;
        int oy = int((1.f - ce) * 20.f);
        for (int k = Gfx::wide() ? 0 : -1; k <= (Gfx::wide() ? 0 : 1); k++)
            gfx.sprite(gfx.titleWindows, 0, 0, AW, UI_H, ox + k * AW, oy, false, Uint8(ce * pulse * 255.f));
    }
    fog(332, 68, 9.f);
    layer(gfx.titleForest, 0.70f, 0.56f, 0.28f, 24.f);
    fog(396, 82, 12.f);
    // os herois do primeiro plano so aparecem na abertura (nos menus eles passavam por baixo e por cima dos paineis)
    if (screen_ == Screen::Title) layer(gfx.titleForeground, 1.f, 0.72f, 0.28f, 28.f);

    float cyc = std::fmod(time_, 12.f);
    if (cyc < 1.1f) {
        int sx = UI_OX + 452 + int(cyc * 62.f), sy = 74 + int(cyc * 38.f);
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
        // a cena recua inteira (o castelo nao disputa atencao com o texto) e escurece mais atras da lista
        gfx.fill(0, 0, UI_W, UI_H, rgba(8, 6, 20, 140));
        if (UI_OX > 0) gfx.fill(0, 0, UI_OX, UI_H, rgba(8, 6, 20, 110));   // lateral da tela larga, atras da lista
        for (int x = 0; x < 336; x += 8) {
            int a = 110 - int(x * 0.3f);
            gfx.fill(UI_OX + x, 0, 8, UI_H, rgba(8, 6, 20, a));
        }
        gfx.gradient(0, 0, UI_W, 44, rgba(8, 6, 20, 95), rgba(8, 6, 20, 0));
        gfx.gradient(0, UI_H - 46, UI_W, 46, rgba(8, 6, 20, 0), rgba(8, 6, 20, 155));
    }
}

static const char* kReportUrl = "https://github.com/elielcerqueira03-collab/portwars-conquest/issues/new?template=bug.yml";
static const char* kReportShown = "github.com/elielcerqueira03-collab/portwars-conquest/issues";

// dados tecnicos do relato: nada de nome do jogador, IP ou pastas do usuario
static std::string reportInfo(Gfx& g, const Settings& st) {
    int w = 0, h = 0;
    SDL_GetRendererOutputSize(g.r(), &w, &h);
    return std::string("PortWars: Conquest ") + PORTWARS_VERSION + "\n" + SDL_GetPlatform() + "  " + std::to_string(w) + "x" + std::to_string(h) +
           "  " + std::to_string(st.fps) + " fps  " + (st.lowQuality ? "low" : "normal") + "\n";
}

void App::openTutorialHero(Screen back) {
    tutHero_ = true;
    playAfterHero_ = 0;
    heroSel_ = settings.prefClass;
    heroReturn_ = back;
    prevSetupSel_ = 0;
    go(Screen::HeroSelect);
}

void App::startTutorial(int cls) {
    tutClass_ = cls;
    startLocalMatch(GameMode::Training, "vale", Difficulty::Easy, 0, cls, true);
}

void App::finishTutorial() {
    stats.achievements |= 1u << ACH_TUTORIAL;
    settings.tutorialDone = true;
    saveAll();
    leaveSession();
    go(Screen::TutorialEnd);
}

const char* App::musicFor(const std::string& mapId, GameMode m) const {
    if (m == GameMode::Arena) return "arena";
    if (mapId == "santuario" || mapId == "ruinas") return "ruins";
    if (mapId == "floresta") return "forest";
    return "battle";
}

void App::startLocalMatch(GameMode mode, const std::string& mapId, Difficulty diff, int timeLimit, int cls, bool tutorial, bool arenaBots) {
    leaveSession();
    auto h = std::make_unique<HostSession>();
    std::string err;
    if (!h->init(&content, "Local", playerName(), settings.look(cls), false, 0, 0, err)) { toast(err); return; }
    h->allowArenaBots = arenaBots;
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
    // tutorial: o heroi inimigo fica parado, para o novato aprender sem ser atacado nem perder as bandeiras
    if (tutorial) for (int i = 1; i < MAX_HEROES; i++) host()->sim.setBot(i, false);
    host()->matchStarted = false;
    beginLoading(mode, mapId);
    enterGame();
}

void App::createLanRoom() {
    leaveSession();
    auto h = std::make_unique<HostSession>();
    std::string err;
    std::string room = std::string(T("lobby.room_of")) + " " + playerName();
    if (!h->init(&content, room, playerName(), settings.look(setupClass_), true, uint16_t(settings.gamePort),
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
    if (!c->connect(&content, addr, port, playerName(), settings.look(), token, err)) {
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
    checkOnline(dt);
    uiSelVel_ += f * dt;
    uiSelPos_ += uiSelVel_ * dt;
    uiCardPos_ += (float(sel_) - uiCardPos_) * std::min(1.f, dt * 10.f);
    if (pauseAnim_ < 1.f) pauseAnim_ = std::min(1.f, pauseAnim_ + dt * 4.f);

    switch (screen_) {
        case Screen::Title:
            if (input.pressed(P_A) || input.pressed(P_START) || input.mouseClick(0)) {
                audio.play("menu_select");
                if (!hadConfig_ && !settings.firstRunDone) { firstRun_ = true; go(Screen::LangSelect); }
                else go(Screen::Main);
            }
            break;
        case Screen::Main:
            if (listNav(sel_, int(mainItems().size()))) {
                switch (mainItems()[size_t(sel_)]) {
                    case 0: go(Screen::Play); break;
                    case 1: go(Screen::Lan); break;
                    case 2: go(Screen::Online); break;
                    case 3: go(Screen::Training); break;
                    case 4: go(Screen::Stats); break;
                    case 5: settingsReturn_ = Screen::Main; go(Screen::Settings); break;
                    case 6: creditsScroll_ = 330.f; go(Screen::Credits); break;
                    case 7: go(Screen::Report); break;
                    case 8: running_ = false; break;
                }
            }
            if (input.pressed(P_B)) { go(Screen::Title); audio.play("menu_back"); }
            break;
        case Screen::Play: {
            int d = (input.repeat(P_RIGHT) ? 1 : input.repeat(P_LEFT) ? -1 : 0) +
                    (input.repeat(P_DOWN) ? 1 : input.repeat(P_UP) ? -1 : 0);
            const auto items = playItems();
            if (d) { sel_ = (sel_ + d + int(items.size()) * 2) % int(items.size()); audio.play("menu_move", 0.7f); }
            if (input.pressed(P_A)) {
                audio.play("menu_select", 0.8f);
                switch (items[size_t(sel_)]) {
                    // os dois modos principais primeiro; o resto fica em "Outros modos"
                    case 0: heroSel_ = settings.prefClass; playAfterHero_ = 1; heroReturn_ = Screen::Play; prevSetupSel_ = 0; go(Screen::HeroSelect); break;
                    case 1: heroSel_ = settings.prefClass; playAfterHero_ = 2; heroReturn_ = Screen::Play; prevSetupSel_ = 1; go(Screen::HeroSelect); break;
                    case 2: quickOnline_ = true; go(Screen::Online); break;
                    case 3: openCustom(); break;
                    default: go(Screen::Main); break;
                }
            }
            if (input.pressed(P_B)) { go(Screen::Main); audio.play("menu_back"); }
            break;
        }
        case Screen::Modes: {
            const auto gm = customModes();
            if (listNav(sel_, int(gm.size()) + 1)) {
                if (sel_ >= int(gm.size())) go(Screen::Play);
                else {
                    setupMode_ = gm[size_t(sel_)];
                    setupForLan_ = false; setupForOnline_ = false;
                    setupMap_ = 0; setupClass_ = settings.prefClass; setupDiff_ = settings.prefDiff;
                    go(Screen::Setup);
                }
            }
            if (input.pressed(P_B)) { go(Screen::Play); audio.play("menu_back"); }
            break;
        }
        case Screen::Report: {
            if (listNav(sel_, 3)) {
                if (sel_ == 0) {
                    if (SDL_OpenURL(kReportUrl) != 0) toast(T("report.open_fail"), 4);
                } else if (sel_ == 1) {
                    SDL_SetClipboardText((reportInfo(gfx, settings) + crashRead(paths.save)).c_str());
                    crashArchive(paths.save);
                    toast(T("report.copied"), 3);
                } else go(Screen::Main);
            }
            if (input.pressed(P_B)) { go(Screen::Main); audio.play("menu_back"); }
            break;
        }
        case Screen::TutorialEnd: {
            if (listNav(sel_, 3)) {
                if (sel_ == 0) startLocalMatch(GameMode::Arena, "arena", Difficulty::Easy, 6, tutClass_, false, true);
                else if (sel_ == 1) startLocalMatch(GameMode::CastleWar, "vale", Difficulty::Easy, 10, tutClass_, false);
                else go(Screen::Main);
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
                    const auto modes = roomModes();
                    const int nm = int(modes.size());
                    for (int k = 0; k < nm; k++) if (modes[size_t(k)] == setupMode_) mi = k;
                    if (nm) setupMode_ = modes[size_t((mi + dx + nm) % nm)];
                    setupMap_ = 0;
                } else if (r == 0) { int n = std::max<int>(1, int(mapsFor(setupMode_).size())); setupMap_ = (setupMap_ + dx + n) % n; }
                else if (r == 1) setupTime_ = (setupTime_ + dx + 5) % 5;
                else if (r == 2) setupDiff_ = (setupDiff_ + dx + 3) % 3;
                else if (r == 3) setupClass_ = (setupClass_ + dx + CL_COUNT) % CL_COUNT;
            }
            if (act) {
                int r = sel_ - off;
                if (r == 3) { heroSel_ = setupClass_; heroReturn_ = Screen::Setup; int keep = sel_; go(Screen::HeroSelect); prevSetupSel_ = keep; break; }
                if (r == 4) {
                    settings.prefClass = setupClass_; settings.prefDiff = setupDiff_;
                    auto maps = mapsFor(setupMode_);
                    if (maps.empty()) { toast(T("lobby.err_mode_map")); break; }
                    std::string mp = maps[size_t(setupMap_) % maps.size()];
                    if (setupForOnline_) createOnlineRoom();
                    else if (setupForLan_) createLanRoom();
                    else startLocalMatch(setupMode_, mp, Difficulty(setupDiff_), kTimes[setupTime_], setupClass_, false);
                } else if (r == 5) go(setupForLan_ ? Screen::Lan : setupForOnline_ ? Screen::Online : customModes().size() > 1 ? Screen::Modes : Screen::Play);
            }
            if (input.pressed(P_B)) { go(setupForLan_ ? Screen::Lan : setupForOnline_ ? Screen::Online : customModes().size() > 1 ? Screen::Modes : Screen::Play); audio.play("menu_back"); }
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
            if (quickOnline_ && (!configured || onlineOffline_ || screenTime_ > 2.2f)) {
                quickOnline_ = false;
                if (configured && !onlineOffline_) {
                    const RoomInfo* best = nullptr;   // sala aberta com mais gente; de preferencia na Arena
                    auto rank = [](const RoomInfo& r) { return int(r.players) * 2 + (r.mode == uint8_t(GameMode::Arena) ? 1 : 0); };
                    for (auto& r : disc_.rooms)
                        if (!r.inMatch && r.protocol == PW_PROTOCOL && r.players > 0 && r.players < r.maxPlayers && (!best || rank(r) > rank(*best))) best = &r;
                    quickRoom_ = false;
                    if (best) { if (joinRoom(best->address, best->port)) onlineFlow_ = true; break; }
                    setupMode_ = GameMode::Arena; setupMap_ = 0; setupTime_ = 1; setupDiff_ = 1; setupClass_ = settings.prefClass;
                    onlineRoomName_ = std::string(T("lobby.room_of")) + " " + playerName();
                    onlineRoomName_ = sanitizeName(onlineRoomName_, loadBadWords(paths.base));
                    if (onlineRoomName_.empty()) onlineRoomName_ = "Arena";
                    quickRoom_ = true;
                    quickStart_ = 0;
                    createOnlineRoom();
                    break;
                }
            }
            if (input.pressed(P_A) || input.pressed(P_B) || input.pressed(P_X)) quickOnline_ = false;
            if (input.pressed(P_Y) && configured) { disc_.rooms.clear(); disc_.ping(); }
            if (input.pressed(P_X) && configured) {
                setupForOnline_ = true; setupForLan_ = false;
                setupMode_ = GameMode::Arena;   // modo com menos gente para comecar
                setupMap_ = 0;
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
            if (vk_.cancelled) {
                if (firstRun_) go(Screen::TutorialAsk);
                else go(screen_ == Screen::IpEntry ? Screen::Lan : (prevScreen_ == Screen::Main ? Screen::Main : Screen::Lan));
            }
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
                    if (firstRun_) go(Screen::TutorialAsk);
                    else go(prevScreen_ == Screen::Title || prevScreen_ == Screen::Main ? Screen::Main : Screen::Lan);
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
            // Online rapido: quando os bots completam a sala, a partida comeca sozinha em 3 s
            if (quickRoom_ && owner && !h) {
                int bots = 0;
                for (auto& s : L.slots) if (s.kind == SlotKind::Bot) bots++;
                std::string why;
                if (bots > 0 && lobbyCanStart(L, &content, why, me)) {
                    quickStart_ += dt;
                    if (quickStart_ > 3.f) {
                        quickRoom_ = false;
                        localReady_ = true;
                        session->setLobbyChoice(L.slots[me].team, L.slots[me].cls, true);
                        session->requestStart();
                    }
                } else quickStart_ = 0;
                if (input.pressed(P_X) || input.pressed(P_Y) || input.pressed(P_LEFT) || input.pressed(P_RIGHT)) quickStart_ = 0;
            }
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
                        const auto modes = roomModes();
                        const int cnt = int(modes.size());
                        for (int k = 0; k < cnt; k++) if (modes[size_t(k)] == L.mode) m = k;
                        GameMode nm = cnt ? modes[size_t((m + dx + cnt) % cnt)] : L.mode;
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
                if (sel_ == 0) openTutorialHero(Screen::Training);
                else if (sel_ == 1) startLocalMatch(GameMode::Training, "vale", Difficulty::Easy, 10, settings.prefClass, false);
                else go(Screen::Main);
            }
            if (input.pressed(P_B)) { go(Screen::Main); audio.play("menu_back"); }
            break;
        case Screen::Stats:
            if (input.pressed(P_R1)) { statsPage_ = (statsPage_ + 1) % 3; audio.play("menu_move", 0.7f); }
            if (input.pressed(P_L1)) { statsPage_ = (statsPage_ + 2) % 3; audio.play("menu_move", 0.7f); }
            dailyRefresh(stats, todayNumber());
            mastHero_ = clampi(mastHero_, 0, CL_COUNT - 1);
            if (statsPage_ == 1 && (input.repeat(P_UP) || input.repeat(P_DOWN))) {
                mastHero_ = (mastHero_ + (input.repeat(P_DOWN) ? 1 : CL_COUNT - 1)) % CL_COUNT;
                audio.play("menu_move", 0.7f);
            }
            if (statsPage_ == 1 && (input.repeat(P_LEFT) || input.repeat(P_RIGHT))) {
                int dir = input.repeat(P_RIGHT) ? 1 : -1;
                int& cur = settings.skins[mastHero_];
                for (int k = 1; k <= SKIN_COUNT; k++) {
                    int c = (cur + dir * k + SKIN_COUNT * 2) % SKIN_COUNT;
                    if (skinUnlocked(stats, mastHero_, c)) { cur = c; audio.play("menu_move"); break; }
                }
            } else if (statsPage_ != 0) {
                // na aba dos desafios as setas nao trocam nada
            } else if (input.repeat(P_LEFT) || input.repeat(P_RIGHT)) {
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
                        case 12: settings.scaleFill = !settings.scaleFill; break;
                        case 13: setFullscreen(!fullscreen_); break;
                        case 14: settings.hudHints = !settings.hudHints; break;
                        case 15: settings.rumble = !settings.rumble; if (settings.rumble) input.rumble(0.6f, 180); break;
                        case 16: settings.bigText = !settings.bigText; break;
                        case 17: settings.reduceFlashes = !settings.reduceFlashes; break;
                        case 19: settings.wasd = !settings.wasd; break;
                    }
                    applySettings();
                }
            }
            if (input.pressed(P_A)) {
                if (sel_ == 9) { vk_.open(T("set.server_title"), settings.onlineServer, 128, true, true); go(Screen::ServerEntry); }
                else if (sel_ == 10) { remapIndex_ = -1; controlsReturn_ = Screen::Settings; go(Screen::Controls); }
                else if (sel_ == 11) { saveAll(); go(settingsReturn_); audio.play("menu_back"); }
                else if (sel_ == 13) { setFullscreen(!fullscreen_); audio.play("menu_select", 0.8f); }
                else if (sel_ == 18) {
                    Settings d;
                    settings.musicVol = d.musicVol; settings.sfxVol = d.sfxVol; settings.lowQuality = d.lowQuality;
                    settings.particles = d.particles; settings.parallax = d.parallax; settings.shake = d.shake; settings.fps = d.fps;
                    settings.scaleFill = d.scaleFill; settings.hudHints = d.hudHints; settings.rumble = d.rumble;
                    settings.bigText = d.bigText; settings.reduceFlashes = d.reduceFlashes; settings.wasd = d.wasd;
                    applySettings(); toast(T("set.restored"), 2); audio.play("menu_select", 0.8f);
                } else audio.play("menu_select", 0.8f);
            }
            if (input.pressed(P_B)) { saveAll(); go(settingsReturn_); audio.play("menu_back"); }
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
                else { saveAll(); go(controlsReturn_); }
            }
            if (input.pressed(P_B)) { saveAll(); go(controlsReturn_); audio.play("menu_back"); }
            break;
        }
        case Screen::HeroSelect: {
            int dx = input.repeat(P_RIGHT) ? 1 : input.repeat(P_LEFT) ? -1 : 0;
            int dy = input.repeat(P_DOWN) ? 1 : input.repeat(P_UP) ? -1 : 0;
            if (dx || dy) {
                int col = heroSel_ % 4, row = heroSel_ / 4;
                col = (col + dx + 4) % 4; row = (row + dy + 2) % 2;
                heroSel_ = row * 4 + col;
                audio.play("menu_move", 0.7f);
            }
            if (input.pressed(P_A)) {
                setupClass_ = heroSel_;
                settings.prefClass = heroSel_;
                audio.play("menu_select");
                int back = prevSetupSel_, after = playAfterHero_;
                playAfterHero_ = 0;
                if (tutHero_) { tutHero_ = false; startTutorial(heroSel_); break; }
                if (after == 1) { startLocalMatch(GameMode::Arena, "arena", Difficulty(settings.prefDiff), 6, heroSel_, false, true); break; }
                if (after == 2) { startLocalMatch(GameMode::CastleWar, "vale", Difficulty(settings.prefDiff), 10, heroSel_, false); break; }
                go(heroReturn_);
                sel_ = back;
            }
            if (input.pressed(P_B)) { int back = prevSetupSel_; tutHero_ = false; playAfterHero_ = 0; go(heroReturn_); sel_ = back; audio.play("menu_back"); }
            break;
        }
        case Screen::LangSelect:
            if (listNav(sel_, 2)) {
                settings.lang = sel_ == 0 ? "pt_BR" : "en";
                gLoc.load(paths.base, settings.lang);
                saveAll();
                vk_.open(T("menu.name"), "", 15, false);
                go(Screen::NameEntry);
            }
            break;
        case Screen::TutorialAsk:
            if (listNav(sel_, 2)) {
                firstRun_ = false;
                settings.firstRunDone = true;
                saveAll();
                if (sel_ == 0) openTutorialHero(Screen::Main);
                else go(Screen::Main);
            }
            break;
        case Screen::Credits:
            creditsScroll_ += dt * (input.held(P_DOWN) ? 110.f : input.held(P_UP) ? -40.f : 28.f);
            if (creditsScroll_ < 0.f) creditsScroll_ = 0.f;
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

// barras de 1 a 5 da tela de herois, normalizadas entre os 8 herois a partir dos dados reais
static void heroBars(const Content& c, int cls, int out[5]) {
    static const int kDifficulty[CL_COUNT] = {2, 3, 1, 2, 1, 4, 4, 3};
    auto stat = [&](int k, int i) -> float {
        const ClassDef& d = c.bal.classes[i];
        const AbilityDef& b = d.ab[AB_BASIC];
        switch (k) {
            case 0: return d.hp * (60.f + d.defense) / 60.f;                                     // vida efetiva
            case 1: return d.attack * b.dmg * float(std::max(1, b.combo)) / std::max(0.2f, b.startup + b.active + b.recovery);
            case 2: return b.kind == AbKind::Projectile ? 200.f + b.speed * 0.2f : float(b.hitX + b.hitW * 0.5f);
            default: return d.speed + d.jump * 0.1f;                                              // mobilidade
        }
    };
    for (int k = 0; k < 4; k++) {
        float lo = 1e9f, hi = -1e9f;
        for (int i = 0; i < CL_COUNT; i++) { float v = stat(k, i); lo = std::min(lo, v); hi = std::max(hi, v); }
        float t = hi > lo ? (stat(k, cls) - lo) / (hi - lo) : 0.5f;
        out[k] = 1 + int(t * 4.f + 0.5f);
    }
    out[4] = kDifficulty[cls % CL_COUNT];
}

void App::drawHeroSelect() {
    uiHeader("PORTWARS · CONQUEST", T("hs.title"));
    // grade 4x2 de retratos (96 -> 48, escala inteira)
    for (int i = 0; i < CL_COUNT; i++) {
        int col = i % 4, row = i / 4;
        int x = 28 + col * 70, y = 92 + row * 78;
        bool s = i == heroSel_;
        hotPick(x - 4, y - 4, 66, 74, &heroSel_, i);
        Color acc = heroColor(i, 1);
        gfx.fillRounded(x - 4, y - 4, 64, 64, 6, rgba(15, 11, 36, 235));
        if (s) {
            gfx.glow(x + 28, y + 28, 40, acc, Uint8(70 + 30 * std::sin(time_ * 4.f)));
            gfx.frameRounded(x - 4, y - 4, 64, 64, 6, 2, acc);
        } else gfx.frameRounded(x - 4, y - 4, 64, 64, 6, 1, rgba(191, 244, 255, 60));
        if (gfx.portraits[i]) gfx.sprite(gfx.portraits[i], 0, 0, 96, 96, x + 4, y + 4, false, s ? 255 : 150, Color{}, 0, 48, 48);
        else gfx.icon(IC_HERO0 + i, x + 4, y + 4, 3, s ? 255 : 150);
        if (s) gfx.textUi(x + 28, y + 62, T(kClassKeys[i]), 0, rgba(255, 244, 230), Align::Center, false);
    }
    // heroi ativo em destaque, animado (folha de 32 px em 3x)
    int c = heroSel_;
    Color acc = heroColor(c, 1);
    uiCard(28, 262, 276, 166, 238, 0.0);
    if (gfx.splash[c]) {
        // arte de menu em 1x da interface (pixel a pixel), com brilho e um leve flutuar
        int tw = 0, th = 0; SDL_QueryTexture(gfx.splash[c], nullptr, nullptr, &tw, &th);
        int bob = int(std::sin(time_ * 2.2f) * 1.5f);
        gfx.glow(84, 340, 58, acc, 70);
        gfx.sprite(gfx.splash[c], 0, 0, tw, th, 84 - tw / 2, 262 + (166 - th) / 2 + bob, false, 255, Color{}, 0, tw, th);
    } else if (gfx.heroesV3[c]) {
        int f = H2_IDLE + (int(time_ * 6.f) % 4);
        gfx.glow(84, 360, 46, acc, 60);
        int vc = gfx.heroesV3Cell[c];
        gfx.sprite(gfx.heroesV3[c], f * vc, 0, vc, vc, 84 - vc * 3 / 2 + 0, 428 - vc * 3, false, 255, Color{}, 0, vc * 3, vc * 3);   // 3x
    } else if (gfx.heroes32) {
        int f = H2_IDLE + (int(time_ * 6.f) % 4);
        gfx.glow(84, 360, 46, acc, 60);
        gfx.sprite(gfx.heroes32, f * 32, c * 32, 32, 32, 36, 290, false, 255, Color{}, 0, 96, 96);
    }
    gfx.textUi(146, 280, T((std::string("hero.title.") + std::to_string(c)).c_str()), 0, acc, Align::Left, false);
    gfx.textUi(146, 294, T(kClassKeys[c]), 1, rgba(255, 244, 230), Align::Left, false);
    int bars[5]; heroBars(content, c, bars);
    static const char* barKeys[5] = {"hs.hp", "hs.dmg", "hs.range", "hs.mob", "hs.diff"};
    for (int k = 0; k < 5; k++) {
        int y = 326 + k * 19;
        gfx.textUi(146, y, T(barKeys[k]), 0, rgba(200, 196, 226), Align::Left, false);
        for (int b = 0; b < 5; b++)
            gfx.fillRounded(230 + b * 13, y + 3, 11, 8, 2, b < bars[k] ? (k == 4 ? rgba(255, 121, 168) : acc) : rgba(40, 33, 72, 255));
    }
    // historia e habilidades
    uiCard(320, 82, 292, 346, 238, 0.0);
    wrapText(gfx, T((std::string("hero.story.") + std::to_string(c)).c_str()), 336, 96, 260, 0, rgba(200, 196, 226), 2);
    gfx.fill(336, 128, 260, 1, rgba(191, 244, 255, 70));
    static const char* padButtons[AB_COUNT] = {"B", "X", "Y", "R1", "R2"};
    static const GameAction abActions[AB_COUNT] = {GA_ATTACK, GA_SKILL1, GA_SKILL2, GA_SPECIAL, GA_DEFEND};
    auto fitW = [&](std::string str, int maxW) {
        if (gfx.textUiWidth(str, 0) <= maxW) return str;
        while (!str.empty() && gfx.textUiWidth(str + "...", 0) > maxW) {
            str.pop_back();
            while (!str.empty() && (static_cast<unsigned char>(str.back()) & 0xC0) == 0x80) str.pop_back();
            if (!str.empty() && (static_cast<unsigned char>(str.back()) & 0xC0) == 0xC0) str.pop_back();
        }
        return str + "...";
    };
    const ClassDef& cd = content.bal.classes[c];
    for (int a = 0; a <= AB_COUNT; a++) {
        int y = 138 + a * 47;
        bool dash = a == AB_COUNT;
        if (!dash) gfx.abilityIcon(c, a, 334, y, 20);
        else gfx.sprite(gfx.uiKitTex, (UK_ARROW_R % 8) * 48, (UK_ARROW_R / 8) * 48, 48, 48, 334, y, false, 230, Color{}, 0, 20, 20);
        std::string btn = dash ? (input.showKeyboard() ? std::string(keyLabel(GA_DASH)) : std::string(T("ctl.double_tap")))
                               : (input.showKeyboard() ? std::string(keyLabel(abActions[a])) : std::string(padButtons[a]));
        int gw = drawButtonGlyph(358, y + 1, btn);
        std::string name = dash ? std::string(T("act.dash"))
                                : std::string(T((std::string("hero.skill.") + std::to_string(c) + "." + std::to_string(a)).c_str()));
        gfx.textUi(364 + gw, y + 2, fitW(name, 236 - gw), 0, rgba(255, 217, 119), Align::Left, false);
        std::string desc = dash ? std::string(T("hs.dash_desc")) : describeAbility(cd.ab[a]);
        gfx.textUi(358, y + 20, fitW(desc, 240), 0, rgba(180, 176, 210), Align::Left, false);
    }
    uiFooter(TK("hint.heroselect"));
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
                                         "main.desc.stats", "main.desc.settings", "main.desc.credits", "main.desc.report", "main.desc.quit"};
            static const char* labels[] = {"menu.play", "menu.lan", "menu.online", "menu.training",
                                           "menu.stats", "menu.settings", "menu.credits", "menu.report", "menu.quit"};
            static const int icons[] = {UK_MODE_CASTLE, UK_MODE_DUEL, UK_MODE_FFA, UK_MODE_TRAINING,
                                        UK_SPARK, UK_SLIDER_KNOB, UK_CHECK, UK_KEY_A, UK_LOCK};
            if (gfx.logo) gfx.sprite(gfx.logo, 0, 0, 520, 190, 48, 24, false, 244, Color{}, 0, 238, 87);
            else { gfx.textUi(60, 44, "PortWars", 1, rgba(255, 217, 119), Align::Left); gfx.textUi(60, 76, "CONQUEST", 0, rgba(95, 216, 255), Align::Left); }
            gfx.fill(58, 128, 46, 2, rgba(255, 179, 71, 215));   // o logotipo ja nomeia o jogo: so o friso
            const auto mItems = mainItems();
            for (int i = 0; i < int(mItems.size()); i++) {
                int y = 146 + i * 32;   // 9 itens cabem acima do rodape
                hotItem(36, y - 8, 300, 32, &sel_, i);
                float dy = std::max(-1.f, std::min(1.f, float(i) - uiSelPos_));
                int shift = int(7.f * (1.f - std::abs(dy)));
                if (i == sel_) {
                    uiBand(40 + shift, y - 7, 292, 34);
                    int bob = int(2.f * std::sin(time_ * 5.f));
                    gfx.sprite(gfx.uiKitTex, (UK_MARKER % 8) * 48, (UK_MARKER / 8) * 48, 48, 48,
                               26, y - 5 + bob, false, 255, Color{}, 0, 22, 22);
                }
                gfx.textUi(58 + shift, y, T(labels[mItems[size_t(i)]]), 1,
                           i == sel_ ? rgba(255, 244, 230) : rgba(206, 200, 230, 245), Align::Left, i != sel_);
            }
            int k = mItems[size_t(clampi(sel_, 0, int(mItems.size()) - 1))];
            uiCard(348, 112, 258, 296, 238, 0.0);
            int ic = icons[k];
            int fav = clampi(settings.prefClass, 0, CL_COUNT - 1);
            for (int i = 0; i < CL_COUNT; i++) if (stats.heroXp[i] > stats.heroXp[fav]) fav = i;
            gfx.gradient(350, 114, 254, 150, rgba(66, 40, 112, 190), rgba(24, 16, 52, 60));
            gfx.glow(477, 196, 92, heroColor(fav, 1), Uint8(80 + 20 * std::sin(time_ * 2.f)));
            if (gfx.splash[fav]) {
                int tw = 0, th = 0;
                SDL_QueryTexture(gfx.splash[fav], nullptr, nullptr, &tw, &th);
                int bob = int(std::sin(time_ * 2.2f) * 1.5f);
                gfx.sprite(gfx.splash[fav], 0, 0, tw, th, 477 - tw / 2, 190 - th / 2 + bob, false, 255, Color{}, 0, tw, th);
            } else if (gfx.portraits[fav]) gfx.sprite(gfx.portraits[fav], 0, 0, 96, 96, 429, 142, false, 255, Color{}, 0, 96, 96);
            gfx.textUi(366, 246, T(kClassKeys[fav]), 0, heroColor(fav, 1), Align::Left, true);
            gfx.textUi(588, 246, std::string(T("mast.level")) + " " + std::to_string(masteryLevel(stats.heroXp[fav])), 0, rgba(255, 217, 119), Align::Right, true);
            gfx.fill(366, 268, 222, 1, rgba(191, 244, 255, 110));
            gfx.sprite(gfx.uiKitTex, (ic % 8) * 48, (ic / 8) * 48, 48, 48, 364, 278, false, 245, Color{}, 0, 30, 30);
            wrapText(gfx, T(keys[k]), 402, 278, 188, 0, rgba(236, 232, 250), 5);
            drawDaily(366, 338, 222);
            gfx.textUi(366, 384, std::string(T("menu.player")) + ": " + playerName(), 0, rgba(191, 244, 255), Align::Left, false);
            uiFooter(TK("hint.menu"));
            break;
        }
        case Screen::Play: {
            static const char* keys[] = {"mode.arena", "mode.castle", "play.online", "play.custom", "menu.back"};
            static const char* desc[] = {"desc.arena_main", "desc.castle_main", "desc.online_quick", "desc.custom", ""};
            static const int icons[] = {UK_MODE_DUEL, UK_MODE_CASTLE, UK_SPARK, UK_MODE_FFA, UK_ARROW_L};
            uiHeader("PORTWARS · CONQUEST", T("ui.play.title"));
            const auto pItems = playItems();
            const int pn = int(pItems.size());
            for (int i = 0; i < pn; i++) {
                int y = 112 + i * 58;
                hotItem(30, y - 12, 304, 50, &sel_, i);
                bool s = i == sel_;
                float dy = std::max(-1.f, std::min(1.f, float(i) - uiCardPos_));
                int shift = int(7.f * (1.f - std::abs(dy)));
                if (s) {
                    uiBand(36 + shift, y - 8, 290, 40);
                    int bob = int(2.f * std::sin(time_ * 5.f));
                    gfx.sprite(gfx.uiKitTex, (UK_MARKER % 8) * 48, (UK_MARKER / 8) * 48, 48, 48,
                               22, y - 4 + bob, false, 255, Color{}, 0, 20, 20);
                }
                gfx.textUi(56 + shift, y, T(keys[pItems[size_t(i)]]), 1, s ? rgba(255, 244, 230) : rgba(154, 147, 184, 225), Align::Left, !s);
            }
            int k = pItems[size_t(clampi(sel_, 0, pn - 1))];
            uiCard(354, 92, 256, 314, 238, 0.0);
            gfx.glow(414, 158, 54, k == 4 ? rgba(95, 216, 255) : rgba(255, 121, 168), 58);
            int ic = icons[k];
            gfx.sprite(gfx.uiKitTex, (ic % 8) * 48, (ic / 8) * 48, 48, 48, 376, 108, false, 245, Color{}, 0, 80, 80);
            wrapText(gfx, T(keys[k]), 466, 122, 136, 1, rgba(255, 217, 119), 3);
            gfx.fill(376, 192, 208, 1, rgba(191, 244, 255, 85));
            if (desc[k][0]) wrapText(gfx, T(desc[k]), 376, 210, 208, 0, rgba(220, 216, 240), 5);
            gfx.fill(376, 350, 208, 1, rgba(255, 121, 168, 85));
            gfx.textUi(376, 364, std::string(T("menu.player")) + ": " + playerName(), 0, rgba(191, 244, 255), Align::Left, false);
            if (k == 0) gfx.textUi(376, 328, T("play.reco"), 0, rgba(95, 216, 255), Align::Left, false);
            for (int i = 0; i < pn; i++) gfx.fill(258 + i * 12, 416, i == sel_ ? 10 : 6, 3, i == sel_ ? rgba(255, 179, 71) : rgba(154, 147, 184, 130));
            uiFooter(TK("hint.menu"));
            break;
        }
        case Screen::Modes: {
            uiHeader("PORTWARS · CONQUEST", T("play.modes"));
            static const char* nm[5] = {"mode.castle", "mode.duel", "mode.ffa", "mode.coop", "menu.back"};
            static const char* ds[5] = {"desc.castle", "desc.duel", "desc.ffa", "desc.coop", "desc.modes"};
            static const int ic[5] = {UK_MODE_CASTLE, UK_MODE_DUEL, UK_MODE_FFA, UK_MODE_COOP, UK_ARROW_L};
            static const GameMode gm[4] = {GameMode::CastleWar, GameMode::Duel, GameMode::FourKingdoms, GameMode::Coop};
            std::vector<int> ids;
            for (int i = 0; i < 4; i++) if (modeVisible(gm[i])) ids.push_back(i);
            ids.push_back(4);
            std::vector<std::string> it;
            for (int id : ids) it.push_back(T(nm[id]));
            int k = ids[size_t(clampi(sel_, 0, int(ids.size()) - 1))];
            drawList(it, sel_, 50, 118, 330, nullptr, 50);
            uiCard(414, 104, 196, 272, 236, 0.0);
            gfx.glow(512, 158, 44, rgba(95, 216, 255), 52);
            gfx.uiKit(ic[k], 484, 120, 224);
            wrapText(gfx, T(ds[k]), 432, 206, 160, 0, rgba(220, 216, 240), 7);
            uiFooter(TK("hint.menu"));
            break;
        }
        case Screen::Report: {
            uiHeader("PORTWARS · CONQUEST", T("menu.report"));
            std::vector<std::string> it = {T("report.open"), T("report.copy"), T("menu.back")};
            drawList(it, sel_, 50, 118, 300, nullptr, 46);
            uiCard(384, 104, 226, 272, 236, 0.0);
            if (!crashRead(paths.save).empty()) gfx.textUi(50, 270, T("crash.ready"), 0, rgba(255, 217, 119), Align::Left, false);
            wrapText(gfx, T("report.help"), 400, 122, 194, 0, rgba(220, 216, 240), 12);
            gfx.textUi(UI_W / 2, 400, kReportShown, 0, rgba(95, 216, 255), Align::Center, false);
            uiFooter(TK("hint.menu"));
            break;
        }
        case Screen::TutorialEnd: {
            uiHeader(T("tut.done_kicker"), T("tut.done_title"));
            static const char* nm[3] = {"mode.arena", "mode.castle", "tut.to_menu"};
            static const char* ds[3] = {"tut.mode_arena", "tut.mode_castle", "tut.mode_menu"};
            static const int ic[3] = {UK_MODE_DUEL, UK_MODE_CASTLE, UK_ARROW_L};
            for (int i = 0; i < 3; i++) {
                int x = 28 + i * 198;
                bool s = i == sel_;
                uiCard(x, 96, 188, 300, 240, 0.0);
                if (s) { gfx.frameRounded(x, 96, 188, 300, 8, 2, rgba(255, 179, 71)); gfx.glow(x + 94, 160, 60, rgba(255, 179, 71), 60); }
                gfx.sprite(gfx.uiKitTex, (ic[i] % 8) * 48, (ic[i] / 8) * 48, 48, 48, x + 70, 120, false, 250, Color{}, 0, 48, 48);
                gfx.textUi(x + 94, 184, T(nm[i]), gfx.textUiWidth(T(nm[i]), 1) > 172 ? 0 : 1, s ? rgba(255, 217, 119) : rgba(220, 216, 240), Align::Center, false);
                wrapText(gfx, T(ds[i]), x + 16, 220, 156, 0, rgba(200, 196, 226), 12);
                hotItem(x, 96, 188, 300, &sel_, i);
            }
            uiFooter(TK("hint.menu"));
            break;
        }
        case Screen::Setup: {
            uiHeader(setupForOnline_ ? T("online.create") : setupForLan_ ? T("lan.create") : "PORTWARS · CONQUEST", T(modeKey(setupMode_)));
            auto maps = mapsFor(setupMode_);
            std::string mapName = maps.empty() ? "-" : T(content.find(maps[size_t(setupMap_) % maps.size()])->nameKey.c_str());
            std::vector<std::string> it, val;
            if (setupForLan_ || setupForOnline_) { it.push_back(T("setup.mode")); val.push_back(T(modeKey(setupMode_))); }
            it.insert(it.end(), {T("setup.map"), T("setup.time"), T("setup.diff"), T("setup.class"),
                                 T(setupForOnline_ ? "online.create" : setupForLan_ ? "lan.create" : "setup.start"), T("menu.back")});
            val.insert(val.end(), {mapName, timeLabel(kTimes[setupTime_]), T(kDiffKeys[setupDiff_]), std::string(T(kClassKeys[setupClass_])) + "  >", "", ""});
            drawList(it, sel_, 40, 102, 292, &val, 40);
            // cartao reto: o conteudo nao gira junto, entao inclinar desalinha texto e moldura
            uiCard(346, 86, 262, 334, 238, 0.0);
            if (!maps.empty()) mapThumb(gfx, content, maps[size_t(setupMap_) % maps.size()], 362, 102, 230, 86);
            Color accent = heroColor(setupClass_, 1);
            // so escala inteira na pixel art: retrato 96 -> 48 (1/2) e heroi 24 -> 48 (2x)
            if (gfx.portraits[setupClass_]) gfx.sprite(gfx.portraits[setupClass_], 0, 0, 96, 96, 362, 198, false, 255, Color{}, 0, 48, 48);
            else gfx.icon(IC_HERO0 + setupClass_, 362, 198, 3);
            int frame = HF_IDLE0 + (int(time_ * 3) % 2);
            gfx.sprite(gfx.heroes, frame * 24, setupClass_ * 24, 24, 24, 416, 198, false, 255, accent, 0, 48, 48);
            gfx.textUi(472, 202, T((std::string("hero.title.") + std::to_string(setupClass_)).c_str()), 0, accent, Align::Left, false);
            gfx.textUi(472, 216, T(heroKey(setupClass_)), 1, rgba(255, 244, 230), Align::Left, false);
            wrapText(gfx, T((std::string("hero.story.") + std::to_string(setupClass_)).c_str()), 362, 252, 226, 0, rgba(200, 196, 226), 2);
            gfx.fill(362, 284, 230, 1, rgba(191, 244, 255, 70));
            // habilidades em lista: icone, botao e nome cortado na largura (antes eram 3 colunas sobrepostas)
            static const char* padButtons[AB_COUNT] = {"B", "X", "Y", "R1", "R2"};
            static const GameAction abActions[AB_COUNT] = {GA_ATTACK, GA_SKILL1, GA_SKILL2, GA_SPECIAL, GA_DEFEND};
            auto fitW = [&](std::string s, int maxW) {
                if (gfx.textUiWidth(s, 0) <= maxW) return s;
                while (!s.empty() && gfx.textUiWidth(s + "...", 0) > maxW) {
                    s.pop_back();
                    while (!s.empty() && (static_cast<unsigned char>(s.back()) & 0xC0) == 0x80) s.pop_back();   // nao corta UTF-8
                    if (!s.empty() && (static_cast<unsigned char>(s.back()) & 0xC0) == 0xC0) s.pop_back();
                }
                return s + "...";
            };
            for (int a = 0; a < AB_COUNT; a++) {
                int y = 292 + a * 24;
                gfx.abilityIcon(setupClass_, a, 361, y - 1, 18);
                std::string btn = input.showKeyboard() ? keyLabel(abActions[a]) : padButtons[a];
                gfx.textUi(384, y + 2, btn, 0, rgba(191, 244, 255), Align::Left, false);
                std::string name = T((std::string("hero.skill.") + std::to_string(setupClass_) + "." + std::to_string(a)).c_str());
                gfx.textUi(412, y + 2, fitW(name, 180), 0, rgba(255, 217, 119), Align::Left, false);
            }
            uiFooter(TK("hint.setup"));
            break;
        }
        case Screen::Lan: {
            uiHeader("PORTWARS · CONQUEST", T("menu.lan"));
            std::vector<std::string> it = {T("lan.create"), T("lan.browse"), T("lan.ip"), T("menu.name"), T("menu.back")};
            drawList(it, sel_, 46, 112, 350, nullptr, 44);
            uiCard(414, 104, 196, 272, 236, 0.0);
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
            else if (quickOnline_) gfx.textUi(UI_W / 2, 230, T("online.quick_wait"), 1, rgba(255, 217, 119), Align::Center, false);
            else if (disc_.rooms.empty()) gfx.textUi(UI_W / 2, 230, T("online.empty"), 1, Color{}, Align::Center, false);
            for (size_t i = 0; configured && !onlineOffline_ && i < disc_.rooms.size() && i < 8; i++) {
                const RoomInfo& r = disc_.rooms[i];
                int y = 140 + int(i) * 32;
                bool s = int(i) == sel_;
                hotItem(28, y - 5, UI_W - 56, 30, &sel_, int(i));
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
                hotItem(50, y - 6, UI_W - 100, 38, &sel_, int(i));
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
                if (owner) hotValue(x - 6, y - 6, 280, 38, &lobbySel_, i, false);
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
                if (owner && lobbySel_ == 4 + i && h) hotValue(40, y - 5, UI_W - 80, 40, &lobbySel_, 4 + i, false);   // ja escolhida: troca a equipe
                else if (owner) hotSelect(40, y - 5, UI_W - 80, 40, &lobbySel_, 4 + i);
                else if (i == session->localSlot) hotPad(40, y - 5, UI_W - 80, 40, sl.team > 0 ? P_LEFT : P_RIGHT);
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
                hotItem(UI_W / 2 - 110, 376, 220, 34, &lobbySel_, 8, false);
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
            uiCard(430, 112, 182, 220, 236, 0.0);
            gfx.glow(520, 166, 46, rgba(95, 216, 255), 55);
            gfx.sprite(gfx.uiKitTex, (UK_MODE_TRAINING % 8) * 48, (UK_MODE_TRAINING / 8) * 48, 48, 48, 484, 124, false, 245, Color{}, 0, 76, 76);
            gfx.fill(446, 208, 148, 1, rgba(191, 244, 255, 80));
            wrapText(gfx, T(sel_ == 0 ? "desc.tutorial" : sel_ == 1 ? "desc.free" : ""), 446, 224, 148, 0, rgba(220, 216, 240), 5);
            uiFooter(TK("hint.menu"));
            break;
        }
        case Screen::Stats: {
            uiHeader("PORTWARS · CONQUEST", T("menu.stats"));
            static const char* tabs[3] = {"mast.tab0", "mast.tab", "daily.tab"};
            for (int i = 0; i < 3; i++) {
                int tx = 196 + i * 138;
                hotSelect(tx, 34, 132, 28, &statsPage_, i);
                if (i == statsPage_) uiBand(tx, 36, 132, 24, rgba(255, 179, 71, 225));
                gfx.textUi(tx + 66, 41, T(tabs[i]), 0, i == statsPage_ ? rgba(15, 11, 36) : rgba(190, 184, 216), Align::Center, false);
            }
            if (statsPage_ == 2) {
                uiCard(60, 96, 520, 300, 238, 0.0);
                gfx.textUi(84, 112, T("daily.title"), 1, rgba(255, 217, 119), Align::Left, false);
                for (int i = 0; i < 3; i++) {
                    int y = 156 + i * 62;
                    DailyGoal g = dailyGoal(stats.dailyDay, i);
                    bool ok = dailyDone(stats, i);
                    gfx.fillRounded(84, y, 472, 50, 6, ok ? rgba(40, 70, 52, 230) : rgba(32, 26, 62, 230));
                    if (ok) gfx.uiKit(UK_CHECK, 94, y + 9, 32);
                    else gfx.uiKit(UK_SPARK, 94, y + 9, 32);
                    gfx.textUi(136, y + 8, dailyText(i), 0, rgba(255, 244, 230), Align::Left, false);
                    gfx.textUi(544, y + 8, "+" + std::to_string(DAILY_XP) + " XP", 0, rgba(255, 217, 119), Align::Right, false);
                    float fr = float(std::min(stats.dailyProg[i], g.need)) / float(g.need);
                    gfx.fillRounded(136, y + 32, 330, 8, 4, rgba(20, 16, 44));
                    if (fr > 0.02f) gfx.fillRounded(136, y + 32, int(330 * fr), 8, 4, ok ? rgba(120, 230, 150) : rgba(95, 216, 255));
                    gfx.textUi(544, y + 28, std::to_string(std::min(stats.dailyProg[i], g.need)) + "/" + std::to_string(g.need), 0, rgba(190, 184, 216), Align::Right, false);
                }
                gfx.textUi(84, 346, std::string(T("daily.bonus")) + "  +" + std::to_string(DAILY_BONUS_XP) + " XP", 0, rgba(191, 244, 255), Align::Left, false);
                gfx.textUi(84, 368, std::string(T("daily.streak")) + ": " + std::to_string(stats.dailyStreak) + "     " + T("daily.total") + ": " + std::to_string(stats.dailyTotal), 0, rgba(220, 216, 240), Align::Left, false);
                uiFooter(TK("hint.daily"));
                break;
            }
            if (statsPage_ == 1) {
                gfx.gradient(26, 72, 582, 264, rgba(10, 8, 24, 190), rgba(10, 8, 24, 110));
                for (int i = 0; i < CL_COUNT; i++) {
                    int x = 40 + (i / 4) * 288, y = 82 + (i % 4) * 63;
                    int xp = stats.heroXp[i], lv = masteryLevel(xp);
                    int a0 = masteryNeed(lv), a1 = lv < MASTERY_MAX ? masteryNeed(lv + 1) : a0 + 1;
                    float fr = lv >= MASTERY_MAX ? 1.f : float(xp - a0) / float(std::max(1, a1 - a0));
                    hotSelect(x - 6, y - 4, 276, 58, &mastHero_, i);
                    if (i == mastHero_) gfx.frameRounded(x - 6, y - 4, 276, 58, 6, 2, rgba(255, 179, 71));
                    if (gfx.portraits[i]) gfx.sprite(gfx.portraits[i], 0, 0, 96, 96, x, y, false, 255, Color{}, 0, 48, 48);
                    gfx.textUi(x + 58, y, T(kClassKeys[i]), 0, heroColor(i, 1), Align::Left, false);
                    gfx.textUi(x + 264, y, std::string(T("mast.level")) + " " + std::to_string(lv), 0, rgba(255, 217, 119), Align::Right, false);
                    gfx.textUi(x + 58, y + 16, T(("mast.title." + std::to_string(masteryTitle(lv))).c_str()), 0, rgba(210, 206, 232), Align::Left, false);
                    gfx.textUi(x + 264, y + 16, std::to_string(stats.heroWins[i]) + " " + T("mast.wins"), 0, rgba(170, 164, 200), Align::Right, false);
                    gfx.fillRounded(x + 58, y + 36, 206, 8, 4, rgba(40, 33, 72));
                    if (fr > 0.02f) gfx.fillRounded(x + 58, y + 36, int(206 * fr), 8, 4, heroColor(i, 1));
                }
                uiCard(26, 342, 582, 92, 238, 0.0);
                const int mh = mastHero_;
                const int owned = settings.skins[mh];
                gfx.textUi(42, 350, std::string(T("mast.color")) + "  " + T(kClassKeys[mh]) + " - " + skinName(mh, owned), 0, rgba(191, 244, 255), Align::Left, false);
                int cell = gfx.heroesV3Cell[mh];
                for (int k = 0; k < SKIN_COUNT; k++) {
                    int x = 42 + k * 94;
                    bool ok = skinUnlocked(stats, mh, k), on = owned == k;
                    if (ok) hotSelect(x - 4, 366, 90, 64, &settings.skins[mh], k);
                    if (on) gfx.frameRounded(x - 4, 368, 88, 60, 5, 2, rgba(255, 179, 71));
                    SDL_Texture* st = gfx.heroSkin(mh, k);
                    if (st && cell > 0) gfx.sprite(st, 0, 0, cell, cell, x + 8, 366, false, ok ? 255 : 110, ok ? Color{} : rgba(90, 84, 120), 0, 64, 64);
                    if (!ok) gfx.textUi(x + 42, 412, std::string(T("mast.lv")) + " " + std::to_string(k * 2), 0, rgba(230, 224, 250), Align::Center, true);
                }
                uiFooter(TK("hint.mast"));
                break;
            }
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
            uiCard(350, 78, 258, 346, 238, 0.0);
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
            hotPad(360, 384, 244, 34, P_RIGHT);
            uiFooter(TK("hint.stats"));
            break;
        }
        case Screen::Settings: {
            static const char* tabKeys[] = {"ui.tab.audio", "ui.tab.video", "ui.tab.game", "ui.tab.access"};
            static const int tabIcons[] = {UK_KEY_A, UK_SLIDER_KNOB, UK_MODE_CASTLE, UK_KEY_L};
            uiHeader("PORTWARS · CONQUEST", T("menu.settings"));
            for (int i = 0; i < 4; i++) {
                int x = 36 + i * 146;
                bool s = i == settingsTab_;
                hotSelect(x, 70, 138, 34, &settingsTab_, i);
                if (s) uiBand(x, 72, 138, 30, rgba(255, 179, 71, 225));
                else gfx.textUi(x + 69, 79, T(tabKeys[i]), 0, rgba(154, 147, 184, 220), Align::Center, false);
                if (s) gfx.textUi(x + 69, 79, T(tabKeys[i]), 0, rgba(15, 11, 36), Align::Center, false);
                (void)tabIcons;
            }
            gfx.gradient(32, 116, 332, 326, rgba(10, 8, 24, 165), rgba(10, 8, 24, 60));
            gfx.fill(32, 116, 3, 326, rgba(95, 216, 255, 115));
            gfx.fill(32, 116, 58, 2, rgba(255, 179, 71, 205));
            uiCard(382, 116, 226, 326, 238, 0.0);
            int cnt = kSetCount[settingsTab_];
            int rowH = cnt > 6 ? 37 : 42;
            auto onoff = [](bool b) { return std::string(T(b ? "set.on" : "set.off")); };
            static const char* cosKeys[4] = {"cos.none", "cos.crown", "cos.cape", "cos.plume"};
            for (int r = 0; r < cnt; r++) {
                int row = kSetRows[settingsTab_][r];
                int y = 132 + r * rowH;
                bool s = r == settingsRow_;
                static const char* rowKeys[20] = {"set.lang", "set.music", "set.sfx", "set.quality", "set.particles", "set.parallax",
                                                  "set.fps", "set.shake", "set.cosmetic", "set.online_server", "set.controls", "menu.back",
                                                  "set.scale", "set.fullscreen", "set.hudhints", "set.rumble", "set.bigtext",
                                                  "set.reduceflash", "set.restore", "set.wasd"};
                std::string label = T(rowKeys[row]);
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
                    case 9: value = onlineServerAddr().empty() ? T("online.not_set") : onlineServerAddr().substr(0, 18); break;
                    case 12: value = T(settings.scaleFill ? "set.scale_fill" : "set.scale_int"); break;
                    case 13: value = onoff(fullscreen_); break;
                    case 14: value = onoff(settings.hudHints); break;
                    case 15: value = onoff(settings.rumble); break;
                    case 16: value = onoff(settings.bigText); break;
                    case 17: value = onoff(settings.reduceFlashes); break;
                    case 19: value = onoff(settings.wasd); break;
                    default: break;
                }
                bool toggle = row == 4 || row == 5 || row == 7 || (row >= 13 && row <= 17) || row == 19;
                if (row == 1 || row == 2) { hotSelect(44, y - 3, 110, rowH - 1, &settingsRow_, r); hotValue(160, y - 3, 196, rowH - 1, &settingsRow_, r); }
                else if (row == 9 || row == 10 || row == 11 || row == 13 || row == 18) hotItem(44, y - 3, 312, rowH - 1, &settingsRow_, r);
                else hotValue(44, y - 3, 312, rowH - 1, &settingsRow_, r);
                uiListItem(50, y, 296, 32, label, s, -1, false);
                if (!value.empty()) {
                    if (row == 1 || row == 2) {
                        int vw = 128, v = std::atoi(value.c_str());
                        // barra e percentual separados (o numero nao encosta mais na barra)
                        int vx = 168;
                        gfx.fillRounded(vx, y + 13, vw, 7, 3, rgba(27, 22, 64, 255));
                        gfx.fillRounded(vx, y + 13, vw * v / 100, 7, 3, rgba(255, 179, 71, 235));
                        gfx.fill(vx + vw * v / 100 - 2, y + 11, 4, 11, rgba(255, 244, 230));
                        gfx.textUi(346, y + 6, value, 0, rgba(191, 244, 255), Align::Right, false);
                    } else if (toggle) {
                        bool on = value == T("set.on");
                        int ti = UK_TOGGLE_ON + (on ? 0 : -1);
                        gfx.sprite(gfx.uiKitTex, (ti % 8) * 48, (ti / 8) * 48, 48, 48, 298, y - 1, false, 255, Color{}, 0, 48, 32);
                    } else if (row == 6) {
                        gfx.textUi(318, y + 6, value, 0, rgba(191, 244, 255), Align::Center, false);
                    } else {
                        gfx.textUi(346, y + 6, value, 0, rgba(191, 244, 255), Align::Right, false);
                    }
                }
                if (s) {
                    gfx.fill(50, y + 30, 296, 1, rgba(255, 179, 71, 120));
                    gfx.sprite(gfx.uiKitTex, (UK_ARROW_L % 8) * 48, 0, 48, 48, 44, y + 4, false, 180, Color{}, 0, 16, 16);
                }
            }
            // painel da direita: explica o item selecionado
            int ic = tabIcons[settingsTab_];
            gfx.sprite(gfx.uiKitTex, (ic % 8) * 48, (ic / 8) * 48, 48, 48, 471, 132, false, 230, Color{}, 0, 48, 48);
            int curRow = kSetRows[settingsTab_][std::min(settingsRow_, cnt - 1)];
            static const char* rowKeys2[20] = {"set.lang", "set.music", "set.sfx", "set.quality", "set.particles", "set.parallax",
                                               "set.fps", "set.shake", "set.cosmetic", "set.online_server", "set.controls", "menu.back",
                                               "set.scale", "set.fullscreen", "set.hudhints", "set.rumble", "set.bigtext",
                                               "set.reduceflash", "set.restore", "set.wasd"};
            gfx.textUi(495, 192, T(rowKeys2[curRow]), 1, rgba(255, 217, 119), Align::Center, false);
            gfx.fill(400, 220, 190, 1, rgba(191, 244, 255, 80));
            wrapText(gfx, T(("set.desc." + std::to_string(curRow)).c_str()), 400, 234, 190, 0, rgba(220, 216, 240), 6);
            uiFooter(TK("hint.settings"));
            break;
        }
        case Screen::Controls: {
            static const char* acts[GA_COUNT] = {"act.jump", "act.attack", "act.skill1", "act.skill2", "act.special", "act.defend",
                                                 "act.interact", "act.menu", "act.pause", "act.map", "act.dash"};
            uiHeader("PORTWARS · CONQUEST", T("set.controls"));
            uiCard(32, 76, UI_W - 64, 358, 238, 0.0);
            for (int i = 0; i < GA_COUNT + 2; i++) {
                int y = 90 + i * 26;
                bool s = i == sel_;
                hotItem(46, y - 2, 540, 26, &sel_, i);
                std::string label = i < GA_COUNT ? T(acts[i]) : T(i == GA_COUNT ? "ctl.reset" : "menu.back");
                std::string value;
                if (i < GA_COUNT) {
                    if (remapIndex_ == i) value = T("ctl.press");
                    else if (settings.buttons[i] < 0) value = T("ctl.double_tap");   // dash sem botao: toque duplo
                    else value = buttonName(settings.buttons[i]);
                }
                uiListItem(54, y, 520, 22, label, s, -1, true);
                if (!value.empty()) {
                    int gw = gfx.textUiWidth(value, 0) + 8;
                    drawButtonGlyph(566 - gw, y + 2, value);
                }
            }
            uiFooter(TK("hint.controls"));
            break;
        }
        case Screen::HeroSelect:
            drawHeroSelect();
            break;
        case Screen::LangSelect: {
            uiHeader("PORTWARS · CONQUEST", T("first.lang_title"));
            std::vector<std::string> it = {"Português (Brasil)", "English"};
            drawList(it, sel_, 60, 150, 300, nullptr, 50);
            uiFooter(TK("hint.menu"));
            break;
        }
        case Screen::TutorialAsk: {
            uiHeader("PORTWARS · CONQUEST", T("first.tut_title"));
            uiCard(352, 110, 252, 200, 238, 0.0);
            gfx.sprite(gfx.uiKitTex, (UK_MODE_TRAINING % 8) * 48, (UK_MODE_TRAINING / 8) * 48, 48, 48, 454, 128, false, 245, Color{}, 0, 48, 48);
            wrapText(gfx, T("first.tut_desc"), 370, 196, 216, 1, rgba(220, 216, 240), 5);
            std::vector<std::string> it = {T("first.yes"), T("first.no")};
            drawList(it, sel_, 60, 150, 260, nullptr, 50);
            uiFooter(TK("hint.menu"));
            break;
        }
        case Screen::Credits: {
            uiHeader("PORTWARS · CONQUEST", T("menu.credits"));
            uiCard(72, 76, UI_W - 144, 360, 238, 0.0);
            // "#" = titulo de secao
            const char* lines[] = {"#cred.sec.game", "cred.1", "cred.2", "cred.3", "cred.7", "",
                                   "#cred.sec.heroes", "cred.lord.0", "cred.lord.1", "cred.lord.2", "cred.lord.3", "cred.lord.4",
                                   "cred.lord.5", "cred.lord.6", "cred.lord.7", "",
                                   "#cred.sec.tech", "cred.4", "cred.5", "cred.6", "",
                                   "#cred.sec.thanks", "cred.8", "cred.9"};
            int total = 0;
            for (auto* l : lines) total += l[0] == '#' ? 30 : l[0] ? 20 : 14;
            float span = float(total + 360);
            float off = std::fmod(creditsScroll_, span);
            SDL_Rect clip{72, 84, UI_W - 144, 344};
            SDL_RenderSetClipRect(gfx.r(), &clip);
            int y = 84 + 344 - int(off);
            for (auto* l : lines) {
                if (l[0] == '#') {
                    gfx.textUi(UI_W / 2, y + 6, T(l + 1), 1, rgba(255, 217, 119), Align::Center, false);
                    gfx.fill(UI_W / 2 - 24, y + 26, 48, 1, rgba(255, 179, 71, 180));
                    y += 30;
                } else if (l[0]) { gfx.textUi(UI_W / 2, y, T(l), 0, rgba(220, 216, 240), Align::Center, false); y += 20; }
                else y += 14;
            }
            SDL_RenderSetClipRect(gfx.r(), nullptr);
            uiFooter(TK("hint.back"));
            break;
        }
        default: break;
    }
}
