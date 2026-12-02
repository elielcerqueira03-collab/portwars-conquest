#include "gfx.h"

#include <cstdio>
#include <cstdlib>

#include <SDL_image.h>

#include <algorithm>
#include <cmath>

#include "../core/json.h"
#include "../core/log.h"
#include "../core/paths.h"

Color teamColor(int team, int shade) {
    static const Color tc[5][3] = {
        {{60, 112, 220, 255}, {120, 170, 255, 255}, {32, 60, 140, 255}},
        {{212, 60, 60, 255}, {255, 130, 110, 255}, {128, 28, 36, 255}},
        {{60, 170, 76, 255}, {130, 226, 120, 255}, {30, 90, 42, 255}},
        {{228, 182, 44, 255}, {255, 226, 120, 255}, {138, 98, 20, 255}},
        {{200, 200, 200, 255}, {240, 240, 240, 255}, {120, 120, 120, 255}},
    };
    if (team < 0 || team > 3) team = 4;
    return tc[team][shade < 0 || shade > 2 ? 0 : shade];
}

Color heroColor(int cls, int shade) {
    static const Color hc[CL_COUNT][3] = {
        {{126, 86, 210, 255}, {182, 148, 255, 255}, {66, 42, 124, 255}},
        {{110, 196, 236, 255}, {176, 232, 255, 255}, {54, 106, 150, 255}},
        {{156, 168, 188, 255}, {210, 220, 232, 255}, {76, 84, 104, 255}},
        {{238, 190, 62, 255}, {255, 232, 132, 255}, {150, 104, 22, 255}},
        {{182, 104, 58, 255}, {230, 158, 96, 255}, {96, 48, 26, 255}},
        {{78, 196, 126, 255}, {144, 240, 180, 255}, {30, 104, 66, 255}},
        {{214, 148, 76, 255}, {250, 198, 124, 255}, {118, 72, 30, 255}},
        {{255, 111, 145, 255}, {255, 176, 198, 255}, {150, 48, 84, 255}},
    };
    if (cls < 0 || cls >= CL_COUNT) cls = 0;
    return hc[cls][shade < 0 || shade > 2 ? 0 : shade];
}

int themeIndex(const std::string& t) {
    if (t == "forest") return 1;
    if (t == "ruins") return 2;
    if (t == "sanctuary") return 3;
    return 0;
}

uint32_t nextCodepoint(const std::string& s, size_t& i) {
    unsigned char c = (unsigned char)s[i++];
    if (c < 0x80) return c;
    int extra = (c >= 0xF0) ? 3 : (c >= 0xE0) ? 2 : (c >= 0xC0) ? 1 : 0;
    uint32_t cp = c & (0x3F >> extra);
    for (int k = 0; k < extra && i < s.size(); k++) cp = (cp << 6) | ((unsigned char)s[i++] & 0x3F);
    return cp;
}

SDL_Texture* Gfx::load(const std::string& rel, std::string& err) {
    std::string path = joinPath(base_, "assets/" + rel);
    SDL_Surface* s = IMG_Load(path.c_str());
    if (!s) { err = "imagem ausente: " + path + " (" + IMG_GetError() + ")"; return nullptr; }
    SDL_Texture* t = SDL_CreateTextureFromSurface(ren_, s);
    SDL_FreeSurface(s);
    if (!t) { err = "textura: " + rel; return nullptr; }
    SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
    return t;
}

void Gfx::configureAspect() {
    bool wideScreen = false;
#ifdef __SWITCH__
    wideScreen = true;
#endif
#ifndef __SWITCH__
    // computador com monitor largo: 16:9. Portateis 4:3 (R36S) continuam em 640x480
    SDL_DisplayMode dm;
    if (SDL_GetDesktopDisplayMode(0, &dm) == 0 && dm.h >= 700 && dm.w * 2 >= dm.h * 3) wideScreen = true;
#endif
    if (const char* w = std::getenv("PW_WIDE")) wideScreen = std::atoi(w) != 0;
    if (wideScreen) {
        UI_W = 854; VIEW_W = 427;                 // 16:9 com a mesma altura (480 / 240)
        UI_OX = (UI_W - UI_BASE_W) / 2;
#ifndef __SWITCH__
        const char* pw = std::getenv("PW_WIDE");
        if (!pw || std::atoi(pw) != 2) VIEW_W = 342, VIEW_H = 192, WORLD_TO_UI = 2.5f, UI_SS = 2;   // PW_WIDE=2 imita o Switch
        //   // camera mais perto (5 pixels por pixel no alvo 2x)
#endif
    } else {
        UI_W = UI_BASE_W; VIEW_W = UI_BASE_W / 2; UI_OX = 0;
    }
}

void Gfx::beginCentered() {
    if (centeredDepth_++ > 0 || !wide()) return;
    // deslocamento nas primitivas (e nao viewport): brilhos e sombras podem passar da janela sem serem cortados
    savedUiW_ = UI_W;
    DRAW_OX = UI_OX;
    UI_W = UI_BASE_W;
}

void Gfx::dimSides(Color c) {
    if (!wide()) return;
    fill(0, 0, UI_OX, UI_H, c);
    fill(UI_OX + UI_BASE_W, 0, UI_W - UI_OX - UI_BASE_W, UI_H, c);
}

void Gfx::endCentered() {
    if (centeredDepth_ <= 0 || --centeredDepth_ > 0 || savedUiW_ == 0) return;
    UI_W = savedUiW_;
    savedUiW_ = 0;
    DRAW_OX = 0;
}

