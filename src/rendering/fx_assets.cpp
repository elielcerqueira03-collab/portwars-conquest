#include "fx_assets.h"

#include <SDL_image.h>

#include <string>

#include "../core/paths.h"

namespace {
SDL_Texture* loadTex(Gfx& g, const std::string& base, const char* rel, SDL_BlendMode mode) {
    std::string path = joinPath(base, std::string("assets/sprites/") + rel);
    SDL_Surface* s = IMG_Load(path.c_str());
    if (!s && path != std::string("assets/sprites/") + rel)
        s = IMG_Load((std::string("assets/sprites/") + rel).c_str());
    if (!s) return nullptr;
    SDL_Texture* t = SDL_CreateTextureFromSurface(g.r(), s);
    SDL_FreeSurface(s);
    if (t) SDL_SetTextureBlendMode(t, mode);
    return t;
}
}  // namespace

void FxAssets::ensure(Gfx& g) {
    if (tried || !g.r()) return;
    tried = true;
    std::string base = resolvePaths(std::string(), std::string()).base;
    sheet = loadTex(g, base, "fx2_effects.png", SDL_BLENDMODE_BLEND);
    sheetAdd = loadTex(g, base, "fx2_effects.png", SDL_BLENDMODE_ADD);
    grade = loadTex(g, base, "fx2_grade.png", SDL_BLENDMODE_BLEND);
    vignette = loadTex(g, base, "fx2_vignette.png", SDL_BLENDMODE_BLEND);
    pets = loadTex(g, base, "pets.png", SDL_BLENDMODE_BLEND);
    nina = loadTex(g, base, "nina.png", SDL_BLENDMODE_BLEND);
}

void FxAssets::release() {
    if (sheet) SDL_DestroyTexture(sheet);
    if (sheetAdd) SDL_DestroyTexture(sheetAdd);
    if (grade) SDL_DestroyTexture(grade);
    if (vignette) SDL_DestroyTexture(vignette);
    if (pets) SDL_DestroyTexture(pets);
    if (nina) SDL_DestroyTexture(nina);
    sheet = sheetAdd = grade = vignette = pets = nina = nullptr;
    tried = false;
}
