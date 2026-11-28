#include "app.h"

#include <SDL.h>

#include <cstdlib>
#include <cstring>

#include "core/loc.h"
#include "core/log.h"
#include "net/net.h"

bool App::init(int argc, char** argv) {
    std::string dataArg, saveArg;
    bool wantFull = std::getenv("PORTWARS_FULLSCREEN") != nullptr;
    for (int i = 1; i < argc; i++) {
        std::string a = argv[i];
        auto val = [&]() { return i + 1 < argc ? std::string(argv[++i]) : std::string(); };
        if (a == "--data") dataArg = val();
        else if (a == "--save") saveArg = val();
        else if (a == "--fullscreen") wantFull = true;
        else if (a == "--windowed") wantFull = false;
        else if (a == "--screenshot") screenshotPath_ = val();
        else if (a == "--demo") autoMode_ = val();
        else if (a == "--fps") showFps_ = true;
    }
    paths = resolvePaths(dataArg, saveArg);
    logInit(joinPath(paths.save, "log.txt"));
    logInfo("PortWars: Conquest - dados em %s, gravacao em %s", paths.base.c_str(), paths.save.c_str());
    std::string warn;
    loadSave(paths.save, settings, stats, warn);
    if (!warn.empty()) { logWarn("%s", warn.c_str()); toast_ = warn; toastTime_ = 4; }
    gLoc.load(paths.base, settings.lang);
    std::string err;
    if (!content.load(paths.base, err)) { logError("dados: %s", err.c_str()); fatal_ = err; }

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMECONTROLLER | SDL_INIT_JOYSTICK) != 0) {
        logError("SDL_Init: %s", SDL_GetError());
        return false;
    }
    // mapeamentos extras de controle, se existirem (o PortMaster define SDL_GAMECONTROLLERCONFIG)
    std::string db = joinPath(paths.base, "gamecontrollerdb.txt");
    if (fileExists(db)) SDL_GameControllerAddMappingsFromFile(db.c_str());
    fullscreen_ = wantFull;
    if (!gfx.init(paths.base, fullscreen_, true, err)) { logError("video: %s", err.c_str()); return false; }
    SDL_ShowCursor(fullscreen_ ? SDL_DISABLE : SDL_ENABLE);
    audio.init(paths.base);
    input.init(&settings);
    applySettings();
    netInit();
    localIps_ = localAddresses();
    if (!fatal_.empty()) return true;
    if (!autoMode_.empty()) {
        // modo demonstracao (capturas de tela e teste visual): partida local so com bots
        GameMode m = autoMode_ == "ffa" ? GameMode::FourKingdoms : GameMode::CastleWar;
        startLocalMatch(m, m == GameMode::FourKingdoms ? "ruinas" : "vale", Difficulty::Normal, 15, 0, false);
        if (host()) host()->sim.setBot(0, true);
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

void App::applySettings() {
    audio.setVolumes(settings.musicVol, settings.sfxVol);
    wr.parts.limit = settings.lowQuality ? 120 : (settings.particles ? Particles::MAX : 60);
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
    screenTime_ = 0;
    sel_ = 0;
    if (s == Screen::Browse) { disc_.start(uint16_t(settings.discoveryPort)); discPing_ = 0; }
    else disc_.stop();
    if (s == Screen::Game) audio.music("battle");
    else if (s != Screen::Results) audio.music("title");
}

void App::leaveSession() {
    if (session) {
        if (HostSession* h = host()) h->shutdown();
        session.reset();
    }
    radialOpen_ = paused_ = false;
    wr.ghost.on = false;
}

void App::frame(float dt) {
    time_ += dt;
    screenTime_ += dt;
    if (toastTime_ > 0) toastTime_ -= dt;
    if (screen_ == Screen::Game || screen_ == Screen::Results) {
        if (screen_ == Screen::Game) updateGame(dt);
        else updateResults(dt);
        if (!running_) return;
        drawGame();
        if (screen_ == Screen::Results) drawResults();
    } else {
        // sessao de rede continua rodando nas telas de lobby/conexao
        if (session) {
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
        drawBackdrop(dt);
        updateMenus(dt);
        if (!running_) return;
        drawMenus();
    }
    if (toastTime_ > 0 && !toast_.empty()) {
        int w = gfx.textWidth(toast_, 2) + 24;
        gfx.panel(UI_W / 2 - w / 2, 420, w, 34, rgba(30, 24, 48, 235), rgba(250, 210, 120));
        gfx.text(UI_W / 2, 432, toast_, 2, rgba(255, 240, 210), Align::Center);
    }
    if (showFps_) {
        fpsAcc_ += dt; fpsFrames_++;
        if (fpsAcc_ >= 1) { fpsShown_ = fpsFrames_; fpsFrames_ = 0; fpsAcc_ = 0; }
        gfx.text(UI_W - 4, UI_H - 14, std::to_string(fpsShown_) + " FPS", 1, rgba(200, 255, 200), Align::Right);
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
        input.beginFrame();
        SDL_Event e;
        while (SDL_PollEvent(&e)) input.event(e);
        input.endFrame(dt);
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
        if (!screenshotPath_.empty() && frameCount == (autoMode_.empty() ? 120 : 900)) {
            if (gfx.screenshot(screenshotPath_)) logInfo("captura gravada em %s", screenshotPath_.c_str());
            running_ = false;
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