bool Gfx::init(const std::string& baseDir, bool fullscreen, bool vsync, std::string& err, bool fixedSize) {
    base_ = baseDir;
    configureAspect();
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");
    Uint32 wf = SDL_WINDOW_SHOWN | (fullscreen ? SDL_WINDOW_FULLSCREEN_DESKTOP : SDL_WINDOW_RESIZABLE);
    // janela 4:3 que cabe na area util do monitor (desconta barra de tarefas e bordas)
    int ww = UI_W, wh = UI_H;
    SDL_Rect usable;
    if (!fullscreen && !fixedSize && SDL_GetDisplayUsableBounds(0, &usable) == 0) {
        int maxH = usable.h - 60, maxW = usable.w - 40;
        // janela em multiplo inteiro da resolucao logica (2x, 3x...): todos os pixels do mesmo tamanho
        int k = std::max(1, std::min(maxH / UI_H, maxW / UI_W));
        ww = UI_W * k; wh = UI_H * k;
    }
    if (const char* ws = std::getenv("PW_WINSIZE")) {   // desenvolvimento: tamanho da janela (capturas como o jogador ve)
        int a = 0, b = 0;
        if (std::sscanf(ws, "%dx%d", &a, &b) == 2 && a >= 320 && b >= 240) { ww = a; wh = b; }
    }
#ifdef __SWITCH__
    ww = 1280; wh = 720; wf = SDL_WINDOW_SHOWN | SDL_WINDOW_FULLSCREEN;   // tela do Switch (portatil e TV)
#endif
    win_ = SDL_CreateWindow("PortWars: Conquest", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, ww, wh, wf);
    if (!win_) { err = std::string("janela: ") + SDL_GetError(); return false; }
    Uint32 rf = SDL_RENDERER_ACCELERATED | SDL_RENDERER_TARGETTEXTURE | (vsync ? SDL_RENDERER_PRESENTVSYNC : 0);
    ren_ = SDL_CreateRenderer(win_, -1, rf);
    if (!ren_) {
        logWarn("renderizador acelerado indisponivel (%s); usando software", SDL_GetError());
        ren_ = SDL_CreateRenderer(win_, -1, SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE);
    }
    if (!ren_) { err = std::string("renderizador: ") + SDL_GetError(); return false; }
    SDL_RendererInfo info;
    if (SDL_GetRendererInfo(ren_, &info) == 0) logInfo("video: renderizador %s", info.name);
    SDL_RenderSetLogicalSize(ren_, UI_W, UI_H);
#ifdef __SWITCH__
    SDL_RenderSetIntegerScale(ren_, SDL_FALSE);   // 720/480 = 1,5: escala inteira deixaria a tela em 1x
#else
    SDL_RenderSetIntegerScale(ren_, SDL_TRUE);
#endif
    SDL_SetRenderDrawBlendMode(ren_, SDL_BLENDMODE_BLEND);
    worldTarget = SDL_CreateTexture(ren_, SDL_PIXELFORMAT_RGBA8888, SDL_TEXTUREACCESS_TARGET, VIEW_W, VIEW_H);
    if (!worldTarget) { err = std::string("alvo de renderizacao: ") + SDL_GetError(); return false; }
    // alvo do modo Preencher. Ampliacao "sharp bilinear": o quadro vai 2x sem filtro para sharp_ (pixels exatos)
    // e so sharp_ e reduzido com filtro linear ate a tela; em escalas como 1,5x nada borra e nenhum pixel
    // fica com largura diferente. Sem sharp_, o proprio alvo e ampliado com filtro linear (como antes).
    if (UI_SS > 1) SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1");
    uiTarget_ = SDL_CreateTexture(ren_, SDL_PIXELFORMAT_RGBA8888, SDL_TEXTUREACCESS_TARGET, UI_W * UI_SS, UI_H * UI_SS);
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1");
    if (UI_SS == 1) sharp_ = SDL_CreateTexture(ren_, SDL_PIXELFORMAT_RGBA8888, SDL_TEXTUREACCESS_TARGET, UI_W * 2, UI_H * 2);
    if (!sharp_ && uiTarget_ && UI_SS == 1) {
        SDL_DestroyTexture(uiTarget_);
        uiTarget_ = SDL_CreateTexture(ren_, SDL_PIXELFORMAT_RGBA8888, SDL_TEXTUREACCESS_TARGET, UI_W, UI_H);
    }
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");
    if (uiTarget_) SDL_SetTextureBlendMode(uiTarget_, SDL_BLENDMODE_BLEND);
    int imgFlags = IMG_INIT_PNG;
    if ((IMG_Init(imgFlags) & imgFlags) != imgFlags) logWarn("SDL_image sem PNG: %s", IMG_GetError());

    struct { SDL_Texture** t; const char* p; } list[] = {
        {&heroes, "sprites/heroes.png"}, {&units, "sprites/units.png"}, {&structs, "sprites/structures.png"},
        {&tiles, "tilesets/tiles.png"}, {&decor, "sprites/decor.png"}, {&flags, "sprites/flags.png"},
        {&proj, "sprites/projectiles.png"}, {&fx, "sprites/fx.png"}, {&icons, "sprites/icons.png"}, {&font, "fonts/font.png"}};
    for (auto& e : list) if (!(*e.t = load(e.p, err))) return false;
    auto loadOptional = [&](const std::string& rel) -> SDL_Texture* {
        std::string path = joinPath(base_, "assets/" + rel);
        SDL_Surface* s = IMG_Load(path.c_str());
        if (!s) { logWarn("arte opcional ausente: %s", path.c_str()); return nullptr; }
        SDL_Texture* t = SDL_CreateTextureFromSurface(ren_, s);
        SDL_FreeSurface(s);
        if (t) SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
        return t;
    };
    boss = loadOptional("sprites/boss.png");
    sanct = loadOptional("tilesets/sanctuary.png");
    decor2 = loadOptional("sprites/decor_sanctuary.png");
    static const char* looks[4] = {"valley", "forest", "ruins", "arena"};
    for (int i = 0; i < 4; i++) {
        sanctLook[i] = loadOptional(std::string("tilesets/sanctuary_") + looks[i] + ".png");
        decorLook[i] = loadOptional(std::string("sprites/decor_sanctuary_") + looks[i] + ".png");
    }
    creatures = loadOptional("sprites/creatures.png");
    gadgets = loadOptional("sprites/gadgets.png");
    light = loadOptional("sprites/light.png");
    heroes32 = loadOptional("sprites/heroes32.png");
    hudIcons = loadOptional("sprites/hud_icons.png");
    items = loadOptional("sprites/items.png");
    abilityIcons = loadOptional("sprites/ability_icons.png");
    vfx = loadOptional("sprites/vfx.png");
    vfxAdd = loadOptional("sprites/vfx.png");
    if (vfxAdd) SDL_SetTextureBlendMode(vfxAdd, SDL_BLENDMODE_ADD);
    if (light) SDL_SetTextureBlendMode(light, SDL_BLENDMODE_ADD);
    for (int c = 0; c < CL_COUNT; c++) {
        std::string key = classKey(c);
        portraits[c] = loadOptional("heroes/" + key + "/portrait.png");
        emblems[c] = loadOptional("heroes/" + key + "/emblem.png");
        std::string v3 = "sprites/heroes_v3/" + key + ".png";
        if (fileExists(joinPath(base_, "assets/" + v3))) heroesV3[c] = loadOptional(v3);
        std::string air = v3;
        air.replace(air.find("heroes_v3"), 9, "heroes_air");
        if (heroesV3[c] && fileExists(joinPath(base_, "assets/" + air))) heroesAir[c] = loadOptional(air);
        if (heroesV3[c]) { int tw = 0, th = 0; SDL_QueryTexture(heroesV3[c], nullptr, nullptr, &tw, &th); heroesV3Cell[c] = th / 4; }
        std::string sp = "heroes/" + key + "/splash.png";
        if (fileExists(joinPath(base_, "assets/" + sp))) splash[c] = loadOptional(sp);
    }
    static const char* themes[4] = {"valley", "forest", "ruins", "sanctuary"};
    for (int t = 0; t < 3; t++)
        for (int l = 0; l < 4; l++)
            if (!(bg[t][l] = load(std::string("backgrounds/") + themes[t] + "_" + std::to_string(l) + ".png", err))) return false;
    for (int l = 0; l < 4; l++) {
        bg[3][l] = loadOptional(std::string("backgrounds/sanctuary_") + std::to_string(l) + ".png");
        if (!bg[3][l]) bg[3][l] = bg[0][l];
    }
    // textura branca 1x1 para retangulos com mistura aditiva
    SDL_Surface* ws = SDL_CreateRGBSurfaceWithFormat(0, 1, 1, 32, SDL_PIXELFORMAT_RGBA8888);
    SDL_FillRect(ws, nullptr, 0xFFFFFFFFu);
    white = SDL_CreateTextureFromSurface(ren_, ws);
    SDL_FreeSurface(ws);

    // Interface v2: fontes de largura variavel e arte da abertura
    if (!(uiFontTex[0] = load("fonts/ui_body.png", err))) return false;
    if (!(uiFontTex[1] = load("fonts/ui_title.png", err))) return false;
#if SDL_VERSION_ATLEAST(2, 0, 12)
    // fonte suavizada desenhada reduzida: filtro linear para nao pular pixels
    SDL_SetTextureScaleMode(uiFontTex[0], SDL_ScaleModeLinear);
    SDL_SetTextureScaleMode(uiFontTex[1], SDL_ScaleModeLinear);
#endif
    uiKitTex = loadOptional("ui/ui_kit.png");
    logo = loadOptional("ui/logo.png");
    landmarks = loadOptional("sprites/landmarks.png");
    glassCard = loadOptional("ui/glass_card.png");
    titleSky = loadOptional("ui/title_sky.png");
    if (wide()) {
        // faixa 1 pixel de largura com a cor tipica de cada linha do ceu (sem estrelas): laterais da tela larga
        if (SDL_Surface* raw = IMG_Load(joinPath(base_, "assets/ui/title_sky.png").c_str())) {
            SDL_Surface* s = SDL_ConvertSurfaceFormat(raw, SDL_PIXELFORMAT_RGBA32, 0);
            SDL_FreeSurface(raw);
            if (s) {
                SDL_Surface* strip = SDL_CreateRGBSurfaceWithFormat(0, 1, s->h, 32, SDL_PIXELFORMAT_RGBA32);
                if (strip) {
                    SDL_LockSurface(s);
                    for (int y = 0; y < s->h; y++) {
                        const Uint8* row = static_cast<const Uint8*>(s->pixels) + y * s->pitch;
                        // media dos pixels mais escuros da linha (estrelas e lua ficam de fora)
                        std::vector<int> lum(size_t(s->w));
                        for (int x = 0; x < s->w; x++) lum[size_t(x)] = row[x * 4] + row[x * 4 + 1] + row[x * 4 + 2];
                        std::vector<int> sorted = lum;
                        size_t cut = size_t(s->w) * 9 / 10;   // fora os 10% mais claros (estrelas, lua)
                        std::nth_element(sorted.begin(), sorted.begin() + long(cut), sorted.end());
                        int med = sorted[cut];
                        long r = 0, g = 0, b = 0, n = 0;
                        for (int x = 0; x < s->w; x++)
                            if (lum[size_t(x)] <= med) { r += row[x * 4]; g += row[x * 4 + 1]; b += row[x * 4 + 2]; n++; }
                        Uint8* o = static_cast<Uint8*>(strip->pixels) + y * strip->pitch;
                        o[0] = Uint8(r / std::max(1L, n)); o[1] = Uint8(g / std::max(1L, n)); o[2] = Uint8(b / std::max(1L, n)); o[3] = 255;
                    }
                    SDL_UnlockSurface(s);
                    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1");
                    skyStrip = SDL_CreateTextureFromSurface(ren_, strip);
                    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");
                    SDL_FreeSurface(strip);
                }
                SDL_FreeSurface(s);
            }
        }
    }
    titleMountains = loadOptional("ui/title_mountains.png");
    titleCastle = loadOptional("ui/title_castle.png");
    titleWindows = loadOptional("ui/title_windows.png");
    titleForest = loadOptional("ui/title_forest.png");
    titleForeground = loadOptional("ui/title_foreground.png");

    Json fj;
    if (!loadJsonFile(joinPath(base_, "assets/fonts/font.json"), fj, err)) return false;
    cw_ = int(fj.num("cw", 6)); ch_ = int(fj.num("ch", 11)); adv_ = int(fj.num("advance", 6));
    std::string chars = fj.str("chars");
    for (size_t i = 0; i < chars.size();) chars_.push_back(nextCodepoint(chars, i));
    if (!loadUiFont("ui_body", uiFonts_[0], err) || !loadUiFont("ui_title", uiFonts_[1], err)) return false;
    return true;
}

