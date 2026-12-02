// Laco principal da simulacao: entradas, herois, tropas, estruturas, captura, economia e vitoria
#include "sim.h"
#include "powers.h"

#include <cstring>

using namespace simx;

const char* modeKey(GameMode m) {
    switch (m) {
        case GameMode::CastleWar: return "mode.castle";
        case GameMode::Duel: return "mode.duel";
        case GameMode::FourKingdoms: return "mode.ffa";
        case GameMode::Coop: return "mode.coop";
        case GameMode::Training: return "mode.training";
        case GameMode::Arena: return "mode.arena";
    }
    return "mode.castle";
}
const char* modeMapTag(GameMode m) {
    switch (m) {
        case GameMode::CastleWar: return "castle";
        case GameMode::Duel: return "duel";
        case GameMode::FourKingdoms: return "ffa";
        case GameMode::Coop: return "coop";
        case GameMode::Training: return "training";
        case GameMode::Arena: return "arena";
    }
    return "castle";
}

static std::vector<Blocker> gBlockers;

bool flagCapturable(int f, int team, const uint8_t* owners, const float* xs, const float* ys, int n, float castleX, float band) {
    if (f < 0 || f >= n || owners[f] != NO_TEAM) return false;
    if (band < 0) return true;   // quatro reinos: todas as bandeiras ficam livres
    float df = xs[f] - castleX;
    for (int g = 0; g < n; g++) {
        if (g == f) continue;
        if (band > 0 && absf(ys[g] - ys[f]) > band) continue;   // outra rota
        float dg = xs[g] - castleX;
        bool sameSide = (dg >= 0) == (df >= 0) || absf(dg) < 24.f;
        bool closer = absf(dg) < absf(df) - 24.f;
        if (sameSide && closer && owners[g] != team) return false;  // falta conquistar uma bandeira antes desta
    }
    return true;
}

bool flagRetakeable(int f, int team, const uint8_t* owners, const float* xs, const float* ys, int n, float castleX, float band) {
    if (f < 0 || f >= n || owners[f] == NO_TEAM || owners[f] == team) return false;
    if (band < 0) return true;
    float df = xs[f] - castleX;
    for (int g = 0; g < n; g++) {
        if (g == f) continue;
        if (band > 0 && absf(ys[g] - ys[f]) > band) continue;
        float dg = xs[g] - castleX;
        bool sameSide = (dg >= 0) == (df >= 0) || absf(dg) < 24.f;
        bool closer = absf(dg) < absf(df) - 24.f;
        if (sameSide && closer && owners[g] != team) return false;
    }
    return true;
}

namespace simx {
bool canCapture(const World& w, int f, int team) {
    int c = castleOfTeam(w, team);
    if (c < 0) return false;
    uint8_t owners[MAX_FLAGS];
    float xs[MAX_FLAGS], ys[MAX_FLAGS];
    for (int i = 0; i < w.numFlags; i++) { owners[i] = w.flags[i].owner; xs[i] = w.flags[i].pos.x; ys[i] = w.flags[i].pos.y; }
    const CastleDef& cd = w.map->castles[size_t(c)];
    return flagCapturable(f, team, owners, xs, ys, w.numFlags, (cd.x1 + cd.x2) * 0.5f, w.map->flagBand());
}
bool canRetake(const World& w, int f, int team) {
    if (f < 0 || f >= w.numFlags || w.flags[f].owner == NO_TEAM || w.flags[f].owner == team) return false;
    int c = castleOfTeam(w, team);
    if (c < 0) return false;
    uint8_t owners[MAX_FLAGS];
    float xs[MAX_FLAGS], ys[MAX_FLAGS];
    for (int i = 0; i < w.numFlags; i++) { owners[i] = w.flags[i].owner; xs[i] = w.flags[i].pos.x; ys[i] = w.flags[i].pos.y; }
    const CastleDef& cd = w.map->castles[size_t(c)];
    return flagRetakeable(f, team, owners, xs, ys, w.numFlags, (cd.x1 + cd.x2) * 0.5f, w.map->flagBand());
}
bool gatesDown(const World& w, int team) {
    if (team < 0 || team >= MAX_TEAMS || !w.teams[team].active || w.teams[team].eliminated) return false;
    // o castelo so fica aberto quando cai todo portao, inclusive o reforcado
    for (auto& s : w.structs) if (s.active && s.team == team && (s.type == ST_GATE || s.type == ST_REINFGATE)) return false;
    return true;
}
float siegeStart(const World& w) { return siegeStartOf(float(w.settings.timeLimitMin * 60)); }
bool dominant(const World& w, int team) {
    // maioria das bandeiras a partir dos 5 min, ou um portao inimigo derrubado (como o inibidor do LoL)
    if (w.numFlags > 0 && w.time >= 210.f && w.teams[team].flags * 2 > w.numFlags) return true;
    for (int t = 0; t < MAX_TEAMS; t++) if (t != team && gatesDown(w, t)) return true;
    return false;
}
bool pressure(const World& w, int team) {
    if (team < 0 || team >= MAX_TEAMS) return false;
    if (dominant(w, team)) return true;
    if (w.time < siegeStart(w)) return false;
    // fase final: so quem nao esta atras em bandeiras recebe ondas de elite (desempata a partida)
    for (int t = 0; t < MAX_TEAMS; t++)
        if (t != team && w.teams[t].active && !w.teams[t].eliminated && w.teams[t].flags > w.teams[team].flags) return false;
    return true;
}
}  // namespace simx

