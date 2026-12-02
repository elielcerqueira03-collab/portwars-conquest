// PortWars: Conquest - aplicacao: telas, sessao de jogo, interface e laco principal
#pragma once
#include <atomic>
#include <memory>
#include <memory>
#include <string>
#include <vector>

#include "audio/audio.h"
#include "core/paths.h"
#include "input/input.h"
#include "net/session.h"
#include "rendering/gfx.h"
#include "rendering/world_render.h"
#include "save/save.h"

enum class Screen { Title, Main, Play, Modes, TutorialEnd, Report, Setup, HeroSelect, Lan, Online, Browse, IpEntry, NameEntry, OnlineName, ServerEntry,
                    Lobby, Connecting, Game, Results, Training, Stats, Settings, Controls, Credits,
                    LangSelect, TutorialAsk };

// Teclado virtual navegavel pelo direcional (nome do jogador, IP e endereco do servidor)
struct VKeyboard {
    std::string text, title;
    int maxLen = 15;
    bool ipMode = false, hostMode = false, done = false, cancelled = false;
    int row = 0, col = 0;
    void open(const std::string& title, const std::string& initial, int maxLen, bool ip, bool host = false);
    void update(Input& in, Audio& au);
    void draw(Gfx& g) const;
    bool hit(int x, int y, int& r, int& c) const;   // tecla sob o ponto (coordenadas da janela de 640)
};

struct FeedLine { std::string text; Color color; float time; };

class App {
public:
    int run(int argc, char** argv);

    // subsistemas
    Paths paths;
    Settings settings;
    Stats stats;
    Content content;
    Gfx gfx;
    Audio audio;
    Input input;
    WorldRenderer wr;
    std::unique_ptr<Session> session;

private:
    // ---- geral (app.cpp)
    bool init(int argc, char** argv);
    void shutdown();
    void frame(float dt);
    void drawTransition();
    void go(Screen s);
    void beginLoading(GameMode mode, const std::string& mapId);
    void toast(const std::string& text, float secs = 2.5f);
    void applySettings();
    void saveAll();
    void leaveSession();
    HostSession* host() const { return dynamic_cast<HostSession*>(session.get()); }
    ClientSession* client() const { return dynamic_cast<ClientSession*>(session.get()); }
    // texto com variante "_kb" quando o jogador usa teclado
    const char* TK(const char* key) const;
    std::string playerName() const { return settings.name.empty() ? std::string("Jogador") : settings.name; }