bool Gfx::loadUiFont(const std::string& name, UiFontData& out, std::string& err) {
    Json j;
    if (!loadJsonFile(joinPath(base_, "assets/fonts/" + name + ".json"), j, err)) return false;
    out.lineHeight = int(j.num("lineHeight", 12));
    out.baseline = int(j.num("baseline", 9));
    out.scale = std::max(1, int(j.num("scale", 1)));
    out.glyphs.clear();
    size_t n = j["glyphs"].size();
    for (size_t i = 0; i < n; i++) {
        const Json& g = j["glyphs"].at(i);
        uint32_t cp = uint32_t(g.num("cp", 0));
        if (cp >= out.glyphs.size()) out.glyphs.resize(size_t(cp) + 1);
        out.glyphs[cp] = UiGlyph{int(g.num("x", 0)), int(g.num("y", 0)), int(g.num("w", 0)),
                                 int(g.num("h", 0)), int(g.num("advance", 0)), int(g.num("yoff", 0))};
    }
    if (out.glyphs.empty()) { err = "fonte de interface vazia: " + name; return false; }
    return true;
}

const UiGlyph& Gfx::uiGlyph(uint32_t cp, int size) const {
    const UiFontData& f = uiFonts_[size ? 1 : 0];
    static const UiGlyph empty;
    if (cp < f.glyphs.size() && f.glyphs[cp].w > 0) return f.glyphs[cp];
    if ('?' < f.glyphs.size() && f.glyphs['?'].w > 0) return f.glyphs['?'];
    return empty;
}

