// PortWars: Conquest - efeitos sonoros e musica (SDL2_mixer), com limite de sons simultaneos
#pragma once
#include <map>
#include <string>
#include <vector>

#include <SDL_mixer.h>

class Audio {
public:
    bool init(const std::string& baseDir);
    void shutdown();
    void setVolumes(int music, int sfx);
    void play(const std::string& name, float volume = 1.f);
    // voz do heroi (assets/sfx/voice/vo_<heroi>_<categoria>): uma fala por vez para cada slot;
    // 'force' corta a fala atual (morte, ultimate). Devolve false se nao tocou.
    bool voice(int slot, const std::string& name, float volume, bool force = false);
    void music(const std::string& name);   // "" para parar
    bool ok() const { return ok_; }
private:
    // variacoes do mesmo som (nome.wav, nome_v2.wav, nome_v3.wav): toca uma diferente a cada vez
    struct Sfx { std::vector<Mix_Chunk*> chunks; double last = 0; unsigned next = 0; };
    std::map<std::string, Sfx> sfx_;
    std::map<std::string, Mix_Music*> music_;
    int voiceCh_[8] = {-1, -1, -1, -1, -1, -1, -1, -1};   // canal da fala atual de cada heroi
    std::string current_;
    int sfxVol_ = 80;
    bool ok_ = false;
};
