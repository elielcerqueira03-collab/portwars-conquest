#include "audio.h"

#include <SDL.h>
#include <SDL_mixer.h>

#include "../core/log.h"
#include "../core/paths.h"

static const char* kSfx[] = {"swing", "hit", "hit_heavy", "crit", "block", "arrow", "magic", "fireball", "explosion", "ice",
                             "jump", "death", "unit_die", "capture", "neutral", "build_start", "build_done", "destroy",
                             "levelup", "respawn", "menu_move", "menu_select", "menu_back", "coin", "alarm", "heal", "dodge",
                             "error", "victory", "defeat"};

bool Audio::init(const std::string& base) {
    if (Mix_OpenAudio(22050, AUDIO_S16SYS, 2, 1024) != 0) {
        logWarn("audio indisponivel: %s (o jogo segue sem som)", Mix_GetError());
        return false;
    }
    Mix_AllocateChannels(16);
    for (const char* n : kSfx) {
        std::string p = joinPath(base, std::string("assets/sfx/") + n + ".wav");
        Mix_Chunk* c = Mix_LoadWAV(p.c_str());
        if (!c) logWarn("som ausente: %s", p.c_str());
        sfx_[n].chunk = c;
    }
    for (const char* n : {"title", "battle"}) {
        std::string p = joinPath(base, std::string("assets/music/") + n + ".wav");
        Mix_Music* m = Mix_LoadMUS(p.c_str());
        if (!m) logWarn("musica ausente: %s", p.c_str());
        music_[n] = m;
    }
    ok_ = true;
    return true;
}

void Audio::shutdown() {
    if (!ok_) return;
    Mix_HaltMusic();
    Mix_HaltChannel(-1);
    for (auto& kv : sfx_) if (kv.second.chunk) Mix_FreeChunk(kv.second.chunk);
    for (auto& kv : music_) if (kv.second) Mix_FreeMusic(kv.second);
    sfx_.clear(); music_.clear();
    Mix_CloseAudio();
    ok_ = false;
}

void Audio::setVolumes(int music, int sfx) {
    sfxVol_ = sfx;
    if (ok_) Mix_VolumeMusic(MIX_MAX_VOLUME * music / 100);
}

void Audio::play(const std::string& name, float volume) {
    if (!ok_ || volume <= 0.02f || sfxVol_ <= 0) return;
    auto it = sfx_.find(name);
    if (it == sfx_.end() || !it->second.chunk) return;
    double now = SDL_GetTicks() / 1000.0;
    if (now - it->second.last < 0.045) return;  // evita o mesmo som empilhado no mesmo instante
    it->second.last = now;
    int ch = Mix_PlayChannel(-1, it->second.chunk, 0);
    if (ch < 0) return;  // todos os canais ocupados: descarta
    float v = volume > 1.f ? 1.f : volume;
    Mix_Volume(ch, int(MIX_MAX_VOLUME * v * sfxVol_ / 100));
}

void Audio::music(const std::string& name) {
    if (!ok_ || name == current_) return;
    current_ = name;
    if (name.empty()) { Mix_FadeOutMusic(400); return; }
    auto it = music_.find(name);
    if (it != music_.end() && it->second) Mix_FadeInMusic(it->second, -1, 600);
}
