// Cores proprias de cada heroi: a folha original e repintada na hora (so quando alguem usa a cor).
// O que muda entre as 4 equipes (faixas e capas do time) e os tons de pele ficam como estao.
#include <SDL_image.h>

#include <cmath>

#include "../core/log.h"
#include "../core/paths.h"
#include "gfx.h"

namespace {
struct SkinSpec { float hue, sat, val; Uint8 r, g, b; float grey; };   // matiz alvo; tinta dos cinzas e quanto dela entra
const SkinSpec kSkins[CL_COUNT][5] = {
    // Elyel
    {{350, 1.15f, 1.05f, 70, 24, 34, .45f}, {190, 1.1f, 1.15f, 210, 236, 246, .5f}, {140, 1.0f, 1.f, 34, 60, 44, .45f}, {42, 1.2f, 1.15f, 60, 48, 26, .4f}, {285, 1.3f, 1.2f, 24, 10, 44, .55f}},
    // Yohann
    {{15, 1.2f, 1.05f, 84, 40, 22, .4f}, {275, 1.1f, 1.05f, 62, 44, 96, .4f}, {165, 1.1f, 1.f, 28, 70, 70, .4f}, {330, 1.1f, 1.1f, 240, 214, 228, .4f}, {48, 1.25f, 1.15f, 250, 238, 200, .45f}},
    // Pedragon
    {{0, 1.1f, 1.f, 122, 44, 44, .5f}, {215, 1.15f, 1.f, 58, 70, 108, .55f}, {130, 1.0f, .95f, 76, 106, 72, .45f}, {280, 1.1f, .9f, 52, 40, 74, .6f}, {45, 1.3f, 1.1f, 230, 190, 92, .6f}},
    // Leonhart
    {{210, 1.1f, 1.f, 60, 92, 138, .4f}, {350, 1.2f, .95f, 110, 36, 46, .4f}, {265, 1.f, .95f, 70, 52, 112, .4f}, {150, 1.0f, 1.f, 58, 100, 76, .4f}, {195, .5f, 1.3f, 236, 246, 252, .5f}},
    // Brunor
    {{205, 1.1f, 1.f, 64, 104, 140, .45f}, {25, .3f, .5f, 40, 34, 34, .5f}, {110, .62f, .78f, 70, 92, 56, .45f}, {300, 1.f, .95f, 96, 58, 104, .4f}, {46, 1.35f, 1.1f, 220, 180, 80, .5f}},
    // Vithur
    {{205, 1.2f, 1.1f, 44, 74, 122, .45f}, {130, 1.1f, 1.f, 40, 82, 50, .45f}, {28, 1.3f, 1.05f, 72, 36, 20, .45f}, {300, 1.2f, 1.1f, 60, 22, 70, .5f}, {190, .4f, 1.3f, 232, 240, 250, .5f}},
    // Danyel
    {{350, 1.2f, 1.f, 120, 46, 50, .4f}, {170, 1.1f, 1.05f, 44, 98, 98, .4f}, {265, 1.1f, 1.f, 78, 60, 130, .4f}, {95, 1.1f, 1.f, 92, 116, 60, .4f}, {44, 1.35f, 1.1f, 236, 198, 96, .5f}},
    // Carolyna
    {{265, 1.1f, 1.f, 88, 64, 140, .35f}, {0, 1.2f, 1.f, 130, 46, 52, .35f}, {195, 1.1f, 1.1f, 190, 232, 246, .4f}, {320, 1.1f, 1.1f, 246, 206, 228, .4f}, {46, 1.2f, 1.15f, 250, 236, 190, .45f}},
};

void toHsv(float r, float g, float b, float& h, float& s, float& v) {
    float mx = std::fmax(r, std::fmax(g, b)), mn = std::fmin(r, std::fmin(g, b)), d = mx - mn;
    v = mx; s = mx > 0 ? d / mx : 0; h = 0;
    if (d > 0.0001f) {
        if (mx == r) h = 60.f * std::fmod((g - b) / d + 6.f, 6.f);
        else if (mx == g) h = 60.f * ((b - r) / d + 2.f);
        else h = 60.f * ((r - g) / d + 4.f);
    }
}
void toRgb(float h, float s, float v, float& r, float& g, float& b) {
    float c = v * s, x = c * (1.f - std::fabs(std::fmod(h / 60.f, 2.f) - 1.f)), m = v - c;
    r = g = b = 0;
    int k = int(h / 60.f) % 6;
    if (k == 0) { r = c; g = x; } else if (k == 1) { r = x; g = c; } else if (k == 2) { g = c; b = x; }
    else if (k == 3) { g = x; b = c; } else if (k == 4) { r = x; b = c; } else { r = c; b = x; }
    r += m; g += m; b += m;
}
}  // namespace

