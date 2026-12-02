#include "audio.h"

#include <SDL.h>
#include <SDL_mixer.h>

#include "../core/log.h"
#include "../core/paths.h"

static const char* kSfx[] = {"swing", "hit", "hit_heavy", "crit", "block", "arrow", "magic", "fireball", "explosion", "ice",
                             "jump", "death", "unit_die", "capture", "neutral", "build_start", "build_done", "destroy",
                             "levelup", "respawn", "menu_move", "menu_select", "menu_back", "coin", "alarm", "heal", "dodge",
                             "error", "victory", "defeat",
                             // combate v2 (tools/audio/sfx_gen.py): golpe por arma, impacto por material, ultimates e poderes
                             "swing_sword", "swing_dagger", "swing_spear", "swing_staff", "swing_hammer", "swing_axe", "swing_heavy",
                             "xbow", "hit_cut", "hit_blunt", "hit_metal", "hit_ice", "hit_magic", "hit_fire",
                             "ult_cine", "ult_elyel", "ult_yohann", "ult_pedragon", "ult_leonhart", "ult_brunor", "ult_vithur",
                             "ult_danyel", "ult_carolyna",
                             "hit_low", "ko", "pw_teleport", "pw_quake", "pw_wind", "pw_poison", "pw_roar", "pw_bomb", "pw_freeze"};

bool Audio::init(const std::string& base) {
    if (Mix_OpenAudio(44100, AUDIO_S16SYS, 2, 1024) != 0) {
        logWarn("audio indisponivel: %s (o jogo segue sem som)", Mix_GetError());
        return false;
    }
    Mix_AllocateChannels(24);
    for (const char* n : kSfx) {
        Sfx& sf = sfx_[n];
        for (int v = 1; v <= 4; v++) {
            std::string file = std::string("assets/sfx/") + n + (v == 1 ? std::string() : "_v" + std::to_string(v)) + ".wav";
            std::string p = joinPath(base, file);
            if (v > 1 && !fileExists(p)) break;
            Mix_Chunk* c = Mix_LoadWAV(p.c_str());
            if (!c) { if (v == 1) logWarn("som ausente: %s", p.c_str()); break; }
            sf.chunks.push_back(c);
        }
    }
    // vozes dos herois (tools/audio/voice_gen.py): vo_<heroi>_<categoria>[_vN].wav
    static const char* kHeroes[] = {"elyel", "yohann", "pedragon", "leonhart", "brunor", "vithur", "danyel", "carolyna"};
    static const char* kCats[] = {"death", "ult", "kill", "respawn"};
    for (const char* hn : kHeroes)
        for (const char* cn : kCats) {
            std::string n = std::string("vo_") + hn + "_" + cn;
            Sfx& sf = sfx_[n];
            for (int v = 1; v <= 4; v++) {
                std::string p = joinPath(base, "assets/sfx/voice/" + n + (v == 1 ? std::string() : "_v" + std::to_string(v)) + ".wav");
                if (!fileExists(p)) break;
                if (Mix_Chunk* c = Mix_LoadWAV(p.c_str())) sf.chunks.push_back(c); else break;
            }
        }
    // trilhas de tools/audio/music_gen.py (ogg); se o aparelho nao ler ogg, usa as antigas em wav
    for (const char* n : {"title", "battle", "arena", "forest", "ruins", "boss"}) {
        std::string p = joinPath(base, std::string("assets/music/") + n + ".ogg");
        Mix_Music* m = fileExists(p) ? Mix_LoadMUS(p.c_str()) : nullptr;
        if (!m) {
            std::string w = joinPath(base, std::string("assets/music/") + (std::string(n) == "title" ? "title" : "battle") + ".wav");
            m = Mix_LoadMUS(w.c_str());
            logWarn("musica %s em ogg indisponivel (%s)", n, Mix_GetError());
        }
        music_[n] = m;
    }
    ok_ = true;
    return true;
}

void Audio::shutdown() {
    if (!ok_) return;
    Mix_HaltMusic();
    Mix_HaltChannel(-1);
    for (auto& kv : sfx_) for (Mix_Chunk* c : kv.second.chunks) Mix_FreeChunk(c);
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
    if (it == sfx_.end() || it->second.chunks.empty()) return;
    double now = SDL_GetTicks() / 1000.0;
    if (now - it->second.last < 0.045) return;  // evita o mesmo som empilhado no mesmo instante
    it->second.last = now;
    Sfx& sf = it->second;
    Mix_Chunk* chunk = sf.chunks[sf.next++ % sf.chunks.size()];
    int ch = Mix_PlayChannel(-1, chunk, 0);
    if (ch < 0) return;  // todos os canais ocupados: descarta
    float v = volume > 1.f ? 1.f : volume;
    Mix_Volume(ch, int(MIX_MAX_VOLUME * v * sfxVol_ / 100));
}

bool Audio::voice(int slot, const std::string& name, float volume, bool force) {
    if (!ok_ || volume <= 0.05f || sfxVol_ <= 0 || slot < 0 || slot >= 8) return false;
    auto it = sfx_.find(name);
    if (it == sfx_.end() || it->second.chunks.empty()) return false;
    int& ch = voiceCh_[slot];
    if (ch >= 0 && Mix_Playing(ch)) {
        if (!force) return false;   // o heroi ainda esta falando
        Mix_HaltChannel(ch);
    }
    Sfx& sf = it->second;
    Mix_Chunk* chunk = sf.chunks[sf.next++ % sf.chunks.size()];
    ch = Mix_PlayChannel(-1, chunk, 0);
    if (ch < 0) return false;
    float v = volume > 1.f ? 1.f : volume;
    Mix_Volume(ch, int(MIX_MAX_VOLUME * v * sfxVol_ / 100));
    return true;
}

void Audio::music(const std::string& name) {
    if (!ok_ || name == current_) return;
    current_ = name;
    if (name.empty()) { Mix_FadeOutMusic(400); return; }
    auto it = music_.find(name);
    if (it != music_.end() && it->second) Mix_FadeInMusic(it->second, -1, 600);
}