namespace simx {
int respawnOptions(const World& w, int team, Vec2* out, int maxOut) {
    int n = 0;
    int c = castleOfTeam(w, team);
    if (c >= 0 && n < maxOut) out[n++] = w.map->castles[size_t(c)].spawn;
    // quarteis construidos, em ordem de id
    int order[MAX_STRUCTS]; int k = 0;
    for (int i = 0; i < MAX_STRUCTS; i++) {
        const Structure& s = w.structs[i];
        if (s.active && s.built && s.team == team && s.type == ST_BARRACKS) order[k++] = i;
    }
    for (int a = 0; a < k; a++)
        for (int b = a + 1; b < k; b++)
            if (w.structs[order[b]].id < w.structs[order[a]].id) std::swap(order[a], order[b]);
    for (int a = 0; a < k && n < maxOut; a++) out[n++] = w.structs[order[a]].pos;
    if (w.map->advancedRespawn)
        for (int f = 0; f < w.numFlags && n < maxOut; f++)
            if (w.flags[f].owner == team) out[n++] = w.flags[f].pos;
    return n;
}
Vec2 respawnPoint(const World& w, const Hero& h) {
    Vec2 opts[16];
    int n = respawnOptions(w, h.team, opts, 16);
    if (n == 0) return h.body.pos;
    Vec2 p = opts[h.spawnChoice % n];
    p.x += float(int(h.slot) - 1) * 6.f;
    return p;
}
}  // namespace simx