    // ---- mouse e toque (pointer.cpp): cada tela registra suas areas clicaveis ao desenhar
    enum HotKind { HK_ITEM, HK_VALUE, HK_PAD, HK_PICK, HK_SELECT };
    struct Hot { int x, y, w, h; HotKind kind; int* sel; int val; Pad pad; bool hover; };
    std::vector<Hot> hots_;
    void hotItem(int x, int y, int w, int h, int* sel, int val, bool hover = true) { hots_.push_back({x + DRAW_OX, y, w, h, HK_ITEM, sel, val, P_A, hover}); }
    void hotValue(int x, int y, int w, int h, int* sel, int val, bool hover = true) { hots_.push_back({x + DRAW_OX, y, w, h, HK_VALUE, sel, val, P_A, hover}); }
    void hotPick(int x, int y, int w, int h, int* sel, int val) { hots_.push_back({x + DRAW_OX, y, w, h, HK_PICK, sel, val, P_A, false}); }     // 1o clique escolhe, 2o confirma
    void hotSelect(int x, int y, int w, int h, int* sel, int val) { hots_.push_back({x + DRAW_OX, y, w, h, HK_SELECT, sel, val, P_A, false}); } // so escolhe
    void hotPad(int x, int y, int w, int h, Pad p) { hots_.push_back({x + DRAW_OX, y, w, h, HK_PAD, nullptr, 0, p, false}); }
    void updatePointer();
    void updateTouch();
    void drawTouch();
    bool touchPlaying() const;
    bool vkScreen() const { return screen_ == Screen::IpEntry || screen_ == Screen::NameEntry || screen_ == Screen::OnlineName || screen_ == Screen::ServerEntry; }
    int respawnClick_ = -1;
    int statsPage_ = 0;
    float aimT_ = 0.f, bossMusicT_ = 0.f;
    int aimDir_ = 0;
    bool cursorOn_ = true;
    // ---- menus (menus.cpp)
    void updateMenus(float dt);
    void drawMenus();
    void drawBackdrop(float dt);
    bool listNav(int& sel, int count);
    void drawList(const std::vector<std::string>& items, int sel, int x, int y, int w, const std::vector<std::string>* values = nullptr, int rowH = 34);
    // componentes da interface v2 (painel de vidro, faixa inclinada com mola, cabecalho e rodape)
    static float easeOut(float t);
    static float easeIn(float t);
    static float easeOutBack(float t);
    void uiPanel(int x, int y, int w, int h, Uint8 alpha = 235, bool accent = false);
    void uiCard(int x, int y, int w, int h, Uint8 alpha = 242, double angle = -2.0);
    void uiBand(int x, int y, int w, int h, Color c = rgba(255, 179, 71, 235));
    void uiListItem(int x, int y, int w, int h, const std::string& label, bool sel, int icon = -1, bool compact = false);
    void uiHeader(const std::string& kicker, const std::string& title);
    void uiFooter(const std::string& text);
    int drawButtonGlyph(int x, int y, const std::string& label);
    void drawTitleScene();
    void drawHeroSelect();
    void drawLoading();
    void startLocalMatch(GameMode mode, const std::string& mapId, Difficulty diff, int timeLimit, int cls, bool tutorial, bool arenaBots = false);
    void createLanRoom();
    bool onlineTarget(std::string& host, uint16_t& port) const;
    std::string onlineServerAddr() const;  // config do jogador ou, se vazia, o padrao de data/online.json
    void createOnlineRoom();
    bool joinRoom(const std::string& hostAddr, uint16_t port);
    std::vector<std::string> mapsFor(GameMode m) const;
    // estreia: modos e mapas escondidos em data/launch.json
    bool modeVisible(GameMode m) const;
    std::vector<GameMode> roomModes() const;      // modos de sala (rede local e online)
    std::vector<GameMode> customModes() const;    // modos de "Partida personalizada"
    std::vector<int> mainItems() const;
    std::vector<int> playItems() const;
    std::string skinName(int cls, int skin) const;
    std::string dailyText(int i) const;
    void drawDaily(int x, int y, int w);
    int mastHero_ = 0;
    void loadLaunchConfig();
    void openCustom();
    // o botao Online so aparece com servidor respondendo (consulta em segundo plano)
    void checkOnline(float dt);
    void hint(const std::string& s);

    // ---- partida (hud.cpp)
    void enterGame();
    void updateGame(float dt);
    void drawGame();
    void drawHud();
    void drawRadial();
    void drawShop();
    void updateShop(const SnapHero& h, bool arena);
    int shopSel_ = 0;   // item (linha * 3 + nivel) ou 100 + espaco da mochila
    void drawScoreboard(bool full);
    void drawRespawn();
    void drawPause();
    void drawResults();
    void updateResults(float dt);
    void drawTutorial();
    void updateTutorial();
    void handleFeed();
    void recordMatchStats();
    bool buildPreview(int type, float& gx, float& gy, int& failKey) const;
    std::string heroName(int slot) const;
    std::string teamName(int team) const;

