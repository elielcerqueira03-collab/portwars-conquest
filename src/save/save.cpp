#include "save.h"

#include <algorithm>
#include <cstdio>

#include "../core/json.h"
#include "../core/paths.h"
#include "../game/balance.h"

// valores de SDL_GameControllerButton (mantidos aqui para o nucleo nao depender do SDL)
enum { GCB_A = 0, GCB_B = 1, GCB_X = 2, GCB_Y = 3, GCB_BACK = 4, GCB_START = 6, GCB_LSHOULDER = 9, GCB_RSHOULDER = 10,
       GCB_LTRIGGER = 100, GCB_RTRIGGER = 101 };  // gatilhos sao eixos: codigos virtuais 100/101

Settings::Settings() { resetButtons(); }

void Settings::resetButtons() {
    buttons[GA_JUMP] = GCB_A;
    buttons[GA_ATTACK] = GCB_B;
    buttons[GA_SKILL1] = GCB_X;
    buttons[GA_SKILL2] = GCB_Y;
    buttons[GA_SPECIAL] = GCB_RSHOULDER;
    buttons[GA_DEFEND] = GCB_RTRIGGER;
    buttons[GA_INTERACT] = GCB_LSHOULDER;
    buttons[GA_MENU] = GCB_LTRIGGER;
    buttons[GA_PAUSE] = GCB_START;
    buttons[GA_MAP] = GCB_BACK;
    buttons[GA_DASH] = -1;          // padrao: toque duplo na direcao (remapeavel)
}

int masteryNeed(int level) { return level <= 1 ? 0 : 60 * (level - 1) + 30 * (level - 1) * (level - 2); }
int masteryLevel(int xp) {
    int l = 1;
    while (l < MASTERY_MAX && xp >= masteryNeed(l + 1)) l++;
    return l;
}
int masteryTitle(int l) { return l >= 10 ? 4 : l >= 8 ? 3 : l >= 5 ? 2 : l >= 3 ? 1 : 0; }
bool skinUnlocked(const Stats& s, int skin) {
    if (skin <= 0) return skin == 0;
    if (skin >= SKIN_COUNT) return false;
    for (int x : s.heroXp) if (masteryLevel(x) >= skin * 2) return true;
    return false;
}
const char* achievementKey(int a) {
    static const char* k[ACH_COUNT] = {"ach.first_win", "ach.kills10", "ach.builder", "ach.conqueror", "ach.veteran", "ach.core", "ach.tutorial"};
    return (a >= 0 && a < ACH_COUNT) ? k[a] : "?";
}
int cosmeticForAchievement(int a) {
    switch (a) { case ACH_FIRST_WIN: return 1; case ACH_VETERAN: return 2; case ACH_CORE: return 3; default: return 0; }
}
bool cosmeticUnlocked(const Stats& s, int c) {
    if (c == 0) return true;
    for (int a = 0; a < ACH_COUNT; a++) if (cosmeticForAchievement(a) == c && s.has(a)) return true;
    return false;
}

static void backupCorrupt(const std::string& path) {
    std::string bak = path + ".corrompido";
    std::remove(bak.c_str());
    std::rename(path.c_str(), bak.c_str());
}

bool loadSave(const std::string& dir, Settings& st, Stats& stats, std::string& warn) {
    st = Settings();
    stats = Stats();
    std::string err;
    std::string cfg = joinPath(dir, "config.json");
    if (fileExists(cfg)) {
        Json j;
        if (loadJsonFile(cfg, j, err) && j.isObject()) {
            st.name = j.str("name", st.name).substr(0, 15);
            st.lang = j.str("lang", st.lang);
            if (st.lang != "pt_BR" && st.lang != "en") st.lang = "pt_BR";
            st.musicVol = int(j.num("musicVol", st.musicVol));
            st.sfxVol = int(j.num("sfxVol", st.sfxVol));
            st.lowQuality = j.flag("lowQuality", st.lowQuality);
            st.particles = j.flag("particles", st.particles);
            st.parallax = j.flag("parallax", st.parallax);
            st.shake = j.flag("shake", st.shake);
            st.hudHints = j.flag("hudHints", st.hudHints);
            st.rumble = j.flag("rumble", st.rumble);
            st.bigText = j.flag("bigText", st.bigText);
            st.reduceFlashes = j.flag("reduceFlashes", st.reduceFlashes);
            st.wasd = j.flag("wasd", st.wasd);
            st.scaleFill = j.flag("scaleFill", st.scaleFill);
            st.fps = int(j.num("fps", st.fps)) == 30 ? 30 : 60;
            st.lastIp = j.str("lastIp", st.lastIp).substr(0, 40);
            st.onlineServer = j.str("onlineServer", "").substr(0, 128);
            st.gamePort = int(j.num("gamePort", st.gamePort));
            st.discoveryPort = int(j.num("discoveryPort", st.discoveryPort));
            st.prefMode = int(j.num("prefMode", 0)); st.prefMap = int(j.num("prefMap", 0));
            st.prefTime = int(j.num("prefTime", 15)); st.prefDiff = int(j.num("prefDiff", 1));
            st.prefClass = int(j.num("prefClass", 0));
            st.cosmetic = int(j.num("cosmetic", 0));
            st.skin = int(j.num("skin", 0));
            st.tutorialDone = j.flag("tutorialDone", false);
            st.firstRunDone = j.flag("firstRunDone", st.firstRunDone);
            st.lastToken = uint32_t(j.num("lastToken", 0));
            st.lastHost = j.str("lastHost", "");
            const Json& b = j["buttons"];
            // config antigo pode nao ter GA_DASH: mantem padrao seguro sem quebrar
            if (b.isArray() && int(b.size()) <= GA_COUNT)
                for (int i = 0; i < int(b.size()); i++) st.buttons[i] = int(b.at(size_t(i)).asNumber(st.buttons[i]));
            auto clampv = [](int& v, int lo, int hi) { if (v < lo) v = lo; if (v > hi) v = hi; };
            clampv(st.musicVol, 0, 100); clampv(st.sfxVol, 0, 100);
            clampv(st.gamePort, 1024, 65535); clampv(st.discoveryPort, 1024, 65535);
            clampv(st.prefMode, 0, 4); clampv(st.prefDiff, 0, 2); clampv(st.prefClass, 0, CL_COUNT - 1); clampv(st.cosmetic, 0, 3);
        } else {
            warn = "config.json corrompido; usando padroes (" + err + ")";
            backupCorrupt(cfg);
        }
    }
    std::string sp = joinPath(dir, "stats.json");
    if (fileExists(sp)) {
        Json j;
        if (loadJsonFile(sp, j, err) && j.isObject()) {
            stats.matches = int(j.num("matches")); stats.wins = int(j.num("wins")); stats.losses = int(j.num("losses"));
            stats.kills = int(j.num("kills")); stats.deaths = int(j.num("deaths")); stats.assists = int(j.num("assists"));
            stats.captures = int(j.num("captures")); stats.builds = int(j.num("builds")); stats.destroys = int(j.num("destroys"));
            stats.playSeconds = j.num("playSeconds");
            stats.achievements = uint32_t(j.num("achievements"));
            const Json& hx = j["heroXp"];
            const Json& hw = j["heroWins"];
            for (int i = 0; i < 8; i++) {
                if (hx.isArray() && i < int(hx.size())) stats.heroXp[i] = std::max(0, std::min(1000000, int(hx.at(size_t(i)).asNumber(0))));
                if (hw.isArray() && i < int(hw.size())) stats.heroWins[i] = std::max(0, int(hw.at(size_t(i)).asNumber(0)));
            }
        } else {
            warn += (warn.empty() ? "" : "; ") + std::string("stats.json corrompido; estatisticas zeradas");
            backupCorrupt(sp);
        }
    }
    if (!cosmeticUnlocked(stats, st.cosmetic)) st.cosmetic = 0;
    if (!skinUnlocked(stats, st.skin)) st.skin = 0;
    return true;
}