void Gfx::shutdown() {
    freeSkins();
    SDL_Texture* all[] = {heroes, units, structs, tiles, decor, flags, proj, fx, icons, font, worldTarget, white, boss, sanct, decor2, creatures, gadgets, light, vfx, vfxAdd, heroes32, hudIcons, abilityIcons,
                           uiFontTex[0], uiFontTex[1], uiKitTex, logo, glassCard, titleSky, titleMountains, titleCastle,
                           titleWindows, titleForest, titleForeground, sharp_, skyStrip, items};
    for (auto* t : all) if (t) SDL_DestroyTexture(t);
    for (int i = 0; i < 4; i++) {
        if (sanctLook[i]) SDL_DestroyTexture(sanctLook[i]);
        if (decorLook[i]) SDL_DestroyTexture(decorLook[i]);
    }
    for (int c = 0; c < CL_COUNT; c++) {
        if (portraits[c]) SDL_DestroyTexture(portraits[c]);
        if (emblems[c]) SDL_DestroyTexture(emblems[c]);
        if (heroesAir[c]) SDL_DestroyTexture(heroesAir[c]);
        heroesAir[c] = nullptr;
        if (heroesV3[c]) SDL_DestroyTexture(heroesV3[c]);
        if (splash[c]) SDL_DestroyTexture(splash[c]);
        heroesV3[c] = splash[c] = nullptr;
        portraits[c] = emblems[c] = nullptr;
    }
    for (int l = 0; l < 4; l++) if (bg[3][l] && bg[3][l] != bg[0][l]) SDL_DestroyTexture(bg[3][l]);
    for (int t = 0; t < 3; t++) for (auto* x : bg[t]) if (x) SDL_DestroyTexture(x);
    if (ren_) SDL_DestroyRenderer(ren_);
    if (win_) SDL_DestroyWindow(win_);
    ren_ = nullptr; win_ = nullptr;
    IMG_Quit();
}

void Gfx::setScaleFill(bool fill) {
    scaleFill_ = fill;
#ifdef __SWITCH__
    // Switch: as duas opcoes passam pelo alvo intermediario (ver present); nunca escala inteira (720/480 = 1,5)
    fill = true;
#endif
    if (ren_) SDL_RenderSetIntegerScale(ren_, fill ? SDL_FALSE : SDL_TRUE);
}

void Gfx::beginFrame() {
    // no modo Preencher a interface inteira e desenhada num alvo 640x480 e depois ampliada para a tela
    if (useTarget() && uiTarget_) {
        SDL_SetRenderTarget(ren_, uiTarget_);
        SDL_RenderSetLogicalSize(ren_, UI_W, UI_H);
        SDL_SetRenderDrawColor(ren_, 0, 0, 0, 255);
        SDL_RenderClear(ren_);
    } else {
        SDL_SetRenderTarget(ren_, nullptr);
        SDL_RenderSetLogicalSize(ren_, UI_W, UI_H);
    }
}

