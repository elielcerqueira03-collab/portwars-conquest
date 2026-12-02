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
    int prefMode = 0, prefMap = 0, prefTime = 10, prefDiff = 1, prefClass = 0;
    int cosmetic = 0;
    int skins[8] = {};              // cor propria escolhida para cada heroi
    uint8_t look(int cls) const { return uint8_t((cosmetic & 3) | (skins[cls & 7] << 2)); }
    uint8_t look() const { return look(prefClass); }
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
    int heroXp[8] = {};             // maestria: experiencia acumulada com cada heroi
    int heroWins[8] = {};
    // desafios do dia
    int dailyDay = 0;               // aaaammdd dos desafios atuais
    int dailyProg[3] = {};
    int dailyStreak = 0;            // dias seguidos com os tres feitos
    int dailyLast = 0;              // ultimo dia com os tres feitos
    int dailyTotal = 0;             // desafios cumpridos ao todo
    bool has(int a) const { return (achievements >> a) & 1u; }
};

constexpr int MASTERY_MAX = 10, SKIN_COUNT = 6;   // cor 0 = original
int masteryNeed(int level);                       // experiencia total para chegar ao nivel (1 = 0)
int masteryLevel(int xp);
int masteryTitle(int level);                      // 0 recruta, 1 guerreiro, 2 veterano, 3 mestre, 4 lenda
bool skinUnlocked(const Stats& s, int cls, int skin);   // niveis 2, 4, 6, 8 e 10 com o proprio heroi
// Desafios do dia: tres por dia, iguais para todo mundo, sorteados pela data
enum DailyKind { DK_PLAY, DK_HERO, DK_ARENA_WIN, DK_KILLS, DK_ASSISTS, DK_DESTROYS, DK_CAPTURES, DK_BUILDS, DK_CASTLE_WIN, DK_WIN, DK_COUNT };
struct DailyGoal { int kind = 0, need = 1, hero = 0; };
struct DailyMatch { bool won = false, arena = false, castle = false; int hero = 0, kills = 0, assists = 0, destroys = 0, captures = 0, builds = 0; };
constexpr int DAILY_XP = 60, DAILY_BONUS_XP = 120;
int todayNumber();                                // aaaammdd no relogio do aparelho
DailyGoal dailyGoal(int day, int i);
void dailyRefresh(Stats& s, int day);             // vira o dia: zera o progresso
bool dailyDone(const Stats& s, int i);
// soma a partida; devolve a mascara dos desafios concluidos agora (bit 3 = fechou os tres) e quanto de maestria ganhou
int dailyAdd(Stats& s, const DailyMatch& m, int& xp);
const char* achievementKey(int a);
int cosmeticForAchievement(int a);   // cosmetico liberado (0 = nenhum)
bool cosmeticUnlocked(const Stats& s, int cosmetic);

bool loadSave(const std::string& dir, Settings& st, Stats& stats, std::string& warn);
bool saveSettings(const std::string& dir, const Settings& st);
bool saveStats(const std::string& dir, const Stats& stats);