bool Sim::init(const MatchSettings& s, const Map* map, const Balance* bal, uint32_t seed, std::string& err) {
    w = World();
    w.map = map;
    w.bal = bal;
    w.settings = s;
    w.rng = Rng(seed);
    for (auto& p : pending_) p.clear();
    for (auto& b : brains) b = BotBrain();
    const bool arena = s.mode == GameMode::Arena;
    switch (s.mode) {
        case GameMode::FourKingdoms: case GameMode::Arena: w.numTeams = 4; break;
        default: w.numTeams = 2; break;
    }
    for (int t = 0; t < w.numTeams && arena; t++) {
        // arena: cada jogador e uma equipe; so ficam ativas as equipes com alguem; nada de castelo, tropa ou bandeira
        bool used = false;
        for (int i = 0; i < MAX_HEROES; i++) if (s.slots[i].used && s.slots[i].team == t) used = true;
        w.teams[t].active = used;
        w.teams[t].supplies = 0;
        w.teams[t].waveTimer = 1e9f;
        // ponto de nascimento da equipe (o "castelo" da arena so tem o spawn, sem estruturas)
        for (size_t c = 0; c < map->castles.size(); c++) if (map->castles[c].team == t) w.teams[t].castle = int(c);
    }
    for (int t = 0; t < w.numTeams && !arena; t++) {
        bool ok = false;
        for (auto& c : map->castles) if (c.team == t) ok = true;
        if (!ok) { err = "o mapa nao tem castelo para a equipe " + std::to_string(t); return false; }
        w.teams[t].active = true;
        w.teams[t].supplies = float(bal->startSupplies);
        w.teams[t].waveTimer = bal->freeWaveInterval * 0.5f;
    }
    w.unitCap = s.unitCapOverride > 0 ? s.unitCapOverride : map->unitCap > 0 ? map->unitCap : bal->unitCap;
    w.numFlags = arena ? 0 : std::min(int(map->flags.size()), MAX_FLAGS);
    for (int f = 0; f < w.numFlags; f++) w.flags[f].pos = map->flags[size_t(f)];
    if (arena) w.unitCap = 0;
    else setupCastles(w);
    bool humanTeam[MAX_TEAMS] = {false, false, false, false};
    for (int i = 0; i < MAX_HEROES; i++) {
        const SlotConfig& sc = s.slots[i];
        Hero& h = w.heroes[i];
        h = Hero();
        h.slot = uint8_t(i);
        if (!sc.used) continue;
        if (sc.team >= w.numTeams) { err = "equipe invalida no slot " + std::to_string(i); return false; }
        h.active = true;
        h.bot = sc.bot;
        h.team = sc.team;
        h.cls = sc.cls < CL_COUNT ? sc.cls : CL_ELYEL;
        h.cosmetic = sc.cosmetic;
        std::strncpy(h.name, sc.name.c_str(), sizeof h.name - 1);
        h.level = 1;
        h.maxHp = h.hp = heroMaxHp(w, h);
        h.gold = float(bal->startGold);
        h.body.w = 10; h.body.h = 20;
        h.body.pos = respawnPoint(w, h);
        int c = castleOfTeam(w, h.team);
        h.facing = int8_t(c >= 0 ? map->castles[size_t(c)].facing : 1);
        h.invuln = bal->spawnProtect;
        // ultimate comeca a partida em recarga (metade do tempo), como nos MOBAs
        if (bal->classes[h.cls].ab[AB_SPECIAL].kind == AbKind::Ultimate) h.cd[AB_SPECIAL] = bal->classes[h.cls].ab[AB_SPECIAL].cooldown * 0.5f;
        if (!sc.bot) humanTeam[h.team] = true;
    }
    for (int t = 0; t < w.numTeams; t++) w.teams[t].ai = !humanTeam[t];
    w.timeLeft = s.timeLimitMin > 0 ? float(s.timeLimitMin * 60) : -1.f;
    w.state = MatchState::Playing;
    if (!arena) {
        setupBoss(w);
        setupJungle(w);
    } else {
        w.ninaNext = -1.f;
    }
    return true;
}

void Sim::setInput(int slot, const InputCmd& in) {
    if (slot < 0 || slot >= MAX_HEROES) return;
    Hero& h = w.heroes[slot];
    h.input = in;
    h.input.mx = int8_t(clampi(in.mx, -1, 1));
    h.input.my = int8_t(clampi(in.my, -1, 1));
    h.lastSeq = in.seq;
}

void Sim::action(int slot, const ActionCmd& a) {
    if (slot < 0 || slot >= MAX_HEROES || pending_[slot].size() >= 8) return;
    pending_[slot].push_back(a);
}

void Sim::setBot(int slot, bool bot) {
    if (slot < 0 || slot >= MAX_HEROES) return;
    w.heroes[slot].bot = bot;
    brains[slot] = BotBrain();
    w.heroes[slot].input = InputCmd();
}

static void doRespawn(World& w, Hero& h) {
    if (h.pendingClass < CL_COUNT) h.cls = h.pendingClass;
    h.pendingClass = 255;
    h.maxHp = heroMaxHp(w, h);
    h.hp = h.maxHp;
    h.state = HeroState::Alive;
    h.invuln = w.bal->spawnProtect;
    for (int a = 0; a < AB_COUNT; a++) if (a != AB_SPECIAL) h.cd[a] = 0;   // a ultimate continua em recarga
    h.act = -1;
    h.stun = h.freeze = h.barrier = 0;
    h.blocking = false;
    h.body.vel = Vec2();
    h.body.pos = respawnPoint(w, h);
    h.body.onGround = false;
    w.emit(EV_RESPAWN, h.body.pos.x, h.body.pos.y, h.slot, h.team);
}

static float teamScore(const World& w, int t) {
    float sc = float(w.teams[t].flags) * 150.f;
    for (auto& s : w.structs) {
        if (!s.active || s.team != t) continue;
        if (s.type == ST_CORE) sc += 1000.f * s.hp / s.maxHp;
        else if (s.type == ST_GATE) sc += 200.f * s.hp / s.maxHp;
    }
    return w.teams[t].eliminated ? -1.f : sc;
}

