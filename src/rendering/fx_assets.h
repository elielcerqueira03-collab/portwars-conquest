#pragma once
#include <SDL.h>

#include "gfx.h"

namespace fx2 {
constexpr int SHEET_W = 512, SHEET_H = 128;
constexpr int RING_FRAMES = 12;
constexpr int RING_Y = 0;
constexpr int BEAM_X = 0, BEAM_Y = 32, BEAM_W = 32, BEAM_H = 64;
constexpr int SOUL_X = 32, SOUL_Y = 32, SOUL_W = 16, SOUL_H = 16, SOUL_FRAMES = 4;
constexpr int LINE_X = 112, LINE_Y = 32, LINE_W = 32, LINE_H = 8;
constexpr int STAR_X = 112, STAR_Y = 40, STAR_W = 8, STAR_H = 8;
constexpr int FOG_X = 144, FOG_Y = 32, FOG_W = 128, FOG_H = 48;
constexpr int PETAL_X = 272, LEAF_X = 280, MOTE_X = 288, EMBER_X = 296, WISP_X = 304, SHARD_X = 312;
constexpr int ICON_Y = 32, ICON_SIZE = 8;
}  // namespace fx2

struct FxAssets {
    SDL_Texture* sheet = nullptr;
    SDL_Texture* sheetAdd = nullptr;
    SDL_Texture* grade = nullptr;
    SDL_Texture* vignette = nullptr;
    SDL_Texture* pets = nullptr;   // pets de bencao (16x16, 4 linhas x 4 quadros)
    SDL_Texture* nina = nullptr;   // Nina, a curandeira (48x48, 8 quadros)
    bool tried = false;
    void ensure(Gfx& g);
    void release();
};
