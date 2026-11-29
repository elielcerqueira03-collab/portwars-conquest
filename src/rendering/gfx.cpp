#include "gfx.h"

#include <SDL_image.h>

#include <algorithm>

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

bool Gfx::init(const std::string& baseDir, bool fullscreen, bool vsync, std::string& err, bool fixedSize) {
    base_ = baseDir;
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");
    Uint32 wf = SDL_WINDOW_SHOWN | (fullscreen ? SDL_WINDOW_FULLSCREEN_DESKTOP : SDL_WINDOW_RESIZABLE);
    // janela 4:3 que cabe na area util do monitor (desconta barra de tarefas e bordas)
    int ww = UI_W, wh = UI_H;
    SDL_Rect usable;
    if (!fullscreen && !fixedSize && SDL_GetDisplayUsableBounds(0, &usable) == 0) {
        int maxH = usable.h - 60, maxW = usable.w - 40;
        wh = std::max(UI_H / 2, std::min(maxH, maxW * 3 / 4));
        ww = wh * 4 / 3;
    }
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
    SDL_SetRenderDrawBlendMode(ren_, SDL_BLENDMODE_BLEND);
    worldTarget = SDL_CreateTexture(ren_, SDL_PIXELFORMAT_RGBA8888, SDL_TEXTUREACCESS_TARGET, VIEW_W, VIEW_H);
    if (!worldTarget) { err = std::string("alvo de renderizacao: ") + SDL_GetError(); return false; }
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
    creatures = loadOptional("sprites/creatures.png");
    gadgets = loadOptional("sprites/gadgets.png");
    light = loadOptional("sprites/light.png");
    heroes32 = loadOptional("sprites/heroes32.png");
    hudIcons = loadOptional("sprites/hud_icons.png");
    vfx = loadOptional("sprites/vfx.png");
    vfxAdd = loadOptional("sprites/vfx.png");
    if (vfxAdd) SDL_SetTextureBlendMode(vfxAdd, SDL_BLENDMODE_ADD);
    if (light) SDL_SetTextureBlendMode(light, SDL_BLENDMODE_ADD);
    for (int c = 0; c < CL_COUNT; c++) {
        std::string key = classKey(c);
        portraits[c] = loadOptional("heroes/" + key + "/portrait.png");
        emblems[c] = loadOptional("heroes/" + key + "/emblem.png");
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

    Json fj;
    if (!loadJsonFile(joinPath(base_, "assets/fonts/font.json"), fj, err)) return false;
    cw_ = int(fj.num("cw", 6)); ch_ = int(fj.num("ch", 11)); adv_ = int(fj.num("advance", 6));
    std::string chars = fj.str("chars");
    for (size_t i = 0; i < chars.size();) chars_.push_back(nextCodepoint(chars, i));
    return true;
}

void Gfx::shutdown() {
    SDL_Texture* all[] = {heroes, units, structs, tiles, decor, flags, proj, fx, icons, font, worldTarget, white, boss, sanct, decor2, creatures, gadgets, light, vfx, vfxAdd, heroes32, hudIcons};
    for (auto* t : all) if (t) SDL_DestroyTexture(t);
    for (int c = 0; c < CL_COUNT; c++) {
        if (portraits[c]) SDL_DestroyTexture(portraits[c]);
        if (emblems[c]) SDL_DestroyTexture(emblems[c]);
        portraits[c] = emblems[c] = nullptr;
    }
    for (int l = 0; l < 4; l++) if (bg[3][l] && bg[3][l] != bg[0][l]) SDL_DestroyTexture(bg[3][l]);
    for (int t = 0; t < 3; t++) for (auto* x : bg[t]) if (x) SDL_DestroyTexture(x);
    if (ren_) SDL_DestroyRenderer(ren_);
    if (win_) SDL_DestroyWindow(win_);
    ren_ = nullptr; win_ = nullptr;
    IMG_Quit();
}

void Gfx::beginWorld() {
    SDL_SetRenderTarget(ren_, worldTarget);
    SDL_RenderSetLogicalSize(ren_, 0, 0);
    SDL_SetRenderDrawColor(ren_, 0, 0, 0, 255);
    SDL_RenderClear(ren_);
}

void Gfx::endWorld(int sx, int sy) {
    SDL_SetRenderTarget(ren_, nullptr);
    SDL_RenderSetLogicalSize(ren_, UI_W, UI_H);
    SDL_SetRenderDrawColor(ren_, 0, 0, 0, 255);
    SDL_RenderClear(ren_);
    SDL_Rect dst{sx * 2, sy * 2, UI_W, UI_H};
    SDL_RenderCopy(ren_, worldTarget, nullptr, &dst);
}

bool Gfx::screenshot(const std::string& path) {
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
    SDL_Rect rc{x, y, w, h};
    SDL_RenderFillRect(ren_, &rc);
}

void Gfx::frame(int x, int y, int w, int h, Color c) {
    SDL_SetRenderDrawColor(ren_, c.r, c.g, c.b, c.a);
    SDL_Rect rc{x, y, w, h};
    SDL_RenderDrawRect(ren_, &rc);
}

void Gfx::sprite(SDL_Texture* t, int sx, int sy, int sw, int sh, int dx, int dy, bool flip, Uint8 alpha, Color tint,
                 double angle, int dw, int dh) {
    SDL_Rect src{sx, sy, sw, sh};
    SDL_Rect dst{dx, dy, dw ? dw : sw, dh ? dh : sh};
    SDL_SetTextureAlphaMod(t, alpha);
    SDL_SetTextureColorMod(t, tint.r, tint.g, tint.b);
    if (flip || angle != 0) SDL_RenderCopyEx(ren_, t, &src, &dst, angle, nullptr, flip ? SDL_FLIP_HORIZONTAL : SDL_FLIP_NONE);
    else SDL_RenderCopy(ren_, t, &src, &dst);
    if (alpha != 255) SDL_SetTextureAlphaMod(t, 255);
    if (tint.r != 255 || tint.g != 255 || tint.b != 255) SDL_SetTextureColorMod(t, 255, 255, 255);
}

void Gfx::flash(SDL_Texture* t, int sx, int sy, int sw, int sh, int dx, int dy, bool flip, Uint8 amount) {
    SDL_SetTextureBlendMode(t, SDL_BLENDMODE_ADD);
    SDL_SetTextureAlphaMod(t, amount);
    SDL_Rect src{sx, sy, sw, sh}, dst{dx, dy, sw, sh};
    SDL_RenderCopyEx(ren_, t, &src, &dst, 0, nullptr, flip ? SDL_FLIP_HORIZONTAL : SDL_FLIP_NONE);
    SDL_SetTextureAlphaMod(t, 255);
    SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
}

int Gfx::glyph(uint32_t cp) const {
    for (size_t i = 0; i < chars_.size(); i++) if (chars_[i] == cp) return int(i);
    return '?' - 32;
}

int Gfx::textWidth(const std::string& s, int scale) const {
    int n = 0;
    for (size_t i = 0; i < s.size();) { nextCodepoint(s, i); n++; }
    return n * adv_ * scale;
}

int Gfx::text(int x, int y, const std::string& s, int scale, Color c, Align a, bool shadow) {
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
                SDL_Rect dst{cx + (pass == 0 ? scale : 0), y - 2 * scale + (pass == 0 ? scale : 0), cw_ * scale, ch_ * scale};
                SDL_RenderCopy(ren_, font, &src, &dst);
            }
            cx += adv_ * scale;
        }
    }
    SDL_SetTextureColorMod(font, 255, 255, 255);
    SDL_SetTextureAlphaMod(font, 255);
    return w;
}

void Gfx::icon(int idx, int x, int y, int scale, Uint8 alpha, Color tint) {
    sprite(icons, (idx % 16) * 16, (idx / 16) * 16, 16, 16, x, y, false, alpha, tint, 0, 16 * scale, 16 * scale);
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