static void updateFlags(World& w) {
    const Balance& b = *w.bal;
    for (int f = 0; f < w.numFlags; f++) {
        Flag& fl = w.flags[f];
        float cnt[MAX_TEAMS] = {0, 0, 0, 0};
        for (auto& h : w.heroes) {
            if (!h.active || h.state != HeroState::Alive) continue;
            if (absf(h.body.pos.x - fl.pos.x) <= b.captureRadiusX && absf(h.body.pos.y - fl.pos.y) <= b.captureRadiusY) cnt[h.team] += 1.f;
        }
        for (auto& u : w.units) {
            if (!u.active) continue;
            if (absf(u.body.pos.x - fl.pos.x) <= b.captureRadiusX && absf(u.body.pos.y - fl.pos.y) <= b.captureRadiusY) cnt[u.team] += 0.5f;
        }
        int present = 0, T = -1;
        for (int t = 0; t < MAX_TEAMS; t++) if (cnt[t] > 0) { present++; T = t; }
        fl.contested = present >= 2;
        if (present == 1 && fl.owner != NO_TEAM) {
            // bandeira da frente troca de dono a qualquer momento depois do comeco (virada)
            bool reopen = w.time >= b.comebackAfter && T != fl.owner && w.teams[T].active && canRetake(w, f, T);
            if (!reopen) present = -1;
        }
        if (fl.owner != NO_TEAM && present <= 0) {   // ninguem atacando: a bandeira volta a ficar firme
            fl.capTeam = fl.owner;
            fl.progress = std::min(1.f, fl.progress + SIM_DT * b.captureDecay);
            continue;
        }
        if (present == 1 && fl.owner == NO_TEAM && !canCapture(w, f, T)) present = -1;
        if (present == 1) {
            float mult = std::min(b.captureMaxMult, 1.f + b.capturePerExtra * (cnt[T] - 1.f));
            if (mult < 1.f) mult = 0.75f;
            if (fl.capTeam != T && fl.progress > 0) {
                fl.progress -= SIM_DT / b.neutralizeTime * mult;
                if (fl.progress <= 0) {
                    fl.progress = 0;
                    if (fl.owner != NO_TEAM) {
                        w.emit(EV_NEUTRAL, fl.pos.x, fl.pos.y, uint8_t(f), fl.owner);
                        fl.owner = NO_TEAM;
                    }
                    fl.capTeam = uint8_t(T);
                }
            } else {
                fl.capTeam = uint8_t(T);
                fl.progress += SIM_DT / b.captureTime * mult;
                if (fl.progress >= 1.f) {
                    fl.progress = 1.f;
                    fl.owner = uint8_t(T);
                    w.emit(EV_CAPTURE, fl.pos.x, fl.pos.y, uint8_t(f), uint8_t(T));
                    GameEvent fe; fe.type = EV_CAPTURE; fe.a = uint8_t(f); fe.b = uint8_t(T); fe.c = 255;
                    for (auto& h : w.heroes) {
                        if (!h.active || h.state != HeroState::Alive || h.team != T) continue;
                        if (absf(h.body.pos.x - fl.pos.x) > b.captureRadiusX || absf(h.body.pos.y - fl.pos.y) > b.captureRadiusY) continue;
                        h.stats.captures++;
                        h.gold = std::min(float(b.goldMax), h.gold + float(b.goldCapture));
                        grantXp(w, h, float(b.xpCapture));
                        if (fe.c == 255) fe.c = h.slot;
                    }
                    w.feed.push_back(fe);
                }
            }
        } else if (present <= 0) {
            if (fl.progress > 0) fl.progress = std::max(0.f, fl.progress - SIM_DT * b.captureDecay);
        }
    }
    for (int t = 0; t < MAX_TEAMS; t++) w.teams[t].flags = 0;
    for (int f = 0; f < w.numFlags; f++) if (w.flags[f].owner != NO_TEAM) w.teams[w.flags[f].owner].flags++;
    // aviso unico quando a equipe entra em dominio (ondas de elite e portoes inimigos frageis)
    for (int t = 0; t < MAX_TEAMS; t++)
        if (w.teams[t].active && !w.teams[t].eliminated && !w.teams[t].dominanceAnnounced && w.time < siegeStart(w) && dominant(w, t)) {
            w.teams[t].dominanceAnnounced = true;
            GameEvent fe; fe.type = EV_DOMINATION; fe.a = uint8_t(t);
            w.feed.push_back(fe);
        }
}

