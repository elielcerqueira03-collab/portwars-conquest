#include "app.h"
#include "game/sim.h"
#include "core/crash.h"
#include "portwars/version.h"
#include <SDL.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>

#include "core/loc.h"
#include "core/log.h"
#include "net/net.h"
#include "net/online.h"

bool App::init(int argc, char** argv) {
    std::string dataArg, saveArg;
#ifdef __SWITCH__
    bool wantFull = true;
#else
    bool wantFull = std::getenv("PORTWARS_FULLSCREEN") != nullptr;
#endif
    for (int i = 1; i < argc; i++) {
        std::string a = argv[i];
        auto val = [&]() { return i + 1 < argc ? std::string(argv[++i]) : std::string(); };
        if (a == "--data") dataArg = val();
        else if (a == "--save") saveArg = val();
        else if (a == "--fullscreen") wantFull = true;
        else if (a == "--windowed") wantFull = false;
        else if (a == "--screenshot") screenshotPath_ = val();
        else if (a == "--demo") autoMode_ = val();
        else if (a == "--map") demoMap_ = val();
        else if (a == "--screen") initialScreen_ = val();
        else if (a == "--hero") {
            std::string v = val();
            int c = std::atoi(v.c_str());
            if (c >= 0 && c < CL_COUNT) forcedHero_ = c;
            else logWarn("heroi invalido em --hero: %s", v.c_str());
        }
        else if (a == "--fps") showFps_ = true;
    }
    paths = resolvePaths(dataArg, saveArg);
    logInit(joinPath(paths.save, "log.txt"));
    logInfo("PortWars: Conquest - dados em %s, gravacao em %s", paths.base.c_str(), paths.save.c_str());
    crashInit(paths.save, PORTWARS_VERSION, SDL_GetPlatform());
    std::string warn;
    hadConfig_ = fileExists(joinPath(paths.save, "config.json"));
    loadSave(paths.save, settings, stats, warn);
    if (!warn.empty()) { logWarn("%s", warn.c_str()); toast_ = warn; toastTime_ = 4; }
    gLoc.load(paths.base, settings.lang);
    std::string err;
    if (!content.load(paths.base, err)) { logError("dados: %s", err.c_str()); fatal_ = err; }
    defaultServer_ = loadDefaultServer(paths.base);
    if (!defaultServer_.empty()) logInfo("servidor online padrao: %s", defaultServer_.c_str());

#ifdef SDL_HINT_WINDOWS_DPI_AWARENESS
    SDL_SetHint(SDL_HINT_WINDOWS_DPI_AWARENESS, "permonitorv2");   // sem isso o Windows amplia a janela e borra (tela em 125%, 150%...)
#endif
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMECONTROLLER | SDL_INIT_JOYSTICK) != 0) {
        logError("SDL_Init: %s", SDL_GetError());
        return false;
    }
    // mapeamentos extras de controle, se existirem (o PortMaster define SDL_GAMECONTROLLERCONFIG)
    std::string db = joinPath(paths.base, "gamecontrollerdb.txt");
    if (fileExists(db)) SDL_GameControllerAddMappingsFromFile(db.c_str());
    fullscreen_ = wantFull;
    if (!gfx.init(paths.base, fullscreen_, true, err, !screenshotPath_.empty())) { logError("video: %s", err.c_str()); return false; }
    SDL_ShowCursor(fullscreen_ ? SDL_DISABLE : SDL_ENABLE);
    audio.init(paths.base);
    input.init(&settings);
    applySettings();
    netInit();
    loadLaunchConfig();
    if (!crashRead(paths.save).empty()) toast(T("crash.found"), 7);
    localIps_ = localAddresses();
    if (!fatal_.empty()) return true;
    if (!initialScreen_.empty()) {
        if (initialScreen_ == "title") go(Screen::Title);
        else if (initialScreen_ == "main") go(Screen::Main);
        else if (initialScreen_ == "play") go(Screen::Play);
        else if (initialScreen_ == "modes") go(Screen::Modes);
        else if (initialScreen_ == "report") go(Screen::Report);
        else if (initialScreen_ == "tutorialend") go(Screen::TutorialEnd);
        else if (initialScreen_ == "tutorial") startTutorial(forcedHero_ >= 0 ? forcedHero_ : 0);
        else if (initialScreen_ == "setup") {
            go(Screen::Setup);
            if (forcedHero_ >= 0) setupClass_ = forcedHero_;
            sel_ = 3;
        } else if (initialScreen_ == "heroselect") {
            go(Screen::HeroSelect);
            heroSel_ = forcedHero_ >= 0 ? forcedHero_ : 0;
            prevSetupSel_ = 3;
        } else if (initialScreen_ == "firstrun") go(Screen::LangSelect);
        else if (initialScreen_ == "tutorialask") go(Screen::TutorialAsk);
        else if (initialScreen_ == "lan") go(Screen::Lan);
        else if (initialScreen_ == "online") go(Screen::Online);
        else if (initialScreen_ == "training") go(Screen::Training);
        else if (initialScreen_ == "stats") go(Screen::Stats);
        else if (initialScreen_ == "settings") go(Screen::Settings);
        else if (initialScreen_ == "controls") go(Screen::Controls);
        else if (initialScreen_ == "credits") go(Screen::Credits);
        else if (initialScreen_ == "loading") { go(Screen::Main); beginLoading(GameMode::CastleWar, "vale"); }
        else if (initialScreen_ == "pause") autoMode_ = "castle";
        else logWarn("tela invalida em --screen: %s", initialScreen_.c_str());
    }
    // a abertura inicial nao precisa de cortina: a propria cena faz a entrada
    transActive_ = false;
    transT_ = 1.f;
    if (!autoMode_.empty()) {
        // modo demonstracao (capturas de tela e teste visual): partida local so com bots
        GameMode m = autoMode_ == "ffa" ? GameMode::FourKingdoms : autoMode_ == "arena" ? GameMode::Arena : GameMode::CastleWar;
        std::string map = m == GameMode::FourKingdoms ? "ruinas" : m == GameMode::Arena ? "arena" : "vale";
        if (!demoMap_.empty()) {
            if (content.find(demoMap_)) map = demoMap_;
            else logWarn("mapa invalido em --map: %s", demoMap_.c_str());
        }
        int cls = forcedHero_ >= 0 ? forcedHero_ : CL_ELYEL;
        startLocalMatch(m, map, Difficulty::Normal, 10, cls, false, m == GameMode::Arena);
        if (host()) host()->sim.setBot(0, true);
    }
    if (initialScreen_ == "pause" && screen_ == Screen::Game) {
        paused_ = true;
        pauseAnim_ = 0.f;
    }
    return true;
}