void Gfx::beginWorld() {
    SDL_SetRenderTarget(ren_, worldTarget);
    SDL_RenderSetLogicalSize(ren_, 0, 0);
    SDL_SetRenderDrawColor(ren_, 0, 0, 0, 255);
    SDL_RenderClear(ren_);
}

void Gfx::endWorld(int sx, int sy) {
    SDL_SetRenderTarget(ren_, (useTarget() && uiTarget_) ? uiTarget_ : nullptr);
    SDL_RenderSetLogicalSize(ren_, UI_W, UI_H);
    SDL_SetRenderDrawColor(ren_, 0, 0, 0, 255);
    SDL_RenderClear(ren_);
    SDL_Rect dst{int(float(sx) * WORLD_TO_UI), int(float(sy) * WORLD_TO_UI), int(float(VIEW_W) * WORLD_TO_UI + 0.5f), int(float(VIEW_H) * WORLD_TO_UI + 0.5f)};
    SDL_RenderCopy(ren_, worldTarget, nullptr, &dst);
}

void Gfx::windowToUi(int wx, int wy, int& ux, int& uy) const {
    int ww = 1, wh = 1, outW = UI_W, outH = UI_H;
    SDL_GetWindowSize(win_, &ww, &wh);
    SDL_GetRendererOutputSize(ren_, &outW, &outH);
    float px = float(wx) * float(outW) / float(ww > 0 ? ww : 1), py = float(wy) * float(outH) / float(wh > 0 ? wh : 1);
    float k = std::min(float(outW) / float(UI_W), float(outH) / float(UI_H));   // mesma conta do present()
    if ((!(useTarget() && uiTarget_) || (UI_SS > 1 && !scaleFill_)) && k >= 1.f) k = std::floor(k);
    if (k <= 0.f) k = 1.f;
    ux = int(std::floor((px - (float(outW) - float(UI_W) * k) * 0.5f) / k));
    uy = int(std::floor((py - (float(outH) - float(UI_H) * k) * 0.5f) / k));
}

void Gfx::present() {
    if (useTarget() && uiTarget_) {
        int outW = UI_W, outH = UI_H;
        SDL_SetRenderTarget(ren_, nullptr);      // antes de medir: com um alvo ativo o SDL devolve o tamanho do alvo, nao da janela
        SDL_GetRendererOutputSize(ren_, &outW, &outH);
        SDL_RenderSetLogicalSize(ren_, 0, 0);
        SDL_SetRenderDrawColor(ren_, 0, 0, 0, 255);
        SDL_RenderClear(ren_);
        // maior 4:3 que ocupa a altura toda (sem faixas pretas em cima/embaixo)
        int dstH = outH, dstW = outH * UI_W / UI_H;
        if (dstW > outW) { dstW = outW; dstH = outW * UI_H / UI_W; }
        if (!scaleFill_ && dstH >= UI_H) { dstH = dstH / UI_H * UI_H; dstW = dstH / UI_H * UI_W; }   // Video: Inteira
        int dstX = (outW - dstW) / 2, dstY = (outH - dstH) / 2;
        SDL_Rect dst{dstX, dstY, dstW, dstH};
        if (sharp_) {
            SDL_SetRenderTarget(ren_, sharp_);
            SDL_RenderCopy(ren_, uiTarget_, nullptr, nullptr);   // 2x sem filtro
            SDL_SetRenderTarget(ren_, nullptr);
            SDL_RenderCopy(ren_, sharp_, nullptr, &dst);          // reducao suave ate a tela
        } else {
            SDL_RenderCopy(ren_, uiTarget_, nullptr, &dst);
        }
        SDL_SetRenderTarget(ren_, nullptr);
    }
    if (!windowShot_.empty()) {   // captura da janela inteira, como o jogador ve
        SDL_RenderSetLogicalSize(ren_, 0, 0);
        saveBackbuffer(windowShot_);
        windowShot_.clear();
    }
    SDL_RenderPresent(ren_);
}

bool Gfx::saveBackbuffer(const std::string& path) {
    int w = 0, h = 0;
    SDL_SetRenderTarget(ren_, nullptr);
    SDL_GetRendererOutputSize(ren_, &w, &h);
    SDL_Surface* s = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_RGBA32);
    if (!s) return false;
    bool ok = SDL_RenderReadPixels(ren_, nullptr, SDL_PIXELFORMAT_RGBA32, s->pixels, s->pitch) == 0 && IMG_SavePNG(s, path.c_str()) == 0;
    SDL_FreeSurface(s);
    return ok;
}

bool Gfx::screenshot(const std::string& path) {
    // no modo Preencher o quadro final esta no alvo intermediario (a janela so recebe a copia no present)
    if (useTarget() && uiTarget_) {
        SDL_SetRenderTarget(ren_, uiTarget_);
        SDL_RenderSetLogicalSize(ren_, 0, 0);
        SDL_Surface* s = SDL_CreateRGBSurfaceWithFormat(0, UI_W * UI_SS, UI_H * UI_SS, 32, SDL_PIXELFORMAT_RGBA32);
        if (!s) return false;
        bool ok = SDL_RenderReadPixels(ren_, nullptr, SDL_PIXELFORMAT_RGBA32, s->pixels, s->pitch) == 0 && IMG_SavePNG(s, path.c_str()) == 0;
        SDL_FreeSurface(s);
        SDL_SetRenderTarget(ren_, nullptr);
        return ok;
    }
    int w, h;
    SDL_GetRendererOutputSize(ren_, &w, &h);
    SDL_Surface* s = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_RGBA32);
    if (!s) return false;
    bool ok = SDL_RenderReadPixels(ren_, nullptr, SDL_PIXELFORMAT_RGBA32, s->pixels, s->pitch) == 0 && IMG_SavePNG(s, path.c_str()) == 0;
    SDL_FreeSurface(s);
    return ok;
}