static void updateEconomy(World& w) {
    const Balance& b = *w.bal;
    int maxFlags = 0;
    for (int t = 0; t < MAX_TEAMS; t++) if (w.teams[t].active && !w.teams[t].eliminated) maxFlags = std::max(maxFlags, w.teams[t].flags);
    for (int t = 0; t < MAX_TEAMS; t++) {
        TeamState& ts = w.teams[t];
        if (!ts.active || ts.eliminated) continue;
        bool behind = ts.flags + 2 <= maxFlags;
        ts.supplies = std::min(float(b.suppliesMax), ts.supplies + SIM_DT * (b.suppliesBase + b.suppliesPerFlag * float(ts.flags) + (behind ? b.comebackSupplies : 0.f)));
        if (ts.coreAlarm > 0) ts.coreAlarm -= SIM_DT;
    }
    for (auto& h : w.heroes) {
        if (!h.active || w.teams[h.team].eliminated) continue;
        const TeamState& ts = w.teams[h.team];
        bool behind = ts.flags + 2 <= maxFlags;
        h.gold = std::min(float(b.goldMax), h.gold + SIM_DT * (b.goldPerSec + b.goldPerFlag * float(ts.flags) + (behind ? b.comebackGold : 0.f)));
    }
}

static void freeWaves(World& w) {
    if (!w.settings.freeWaves || w.bal->freeWaveCount <= 0) return;
    for (int t = 0; t < MAX_TEAMS; t++) {
        TeamState& ts = w.teams[t];
        if (!ts.active || ts.eliminated) continue;
        ts.waveTimer -= SIM_DT;
        if (ts.waveTimer > 0) continue;
        // fim de partida: ondas mais frequentes para forcar o desfecho
        bool press = pressure(w, t);
        ts.waveTimer = w.bal->freeWaveInterval * (press ? 0.6f : w.time > 330 ? 0.75f : 1.f);
        if (w.teamUnits(t) >= w.unitCap - 2) continue;  // deixa vagas para o recrutamento dos jogadores
        int c = ts.castle;
        if (c < 0) continue;
        Vec2 p = w.map->castles[size_t(c)].barracks;
        int waveNo = int(w.time / w.bal->freeWaveInterval);
        // ondas crescem a cada 5 minutos; a IA do cooperativo recebe reforcos conforme a dificuldade
        int count = w.bal->freeWaveCount + int(w.time / 210.f);
        // quatro reinos: castelo do meio e atacado dos dois lados e ganha reforco
        if (w.settings.mode == GameMode::FourKingdoms && w.map->castles[size_t(c)].gates.size() > 1) count += 2;
        if (w.settings.mode == GameMode::Coop && ts.ai) count += 1 + int(w.settings.difficulty);
        // mapa com rotas: um grupo por rota em cada onda
        int nl = std::max(1, int(w.map->lanes.size()));
        for (int l = 0; l < nl; l++) {
        ts.laneNext = l;
        if (l > 0 && w.teamUnits(t) >= w.unitCap - 1) break;
        if (w.map->laneCap > 0) {
            int inLane = 0;
            for (auto& u : w.units) if (u.active && u.team == t && u.owner < 0 && u.lane == l) inLane++;
            if (inLane >= w.map->laneCap) continue;   // rota cheia: a onda vai para as outras
        }
        for (int k = 0; k < count; k++) {
            int type = UT_SOLDIER;
            if (k == 1 && waveNo % 2 == 1) type = UT_ARCHER;
            if (k == 2) type = UT_SPEAR;
            if (k == 0 && waveNo > 0 && waveNo % (w.time > 330 ? 2 : 4) == 0) type = UT_SIEGE;
            int u = spawnUnit(w, type, t, -1, Vec2(p.x + float(k) * 8.f * w.map->castles[size_t(c)].facing, p.y));
            if (u >= 0) w.units[u].order = TroopOrder::Attack;
        }
        }
        if (press) {
            // ondas de elite: cavaleiro + maquina de cerco (ignoram a reserva de vagas)
            for (int type : {UT_KNIGHT, UT_SIEGE}) {
                int u = spawnUnit(w, type, t, -1, p);
                if (u >= 0) { w.units[u].order = TroopOrder::Attack; w.units[u].boost = 20.f; }
            }
        }
    }
}