void App::shutdown() {
    leaveSession();
    saveAll();
    disc_.stop();
    netShutdown();
    audio.shutdown();
    gfx.shutdown();
    SDL_Quit();
    logShutdown();
}

void App::setFullscreen(bool on) {
    fullscreen_ = on;
    if (SDL_Window* w = gfx.window()) SDL_SetWindowFullscreen(w, on ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);
    SDL_ShowCursor(on ? SDL_DISABLE : SDL_ENABLE);
}

void App::applySettings() {
    audio.setVolumes(settings.musicVol, settings.sfxVol);
    wr.parts.limit = settings.lowQuality ? 120 : (settings.particles ? Particles::MAX : 60);
    gfx.setScaleFill(settings.scaleFill);
    wr.fx.reduceFlashes = settings.reduceFlashes;
}

void App::saveAll() {
    if (!saveSettings(paths.save, settings)) logWarn("nao foi possivel gravar config.json");
    if (!saveStats(paths.save, stats)) logWarn("nao foi possivel gravar stats.json");
}

const char* App::TK(const char* key) const {
    if (input.showKeyboard()) {
        std::string kb = std::string(key) + "_kb";
        if (gLoc.has(kb)) return gLoc.get(kb).c_str();
    }
    return T(key);
}

void App::toast(const std::string& t, float secs) {
    toast_ = t;
    toastTime_ = secs;
}