SDL_Texture* Gfx::heroSkin(int cls, int skin, bool air) {
    SDL_Texture* base = air ? heroesAir[cls] : heroesV3[cls];
    if (!base || skin <= 0 || skin > 5) return base;
    SDL_Texture*& slot = skinTex_[cls][skin - 1][air ? 1 : 0];
    if (slot || skinTried_[cls][skin - 1][air ? 1 : 0]) return slot ? slot : base;
    skinTried_[cls][skin - 1][air ? 1 : 0] = true;
    std::string p = joinPath(base_, std::string("assets/sprites/") + (air ? "heroes_air/" : "heroes_v3/") + classKey(cls) + ".png");
    SDL_Surface* raw = IMG_Load(p.c_str());
    if (!raw) return base;
    SDL_Surface* s = SDL_ConvertSurfaceFormat(raw, SDL_PIXELFORMAT_RGBA32, 0);
    SDL_FreeSurface(raw);
    if (!s) return base;
    const SkinSpec& k = kSkins[cls][skin - 1];
    const int rows = 4, rh = s->h / rows;
    auto at = [&](int x, int y) { return static_cast<Uint8*>(s->pixels) + y * s->pitch + x * 4; };
    for (int y = 0; y < rh; y++)
        for (int x = 0; x < s->w; x++) {
            Uint8* a = at(x, y);
            bool team = false;   // cor do time: diferente de uma equipe para outra
            for (int r = 1; r < rows && !team; r++) {
                Uint8* o = at(x, y + r * rh);
                team = o[0] != a[0] || o[1] != a[1] || o[2] != a[2];
            }
            if (team || a[3] == 0) continue;
            float h, sa, v, R, G, B;
            toHsv(a[0] / 255.f, a[1] / 255.f, a[2] / 255.f, h, sa, v);
            if (v < 0.13f) continue;                                                     // contorno
            if (h > 10.f && h < 34.f && sa > 0.22f && sa < 0.62f && v > 0.62f) continue;   // pele
            if ((cls == CL_YOHANN || cls == CL_CAROLYNA) && h > 6.f && h < 38.f && sa > 0.2f && sa < 0.8f && v > 0.3f) continue;   // pele escura
            if (sa > 0.24f) {
                toRgb(k.hue, std::fmin(1.f, sa * k.sat), std::fmin(1.f, v * k.val), R, G, B);
            } else {
                float l = 0.35f + v * 0.9f;
                R = a[0] / 255.f * (1.f - k.grey) + std::fmin(1.f, k.r / 255.f * l) * k.grey;
                G = a[1] / 255.f * (1.f - k.grey) + std::fmin(1.f, k.g / 255.f * l) * k.grey;
                B = a[2] / 255.f * (1.f - k.grey) + std::fmin(1.f, k.b / 255.f * l) * k.grey;
            }
            for (int r = 0; r < rows; r++) {
                Uint8* o = at(x, y + r * rh);
                o[0] = Uint8(R * 255.f); o[1] = Uint8(G * 255.f); o[2] = Uint8(B * 255.f);
            }
        }
    slot = SDL_CreateTextureFromSurface(ren_, s);
    SDL_FreeSurface(s);
    if (slot) SDL_SetTextureBlendMode(slot, SDL_BLENDMODE_BLEND);
    return slot ? slot : base;
}

void Gfx::freeSkins() {
    for (auto& c : skinTex_) for (auto& k : c) for (auto*& t : k) { if (t) SDL_DestroyTexture(t); t = nullptr; }
}
