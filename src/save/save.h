// PortWars: Conquest - configuracoes, estatisticas e conquistas (JSON versionado, tolerante a corrupcao)
#pragma once
#include <cstdint>
#include <string>

enum GameAction {
    GA_JUMP, GA_ATTACK, GA_SKILL1, GA_SKILL2, GA_SPECIAL, GA_DEFEND, GA_INTERACT, GA_MENU, GA_PAUSE, GA_MAP, GA_DASH, GA_COUNT
};

struct Settings {
    int version = 1;
    std::string name = "Jogador";
    std::string lang = "pt_BR";
    int musicVol = 60, sfxVol = 80;
    bool lowQuality = false, particles = true, parallax = true, shake = true;
    bool hudHints = true, rumble = true, bigText = false, reduceFlashes = false;
    bool wasd = false;              // teclado: WASD + mouse em vez de setas + QWED
#if (defined(__aarch64__) || defined(__arm__)) && !defined(__SWITCH__)
    bool scaleFill = false;         // Video: Escala Inteira (portatil 640x480 ja e 1:1; evita uma copia extra por quadro)
#else
    bool scaleFill = true;          // Video: Preencher no PC (tela cheia sem faixas pretas grossas)
#endif
    int fps = 60;
    std::string lastIp = "192.168.0.2";
    std::string onlineServer;
    int gamePort = 47820, discoveryPort = 47821;
    int buttons[GA_COUNT];          // botao do SDL_GameController para cada acao (-1 = sem botao)
    int prefMode = 0, prefMap = 0, prefTime = 15, prefDiff = 1, prefClass = 0;
    int cosmetic = 0;
    bool tutorialDone = false;
    bool firstRunDone = false;      // primeira execucao concluida (idioma/nome/tutorial)
    uint32_t lastToken = 0;         // reconexao a ultima sala
    std::string lastHost;
    Settings();
    void resetButtons();
};

enum Achievement {
    ACH_FIRST_WIN, ACH_KILLS10, ACH_BUILDER, ACH_CONQUEROR, ACH_VETERAN, ACH_CORE, ACH_TUTORIAL, ACH_COUNT
};

struct Stats {
    int matches = 0, wins = 0, losses = 0, kills = 0, deaths = 0, assists = 0, captures = 0, builds = 0, destroys = 0;
    double playSeconds = 0;
    uint32_t achievements = 0;
    bool has(int a) const { return (achievements >> a) & 1u; }
};

const char* achievementKey(int a);
int cosmeticForAchievement(int a);   // cosmetico liberado (0 = nenhum)
bool cosmeticUnlocked(const Stats& s, int cosmetic);

bool loadSave(const std::string& dir, Settings& st, Stats& stats, std::string& warn);
bool saveSettings(const std::string& dir, const Settings& st);
bool saveStats(const std::string& dir, const Stats& stats);