    Screen screen_ = Screen::Title, prevScreen_ = Screen::Title;
    float time_ = 0, screenTime_ = 0;
    // interface v2: transicoes, carregamento e animacao dos componentes
    bool transActive_ = false;
    float transT_ = 1.f;
    float loading_ = 0.f;
    std::string loadingMap_, loadingMode_, loadingTip_;
    float uiSelPos_ = 0.f, uiSelVel_ = 0.f, uiCardPos_ = 0.f;
    int settingsTab_ = 0, settingsRow_ = 0;
    float pauseAnim_ = 0.f;
    bool running_ = true;
    std::string toast_;
    float toastTime_ = 0;
    std::string fatal_;
    bool fullscreen_ = false;
    std::string screenshotPath_;
    int screenshotFrames_ = -1;
    std::string autoMode_, demoMap_, initialScreen_;
    int forcedHero_ = -1;
    bool firstRun_ = false;      // config.json inexistente: primeira execucao
    bool hadConfig_ = false;
    float creditsScroll_ = 330.f;   // comeca com o primeiro bloco ja visivel
    Screen settingsReturn_ = Screen::Main, controlsReturn_ = Screen::Settings, heroReturn_ = Screen::Setup;
    bool inPauseMenu_ = false;   // Configuracoes/Controles abertos pela pausa (partida local congelada)
    int heroSel_ = 0, prevSetupSel_ = 0;
    int pauseConfirm_ = -1;      // >= 0: caixa "sair da partida?" aberta (0 = nao, 1 = sim)
    float objPulse_ = 0.f, defendT_ = 0.f;   // defendT_: alerta de castelo atacado (linha de objetivo)
    bool pauseScore_ = false;
    void setFullscreen(bool on);

    // menus
    int sel_ = 0;
    GameMode setupMode_ = GameMode::CastleWar;
    int setupMap_ = 0, setupTime_ = 1, setupDiff_ = 1, setupClass_ = 0;
    bool setupForLan_ = false, setupForOnline_ = false;
    bool onlineFlow_ = false, onlineOffline_ = false;
    std::string defaultServer_;
    int onlineMisses_ = 0;
    std::string onlineRoomName_;
    VKeyboard vk_;
    DiscoveryClient disc_;
    double discPing_ = 0;
    int lobbySel_ = 0;
    int localTeam_ = 0, localClass_ = 0;
    bool localReady_ = false;
    int remapIndex_ = -1;
    std::vector<std::string> localIps_;

    // partida
    LocalInput local_;
    bool paused_ = false;
    int pauseSel_ = 0;
    bool radialOpen_ = false;
    int radialPage_ = 0, radialSel_ = -1;
    // anda na grade de herois 4 x 2 sem dar a volta; um eixo por toque
    static int gridMove(int i, int dx, int dy) {
        int col = i % 4, row = i / 4;
        if (dx) col = std::max(0, std::min(3, col + dx));
        else row = std::max(0, std::min(1, row + dy));
        return row * 4 + col;
    }
    int respawnClass_ = 0, respawnSpawn_ = 0;
    float resultTimer_ = 0;
    bool statsRecorded_ = false;
    int resultsSel_ = 0;
    std::vector<FeedLine> feed_;
    bool tutorial_ = false;
    bool tutHero_ = false;       // a escolha de heroi aberta agora e a do tutorial
    int playAfterHero_ = 0;      // 1 Arena, 2 Castelos: comeca a partida depois de escolher o heroi
    int tutClass_ = 0;
    std::vector<std::string> hiddenModes_, hiddenMaps_;
    struct OnlineProbe { std::atomic<int> state{0}; std::atomic<bool> busy{false}; };   // 0 nao sei, 1 no ar, 2 fora do ar
    std::shared_ptr<OnlineProbe> probe_ = std::make_shared<OnlineProbe>();
    float probeT_ = 0;
    bool onlineShown_ = false;
    bool quickRoom_ = false;        // sala criada pelo Online rapido: comeca sozinha quando os bots completam
    float quickStart_ = 0;
    bool quickOnline_ = false;   // Jogar online agora: entra na primeira sala aberta ou cria uma
    void startTutorial(int cls);
    void openTutorialHero(Screen back);
    void finishTutorial();
    const char* musicFor(const std::string& mapId, GameMode m) const;
    int tutStep_ = 0;
    float tutTimer_ = 0;
    float tutStartX_ = 0;
    bool offlinePausable_ = false;
    int lastAlive_ = -1;
    float fpsAcc_ = 0;
    int fpsFrames_ = 0, fpsShown_ = 0;
    bool showFps_ = false;
};