void App::go(Screen s) {
    prevScreen_ = screen_;
    screen_ = s;
    inPauseMenu_ = session && paused_ && (s == Screen::Settings || s == Screen::Controls);
    crashNote(("tela " + std::to_string(int(s))).c_str());
    screenTime_ = 0;
    sel_ = 0;
    if (s == Screen::Main || s == Screen::Play) onlineShown_ = !settings.onlineServer.empty() || probe_->state == 1;
    uiSelPos_ = 0.f;
    uiCardPos_ = 0.f;
    settingsTab_ = 0;
    settingsRow_ = 0;
    if (loading_ <= 0.f && prevScreen_ != s) { transActive_ = true; transT_ = 0.f; }
    else { transActive_ = false; transT_ = 1.f; }
    if (s == Screen::Game) pauseAnim_ = 0.f;
    if (s == Screen::Browse) { disc_.rooms.clear(); disc_.start(uint16_t(settings.discoveryPort)); discPing_ = 0; }
    else if (s == Screen::Online) {
        disc_.rooms.clear();
        std::string h; uint16_t p = PW_MASTER_PORT;
        onlineMisses_ = 0;
        if (onlineTarget(h, p)) { disc_.startTarget(h, p); discPing_ = 0; onlineOffline_ = false; }
        else { disc_.stop(); onlineOffline_ = false; toast(T("online.no_server"), 4); }
    }
    else disc_.stop();
    if (s == Screen::Game) { if (prevScreen_ != Screen::Settings && prevScreen_ != Screen::Controls) audio.music(session ? musicFor(session->lobby.mapId, session->lobby.mode) : "battle"); }
    else if (s != Screen::Results && !inPauseMenu_) audio.music("title");
}

void App::beginLoading(GameMode mode, const std::string& mapId) {
    loading_ = 0.65f;   // nunca pisca: minimo 0,6 s
    crashNote((std::string("partida ") + modeMapTag(mode) + " " + mapId).c_str());
    const Map* mp = content.find(mapId);
    loadingMap_ = mp ? T(mp->nameKey.c_str()) : mapId;
    loadingMode_ = T(modeKey(mode));
    static const char* tips[] = {"ui.loading.tip.0", "ui.loading.tip.1", "ui.loading.tip.2", "ui.loading.tip.3", "ui.loading.tip.4"};
    loadingTip_ = T(tips[size_t(SDL_GetTicks() / 1000) % 5]);
}

void App::drawTransition() {
    if (!transActive_) return;
    float t = transT_;
    // ease-in na entrada e ease-out na saida da cortina
    float e = t < 0.5f ? 4.f * t * t * t : 1.f - std::pow(-2.f * t + 2.f, 3.f) / 2.f;
    gfx.transitionCurtain(e, rgba(15, 11, 36, 255));
}

std::string App::onlineServerAddr() const {
    return settings.onlineServer.empty() ? defaultServer_ : settings.onlineServer;
}

bool App::onlineTarget(std::string& host, uint16_t& port) const {
    std::string addr = onlineServerAddr();
    if (addr.empty()) return false;
    size_t sep = addr.rfind(':');
    if (!parseHostPort(addr, host, port)) return false;
    if (sep == std::string::npos) port = PW_MASTER_PORT;
    return true;
}

void App::leaveSession() {
    if (session) {
        if (HostSession* h = host()) h->shutdown();
        session.reset();
    }
    radialOpen_ = paused_ = false;
    onlineFlow_ = false;
    tutorial_ = false;
    wr.ghost.on = false;
}