static void endMatch(World& w, uint8_t winner) {
    w.state = MatchState::Ended;
    w.winner = winner;
    w.emit(EV_MATCH_END, 0, 0, winner);
    GameEvent fe; fe.type = EV_MATCH_END; fe.a = winner;
    w.feed.push_back(fe);
}

static int arenaKills(const World& w, int t) {
    int k = 0;
    for (auto& h : w.heroes) if (h.active && h.team == t) k += h.stats.kills;
    return k;
}

static void checkArenaVictory(World& w) {
    int best = -1, bt = -1;
    bool tie = false;
    for (int t = 0; t < MAX_TEAMS; t++) {
        if (!w.teams[t].active) continue;
        int k = arenaKills(w, t);
        if (k >= ARENA_KILLS) { endMatch(w, uint8_t(t)); return; }
        if (k > best) { best = k; bt = t; tie = false; }
        else if (k == best) tie = true;
    }
    if (w.timeLeft < 0) return;
    if (w.state == MatchState::Playing) {
        w.timeLeft -= SIM_DT;
        if (w.timeLeft <= 0) {
            w.timeLeft = 0;
            if (!tie && bt >= 0) endMatch(w, uint8_t(bt));
            else { w.state = MatchState::SuddenDeath; w.suddenLeft = w.bal->suddenDeath; }   // proximo abate decide
        }
    } else if (w.state == MatchState::SuddenDeath) {
        if (!tie && bt >= 0) { endMatch(w, uint8_t(bt)); return; }
        w.suddenLeft -= SIM_DT;
        if (w.suddenLeft <= 0) endMatch(w, NO_TEAM);
    }
}

// Cerco final: quem esta atras em bandeiras perde vida do nucleo aos poucos, ate cair
static void updateSiege(World& w) {
    if (w.state != MatchState::Playing || w.numFlags == 0 || w.settings.mode == GameMode::Arena || w.settings.mode == GameMode::Training) return;
    if (w.time < siegeStart(w)) return;
    int best = 0;
    for (int t = 0; t < MAX_TEAMS; t++) if (w.teams[t].active && !w.teams[t].eliminated) best = std::max(best, w.teams[t].flags);
    const bool ffa = w.settings.mode == GameMode::FourKingdoms;   // quatro reinos: queima so o ultimo colocado
    int worst = 99;
    for (int t = 0; t < MAX_TEAMS; t++) if (w.teams[t].active && !w.teams[t].eliminated) worst = std::min(worst, w.teams[t].flags);
    float span = w.settings.timeLimitMin > 0 ? float(w.settings.timeLimitMin * 60) * SIEGE_BURN : SIEGE_UNLIMITED * 0.5f;
    for (int t = 0; t < MAX_TEAMS; t++) {
        TeamState& ts = w.teams[t];
        const bool middle = ffa && ts.castle >= 0 && w.map->castles[size_t(ts.castle)].gates.size() > 1;
        int lead = best - ts.flags - (middle ? 1 : 0), ci = ts.coreStruct;
        if (ffa && ts.flags > worst) continue;
        if (!ts.active || ts.eliminated || lead <= 0 || ci < 0 || !w.structs[ci].active || w.structs[ci].team != t) continue;
        Structure& s = w.structs[ci];
        s.hp -= s.maxHp / span * (1.f + 0.35f * float(lead - 1)) * SIM_DT;
        if (ts.coreAlarm <= 0) { w.emit(EV_CORE_ALARM, s.pos.x, s.pos.y, s.team, s.type); ts.coreAlarm = 8.f; }
        if (s.hp <= 0) { s.active = false; w.emit(EV_STRUCT_DIE, s.pos.x, s.pos.y, s.type, s.team); }
    }
}