bool saveSettings(const std::string& dir, const Settings& st) {
    Json j = Json::object();
    j.set("version", Json::number(st.version));
    j.set("name", Json::string(st.name));
    j.set("lang", Json::string(st.lang));
    j.set("musicVol", Json::number(st.musicVol));
    j.set("sfxVol", Json::number(st.sfxVol));
    j.set("lowQuality", Json::boolean(st.lowQuality));
    j.set("particles", Json::boolean(st.particles));
    j.set("parallax", Json::boolean(st.parallax));
    j.set("shake", Json::boolean(st.shake));
    j.set("hudHints", Json::boolean(st.hudHints));
    j.set("rumble", Json::boolean(st.rumble));
    j.set("bigText", Json::boolean(st.bigText));
    j.set("reduceFlashes", Json::boolean(st.reduceFlashes));
    j.set("wasd", Json::boolean(st.wasd));
    j.set("scaleFill", Json::boolean(st.scaleFill));
    j.set("fps", Json::number(st.fps));
    j.set("lastIp", Json::string(st.lastIp));
    j.set("onlineServer", Json::string(st.onlineServer));
    j.set("gamePort", Json::number(st.gamePort));
    j.set("discoveryPort", Json::number(st.discoveryPort));
    j.set("prefMode", Json::number(st.prefMode));
    j.set("prefMap", Json::number(st.prefMap));
    j.set("prefTime", Json::number(st.prefTime));
    j.set("prefDiff", Json::number(st.prefDiff));
    j.set("prefClass", Json::number(st.prefClass));
    j.set("cosmetic", Json::number(st.cosmetic));
    j.set("skin", Json::number(st.skin));
    j.set("tutorialDone", Json::boolean(st.tutorialDone));
    j.set("firstRunDone", Json::boolean(st.firstRunDone));
    j.set("lastToken", Json::number(double(st.lastToken)));
    j.set("lastHost", Json::string(st.lastHost));
    Json b = Json::array();
    for (int i = 0; i < GA_COUNT; i++) b.push(Json::number(st.buttons[i]));
    j.set("buttons", b);
    return writeTextFileAtomic(joinPath(dir, "config.json"), j.dump(2));
}

bool saveStats(const std::string& dir, const Stats& s) {
    Json j = Json::object();
    j.set("version", Json::number(1));
    j.set("matches", Json::number(s.matches)); j.set("wins", Json::number(s.wins)); j.set("losses", Json::number(s.losses));
    j.set("kills", Json::number(s.kills)); j.set("deaths", Json::number(s.deaths)); j.set("assists", Json::number(s.assists));
    j.set("captures", Json::number(s.captures)); j.set("builds", Json::number(s.builds)); j.set("destroys", Json::number(s.destroys));
    j.set("playSeconds", Json::number(s.playSeconds));
    j.set("achievements", Json::number(double(s.achievements)));
    Json hx = Json::array(), hw = Json::array();
    for (int i = 0; i < 8; i++) { hx.push(Json::number(s.heroXp[i])); hw.push(Json::number(s.heroWins[i])); }
    j.set("heroXp", hx); j.set("heroWins", hw);
    return writeTextFileAtomic(joinPath(dir, "stats.json"), j.dump(2));
}