void App::frame(float dt) {
    time_ += dt;
    // desenvolvimento: PW_CRASH=1 derruba o jogo depois de 1 s (testa o relatorio de falha)
    static const bool crashTest = std::getenv("PW_CRASH") != nullptr;
    if (crashTest && time_ > 1.0) { volatile int* bad = nullptr; *bad = 1; }
    screenTime_ += dt;
    if (toastTime_ > 0) toastTime_ -= dt;
    if (transActive_) {
        transT_ += dt / 0.35f;
        if (transT_ >= 1.f) { transT_ = 1.f; transActive_ = false; }
    }
    if (loading_ > 0.f) {
        hots_.clear();
        loading_ -= dt;
        drawLoading();
        if (transActive_) drawTransition();
        return;
    }
    updatePointer();
    if (screen_ == Screen::Game || screen_ == Screen::Results) {
        if (screen_ == Screen::Game) updateGame(dt);
        else updateResults(dt);
        if (!running_) return;
        drawGame();
        if (screen_ == Screen::Results) {
            gfx.beginCentered(); drawResults(); gfx.endCentered();
        }
    } else {
        // sessao de rede continua rodando nas telas de lobby/conexao
        // (Configuracoes/Controles abertos pela pausa de uma partida local: a simulacao fica congelada)
        if (session && !(inPauseMenu_ && offlinePausable_)) {
            LocalInput idle;
            session->update(dt, idle);
            if (session->matchStarted) { session->matchStarted = false; enterGame(); }
            if (session && session->phase == Session::Phase::Closed && screen_ != Screen::Main) {
                std::string why = session->closeReason;
                leaveSession();
                go(Screen::Main);
                toast(T(why.empty() ? "net.host_lost" : why.c_str()), 4);
            }
        }
        // Configuracoes/Controles abertos pela pausa: a partida congelada fica visivel atras
        if (inPauseMenu_ && session && session->map) {
            const Snapshot& v = session->view();
            gfx.beginWorld();
            wr.draw(gfx, v, content.bal, session->localSlot, time_, settings.parallax && !settings.lowQuality);
            gfx.endWorld(wr.shakeX(), wr.shakeY());
            wr.drawOverlay(gfx, v, session->localSlot);
            gfx.fill(0, 0, UI_W, UI_H, rgba(10, 8, 24, 150));
        } else {
            drawBackdrop(dt);
        }
        updateMenus(dt);
        if (!running_) return;
        gfx.beginCentered();   // menus foram desenhados para 640x480 (centralizados na tela larga)
        drawMenus();
        gfx.endCentered();
    }
    if (toastTime_ > 0 && !toast_.empty()) {
        int w = gfx.textUiWidth(toast_, 0) + 28;
        int y = 424;
        gfx.shadowRounded(UI_W / 2 - w / 2, y, w, 28, 7, 4, 120);
        gfx.fillRounded(UI_W / 2 - w / 2, y, w, 28, 7, rgba(18, 12, 38, 235));
        gfx.frameRounded(UI_W / 2 - w / 2, y, w, 28, 7, 1, rgba(255, 179, 71, 190));
        gfx.textUi(UI_W / 2, y + 8, toast_, 0, rgba(255, 240, 210), Align::Center);
    }
    if (transActive_) drawTransition();
    if (showFps_) {
        fpsAcc_ += dt; fpsFrames_++;
        if (fpsAcc_ >= 1) { fpsShown_ = fpsFrames_; fpsFrames_ = 0; fpsAcc_ = 0; }
        gfx.textUi(UI_W - 6, UI_H - 16, std::to_string(fpsShown_) + " FPS", 0, rgba(200, 255, 200), Align::Right, false);
    }
}