void Gfx::fill(int x, int y, int w, int h, Color c) {
    SDL_SetRenderDrawColor(ren_, c.r, c.g, c.b, c.a);
    SDL_Rect rc{x + DRAW_OX, y, w, h};
    SDL_RenderFillRect(ren_, &rc);
}

void Gfx::frame(int x, int y, int w, int h, Color c) {
    SDL_SetRenderDrawColor(ren_, c.r, c.g, c.b, c.a);
    SDL_Rect rc{x + DRAW_OX, y, w, h};
    SDL_RenderDrawRect(ren_, &rc);
}

void Gfx::sprite(SDL_Texture* t, int sx, int sy, int sw, int sh, int dx, int dy, bool flip, Uint8 alpha, Color tint,
                 double angle, int dw, int dh) {
    SDL_Rect src{sx, sy, sw, sh};
    SDL_Rect dst{dx + DRAW_OX, dy, dw ? dw : sw, dh ? dh : sh};
    SDL_SetTextureAlphaMod(t, alpha);
    SDL_SetTextureColorMod(t, tint.r, tint.g, tint.b);
    if (flip || angle != 0) SDL_RenderCopyEx(ren_, t, &src, &dst, angle, nullptr, flip ? SDL_FLIP_HORIZONTAL : SDL_FLIP_NONE);
    else SDL_RenderCopy(ren_, t, &src, &dst);
    if (alpha != 255) SDL_SetTextureAlphaMod(t, 255);
    if (tint.r != 255 || tint.g != 255 || tint.b != 255) SDL_SetTextureColorMod(t, 255, 255, 255);
}

void Gfx::flash(SDL_Texture* t, int sx, int sy, int sw, int sh, int dx, int dy, bool flip, Uint8 amount, double angle, int dw, int dh) {
    SDL_SetTextureBlendMode(t, SDL_BLENDMODE_ADD);
    SDL_SetTextureAlphaMod(t, amount);
    SDL_Rect src{sx, sy, sw, sh}, dst{dx + DRAW_OX, dy, dw > 0 ? dw : sw, dh > 0 ? dh : sh};
    SDL_RenderCopyEx(ren_, t, &src, &dst, angle, nullptr, flip ? SDL_FLIP_HORIZONTAL : SDL_FLIP_NONE);
    SDL_SetTextureAlphaMod(t, 255);
    SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
}

int Gfx::glyph(uint32_t cp) const {
    for (size_t i = 0; i < chars_.size(); i++) if (chars_[i] == cp) return int(i);
    return '?' - 32;
}

int Gfx::textWidth(const std::string& s, int scale) const {
    if (uiFontTex[0]) return textUiWidth(s, scale >= 2 ? 1 : 0);   // tudo na fonte da interface (Exo 2)
    int n = 0;
    for (size_t i = 0; i < s.size();) { nextCodepoint(s, i); n++; }
    return n * adv_ * scale;
}

int Gfx::text(int x, int y, const std::string& s, int scale, Color c, Align a, bool shadow) {
    // a fonte de pixel 6x11 antiga ficou so de reserva: com a fonte da interface carregada, todo texto usa ela
    if (uiFontTex[0]) return textUi(x, y, s, scale >= 2 ? 1 : 0, c, a, shadow);
    int w = textWidth(s, scale);
    if (a == Align::Center) x -= w / 2;
    else if (a == Align::Right) x -= w;
    for (int pass = shadow ? 0 : 1; pass < 2; pass++) {
        int cx = x;
        if (pass == 0) SDL_SetTextureColorMod(font, 20, 16, 30);
        else SDL_SetTextureColorMod(font, c.r, c.g, c.b);
        SDL_SetTextureAlphaMod(font, c.a);
        for (size_t i = 0; i < s.size();) {
            uint32_t cp = nextCodepoint(s, i);
            if (cp != ' ') {
                int g = glyph(cp);
                SDL_Rect src{(g % 16) * cw_, (g / 16) * ch_, cw_, ch_};
                SDL_Rect dst{cx + DRAW_OX + (pass == 0 ? scale : 0), y - 2 * scale + (pass == 0 ? scale : 0), cw_ * scale, ch_ * scale};
                SDL_RenderCopy(ren_, font, &src, &dst);
            }
            cx += adv_ * scale;
        }
    }
    SDL_SetTextureColorMod(font, 255, 255, 255);
    SDL_SetTextureAlphaMod(font, 255);
    return w;
}

int Gfx::textUiWidth(const std::string& s, int size) const {
    int w = 0;
    for (size_t i = 0; i < s.size();) w += uiGlyph(nextCodepoint(s, i), size).adv;
    int sc = uiFonts_[size ? 1 : 0].scale;
    return (w + sc / 2) / sc;
}

int Gfx::textUi(int x, int y, const std::string& s, int size, Color c, Align a, bool shadow) {
    int idx = size ? 1 : 0;
    SDL_Texture* t = uiFontTex[idx];
    if (!t) return 0;
    int w = textUiWidth(s, size);
    if (a == Align::Center) x -= w / 2;
    else if (a == Align::Right) x -= w;
    for (int pass = shadow ? 0 : 1; pass < 2; pass++) {
        if (pass == 0) { SDL_SetTextureColorMod(t, 12, 9, 26); SDL_SetTextureAlphaMod(t, c.a); }
        else { SDL_SetTextureColorMod(t, c.r, c.g, c.b); SDL_SetTextureAlphaMod(t, c.a); }
        // a folha pode ter resolucao maior (scale): desenha reduzido, em coordenadas fracionarias, e o
        // ampliamento da janela devolve os pixels da folha quase 1:1 (texto nitido e sem esticar)
        const float sc = float(uiFonts_[idx].scale);
        float cx = float(x);
        for (size_t i = 0; i < s.size();) {
            uint32_t cp = nextCodepoint(s, i);
            const UiGlyph& g = uiGlyph(cp, size);
            if (g.w > 0 && g.h > 0 && cp != ' ') {
                SDL_Rect src{g.x, g.y, g.w, g.h};
                float off = pass ? 0.f : 1.f;
#if SDL_VERSION_ATLEAST(2, 0, 10)
                SDL_FRect dst{cx + float(DRAW_OX) + off, float(y) + float(g.yoff) / sc + off, float(g.w) / sc, float(g.h) / sc};
                SDL_RenderCopyF(ren_, t, &src, &dst);
#else
                SDL_Rect dst{int(cx + off) + DRAW_OX, y + int(float(g.yoff) / sc + off), int(float(g.w) / sc + 0.5f), int(float(g.h) / sc + 0.5f)};
                SDL_RenderCopy(ren_, t, &src, &dst);
#endif
            }
            cx += float(g.adv) / sc;
        }
    }
    SDL_SetTextureColorMod(t, 255, 255, 255);
    SDL_SetTextureAlphaMod(t, 255);
    return w;
}