static void checkVictory(World& w) {
    if (w.state == MatchState::Ended) return;
    if (w.settings.mode == GameMode::Arena) { checkArenaVictory(w); return; }
    for (int t = 0; t < MAX_TEAMS; t++) {
        TeamState& ts = w.teams[t];
        if (!ts.active || ts.eliminated) continue;
        int ci = ts.coreStruct;
        bool alive = ci >= 0 && w.structs[ci].active && w.structs[ci].type == ST_CORE && w.structs[ci].team == t;
        if (!alive) {
            ts.eliminated = true;
            GameEvent fe; fe.type = EV_STRUCT_DIE; fe.a = ST_CORE; fe.b = uint8_t(t); fe.c = 255;
            w.feed.push_back(fe);
            for (auto& u : w.units) if (u.active && u.team == t) u.active = false;
            for (auto& s : w.structs) if (s.active && s.team == t) s.active = false;
            for (auto& h : w.heroes) if (h.active && h.team == t) { h.state = HeroState::Eliminated; h.hp = 0; }
            for (int f = 0; f < w.numFlags; f++) if (w.flags[f].owner == t) { w.flags[f].owner = NO_TEAM; w.flags[f].progress = 0; }
        }
    }
    int aliveTeams = 0, last = -1;
    for (int t = 0; t < MAX_TEAMS; t++) if (w.teams[t].active && !w.teams[t].eliminated) { aliveTeams++; last = t; }
    if (w.settings.mode == GameMode::Coop) {
        if (w.teams[0].eliminated) { endMatch(w, 1); return; }
        if (aliveTeams == 1 && last == 0) { endMatch(w, 0); return; }
    } else if (aliveTeams <= 1) {
        endMatch(w, last >= 0 ? uint8_t(last) : NO_TEAM);
        return;
    }
    if (w.timeLeft < 0) return;
    auto leader = [&](bool& tie) {
        float best = -2; int bt = -1; tie = false;
        for (int t = 0; t < MAX_TEAMS; t++) {
            if (!w.teams[t].active || w.teams[t].eliminated) continue;
            float s = teamScore(w, t);
            if (s > best + 0.5f) { best = s; bt = t; tie = false; }
            else if (absf(s - best) <= 0.5f) tie = true;
        }
        return bt;
    };
    if (w.state == MatchState::Playing) {
        w.timeLeft -= SIM_DT;
        if (w.timeLeft <= 0) {
            w.timeLeft = 0;
            bool tie;
            int bt = leader(tie);
            if (!tie && bt >= 0) endMatch(w, uint8_t(bt));
            else { w.state = MatchState::SuddenDeath; w.suddenLeft = w.bal->suddenDeath; }
        }
    } else if (w.state == MatchState::SuddenDeath) {
        w.suddenLeft -= SIM_DT;
        bool tie;
        int bt = leader(tie);
        if (!tie && bt >= 0) endMatch(w, uint8_t(bt));
        else if (w.suddenLeft <= 0) endMatch(w, NO_TEAM);
    }
}