int App::run(int argc, char** argv) {
    if (!init(argc, argv)) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "PortWars: Conquest", "Falha ao iniciar o video. Veja log.txt.", nullptr);
        return 1;
    }
    Uint64 freq = SDL_GetPerformanceFrequency();
    Uint64 last = SDL_GetPerformanceCounter();
    int frameCount = 0;
    while (running_) {
        Uint64 now = SDL_GetPerformanceCounter();
        float dt = float(double(now - last) / double(freq));
        last = now;
        if (dt > 0.1f) dt = 0.1f;
        if (std::getenv("PW_REC")) dt = 1.f / 60.f;
        input.beginFrame();
        SDL_Event e;
        // desenvolvimento: PW_TOUCH="quadro:x:y:duracao,..." encosta um dedo (janela 640x480)
        if (const char* tp = std::getenv("PW_TOUCH"))
            for (const char* p = tp; p && *p;) {
                int fr = 0, tx = 0, ty = 0, du = 1;
                if (std::sscanf(p, "%d:%d:%d:%d", &fr, &tx, &ty, &du) == 4 && (frameCount == fr || frameCount == fr + 1 || frameCount == fr + du)) {
                    SDL_Event t;
                    SDL_zero(t);
                    t.type = frameCount == fr ? SDL_FINGERDOWN : frameCount == fr + du ? SDL_FINGERUP : SDL_FINGERMOTION;
                    t.tfinger.fingerId = fr; t.tfinger.x = float(tx + (tx < 256 && frameCount > fr ? 60 : 0)) / 640.f;   // na metade esquerda, arrasta para a direita
                    t.tfinger.y = float(ty) / 480.f;
                    SDL_PushEvent(&t);
                }
                p = std::strchr(p, ',');
                if (p) p++;
            }
        // desenvolvimento: PW_KEYS="quadro:UDLRA12..." toca as teclas, uma a cada 6 quadros
        if (const char* ks = std::getenv("PW_KEYS")) {
            int from = std::atoi(ks);
            const char* seq = std::strchr(ks, ':');
            int k = (frameCount - from) / 6, ph = (frameCount - from) % 6;
            if (seq && frameCount >= from && k < int(std::strlen(seq + 1)) && (ph == 0 || ph == 3)) {
                char c = seq[1 + k];
                SDL_Event t;
                SDL_zero(t);
                t.type = ph == 0 ? SDL_KEYDOWN : SDL_KEYUP;
                t.key.keysym.sym = c == 'U' ? SDLK_UP : c == 'D' ? SDLK_DOWN : c == 'L' ? SDLK_LEFT : c == 'R' ? SDLK_RIGHT : c == 'A' ? SDLK_RETURN : c == '1' ? SDLK_1 : c == '2' ? SDLK_2 : SDLK_F15;
                SDL_PushEvent(&t);
            }
        }
        while (SDL_PollEvent(&e)) input.event(e);
        input.endFrame(dt);
        // desenvolvimento: PW_CLICKS="quadro:x:y,..." clica em pontos da interface (janela 640x480)
        if (const char* cl = std::getenv("PW_CLICKS"))
            for (const char* p = cl; p && *p;) {
                int fr = 0, cx = 0, cy = 0;
                if (std::sscanf(p, "%d:%d:%d", &fr, &cx, &cy) == 3 && fr == frameCount) { input.debugClick(cx, cy); }
                p = std::strchr(p, ',');
                if (p) p++;
            }
        gfx.beginFrame();   // modo Preencher: o quadro vai para o alvo intermediario
        // controle desconectado ou janela sem foco: abre a pausa (fora do modo demonstracao)
        if (input.takeFocusLost() && screen_ == Screen::Game && !paused_ && autoMode_.empty() && screenshotPath_.empty()) {
            paused_ = true; pauseSel_ = 0; pauseAnim_ = 0.f; radialOpen_ = false;
        }
        if (input.quitRequested()) running_ = false;
        if (input.hotkeyExit() && screen_ != Screen::Controls) running_ = false;   // Start + Select: sair (padrao PortMaster)
        if (!fatal_.empty()) {
            gfx.endWorld(0, 0);
            gfx.text(UI_W / 2, 200, "Erro ao carregar dados do jogo", 2, rgba(255, 120, 120), Align::Center);
            gfx.text(UI_W / 2, 240, fatal_.substr(0, 100), 1, Color{}, Align::Center);
            gfx.text(UI_W / 2, 300, "Start+Select para sair", 2, Color{}, Align::Center);
            gfx.present();
            SDL_Delay(30);
            continue;
        }
        frame(dt);
        if (!running_) break;
        frameCount++;
        // desenvolvimento: PW_DEMO_ULT=<quadro> poe os inimigos na frente do heroi 0 e solta a ultimate dele
        static const int ultFrame = std::getenv("PW_DEMO_ULT") ? std::atoi(std::getenv("PW_DEMO_ULT")) : 0;
        if (ultFrame > 0 && frameCount == ultFrame && host()) {
            World& w = host()->sim.w;
            Hero& me = w.heroes[0];
            int k = 0;
            for (auto& o : w.heroes)
                if (o.active && o.team != me.team && o.state == HeroState::Alive) {
                    o.body.pos = Vec2(me.body.pos.x + float(me.facing) * (34.f + 22.f * float(k++)), me.body.pos.y);
                    o.body.vel = Vec2(0, 0);
                }
            w.debugForceUlt |= 1;
            if (const char* sl = std::getenv("PW_DEMO_SLOT")) w.debugForceSlot = int8_t(clampi(std::atoi(sl), 0, AB_COUNT - 1));
        }
        // desenvolvimento: PW_KILL=<quadro> derrota o heroi 0 (tela de renascimento)
        static const int killFrame = std::getenv("PW_KILL") ? std::atoi(std::getenv("PW_KILL")) : 0;
        if (killFrame > 0 && frameCount == killFrame && host()) simx::killHero(host()->sim.w, 0, -1);
        // desenvolvimento: PW_DEMO_AIR=<quadro> lanca o heroi 0 para o alto e ataca no ar 6 quadros depois
        static const int airFrame = std::getenv("PW_DEMO_AIR") ? std::atoi(std::getenv("PW_DEMO_AIR")) : 0;
        if (airFrame > 0 && host()) {
            World& w = host()->sim.w;
            if (frameCount == airFrame) { w.heroes[0].body.vel = Vec2(float(w.heroes[0].facing) * 120.f, -380.f); w.heroes[0].body.onGround = false; }
            if (frameCount == airFrame + 6) { w.debugForceSlot = int8_t(std::getenv("PW_DEMO_SLOT") ? std::atoi(std::getenv("PW_DEMO_SLOT")) : AB_BASIC); w.debugForceUlt |= 1; }
        }
        static const int shotFrame = std::getenv("PW_SHOT_FRAME") ? std::atoi(std::getenv("PW_SHOT_FRAME")) : 0;   // desenvolvimento
        if (!screenshotPath_.empty() && frameCount == (shotFrame > 0 ? shotFrame : autoMode_.empty() ? 120 : 900)) {
            static const bool winShot = std::getenv("PW_SHOT_WIN") != nullptr;
            if (winShot) { gfx.requestWindowShot(screenshotPath_); gfx.present(); }
            else if (gfx.screenshot(screenshotPath_)) logInfo("captura gravada em %s", screenshotPath_.c_str());
            running_ = false;
        }
        // desenvolvimento: PW_REC=<pasta> grava 1 a cada 2 quadros com passo fixo (trailer)
        static const char* rec = std::getenv("PW_REC");
        static const int recFrom = std::getenv("PW_REC_FROM") ? std::atoi(std::getenv("PW_REC_FROM")) : 0;
        if (rec && frameCount >= recFrom && frameCount % 2 == 0) {
            char nm[32];
            std::snprintf(nm, sizeof nm, "/f%05d.png", (frameCount - recFrom) / 2);
            gfx.screenshot(std::string(rec) + nm);
        }
        gfx.present();
        if (settings.fps == 30) {
            float spent = float(double(SDL_GetPerformanceCounter() - now) / double(freq));
            if (spent < 1.f / 30.f) SDL_Delay(Uint32((1.f / 30.f - spent) * 1000.f));
        }
    }
    shutdown();
    return 0;
}