int Gfx::textUiOutline(int x, int y, const std::string& s, int size, Color c, Align a, Color ol) {
    static const int d[8][2] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}, {-1, -1}, {1, -1}, {-1, 1}, {1, 1}};
    for (auto& o : d) textUi(x + o[0], y + o[1], s, size, ol, a, false);
    return textUi(x, y, s, size, c, a, false);
}

void Gfx::uiKit(int idx, int x, int y, Uint8 alpha, Color tint) {
    if (!uiKitTex || idx < 0 || idx >= 22) return;
    sprite(uiKitTex, (idx % 8) * 48, (idx / 8) * 48, 48, 48, x, y, false, alpha, tint);
}

void Gfx::transitionCurtain(float t, Color c) {
    if (t <= 0.f || t >= 1.f) return;
    float p = t < 0.5f ? t * 2.f : (1.f - t) * 2.f;
    const int skew = 96;
    for (int y = 0; y < UI_H; y++) {
        int extent = int(p * float(UI_W + skew) - float(y) / float(UI_H) * float(skew));
        if (extent <= 0) continue;
        int e = std::min(extent, UI_W);
        fill(0, y, e, 1, c);
        if (e < UI_W) fill(e, y, 2, 1, rgba(255, 217, 119, 210));
    }
}

void Gfx::abilityIcon(int cls, int ab, int x, int y, int size, Uint8 alpha) {
    if (abilityIcons) sprite(abilityIcons, ab * 32, cls * 32, 32, 32, x, y, false, alpha, Color{}, 0, size, size);
    else icon(IC_AB0 + cls * 5 + ab, x, y, size / 16, alpha);
}

void Gfx::icon(int idx, int x, int y, int scale, Uint8 alpha, Color tint) {
    sprite(icons, (idx % 16) * 16, (idx / 16) * 16, 16, 16, x, y, false, alpha, tint, 0, 16 * scale, 16 * scale);
}

namespace {
constexpr float kPi = 3.14159265358979323846f;
SDL_Color sc(Color c) { return SDL_Color{c.r, c.g, c.b, c.a}; }
void srect(SDL_Renderer* ren, int x, int y, int w, int h, SDL_Color c) {
    if (w <= 0 || h <= 0) return;
    SDL_Rect rc{x + DRAW_OX, y, w, h};
    SDL_SetRenderDrawColor(ren, c.r, c.g, c.b, c.a);
    SDL_RenderFillRect(ren, &rc);
}
// triangulo preenchido por scanline (sem SDL_RenderGeometry; funciona em qualquer SDL2)
void tri(SDL_Renderer* ren, float x0, float y0, float x1, float y1, float x2, float y2, SDL_Color c) {
    float xs[3] = {x0, x1, x2}, ys[3] = {y0, y1, y2};
    float minY = std::min(ys[0], std::min(ys[1], ys[2])), maxY = std::max(ys[0], std::max(ys[1], ys[2]));
    int yStart = int(std::ceil(minY)), yEnd = int(std::floor(maxY));
    const float ea[3][2] = {{0.f, 1.f}, {1.f, 2.f}, {2.f, 0.f}};
    for (int yy = yStart; yy <= yEnd; yy++) {
        float hit[2]; int n = 0;
        float yc = float(yy);
        for (auto& e : ea) {
            float ax = xs[int(e[0])], ay = ys[int(e[0])], bx = xs[int(e[1])], by = ys[int(e[1])];
            if ((ay <= yc && by > yc) || (by <= yc && ay > yc)) {
                float t = (yc - ay) / (by - ay);
                hit[n++] = ax + t * (bx - ax);
                if (n == 2) break;
            }
        }
        if (n == 2) {
            int xa = int(std::ceil(std::min(hit[0], hit[1]))), xb = int(std::floor(std::max(hit[0], hit[1])));
            srect(ren, xa, yy, xb - xa + 1, 1, c);
        }
    }
}
void fanCorner(SDL_Renderer* ren, float cx, float cy, float r, float a0, float a1, SDL_Color c) {
    const int seg = 8;
    for (int i = 0; i < seg; i++) {
        float t0 = a0 + (a1 - a0) * float(i) / seg, t1 = a0 + (a1 - a0) * float(i + 1) / seg;
        tri(ren, cx, cy, cx + std::cos(t0) * r, cy + std::sin(t0) * r, cx + std::cos(t1) * r, cy + std::sin(t1) * r, c);
    }
}
void ringCorner(SDL_Renderer* ren, float cx, float cy, float ro, float ri, float a0, float a1, SDL_Color c) {
    const int seg = 8;
    for (int i = 0; i < seg; i++) {
        float t0 = a0 + (a1 - a0) * float(i) / seg, t1 = a0 + (a1 - a0) * float(i + 1) / seg;
        float ox0 = cx + std::cos(t0) * ro, oy0 = cy + std::sin(t0) * ro, ox1 = cx + std::cos(t1) * ro, oy1 = cy + std::sin(t1) * ro;
        float ix0 = cx + std::cos(t0) * ri, iy0 = cy + std::sin(t0) * ri, ix1 = cx + std::cos(t1) * ri, iy1 = cy + std::sin(t1) * ri;
        tri(ren, ox0, oy0, ix0, iy0, ix1, iy1, c);
        tri(ren, ox0, oy0, ix1, iy1, ox1, oy1, c);
    }
}
}  // namespace