void Sim::step() {
    w.events.clear();
    if (w.state == MatchState::Ended) return;
    w.map->setTraps(w.trapOpen);
    w.tick++;
    float prevTime = w.time;
    w.time += SIM_DT;
    if (w.settings.mode != GameMode::Arena && w.settings.mode != GameMode::Training && prevTime < siegeStart(w) && w.time >= siegeStart(w)) {
        GameEvent fe; fe.type = EV_FINAL_PHASE;
        w.feed.push_back(fe);
    }
    const Balance& b = *w.bal;
    collectBlockers(w, gBlockers);

    // bots geram entradas e acoes
    for (int i = 0; i < MAX_HEROES; i++) {
        Hero& h = w.heroes[i];
        if (!h.active || !h.bot) continue;
        InputCmd cmd;
        std::vector<ActionCmd> acts;
        botUpdate(w, i, brains, cmd, acts);
        setInput(i, cmd);
        for (auto& a : acts) action(i, a);
    }
    // acoes de menu (recrutar, construir, ordens, classe, renascimento)
    for (int i = 0; i < MAX_HEROES; i++) {
        Hero& h = w.heroes[i];
        for (auto& a : pending_[i]) {
            if (!h.active) continue;
            if (w.settings.mode == GameMode::Arena && (a.type == ActionType::Recruit || a.type == ActionType::Build || a.type == ActionType::Command)) continue;
            switch (a.type) {
                case ActionType::Recruit: recruit(w, i, a.arg); break;
                case ActionType::Build: {
                    int fail = BF_OK;
                    bool ok = buildAt(w, i, a.arg, &fail);
                    if (!ok) w.emit(EV_BUILD_START, h.body.pos.x, h.body.pos.y - 24, a.arg, h.team, uint16_t(i), uint8_t(fail));
                    break;
                }
                case ActionType::Command: if (a.arg <= uint8_t(TroopOrder::Regroup)) commandTroops(w, i, TroopOrder(a.arg)); break;
                case ActionType::ChangeClass: if (a.arg < CL_COUNT) h.pendingClass = a.arg; break;
                case ActionType::SpawnPoint: h.spawnChoice = a.arg; break;
                default: break;
            }
        }
        pending_[i].clear();
    }
    // herois
    for (int i = 0; i < MAX_HEROES; i++) {
        Hero& h = w.heroes[i];
        if (!h.active) continue;
        const ClassDef& cd = b.classes[h.cls];
        // borda de CIMA calculada antes de prevInput ser atualizado (usada pelos portais em updateJungle)
        h.upPressed = h.input.my < 0 && h.prevInput.my >= 0;
        bool inHitstop = h.state == HeroState::Alive && h.hitstop > 0;
        if (h.invuln > 0) h.invuln -= SIM_DT;
        if (!inHitstop) {   // o hitstop nao pode "comer" o atordoamento de quem apanhou
            if (h.stun > 0) h.stun -= SIM_DT;
            if (h.freeze > 0) h.freeze -= SIM_DT;
            if (h.stunImmune > 0) h.stunImmune -= SIM_DT;
        }
        if (h.barrier > 0) h.barrier -= SIM_DT;
        if (!inHitstop) powersUpdate(w, h);
        if (h.siegeBoost > 0) h.siegeBoost -= SIM_DT;
        if (h.regenDelay > 0) h.regenDelay -= SIM_DT;
        for (float& f : h.dmgFrom) if (f > 0) f -= SIM_DT;
        if (h.state == HeroState::Dead) {
            h.respawn -= SIM_DT;
            if (h.respawn <= 0 && !w.teams[h.team].eliminated) doRespawn(w, h);
        } else if (inHitstop) {
            // parada de impacto: congela acao e movimento; os toques feitos agora sao guardados
            // e entregues no primeiro passo livre (um toque curto dentro do hitstop nao se perde)
            uint16_t latchable = BTN_JUMP | BTN_ATTACK | BTN_SKILL1 | BTN_SKILL2 | BTN_SPECIAL;
            if (cd.ab[AB_DEFENSE].kind != AbKind::Block) latchable |= BTN_DEFEND;   // guarda e segurar, nao toque
            h.pressLatch |= uint16_t(h.input.buttons & ~h.prevInput.buttons & latchable);
            h.hitstop -= SIM_DT;
            if (h.hurtFlash > 0) h.hurtFlash -= SIM_DT;
            h.prevInput = h.input;
            continue;
        } else if (h.state == HeroState::Alive) {
            if (h.pressLatch) {
                h.input.buttons |= h.pressLatch;
                h.prevInput.buttons &= uint16_t(~h.pressLatch);
                h.pressLatch = 0;
            }
            if (h.hurtFlash > 0) h.hurtFlash -= SIM_DT;
            updateHeroActions(w, h);
            bool jumped = false;
            heroMove(h, cd, b, *w.map, gBlockers, SIM_DT, w.teams[h.team].abyssBuff > 0 ? b.abyssSpeed : 1.f, &jumped);
            if (jumped) { w.emit(EV_JUMP, h.body.pos.x, h.body.pos.y, 0); powersOnMove(w, h, true, false); }
            repairNearby(w, h, SIM_DT);
            if (h.regenDelay <= 0) {
                float regen = 0;
                if (inOwnCastle(w, h.team, h.body.pos.x) && !gatesDown(w, h.team)) regen = b.castleRegen;
                else
                    for (int f = 0; f < w.numFlags; f++)  // territorio aliado cura devagar
                        if (w.flags[f].owner == h.team && !w.flags[f].contested &&
                            absf(w.flags[f].pos.x - h.body.pos.x) < b.captureRadiusX * 1.5f && absf(w.flags[f].pos.y - h.body.pos.y) < b.captureRadiusY)
                            regen = b.castleRegen * 0.4f;
                if (regen > 0) h.hp = std::min(h.maxHp, h.hp + regen * SIM_DT);
            }
            if (h.body.pos.y > w.map->pixelH() + 32) killHero(w, i, -1);
        }
        h.prevInput = h.input;
    }
    const bool arena = w.settings.mode == GameMode::Arena;
    if (!arena) {
        updateUnits(w);
        updateBoss(w);
        updateJungle(w);
        updateStructures(w);
    }
    updateProjectiles(w);
    powersWorldUpdate(w);
    if (!arena) {
        updateFlags(w);
        updateEconomy(w);
        freeWaves(w);
    }
    updateSiege(w);
    checkVictory(w);
}