void Gfx::gradient(int x, int y, int w, int h, Color top, Color bottom) {
    if (w <= 0 || h <= 0) return;
    for (int i = 0; i < h; i++) {
        float t = h > 1 ? float(i) / float(h - 1) : 0.f;
        uint8_t r = uint8_t(top.r + (bottom.r - top.r) * t), g = uint8_t(top.g + (bottom.g - top.g) * t);
        uint8_t b = uint8_t(top.b + (bottom.b - top.b) * t), a = uint8_t(top.a + (bottom.a - top.a) * t);
        srect(ren_, x, y + i, w, 1, SDL_Color{r, g, b, a});
    }
}

void Gfx::fillRounded(int x, int y, int w, int h, int r, Color c) {
    if (w <= 0 || h <= 0) return;
    if (r < 1) { fill(x, y, w, h, c); return; }
    r = std::min(r, std::min(w, h) / 2);
    SDL_Color col = sc(c);
    fill(x + r, y, w - 2 * r, h, c);
    fill(x, y + r, r, h - 2 * r, c);
    fill(x + w - r, y + r, r, h - 2 * r, c);
    fanCorner(ren_, float(x + r), float(y + r), float(r), kPi, kPi * 1.5f, col);
    fanCorner(ren_, float(x + w - r), float(y + r), float(r), kPi * 1.5f, kPi * 2.f, col);
    fanCorner(ren_, float(x + w - r), float(y + h - r), float(r), 0.f, kPi * 0.5f, col);
    fanCorner(ren_, float(x + r), float(y + h - r), float(r), kPi * 0.5f, kPi, col);
}

void Gfx::frameRounded(int x, int y, int w, int h, int r, int thick, Color c) {
    if (w <= 0 || h <= 0 || thick < 1) return;
    if (r < 1) { fill(x, y, w, thick, c); fill(x, y + h - thick, w, thick, c); fill(x, y, thick, h, c); fill(x + w - thick, y, thick, h, c); return; }
    r = std::min(r, std::min(w, h) / 2);
    SDL_Color col = sc(c);
    int ri = std::max(0, r - thick);
    fill(x + r, y, w - 2 * r, thick, c);
    fill(x + r, y + h - thick, w - 2 * r, thick, c);
    fill(x, y + r, thick, h - 2 * r, c);
    fill(x + w - thick, y + r, thick, h - 2 * r, c);
    ringCorner(ren_, float(x + r), float(y + r), float(r), float(ri), kPi, kPi * 1.5f, col);
    ringCorner(ren_, float(x + w - r), float(y + r), float(r), float(ri), kPi * 1.5f, kPi * 2.f, col);
    ringCorner(ren_, float(x + w - r), float(y + h - r), float(r), float(ri), 0.f, kPi * 0.5f, col);
    ringCorner(ren_, float(x + r), float(y + h - r), float(r), float(ri), kPi * 0.5f, kPi, col);
}

void Gfx::shadowRounded(int x, int y, int w, int h, int r, int blur, Uint8 alpha) {
    for (int i = blur; i >= 1; i--) {
        Uint8 a = Uint8(std::max(0, int(alpha) * (blur - i + 1) / (blur * 2)));
        fillRounded(x - i, y - i + 2, w + 2 * i, h + 2 * i, r + i, rgba(0, 0, 0, a));
    }
}

void Gfx::skewBar(int x, int y, int w, int h, int skew, Color c) {
    if (w <= 0 || h <= 0) return;
    for (int r = 0; r < h; r++) {
        int off = h > 1 ? skew * (h - 1 - r) / (h - 1) : 0;
        fill(x + off, y + r, w, 1, c);
    }
}

int Gfx::textOutline(int x, int y, const std::string& s, int scale, Color c, Align a, Color ol) {
    static const int d[8][2] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}, {-1, -1}, {1, -1}, {-1, 1}, {1, 1}};
    for (auto& o : d) text(x + o[0], y + o[1], s, scale, ol, a, false);
    return text(x, y, s, scale, c, a, false);
}

void Gfx::itemIcon(int item, int x, int y, int size, Uint8 alpha) {
    if (items) sprite(items, (item / 3) * 24, (item % 3) * 24, 24, 24, x, y, false, alpha, Color{}, 0, size, size);
}

void Gfx::hudIcon(int idx, int x, int y, int size, Uint8 alpha, Color tint) {
    if (hudIcons) sprite(hudIcons, (idx % 8) * 24, (idx / 8) * 24, 24, 24, x, y, false, alpha, tint, 0, size, size);
    else fill(x + size / 4, y + size / 4, size / 2, size / 2, tint);
}

void Gfx::glow(int cx, int cy, int r, Color c, Uint8 alpha) {
    if (light) sprite(light, 0, 0, 64, 64, cx - r, cy - r, false, alpha, c, 0, r * 2, r * 2);
}

void Gfx::panel(int x, int y, int w, int h, Color f, Color b) {
    fill(x, y, w, h, f);
    frame(x, y, w, h, b);
    frame(x + 2, y + 2, w - 4, h - 4, rgba(b.r / 2, b.g / 2, b.b / 2, b.a));
}
