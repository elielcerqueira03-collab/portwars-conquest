// Tela de partida: entrada do jogador, camera, HUD, menu radial, renascimento, placar, pausa, tutorial e resultados
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstdio>

#include "../app.h"
#include "../core/loc.h"
#include "../core/log.h"

static const char* kClassKeys[] = {"class.elyel", "class.yohann", "class.pedragon", "class.leonhart", "class.brunor", "class.vithur", "class.danyel", "class.carolyna"};
static const char* kStructKeys[] = {"st.gate", "st.core", "st.tower", "st.turret", "st.barricade", "st.archer_tower", "st.magic_tower",
                                    "st.catapult", "st.ballista", "st.heal_post", "st.barracks", "st.reinforced_gate"};
static const char* kAbButtons[AB_COUNT] = {"B", "X", "Y", "R1", "R2"};

static int hudSize(int scale) { return scale >= 2 ? 1 : 0; }
static int hudText(Gfx& g, int x, int y, const std::string& s, int scale, Color c = Color{}, Align a = Align::Left, bool shadow = true) {
    return g.textUi(x, y, s, hudSize(scale), c, a, shadow);
}
static int hudTextOutline(Gfx& g, int x, int y, const std::string& s, int scale, Color c = Color{}, Align a = Align::Left,
                          Color ol = rgba(8, 6, 16, 230)) {
    return g.textUiOutline(x, y, s, hudSize(scale), c, a, ol);
}
static int hudTextWidth(Gfx& g, const std::string& s, int scale) { return g.textUiWidth(s, hudSize(scale)); }

std::string App::heroName(int slot) const {
    if (!session || slot < 0 || slot >= MAX_HEROES) return "?";
    return session->view().heroes[slot].name;
}
std::string App::teamName(int team) const {
    char k[16];
    std::snprintf(k, sizeof k, "team.%d", team);
    return T(k);
}

void App::enterGame() {
    wr.reset(session->map);
    const SnapHero& h = session->view().heroes[session->localSlot];
    if (session->map) {
        float x = h.active ? h.x : session->map->castles[0].spawn.x;
        float y = h.active ? h.y : session->map->castles[0].spawn.y;
        for (auto& c : session->map->castles) if (h.active && c.team == h.team) { x = c.spawn.x; y = c.spawn.y; }
        wr.lookAt(x, y - 20);
    }
    local_ = LocalInput();
    paused_ = radialOpen_ = false;
    radialPage_ = 0; radialSel_ = -1;
    resultTimer_ = 0;
    statsRecorded_ = false;
    resultsSel_ = 0;
    feed_.clear();
    bossMusicT_ = 0.f;
    tutStep_ = 0; tutTimer_ = 0; tutStartX_ = h.x;
    respawnClass_ = h.active ? h.cls : 0;
    respawnSpawn_ = 0;
    offlinePausable_ = !session->networked();
    lastAlive_ = -1;
    session->fx.clear();
    session->feed.clear();
    go(Screen::Game);
}

bool App::buildPreview(int type, float& gx, float& gy, int& failKey) const {
    const Snapshot& v = session->view();
    const SnapHero& h = v.heroes[session->localSlot];
    const Map* m = session->map;
    failKey = BF_OK;
    if (!m || !h.active || h.state != uint8_t(HeroState::Alive)) { failKey = BF_DEAD; return false; }
    int best = -1; float bd = 30;
    for (size_t i = 0; i < m->spots.size(); i++) {
        const BuildSpot& s = m->spots[i];
        float dx = absf(s.pos.x - h.x), dy = absf(s.pos.y - h.y);
        if (dy > 28 || dx > bd) continue;
        bd = dx; best = int(i);
    }
    if (best < 0) { failKey = BF_NO_SPOT; gx = h.x; gy = h.y; return false; }
    const BuildSpot& s = m->spots[size_t(best)];
    gx = s.pos.x; gy = s.pos.y;
    for (auto& st : v.structs) if (st.spot == best) { failKey = BF_OCCUPIED; return false; }
    bool owned = s.flag >= 0 ? v.flags[s.flag].owner == h.team : s.team == h.team;
    if (!owned) { failKey = BF_TERRITORY; return false; }
    const StructDef& d = content.bal.structs[type];
    if (d.castleOnly && !s.castle) { failKey = BF_CASTLE_ONLY; return false; }
    if (float(v.teams[h.team].supplies) < float(d.cost) * content.bal.classes[h.cls].buildCost) { failKey = BF_SUPPLIES; return false; }
    return true;
}

// troca {n} no texto traduzido por um numero (ex.: "desperta em {n} s")
static std::string withNum(const char* text, int n) {
    std::string s = text;
    size_t p = s.find("{n}");
    if (p != std::string::npos) s.replace(p, 3, std::to_string(n));
    return s;
}

void App::handleFeed() {
    for (auto& e : session->feed) {
        FeedLine f;
        f.time = 6.f;
        f.color = Color{};
        switch (e.type) {
            case EV_KILLFEED:
                if (e.a < MAX_HEROES) {
                    f.text = heroName(e.a) + " " + T("feed.defeated") + " " + heroName(e.b);
                    {   // fala do vencedor (alta se for o jogador; dos outros, mais baixa)
                        const SnapHero& kh = session->view().heroes[e.a];
                        int me = session->localSlot;
                        if (kh.active && kh.state == uint8_t(HeroState::Alive))
                            audio.voice(e.a, std::string("vo_") + classKey(kh.cls) + "_kill", e.a == me ? 1.f : 0.5f, false);
                    }
                    f.color = teamColor(session->view().heroes[e.a].team, 1);
                } else {
                    f.text = heroName(e.b) + " " + T("feed.fell");
                    f.color = rgba(220, 220, 220);
                }
                break;
            case EV_CAPTURE:
                f.text = teamName(e.b) + " " + T("feed.captured") + " " + std::to_string(e.a + 1);
                f.color = teamColor(e.b, 1);
                break;
            case EV_STRUCT_DIE:
                f.text = std::string(T(kStructKeys[e.a < ST_COUNT ? e.a : 0])) + " - " + teamName(e.b) + " " + T("feed.destroyed");
                f.color = rgba(255, 200, 120);
                if (e.a == ST_CORE) f.text = teamName(e.b) + " " + T("feed.eliminated");
                break;
            case EV_PLAYER_LEFT:
                f.text = heroName(e.a) + " " + T("feed.left");
                f.color = rgba(255, 150, 150);
                break;
            case EV_PLAYER_BACK:
                f.text = heroName(e.a) + " " + T("feed.back");
                f.color = rgba(150, 255, 150);
                break;
            case EV_DOMINATION:
                f.text = teamName(e.a) + " " + T("feed.domination");
                f.color = teamColor(e.a, 1);
                toast(f.text, 4);
                audio.play("alarm", 0.8f);
                break;
            case EV_BOSS_WARN:
                f.text = withNum(T("boss.warn"), e.v);
                f.color = rgba(255, 150, 70);
                toast(f.text, 4);
                audio.play("alarm", 0.8f);
                break;
            case EV_BOSS_SPAWN:
                f.text = T("boss.spawn");
                f.color = rgba(255, 150, 70);
                toast(f.text, 4);
                audio.play("explosion", 0.9f);
                break;
            case EV_BOSS_KILL:
                f.text = (e.b < MAX_HEROES ? heroName(e.b) + " (" + teamName(e.a) + ")" : teamName(e.a)) + " " + withNum(T("boss.kill"), e.v);
                f.color = e.a < MAX_TEAMS ? teamColor(e.a, 1) : rgba(255, 200, 120);
                f.time = 8.f;
                toast(teamName(e.a) + " " + withNum(T("boss.kill"), e.v), 5);
                audio.play("levelup", 1.f);
                break;
            case EV_CAMP_KILL: {
                std::string who = e.b < MAX_HEROES ? heroName(e.b) + " (" + teamName(e.a) + ")" : teamName(e.a);
                std::string cid = e.c < content.bal.creatures.size() ? content.bal.creatures[e.c].id : "boar";
                f.text = who + " " + T(("camp.kill." + cid).c_str());
                f.color = e.a < MAX_TEAMS ? teamColor(e.a, 1) : rgba(255, 200, 120);
                f.time = 7.f;
                if (cid == "wyrm") { toast(teamName(e.a) + " " + T("camp.kill.wyrm"), 5); audio.play("levelup", 1.f); }
                break;
            }
            case EV_NINA:
                f.text = T("feed.nina");
                f.color = rgba(150, 255, 180);
                f.time = 6.f;
                break;
            case EV_CAMP_SPAWN: {
                std::string cid = e.c < content.bal.creatures.size() ? content.bal.creatures[e.c].id : "wyrm";
                f.text = withNum(T(("camp.spawn." + cid).c_str()), e.v);
                f.color = rgba(120, 240, 220);
                toast(f.text, 4);
                audio.play("alarm", 0.6f);
                break;
            }
            case EV_BOSS_BUFF_END:
                f.text = teamName(e.a) + " " + T("boss.buff_end");
                f.color = rgba(200, 200, 210);
                break;
            case EV_FINAL_PHASE:
                f.text = T("feed.final_phase");
                f.color = rgba(255, 140, 100);
                toast(f.text, 4);
                audio.play("alarm", 0.8f);
                break;
            default: continue;
        }
        feed_.push_back(f);
    }
    session->feed.clear();
    while (feed_.size() > 5) feed_.erase(feed_.begin());
}

void App::recordMatchStats() {
    if (statsRecorded_) return;
    statsRecorded_ = true;
    const Snapshot& s = session->latest();
    const SnapHero& h = s.heroes[session->localSlot];
    if (!h.active) return;
    uint32_t before = stats.achievements;
    stats.matches++;
    bool won = s.winner == h.team;
    if (won) stats.wins++; else if (s.winner != NO_TEAM) stats.losses++;
    stats.kills += h.stats.kills; stats.deaths += h.stats.deaths; stats.assists += h.stats.assists;
    stats.captures += h.stats.captures; stats.builds += h.stats.builds; stats.destroys += h.stats.destroys;
    stats.playSeconds += s.time;
    if (!tutorial_ && h.cls < CL_COUNT && s.time > 60.f) {
        // maestria do heroi usado no fim da partida
        int old = masteryLevel(stats.heroXp[h.cls]);
        bool hadSkin[SKIN_COUNT];
        for (int k = 0; k < SKIN_COUNT; k++) hadSkin[k] = skinUnlocked(stats, h.cls, k);
        // desafios do dia: a recompensa vira maestria do heroi usado
        dailyRefresh(stats, todayNumber());
        DailyMatch dm;
        GameMode mode = session->lobby.mode;
        dm.won = won; dm.arena = mode == GameMode::Arena; dm.castle = mode == GameMode::CastleWar; dm.hero = h.cls;
        dm.kills = h.stats.kills; dm.assists = h.stats.assists; dm.destroys = h.stats.destroys; dm.captures = h.stats.captures; dm.builds = h.stats.builds;
        int dailyXp = 0;
        int dailyMask = mode == GameMode::Training ? 0 : dailyAdd(stats, dm, dailyXp);
        stats.heroXp[h.cls] += dailyXp;
        if (dailyMask & 8) toast(std::string(T("daily.all")) + "  +" + std::to_string(dailyXp) + " XP", 5);
        else if (dailyMask) toast(std::string(T("daily.one")) + "  +" + std::to_string(dailyXp) + " XP", 4);
        stats.heroXp[h.cls] += 30 + std::min(60, int(h.stats.kills) * 6) + std::min(40, int(h.stats.captures) * 8) + std::min(30, int(h.stats.assists) * 3) + (won ? 40 : 0);
        if (won) stats.heroWins[h.cls]++;
        int lv = masteryLevel(stats.heroXp[h.cls]);
        if (lv > old) toast(std::string(T(heroKey(h.cls))) + " - " + T("mast.level") + " " + std::to_string(lv), 4);
        for (int k = 1; k < SKIN_COUNT; k++) if (!hadSkin[k] && skinUnlocked(stats, h.cls, k)) toast(std::string(T("mast.new_color")) + ": " + skinName(h.cls, k), 5);
    }
    auto unlock = [&](int a) { stats.achievements |= (1u << a); };
    if (won) unlock(ACH_FIRST_WIN);
    if (h.stats.kills >= 10) unlock(ACH_KILLS10);
    if (h.stats.builds >= 5) unlock(ACH_BUILDER);
    if (h.stats.captures >= 5) unlock(ACH_CONQUEROR);
    if (stats.matches >= 10) unlock(ACH_VETERAN);
    bool enemyCoreDown = false;
    for (int t = 0; t < MAX_TEAMS; t++) if (t != h.team && s.teams[t].active && s.teams[t].eliminated) enemyCoreDown = true;
    if (won && enemyCoreDown) unlock(ACH_CORE);
    if (tutorial_ && won) { unlock(ACH_TUTORIAL); settings.tutorialDone = true; }
    for (int a = 0; a < ACH_COUNT; a++)
        if ((stats.achievements >> a & 1u) && !(before >> a & 1u)) toast(std::string(T("ach.unlocked")) + ": " + T(achievementKey(a)), 4);
    saveAll();
}

void App::updateTutorial() {
    if (!tutorial_ || !session) return;
    const Snapshot& v = session->view();
    const SnapHero& h = v.heroes[session->localSlot];
    if (!h.active) return;
    bool done = false;
    tutTimer_ += 1.f / 60.f;
    switch (tutStep_) {
        case 0: done = absf(h.x - tutStartX_) > 60; break;
        case 1: done = !(h.flags & SH_GROUND) && h.vy < 0; break;
        case 2: done = input.actionPressed(GA_DASH) || input.dashDoubleTap(); break;
        case 3: done = h.act == AB_BASIC; break;
        case 4: done = h.act == AB_SKILL1; break;
        case 5: done = h.act == AB_SKILL2; break;
        case 6: done = h.act == AB_SPECIAL || tutTimer_ > 25.f; break;   // recarga longa: nao prende o jogador
        case 7: for (int f = 0; f < v.numFlags; f++) if (v.flags[f].owner == h.team) done = true; break;
        case 8: for (uint8_t it : h.items) if (it != NO_ITEM) done = true; break;
        case 9: if (tutTimer_ > 2.5f) { finishTutorial(); return; } break;
        default: break;
    }
    if (done && tutStep_ < 9) { tutStep_++; tutTimer_ = 0; audio.play("levelup", 0.8f); }
}

void App::updateGame(float dt) {
    if (!session) { go(Screen::Main); return; }
    if (session->phase == Session::Phase::Closed) {
        std::string why = session->closeReason;
        leaveSession();
        go(Screen::Main);
        toast(T(why.empty() ? "net.host_lost" : why.c_str()), 4);
        return;
    }
    if (session->backToLobby) { session->backToLobby = false; go(Screen::Lobby); return; }
    int me = session->localSlot;
    const SnapHero& mh = session->view().heroes[me];
    bool alive = mh.active && mh.state == uint8_t(HeroState::Alive);
    bool dead = mh.active && mh.state == uint8_t(HeroState::Dead);

    // pausa (offline congela a simulacao; em rede o jogo segue)
    bool pauseToggled = false;
    if (input.actionPressed(GA_PAUSE) && !radialOpen_) {
        paused_ = !paused_; pauseSel_ = 0; pauseToggled = true;
        if (paused_) pauseAnim_ = 0.f;
        audio.play(paused_ ? "menu_select" : "menu_back");
    }
    if (!paused_) { pauseConfirm_ = -1; pauseScore_ = false; }
    if (paused_ && pauseScore_) {
        // "Objetivos e placar" aberto pela pausa: qualquer botao volta
        if (input.pressed(P_B) || input.pressed(P_A)) { pauseScore_ = false; audio.play("menu_back", 0.7f); }
    } else if (paused_ && pauseConfirm_ >= 0) {
        if (input.repeat(P_UP) || input.repeat(P_DOWN) || input.repeat(P_LEFT) || input.repeat(P_RIGHT)) { pauseConfirm_ ^= 1; audio.play("menu_move", 0.6f); }
        if (input.pressed(P_B)) { pauseConfirm_ = -1; audio.play("menu_back"); }
        else if (input.pressed(P_A)) {
            if (pauseConfirm_ == 1) { pauseConfirm_ = -1; paused_ = false; leaveSession(); go(Screen::Main); return; }
            pauseConfirm_ = -1; audio.play("menu_back");
        }
    } else if (paused_) {
        // Continuar, Objetivos, Configuracoes, Controles, [Reiniciar], Sair
        int n = offlinePausable_ ? 6 : 5;
        if (input.repeat(P_UP)) { pauseSel_ = (pauseSel_ + n - 1) % n; audio.play("menu_move", 0.6f); }
        if (input.repeat(P_DOWN)) { pauseSel_ = (pauseSel_ + 1) % n; audio.play("menu_move", 0.6f); }
        if (input.pressed(P_B) && !pauseToggled) paused_ = false;
        if (input.pressed(P_A)) {
            int item = pauseSel_;
            if (!offlinePausable_ && item >= 4) item = 5;
            audio.play("menu_select", 0.8f);
            switch (item) {
                case 0: paused_ = false; break;
                case 1: pauseScore_ = true; break;
                case 2: settingsReturn_ = Screen::Game; go(Screen::Settings); return;
                case 3: controlsReturn_ = Screen::Game; go(Screen::Controls); return;
                case 4: {   // reiniciar a partida local com as mesmas regras
                    HostSession* hs = host();
                    if (hs) {
                        LobbyState L = hs->lobby;
                        int cls = mh.cls;
                        bool tut = tutorial_;
                        paused_ = false;
                        startLocalMatch(L.mode, L.mapId, L.difficulty, L.timeLimit, cls, tut, L.mode == GameMode::Arena);
                        return;
                    }
                    break;
                }
                default: pauseConfirm_ = 0; break;
            }
        }
    }

    // menu radial (L2)
    const bool arenaOnly = session->map->supportsMode("arena") && session->map->modes.size() == 1;
    static int devFrames = 0;
    static const int devShop = std::getenv("PW_SHOP") ? std::atoi(std::getenv("PW_SHOP")) : 0;   // desenvolvimento: abre a loja nesse quadro
    if (!paused_ && (alive || dead) && (input.actionPressed(GA_MENU) || (devShop && ++devFrames == devShop))) {
        radialOpen_ = !radialOpen_;
        radialSel_ = -1;
        radialPage_ = arenaOnly || mh.shop ? 0 : 1;   // longe da loja, abre em construir
        int rec = simx::nextItem(content.bal, arenaOnly ? GameMode::Arena : GameMode::CastleWar, mh.cls, mh.items);
        shopSel_ = rec >= 0 ? rec : 0;
        audio.play(radialOpen_ ? "menu_select" : "menu_back", 0.7f);
    }
    if (!alive && !dead) radialOpen_ = false;
    if (!alive && radialPage_ == 1) radialPage_ = 0;
    wr.ghost.on = false;
    if (radialOpen_) {
        if ((input.pressed(P_L1) || input.pressed(P_R1)) && alive && !arenaOnly) { radialPage_ = 1 - radialPage_; radialSel_ = -1; audio.play("menu_move", 0.6f); }
        if (radialPage_ == 0) updateShop(mh, arenaOnly);
        int n = BUILDABLE_COUNT;
        float dx = float(input.held(P_RIGHT) - input.held(P_LEFT)), dy = float(input.held(P_DOWN) - input.held(P_UP));
        if (radialPage_ == 1 && (dx != 0 || dy != 0)) {
            float ang = std::atan2(dx, -dy);
            if (ang < 0) ang += 6.2832f;
            int idx = int(std::lround(ang / (6.2832f / float(n)))) % n;
            if (idx != radialSel_) audio.play("menu_move", 0.5f);
            radialSel_ = idx;
        }
        if (radialPage_ == 1 && radialSel_ >= 0) {
            int fk;
            float gx, gy;
            bool ok = buildPreview(ST_FIRST_BUILDABLE + radialSel_, gx, gy, fk);
            wr.ghost.on = fk != BF_NO_SPOT && fk != BF_DEAD;
            wr.ghost.type = ST_FIRST_BUILDABLE + radialSel_; wr.ghost.x = gx; wr.ghost.y = gy; wr.ghost.valid = ok;
        }
        if (radialPage_ == 1 && input.pressed(P_A) && radialSel_ >= 0) {
            session->sendAction({ActionType::Build, uint8_t(ST_FIRST_BUILDABLE + radialSel_), 0});
            radialOpen_ = false;
            audio.play("menu_select", 0.7f);
        }
        if (input.pressed(P_B)) { radialOpen_ = false; audio.play("menu_back", 0.6f); }
    }

    // tela de renascimento: heroi pela grade (direcional) e ponto (L1/R1 ou 1/2)
    if (dead && !paused_ && !radialOpen_) {
        if (respawnClick_ >= 0 && respawnClick_ < CL_COUNT) {   // clique no cartao do heroi
            respawnClass_ = respawnClick_;
            session->sendAction({ActionType::ChangeClass, uint8_t(respawnClass_), 0});
            settings.prefClass = respawnClass_;
        }
        int gdx = input.repeat(P_RIGHT) ? 1 : input.repeat(P_LEFT) ? -1 : 0;
        int gdy = input.repeat(P_DOWN) ? 1 : input.repeat(P_UP) ? -1 : 0;
        if ((gdx || gdy) && gridMove(respawnClass_, gdx, gdy) != respawnClass_) {
            respawnClass_ = gridMove(respawnClass_, gdx, gdy);
            session->sendAction({ActionType::ChangeClass, uint8_t(respawnClass_), 0});
            settings.prefClass = respawnClass_;
            audio.play("menu_move", 0.7f);
        }
        if (input.repeat(P_L1) || input.repeat(P_R1)) {
            Vec2 opts[16];
            int n = snapRespawnOptions(session->view(), *session->map, mh.team, opts, 16);
            if (n > 0) {
                respawnSpawn_ = (respawnSpawn_ + (input.repeat(P_R1) ? 1 : n - 1)) % n;
                session->sendAction({ActionType::SpawnPoint, uint8_t(respawnSpawn_), 0});
                audio.play("menu_move", 0.7f);
            }
        }
    }
    respawnClick_ = -1;
    if (alive && lastAlive_ == 0) { respawnClass_ = mh.cls; }
    lastAlive_ = alive ? 1 : 0;

    // entradas do heroi
    updateTouch();
    local_.mx = local_.my = 0;
    local_.held = 0;
    if (alive && !paused_ && !radialOpen_) {
        float ax = input.axisX(), ay = input.axisY();
        int mx = input.held(P_RIGHT) - input.held(P_LEFT);
        int my = input.held(P_DOWN) - input.held(P_UP);
        if (mx == 0 && absf(ax) > 0.35f) mx = ax > 0 ? 1 : -1;
        if (my == 0 && absf(ay) > 0.5f) my = ay > 0 ? 1 : -1;
        // WASD + mouse: parado, o golpe sai para o lado do cursor
        if (settings.wasd && input.mouseClick(0) && !input.usingTouch()) {
            int ux, uy;
            gfx.windowToUi(input.mouseX(), input.mouseY(), ux, uy);
            aimDir_ = float(ux) < (mh.x - wr.camX) * WORLD_TO_UI ? -1 : 1;
            aimT_ = 0.06f;
        }
        if (aimT_ > 0.f) { aimT_ -= dt; if (mx == 0) mx = aimDir_; }
        local_.mx = int8_t(mx); local_.my = int8_t(my);
        struct { GameAction a; uint16_t b; } map[] = {{GA_JUMP, BTN_JUMP}, {GA_ATTACK, BTN_ATTACK}, {GA_SKILL1, BTN_SKILL1}, {GA_SKILL2, BTN_SKILL2},
                                                     {GA_SPECIAL, BTN_SPECIAL}, {GA_DEFEND, BTN_DEFEND}, {GA_INTERACT, BTN_INTERACT}};
        for (auto& e : map) {
            if (input.actionHeld(e.a)) local_.held |= e.b;
            if (input.actionPressed(e.a)) local_.latched |= e.b;
        }
        // dash universal: toque duplo esquerda/direita, Shift ou o botao remapeado (BTN_DASH = 128 em src/game/world.h)
        if (input.dashDoubleTap() || input.actionPressed(GA_DASH)) local_.latched |= BTN_DASH;
    }

    if (!(paused_ && offlinePausable_)) session->update(dt, local_);
    if (!session) return;
    if (session->phase == Session::Phase::Lobby && !session->isHost()) { go(Screen::Lobby); return; }
    const Snapshot& v = session->view();
    if (settings.rumble) {
        const SnapHero& lh = v.heroes[me];
        for (auto& e : session->fx) {
            if ((e.type == EV_HIT || e.type == EV_CRIT) && e.b == 1 && e.a != 2 && lh.active &&
                absf(float(e.x) - lh.x) < 8.f && absf(float(e.y) - (lh.y - 12.f)) < 8.f)
                input.rumble(e.type == EV_CRIT || e.v >= 25 ? 0.75f : 0.4f, e.type == EV_CRIT ? 170 : 110);
            else if ((e.type == EV_HIT || e.type == EV_CRIT) && e.b == 1 && e.a == 0 && lh.active && e.v >= 25 &&
                     absf(float(e.x) - lh.x) < 34.f && absf(float(e.y) - (lh.y - 12.f)) < 24.f)
                input.rumble(0.35f, 80);   // golpe forte do proprio jogador tambem vibra, mais leve
            else if (e.type == EV_HERO_DIE && e.a == me) input.rumble(1.f, 380);
            else if (e.type == EV_STRUCT_DIE && e.b == lh.team && (e.a == ST_GATE || e.a == ST_CORE || e.a == ST_CTOWER || e.a == ST_REINFGATE))
                input.rumble(0.7f, 260);
        }
    }
    wr.onEvents(session->fx, v, audio, me, settings.shake);
    session->fx.clear();
    handleFeed();
    if (!tutorial_ && v.state != uint8_t(MatchState::Ended)) {
        // Colosso vivo e perto do heroi: trilha do chefe (com folga, para nao trocar a toda hora)
        float d = absf(v.boss.x - v.heroes[me].x);
        if (v.boss.hp > 0 && d < 420.f) bossMusicT_ = 6.f;
        else if (bossMusicT_ > 0.f) bossMusicT_ -= dt;
        audio.music(bossMusicT_ > 0.f ? "boss" : musicFor(session->map ? session->map->id : "", session->lobby.mode));
    }
    for (auto& m : wr.messages) {
        toast(T(m.c_str()), 2.5f);
        if (m == "hud.core_attack" || m == "hud.gate_attack") defendT_ = 6.f;
    }
    if (defendT_ > 0.f) defendT_ -= dt;
    wr.messages.clear();
    wr.update(dt);
    for (auto& f : feed_) f.time -= dt;
    feed_.erase(std::remove_if(feed_.begin(), feed_.end(), [](const FeedLine& f) { return f.time <= 0; }), feed_.end());

    // camera
    const SnapHero& hv = v.heroes[me];
    if (hv.active && hv.state == uint8_t(HeroState::Alive)) wr.follow(hv.x, hv.y, hv.facing, input.rightX(), dt);
    else if (hv.active && hv.state == uint8_t(HeroState::Dead) && session->map) {
        Vec2 opts[16];
        int n = snapRespawnOptions(v, *session->map, hv.team, opts, 16);
        if (n > 0) { Vec2 p = opts[respawnSpawn_ % n]; wr.follow(p.x, p.y, 0, 0, dt * 0.6f); }
    } else if (hv.active) {
        // eliminado: acompanha o lider
        for (auto& o : v.heroes) if (o.active && o.state == uint8_t(HeroState::Alive)) { wr.follow(o.x, o.y, o.facing, 0, dt); break; }
    }
    updateTutorial();
    if (!session) return;
    if (session->latest().state == uint8_t(MatchState::Ended)) {
        resultTimer_ += dt;
        if (resultTimer_ > 2.5f) {
            recordMatchStats();
            bool won = session->latest().winner == hv.team;
            audio.music("");
            audio.play(session->latest().winner == NO_TEAM ? "neutral" : won ? "victory" : "defeat");
            radialOpen_ = paused_ = false;
            wr.ghost.on = false;
            screen_ = Screen::Results;
            screenTime_ = 0;
            resultsSel_ = 0;
        }
    }
}

void App::updateResults(float dt) {
    if (!session) { go(Screen::Main); return; }
    LocalInput idle;
    session->update(dt, idle);
    wr.onEvents(session->fx, session->view(), audio, session->localSlot, false);
    session->fx.clear();
    session->feed.clear();
    wr.update(dt);
    if (session->backToLobby) { session->backToLobby = false; go(Screen::Lobby); return; }
    if (session->phase == Session::Phase::Closed) {
        leaveSession();
        go(Screen::Main);
        toast(T("net.host_lost"), 4);
        return;
    }
    if (screenTime_ < 1.0f) return;
    int n = 2;
    if (input.repeat(P_UP) || input.repeat(P_DOWN) || input.repeat(P_LEFT) || input.repeat(P_RIGHT)) { resultsSel_ = (resultsSel_ + 1) % n; audio.play("menu_move", 0.6f); }
    if (input.pressed(P_A)) {
        audio.play("menu_select");
        HostSession* h = host();
        if (resultsSel_ == 0 && h) {
            if (!h->networked()) {
                std::string err;
                h->returnToLobby();
                if (h->startMatch(uint32_t(SDL_GetTicks() * 2654435761u + 3u), err)) { h->matchStarted = false; enterGame(); }
                else toast(T(err.c_str()));
            } else {
                h->returnToLobby();
                localReady_ = true;
                go(Screen::Lobby);
            }
        } else if (resultsSel_ == 0 && client()) {
            toast(T("results.wait_host"), 2);
        } else {
            leaveSession();
            go(Screen::Main);
        }
    }
}

// ---------------------------------------------------------------- desenho

void App::drawGame() {
    if (!session || !session->map) return;
    const Snapshot& v = session->view();
    gfx.beginWorld();
    wr.draw(gfx, v, content.bal, session->localSlot, time_, settings.parallax && !settings.lowQuality);
    gfx.endWorld(wr.shakeX(), wr.shakeY());
    wr.drawOverlay(gfx, v, session->localSlot);
    if (screen_ == Screen::Results) return;
    drawHud();
    const SnapHero& h = v.heroes[session->localSlot];
    // telas por cima do jogo com layout de 640x480: escurecem a tela larga toda e ficam centralizadas
    auto centered = [&](auto&& draw, Uint8 dim) {
        (void)dim;   // os fundos dessas telas usam fullX()/fullW() e cobrem a tela larga toda
        gfx.beginCentered(); draw(); gfx.endCentered();
    };
    if (h.active && h.state == uint8_t(HeroState::Dead) && !radialOpen_) centered([&] { drawRespawn(); }, 150);
    if (radialOpen_ && radialPage_ == 0) centered([&] { drawShop(); }, 150);
    else if (radialOpen_) drawRadial();
    if (input.actionHeld(GA_MAP) && !paused_) centered([&] { drawScoreboard(true); }, 0);
    if (tutorial_ && !radialOpen_) drawTutorial();
    if (touchPlaying()) drawTouch();
    if (paused_) centered([&] { drawPause(); }, 155);
}

static void bar(Gfx& g, int x, int y, int w, int h, float frac, Color c, Color back = rgba(20, 16, 30, 220)) {
    g.fill(x, y, w, h, back);
    int fw = int(float(w - 2) * clampf(frac, 0, 1));
    if (fw > 0) g.fill(x + 1, y + 1, fw, h - 2, c);
}

void App::drawHud() {
    const Snapshot& v = session->view();
    const SnapHero& h = v.heroes[session->localSlot];
    if (!h.active) return;
    const Map& m = *session->map;
    // ---------------------------------------------------------------- HUD moderno (estilo neon)
    // Sem paineis: elementos flutuam nos cantos com texto contornado, barras inclinadas e brilhos.
    enum { HI_COIN, HI_SUPPLIES, HI_TROOPS, HI_HEART, HI_GEM, HI_FLAG, HI_CLOCK, HI_SKULL, HI_SWORD, HI_SHIELD, HI_EMBER, HI_SAP,
           HI_ABYSS, HI_BLESS, HI_CASTLE, HI_CORE, HI_CMD0, HI_WIFI = 20, HI_BOSS, HI_LOCK, HI_STAR };
    const Color kInk = rgba(8, 6, 16, 230);
    Color teamC = teamColor(h.team, 1);
    // faixa escura atras do topo: o cenario nao briga com vida, tempo e placar
    gfx.gradient(0, 0, UI_W, 78, rgba(8, 6, 20, 225), rgba(8, 6, 20, 0));
    // canto superior esquerdo: retrato inclinado, nome, nivel, vida em segmentos e experiencia
    {
        int px = 10, py = 8;
        gfx.glow(px + 22, py + 20, 30, teamColor(h.team), 70);
        gfx.skewBar(px, py, 44, 40, 6, rgba(teamC.r, teamC.g, teamC.b, 230));
        gfx.skewBar(px + 2, py + 2, 40, 36, 6, rgba(14, 12, 26, 240));
        // herois v3 usam o retrato novo (96 px desenhado a 1/3 = 32 px); os outros, o icone antigo
        if (h.cls < CL_COUNT && gfx.heroesV3[h.cls] && gfx.portraits[h.cls])
            gfx.sprite(gfx.portraits[h.cls], 0, 0, 96, 96, px + 6, py + 4, false, 255, Color{}, 0, 32, 32);
        else gfx.icon(IC_HERO0 + h.cls, px + 7, py + 4, 2);
        int nx = px + 54;
        // nome com contraste: placa escura, texto quase branco e sublinhado na cor da equipe
        int lw = hudTextWidth(gfx,h.name, 1);
        gfx.fillRounded(nx - 3, py - 3, lw + 6, 15, 4, rgba(8, 6, 16, 175));
        hudTextOutline(gfx,nx, py, h.name, 1, rgba(255, 248, 240));
        gfx.fill(nx, py + 11, lw, 2, teamC);
        gfx.hudIcon(HI_GEM, nx + lw + 4, py - 6, 20);
        hudTextOutline(gfx,nx + lw + 24, py, std::to_string(h.level), 1, rgba(214, 170, 255));
        // vida: um segmento a cada 20 pontos (como coracoes), inclinados
        const int perSeg = 20;
        int segs = clampi((h.maxHp + perSeg - 1) / perSeg, 1, 12);
        int sw = clampi(156 / segs - 3, 8, 16), sh = 13, sy = py + 15;
        bool low = h.hp * 10 < h.maxHp * 3;
        float pulse = low ? 0.65f + 0.35f * std::sin(time_ * 10.f) : 1.f;
        for (int i = 0; i < segs; i++) {
            int sx = nx + i * (sw + 3);
            gfx.skewBar(sx - 1, sy - 1, sw + 2, sh + 2, 4, kInk);
            gfx.skewBar(sx, sy, sw, sh, 4, rgba(52, 24, 44, 230));
            float fill = clampf(float(h.hp - i * perSeg) / float(perSeg), 0.f, 1.f);
            if (fill <= 0) continue;
            int fw = std::max(2, int(sw * fill));
            Color base = rgba(int(240 * pulse), int(52 * pulse), int(76 * pulse));
            gfx.skewBar(sx, sy, fw, sh, 4, base);
            gfx.skewBar(sx + 3, sy + 1, std::max(1, fw - 4), 3, 1, rgba(255, 150, 160));
        }
        if (h.flags & SH_BARRIER) {   // barreira: segmento azul extra
            int sx = nx + segs * (sw + 3);
            gfx.skewBar(sx - 1, sy - 1, sw + 2, sh + 2, 4, kInk);
            gfx.skewBar(sx, sy, sw, sh, 4, rgba(70, 150, 255));
            gfx.skewBar(sx + 3, sy + 1, sw - 4, 3, 1, rgba(180, 220, 255));
        }
        hudTextOutline(gfx,nx + segs * (sw + 3) + ((h.flags & SH_BARRIER) ? sw + 6 : 4), sy + 2,
                        std::to_string(h.hp), 1, low ? rgba(255, 120, 120) : rgba(255, 220, 225));
        // experiencia: barra fina violeta
        const auto& th = content.bal.levelXp;
        float xpFrac = 1.f;
        if (h.level < int(th.size())) xpFrac = float(h.xp - th[size_t(h.level - 1)]) / float(std::max(1, th[size_t(h.level)] - th[size_t(h.level - 1)]));
        int xw = segs * (sw + 3) - 3;
        gfx.skewBar(nx - 1, sy + sh + 4, xw + 2, 5, 2, kInk);
        gfx.skewBar(nx, sy + sh + 5, xw, 3, 1, rgba(46, 30, 70, 230));
        gfx.skewBar(nx, sy + sh + 5, int(xw * clampf(xpFrac, 0, 1)), 3, 1, rgba(176, 108, 255));
        // experiencia com rotulo: o numero solto vira "150 XP" com icone
        int xpx = nx + xw + 8;
        gfx.hudIcon(HI_GEM, xpx, sy + sh + 1, 16, 255, rgba(176, 108, 255));
        hudTextOutline(gfx,xpx + 17, sy + sh + 1, std::to_string(h.xp) + " " + T("hud.xp"), 0, rgba(214, 170, 255));
    }

    // centro: tempo grande, bandeiras como icones e vida dos nucleos em barras inclinadas
    {
        char tbuf[32];
        bool sudden = v.state == uint8_t(MatchState::SuddenDeath);
        if (sudden) std::snprintf(tbuf, sizeof tbuf, "%s %d", T("hud.sudden"), int(v.suddenLeft));
        else if (v.timeLeft < 0) std::snprintf(tbuf, sizeof tbuf, "%s", T("time.unlimited"));
        else std::snprintf(tbuf, sizeof tbuf, "%d:%02d", int(v.timeLeft) / 60, int(v.timeLeft) % 60);
        hudTextOutline(gfx,UI_W / 2, 8, tbuf, 2, sudden ? rgba(255, 110, 100) : rgba(240, 240, 255), Align::Center);
        const bool arena = m.supportsMode("arena") && m.modes.size() == 1;
        if (arena) {
            // arena PvP: placar de abates (cada jogador na cor da equipe) e meta
            int n = 0;
            for (auto& hh : v.heroes) if (hh.active) n++;
            int cw = 64, x0 = UI_W / 2 - n * (cw + 6) / 2;
            int k = 0;
            for (auto& hh : v.heroes) {
                if (!hh.active) continue;
                int bx = x0 + k * (cw + 6);
                Color tc = teamColor(hh.team, 1);
                bool me = hh.slot == h.slot;
                gfx.skewBar(bx - 1, 29, cw + 2, 22, 4, me ? rgba(tc.r, tc.g, tc.b, 230) : kInk);
                gfx.skewBar(bx + 1, 31, cw - 2, 18, 4, rgba(14, 12, 26, 235));
                if (hh.cls < CL_COUNT && gfx.portraits[hh.cls]) gfx.sprite(gfx.portraits[hh.cls], 0, 0, 96, 96, bx + 3, 32, false, 255, Color{}, 0, 16, 16);
                hudTextOutline(gfx, bx + cw - 8, 33, std::to_string(hh.stats.kills), 1, hh.stats.kills >= ARENA_KILLS - 2 ? rgba(255, 210, 90) : tc, Align::Right);
                k++;
            }
            char gb[64];
            std::snprintf(gb, sizeof gb, T("hud.arena_goal"), ARENA_KILLS);
            hudTextOutline(gfx, UI_W / 2, 54, gb, 0, rgba(220, 215, 240), Align::Center);
        }
        for (int t = 0; t < v.numTeams && v.numTeams == 2 && !arena; t++) {
            float hp = 0;
            for (auto& st : v.structs) if (st.type == ST_CORE && st.team == t) hp = float(st.hp) / std::max(1.f, float(st.maxHp));
            int bw = 70, bx = t == 0 ? UI_W / 2 - 46 - bw : UI_W / 2 + 46;
            int sk = t == 0 ? 3 : -3;
            gfx.skewBar(bx - 1, 12, bw + 2, 9, sk, kInk);
            gfx.skewBar(bx, 13, bw, 7, sk, rgba(30, 24, 44, 230));
            int fw = int(bw * hp);
            if (t == 0) gfx.skewBar(bx + bw - fw, 13, fw, 7, sk, teamColor(t));
            else gfx.skewBar(bx, 13, fw, 7, sk, teamColor(t));
            gfx.hudIcon(HI_CORE, t == 0 ? bx - 22 : bx + bw + 2, 4, 20, 255, teamColor(t, 1));
        }
        if (v.numTeams != 2 && !arena)
            for (int t = 0; t < v.numTeams; t++) {
                float hp = 0;
                for (auto& st : v.structs) if (st.type == ST_CORE && st.team == t) hp = float(st.hp) / std::max(1.f, float(st.maxHp));
                int bw = 46, bx = UI_W / 2 - v.numTeams * 25 + t * 50;
                gfx.skewBar(bx, 52, bw, 5, 2, rgba(30, 24, 44, 230));
                gfx.skewBar(bx, 52, int(bw * hp), 5, 2, teamColor(t));
            }
        int fw = 20;
        for (int f = 0; f < v.numFlags; f++) {
            int fx = UI_W / 2 - v.numFlags * fw / 2 + f * fw;
            Color c = v.flags[f].owner < 4 ? teamColor(v.flags[f].owner, 1) : rgba(150, 150, 165);
            if (v.flags[f].owner < 4) gfx.glow(fx + 10, 40, 10, teamColor(v.flags[f].owner), 80);
            bool blink = v.flags[f].contested && int(time_ * 6) % 2;
            gfx.hudIcon(HI_FLAG, fx, 30, 20, blink ? 140 : 255, blink ? rgba(255, 255, 255) : c);
        }
    }

    // linha de objetivo (abaixo das bandeiras), seta na borda quando o alvo esta fora da tela e pontos por equipe
    if (settings.hudHints && !tutorial_ && !input.usingTouch() && h.state == uint8_t(HeroState::Alive) && !(m.supportsMode("arena") && m.modes.size() == 1)) {
        std::string obj, sub;   // sub: segunda linha (protecao do castelo inimigo)
        float tx = -1.f, ty = -1.f;
        int myCastle = v.teams[h.team].castle;
        uint8_t owners[MAX_FLAGS]; float xs[MAX_FLAGS], ys[MAX_FLAGS];
        for (int f = 0; f < v.numFlags; f++) { owners[f] = v.flags[f].owner; xs[f] = v.flags[f].x; ys[f] = v.flags[f].y; }
        float castleX = 0.f;
        if (myCastle >= 0 && myCastle < int(m.castles.size())) castleX = (m.castles[size_t(myCastle)].x1 + m.castles[size_t(myCastle)].x2) * 0.5f;
        float band = m.flagBand();
        // mesma regra de sim.cpp (flagCapturable / flagRetakeable), com os dados do retrato
        int capFlag = -1; float capD = 1e9f;
        for (int f = 0; f < v.numFlags; f++)
            if (owners[f] == NO_TEAM && flagCapturable(f, h.team, owners, xs, ys, v.numFlags, castleX, band)) {
                float d = absf(xs[f] - h.x);
                if (d < capD) { capD = d; capFlag = f; }
            }
        int myFlags = v.teams[h.team].flags, bestEnemy = 0;
        for (int t = 0; t < v.numTeams; t++) if (t != h.team) bestEnemy = std::max<int>(bestEnemy, v.teams[t].flags);
        int retake = -1;
        if (v.time >= content.bal.comebackAfter && capFlag < 0)
            for (int f = 0; f < v.numFlags; f++)
                if (flagRetakeable(f, h.team, owners, xs, ys, v.numFlags, castleX, band)) { retake = f; break; }
        // portao/nucleo inimigo mais proximo
        int enemyGate = -1, enemyCore = -1; float gd = 1e9f, cdd = 1e9f;
        for (size_t i = 0; i < v.structs.size(); i++) {
            const SnapStruct& st = v.structs[i];
            if (st.team == h.team || st.team >= MAX_TEAMS) continue;
            float d = absf(st.x - h.x);
            if ((st.type == ST_GATE || st.type == ST_REINFGATE) && d < gd) { gd = d; enemyGate = int(i); }
            if (st.type == ST_CORE && d < cdd) { cdd = d; enemyCore = int(i); }
        }
        bool fortified = v.time < content.bal.fortifyUntil;
        bool domination = (v.numFlags > 0 && v.time >= 300.f && myFlags * 2 > v.numFlags);
        char buf[96];
        const float total = v.timeLeft >= 0 ? v.time + v.timeLeft : 0.f;
        const bool burning = !tutorial_ && session->lobby.mode != GameMode::Training && v.timeLeft != 0 && v.time >= siegeStartOf(total) && myFlags != bestEnemy && v.numTeams <= 2;
        if (burning && myFlags < bestEnemy) {
            obj = T("hud.burn");
            int tf = retake >= 0 ? retake : capFlag;
            if (tf >= 0) { tx = xs[tf]; ty = ys[tf]; }
        } else if (burning && enemyCore >= 0 && defendT_ <= 0.f && capFlag < 0) {
            obj = T("hud.burn_enemy"); tx = v.structs[size_t(enemyCore)].x; ty = v.structs[size_t(enemyCore)].y;
        } else if (defendT_ > 0.f && myCastle >= 0 && myCastle < int(m.castles.size())) {
            obj = T("obj.defend"); tx = m.castles[size_t(myCastle)].core.x; ty = m.castles[size_t(myCastle)].core.y;
        } else if (retake >= 0) {
            obj = T("obj.comeback"); tx = xs[retake]; ty = ys[retake];
        } else if (capFlag >= 0) {
            std::snprintf(buf, sizeof buf, "%s %d", T("obj.capture"), capFlag + 1);
            obj = buf; tx = xs[capFlag]; ty = ys[capFlag];
            if (fortified) {
                int left = int(content.bal.fortifyUntil - v.time);
                std::snprintf(buf, sizeof buf, "%s %d:%02d", T("obj.protected"), left / 60, left % 60);
                sub = buf;
            }
        } else if (enemyGate >= 0) {
            obj = T(domination ? "obj.domination" : "obj.gate"); tx = v.structs[size_t(enemyGate)].x; ty = v.structs[size_t(enemyGate)].y;
        } else if (enemyCore >= 0) {
            obj = T("obj.core"); tx = v.structs[size_t(enemyCore)].x; ty = v.structs[size_t(enemyCore)].y;
        }
        // parado numa bandeira neutra que ainda nao pode ser capturada: diz qual vem antes
        for (int f = 0; f < v.numFlags; f++) {
            if (owners[f] != NO_TEAM || absf(xs[f] - h.x) > content.bal.captureRadiusX || absf(ys[f] - h.y) > content.bal.captureRadiusY) continue;
            if (!flagCapturable(f, h.team, owners, xs, ys, v.numFlags, castleX, band) && capFlag >= 0) {
                std::snprintf(buf, sizeof buf, "%s %d", T("obj.locked"), capFlag + 1);
                obj = buf; tx = xs[capFlag]; ty = ys[capFlag];
            }
        }
        if (!obj.empty()) {
            int sz = settings.bigText ? 1 : 0;
            int ow = hudTextWidth(gfx, obj, sz);
            int oy = 56;
            gfx.fillRounded(UI_W / 2 - ow / 2 - 10, oy - 3, ow + 20, sz ? 22 : 17, 6, rgba(10, 8, 24, 170));
            hudTextOutline(gfx, UI_W / 2, oy, obj, sz, rgba(255, 236, 190), Align::Center);
            if (!sub.empty()) hudTextOutline(gfx, UI_W / 2, oy + (sz ? 22 : 17), sub, 0, rgba(191, 244, 255), Align::Center);
            // seta na borda da tela apontando para o alvo
            float sx = (tx - wr.camX) * WORLD_TO_UI, sy = (ty - 12.f - wr.camY) * WORLD_TO_UI;
            if (tx >= 0 && (sx < 0 || sx > UI_W || sy < 0 || sy > UI_H)) {
                float pulse = 0.5f + 0.5f * std::sin(time_ * 6.f);
                int ax = int(clampf(sx, 18.f, float(UI_W - 38))), ay = int(clampf(sy, 96.f, float(UI_H - 130)));
                int ic = sx < 0 ? UK_ARROW_L : UK_ARROW_R;
                gfx.glow(ax + 10, ay + 10, 18, rgba(255, 179, 71), Uint8(60 + 60 * pulse));
                gfx.sprite(gfx.uiKitTex, (ic % 8) * 48, (ic / 8) * 48, 48, 48, ax + (sx < 0 ? -int(3 * pulse) : int(3 * pulse)), ay, false, 255, Color{}, 0, 24, 24);
            }
        }
        // pontos (mesma conta de teamScore em sim.cpp): bandeira 150, portao 200 x vida, nucleo 1000 x vida
        if (v.numTeams == 2) {
            int pts[2] = {0, 0};
            for (int t = 0; t < 2; t++) {
                float sc = float(v.teams[t].flags) * 150.f;
                for (auto& st : v.structs) {
                    if (st.team != t) continue;
                    if (st.type == ST_CORE) sc += 1000.f * float(st.hp) / std::max(1.f, float(st.maxHp));
                    else if (st.type == ST_GATE) sc += 200.f * float(st.hp) / std::max(1.f, float(st.maxHp));
                }
                pts[t] = int(sc);
            }
            char pb[48];
            std::snprintf(pb, sizeof pb, "%d", pts[0]);
            hudTextOutline(gfx, UI_W / 2 - 8, 92, pb, 0, teamColor(0, 1), Align::Right);
            std::snprintf(pb, sizeof pb, "%d", pts[1]);
            hudTextOutline(gfx, UI_W / 2 + 8, 92, pb, 0, teamColor(1, 1), Align::Left);
            hudTextOutline(gfx, UI_W / 2, 92, "x", 0, rgba(154, 147, 184), Align::Center);
        }
    }

    // canto superior direito: ouro, suprimentos, tropas e ordem atual
    {
        int rx = UI_W - 12;
        auto stat = [&](int icon, const std::string& val, Color c, int y, int scale) {
            int w = hudTextWidth(gfx,val, scale);
            hudTextOutline(gfx,rx, y + (scale == 2 ? 4 : 8), val, scale, c, Align::Right);
            gfx.hudIcon(icon, rx - w - 26, y, 24);
            return w + 32;
        };
        const bool arenaHud = m.supportsMode("arena") && m.modes.size() == 1;   // arena: sem suprimentos nem tropas
        int used = 0;
        used = stat(HI_COIN, std::to_string(h.gold), rgba(255, 214, 90), 6, 2);
        rx -= used;
        if (!arenaHud) {
            stat(HI_SUPPLIES, std::to_string(v.teams[h.team].supplies), rgba(230, 196, 150), 6, 2);
        }
        rx = UI_W - 12;
        if (!arenaHud) {
            int myUnits = 0;
            for (auto& u : v.units) if (u.team == h.team) myUnits++;
            used = stat(HI_TROOPS, std::to_string(myUnits) + "/" + std::to_string(v.unitCap), rgba(220, 225, 240), 32, 1);
            rx -= used;
        }
        if (session->networked() && !session->isHost()) {
            Color pc = session->pingMs > 150 ? rgba(255, 120, 100) : rgba(150, 255, 170);
            hudTextOutline(gfx,rx, 40, std::to_string(session->pingMs) + "ms", 1, pc, Align::Right);
            gfx.hudIcon(HI_WIFI, rx - hudTextWidth(gfx,std::to_string(session->pingMs) + "ms", 1) - 24, 32, 22, 255, pc);
        }
    }
    // mensagens (abates, capturas): texto contornado, sem caixa (abaixo da linha de objetivo do centro)
    int fy = 110;
    for (auto& f : feed_) {
        Color c = f.color;
        c.a = Uint8(255 * clampf(f.time, 0, 1));
        hudTextOutline(gfx,UI_W - 10, fy, f.text, 1, c, Align::Right, rgba(8, 6, 16, c.a));
        fy += 13;
    }
    // Colosso de Basalto: contagem antes de despertar e barra de chefe no topo
    {
        const SnapBoss& b = v.boss;
        int by = 58;
        if (b.phase != BP_OFF && b.phase != BP_ALIVE && b.spawnIn > 0 && b.spawnIn <= 30) {
            gfx.hudIcon(HI_BOSS, UI_W / 2 - 130, by - 2, 22, 255, rgba(255, 180, 120));
            hudTextOutline(gfx,UI_W / 2 + 8, by + 4, withNum(T("boss.countdown"), b.spawnIn), 1, rgba(255, 190, 120), Align::Center);
        } else if (b.phase == BP_ALIVE && absf(b.x - h.x) < 360.f && absf(b.y - h.y) < 200.f) {
            int bw = 300, bx = UI_W / 2 - bw / 2;
            hudTextOutline(gfx,UI_W / 2, by, T(b.flags & 2 ? "boss.resetting" : "boss.name"), 1, rgba(255, 235, 215), Align::Center);
            gfx.skewBar(bx - 2, by + 13, bw + 4, 12, 4, kInk);
            gfx.skewBar(bx, by + 14, bw, 10, 4, rgba(60, 26, 30, 235));
            int fwb = int(bw * b.hpPct / 255.f);
            gfx.skewBar(bx, by + 14, fwb, 10, 4, rgba(226, 46, 52));
            gfx.skewBar(bx + 2, by + 15, std::max(0, fwb - 4), 3, 1, rgba(255, 130, 120));
            if (fwb > 2) gfx.fill(bx + fwb - 1, by + 13, 2, 12, rgba(255, 220, 120));
            gfx.hudIcon(HI_BOSS, bx - 26, by + 6, 22, 255, rgba(255, 190, 140));
        }
        // bencaos ativas: icones com segundos (embaixo da vida, a esquerda)
        int bx = 64, byy = 58;
        auto chip = [&](int icon, int secs, Color c, bool enemy) {
            if (secs <= 0) return;
            gfx.glow(bx + 11, byy + 11, 14, c, enemy ? 50 : 90);
            gfx.hudIcon(icon, bx, byy, 22, enemy ? 170 : 255, enemy ? rgba(255, 150, 150) : Color{});
            hudTextOutline(gfx,bx + 11, byy + 22, std::to_string(secs), 1, enemy ? rgba(255, 150, 150) : c, Align::Center);
            bx += 30;
        };
        for (int t = 0; t < v.numTeams; t++) if (v.teams[t].bossBuff) chip(HI_BLESS, v.teams[t].bossBuff, rgba(255, 210, 90), t != h.team);
        chip(HI_EMBER, h.buffEmber, rgba(255, 150, 70), false);
        chip(HI_SAP, h.buffSap, rgba(140, 240, 120), false);
        for (int t = 0; t < v.numTeams; t++) if (v.teams[t].abyssBuff) chip(HI_ABYSS, v.teams[t].abyssBuff, rgba(90, 240, 220), t != h.team);
    }
    // alerta de nucleo: bordas vermelhas pulsando (vinheta)
    if (v.teams[h.team].alarm) {
        Uint8 a = Uint8(60 + 60 * std::sin(time_ * 8.f));
        for (int i = 0; i < 10; i++) {
            Color c = rgba(255, 40, 50, Uint8(a * (10 - i) / 10));
            gfx.fill(0, i, UI_W, 1, c); gfx.fill(0, UI_H - 1 - i, UI_W, 1, c);
            gfx.fill(i, 0, 1, UI_H, c); gfx.fill(UI_W - 1 - i, 0, 1, UI_H, c);
        }
    }
    // habilidades: espacos inclinados, brilho quando prontas, recarga escurecendo de cima para baixo
    if (h.state == uint8_t(HeroState::Alive)) {
        Color acc = heroColor(h.cls, 1);
        for (int a = 0; a < AB_COUNT; a++) {
            int x = 12 + a * 46, y = UI_H - 56;
            bool ready = h.cd[a] == 0;
            if (ready) gfx.glow(x + 21, y + 20, 26, acc, 60);
            gfx.skewBar(x - 1, y - 1, 44, 42, 5, ready ? rgba(acc.r, acc.g, acc.b, 230) : rgba(60, 56, 80, 230));
            gfx.skewBar(x + 1, y + 1, 40, 38, 5, rgba(14, 12, 26, 240));
            gfx.abilityIcon(h.cls, a, x + 5, y + 3, 32, ready ? 255 : 235);
            if (!ready) {
                int ch = 38 * h.cd[a] / 255;
                gfx.skewBar(x + 1, y + 1, 40, ch, 5 * ch / 38, rgba(6, 4, 14, 70));
                // segundos que faltam (so nas recargas que da para contar)
                float left = float(h.cd[a]) / 255.f * content.bal.classes[h.cls].ab[a].cooldown;
                if (left > 0.35f && content.bal.classes[h.cls].ab[a].cooldown >= 1.f)
                    hudTextOutline(gfx, x + 21, y + 10, std::to_string(int(std::ceil(left))), 2, rgba(255, 255, 255), Align::Center);
            }
            static const GameAction abAct[AB_COUNT] = {GA_ATTACK, GA_SKILL1, GA_SKILL2, GA_SPECIAL, GA_DEFEND};
            std::string key = input.showKeyboard() ? keyLabel(abAct[a]) : kAbButtons[a];
            int kw = std::max(14, hudTextWidth(gfx,key, 1) + 8);
            gfx.skewBar(x + 21 - kw / 2, y + 36, kw, 12, 3, rgba(20, 18, 34, 240));
            hudTextOutline(gfx,x + 22, y + 38, key, 1, ready ? rgba(255, 240, 210) : rgba(160, 160, 180), Align::Center);
        }
    }
    // itens da loja ao lado das habilidades, e aviso quando da para comprar o recomendado
    if (h.state == uint8_t(HeroState::Alive)) {
        const bool ar = m.supportsMode("arena") && m.modes.size() == 1;
        int x0 = 12 + AB_COUNT * 46 + 2, y0 = UI_H - 54;
        for (int i = 0; i < ITEM_SLOTS; i++) {
            int x = x0 + (i % 2) * 24, y = y0 + (i / 2) * 22;
            gfx.fill(x, y, 22, 20, rgba(14, 12, 26, 210));
            if (h.items[i] != NO_ITEM) gfx.itemIcon(h.items[i], x + 1, y, 20);
        }
        int rec = simx::nextItem(content.bal, ar ? GameMode::Arena : GameMode::CastleWar, h.cls, h.items);
        if (h.shop && rec >= 0 && h.gold >= simx::itemPrice(content.bal, h.items, rec) && !radialOpen_ && !tutorial_) {
            std::string key = input.usingTouch() ? std::string() : (input.showKeyboard() ? keyLabel(GA_MENU) : std::string("L2")) + ": ";
            hudTextOutline(gfx, x0 + 54, y0 + 8, key + T("shop.can"), 1, rgba(255, 224, 120));
        }
    }
    // minimapa
    SDL_Texture* mini = wr.minimap(gfx);
    int mw = 220, mh = std::max(20, m.h * mw / m.w);
    int mx = UI_W - mw - 8, my = UI_H - mh - 8;
    gfx.fill(mx - 3, my - 3, mw + 6, mh + 6, rgba(8, 6, 16, 170));
    {
        Color nc = rgba(90, 220, 255, 200);   // cantoneiras neon
        int L = 10;
        gfx.fill(mx - 3, my - 3, L, 2, nc); gfx.fill(mx - 3, my - 3, 2, L, nc);
        gfx.fill(mx + mw + 3 - L, my - 3, L, 2, nc); gfx.fill(mx + mw + 1, my - 3, 2, L, nc);
        gfx.fill(mx - 3, my + mh + 1, L, 2, nc); gfx.fill(mx - 3, my + mh + 3 - L, 2, L, nc);
        gfx.fill(mx + mw + 3 - L, my + mh + 1, L, 2, nc); gfx.fill(mx + mw + 1, my + mh + 3 - L, 2, L, nc);
    }
    SDL_Rect dst{mx, my, mw, mh};
    SDL_RenderCopy(gfx.r(), mini, nullptr, &dst);
    float k = float(mw) / m.pixelW();
    auto dot = [&](float x, float y, int s, Color c) { gfx.fill(mx + int(x * k) - s / 2, my + int(y * k) - s, s, s, c); };
    for (auto& c : m.castles) if (c.team < v.numTeams) dot(c.core.x, c.core.y, 6, teamColor(c.team, 2));
    for (int f = 0; f < v.numFlags; f++) dot(v.flags[f].x, v.flags[f].y, 4, v.flags[f].owner < 4 ? teamColor(v.flags[f].owner, 1) : rgba(220, 220, 220));
    if (v.boss.phase == BP_ALIVE || (v.boss.spawnIn > 0 && v.boss.spawnIn <= 30 && int(time_ * 3) % 2)) {
        float bx = v.boss.phase == BP_ALIVE ? v.boss.x : v.boss.homeX, byy = v.boss.phase == BP_ALIVE ? v.boss.y : v.boss.homeY;
        dot(bx, byy, 7, rgba(255, 110, 30));
        dot(bx, byy - 1.5f / k, 3, rgba(255, 230, 150));
    }
    auto visible = [&](float x, float y) {
        for (auto& o : v.heroes) if (o.active && o.team == h.team && o.state == 0 && absf(o.x - x) < 170 && absf(o.y - y) < 120) return true;
        for (auto& u : v.units) if (u.team == h.team && absf(u.x - x) < 120 && absf(u.y - y) < 100) return true;
        for (int f = 0; f < v.numFlags; f++) if (v.flags[f].owner == h.team && absf(v.flags[f].x - x) < 160) return true;
        return false;
    };
    for (auto& u : v.units) if (u.team == h.team || visible(u.x, u.y)) dot(u.x, u.y, 2, teamColor(u.team, 1));
    for (auto& o : v.heroes) {
        if (!o.active || o.state != 0) continue;
        if (o.team != h.team && !visible(o.x, o.y)) continue;
        dot(o.x, o.y, o.slot == session->localSlot ? 5 : 4, o.slot == session->localSlot ? rgba(255, 255, 255) : teamColor(o.team, 1));
    }
    for (auto& c : v.creatures) {
        bool big = c.type < content.bal.creatures.size() && (content.bal.creatures[c.type].big || content.bal.creatures[c.type].buff);
        dot(c.x, c.y, big ? 4 : 2, big ? rgba(120, 255, 220) : rgba(200, 200, 140));
    }
    float vx = wr.camX * k, vw = VIEW_W * k;
    if (m.pixelH() > VIEW_H * 1.5f) gfx.frame(mx + int(vx), my + int(wr.camY * k), int(vw), std::max(4, int(VIEW_H * k)), rgba(255, 255, 255, 120));
    else gfx.frame(mx + int(vx), my, int(vw), mh, rgba(255, 255, 255, 120));

    // progresso de captura quando o jogador esta na zona
    for (int f = 0; f < v.numFlags; f++) {
        const SnapFlag& fl = v.flags[f];
        if (absf(fl.x - h.x) > content.bal.captureRadiusX || absf(fl.y - h.y) > content.bal.captureRadiusY || h.state != 0) continue;
        if (fl.owner == h.team && !fl.contested) continue;
        if (fl.owner != NO_TEAM && fl.owner != h.team && v.time < content.bal.comebackAfter) continue;
        int ci = v.teams[h.team].castle;
        if (ci >= 0 && ci < int(m.castles.size())) {
            uint8_t owners[MAX_FLAGS]; float xs[MAX_FLAGS], ys[MAX_FLAGS];
            for (int i = 0; i < v.numFlags; i++) { owners[i] = v.flags[i].owner; xs[i] = v.flags[i].x; ys[i] = v.flags[i].y; }
            const CastleDef& cd = m.castles[size_t(ci)];
            float cx = (cd.x1 + cd.x2) * 0.5f, band = m.flagBand();
            if (owners[f] == NO_TEAM ? !flagCapturable(f, h.team, owners, xs, ys, v.numFlags, cx, band)
                                     : owners[f] != h.team && !flagRetakeable(f, h.team, owners, xs, ys, v.numFlags, cx, band)) {
                // diz qual bandeira capturar antes (a mais proxima que ja pode)
                int nextCap = -1; float nd = 1e9f;
                for (int i = 0; i < v.numFlags; i++)
                    if (owners[i] == NO_TEAM && flagCapturable(i, h.team, owners, xs, ys, v.numFlags, cx, band)) {
                        float d = absf(xs[i] - h.x) + absf(ys[i] - h.y);
                        if (d < nd) { nd = d; nextCap = i; }
                    }
                std::string lockedTxt = nextCap >= 0 ? withNum(T("hud.flag_locked_n"), nextCap + 1) : std::string(T("hud.flag_locked"));
                hudTextOutline(gfx,UI_W / 2, UI_H - 102, lockedTxt, 1, rgba(255, 200, 140), Align::Center);
                continue;
            }
        }
        int bw = 200;
        std::string label = fl.contested ? T("hud.contested") : (fl.owner != NO_TEAM && fl.owner != h.team) ? T("hud.neutralizing") : T("hud.capturing");
        hudTextOutline(gfx,UI_W / 2, UI_H - 108, label, 1, Color{}, Align::Center);
        Color cc = teamColor(fl.capTeam < 4 ? fl.capTeam : h.team);
        gfx.skewBar(UI_W / 2 - bw / 2 - 2, UI_H - 94, bw + 4, 12, 4, rgba(8, 6, 16, 230));
        gfx.skewBar(UI_W / 2 - bw / 2, UI_H - 93, bw, 10, 4, rgba(30, 24, 44, 230));
        gfx.skewBar(UI_W / 2 - bw / 2, UI_H - 93, int(bw * fl.progress / 255.f), 10, 4, cc);
    }
    // nivel novo
    if (!wr.levelUps.empty()) {
        static float lvT = 0;
        lvT += 1.f / 60.f;
        hudTextOutline(gfx,UI_W / 2, 150, std::string(T("hud.level")) + " " + std::to_string(wr.levelUps.back()) + "!", 3, rgba(214, 170, 255), Align::Center);
        if (lvT > 1.6f) { wr.levelUps.clear(); lvT = 0; }
    }
    if (h.state == 0 && !radialOpen_ && !input.actionHeld(GA_MAP) && screenTime_ < 12 && !(m.supportsMode("arena") && m.modes.size() == 1))
        if (!input.usingTouch()) hudTextOutline(gfx,UI_W / 2, UI_H - 128, TK("hud.hint"), 1, rgba(230, 230, 240), Align::Center);
}

// abas do menu de partida (loja e construir); na arena e durante o renascimento so ha a loja
static void menuTabs(Gfx& gfx, int cx, int page) {
    for (int p = 0; p < 2; p++) {
        bool s = p == page;
        int px = cx - 140 + p * 145;
        gfx.fill(px, 40, 135, 26, s ? rgba(250, 200, 90) : rgba(40, 36, 64, 220));
        hudText(gfx, px + 67, 46, T(p == 0 ? "radial.shop" : "radial.build"), 1, s ? rgba(30, 20, 30) : Color{}, Align::Center, !s);
    }
    hudText(gfx, cx - 150, 46, "L1", 1, rgba(200, 200, 220), Align::Right);
    hudText(gfx, cx + 150, 46, "R1", 1, rgba(200, 200, 220));
}

static std::string itemStatsText(const ItemLine& l, int tier) {
    std::string out;
    for (int s = 0; s < IS_COUNT; s++) {
        float x = l.stat[s][tier];
        if (x <= 0) continue;
        char b[24];
        if (s == IS_HP || s == IS_DEFENSE) std::snprintf(b, sizeof b, "+%d ", int(x + 0.5f));
        else if (s == IS_REGEN) std::snprintf(b, sizeof b, "+%.1f ", x);
        else std::snprintf(b, sizeof b, "%s%d%% ", s == IS_HASTE ? "-" : "+", int(x * 100.f + 0.5f));
        if (!out.empty()) out += ", ";
        out += b;
        out += T((std::string("istat.") + itemStatKey(s)).c_str());
    }
    return out;
}

void App::updateShop(const SnapHero& h, bool arena) {
    const int lines = IL_COUNT;
    const GameMode gm = arena ? GameMode::Arena : GameMode::CastleWar;
    int mx = (input.repeat(P_RIGHT) ? 1 : 0) - (input.repeat(P_LEFT) ? 1 : 0), my = (input.repeat(P_DOWN) ? 1 : 0) - (input.repeat(P_UP) ? 1 : 0);
    if (mx || my) {
        if (shopSel_ >= 100) {
            int i = shopSel_ - 100;
            if (mx) shopSel_ = 100 + (i + mx + ITEM_SLOTS) % ITEM_SLOTS;
            else shopSel_ = std::min(lines - 1, i) * ITEM_TIERS + (my > 0 ? 0 : ITEM_TIERS - 1);
        } else {
            int l = shopSel_ / ITEM_TIERS, t = shopSel_ % ITEM_TIERS;
            if (mx) do { l = (l + mx + lines) % lines; } while (!simx::itemUseful(gm, l * ITEM_TIERS));
            t += my;
            shopSel_ = t < 0 || t >= ITEM_TIERS ? 100 + std::min(ITEM_SLOTS - 1, l / 2) : l * ITEM_TIERS + t;
            if (shopSel_ < 100 && !simx::itemUseful(gm, shopSel_)) shopSel_ = 0;
        }
        audio.play("menu_move", 0.5f);
    }
    if (!input.pressed(P_A)) return;
    if (shopSel_ >= 100) {
        bool can = h.shop && h.items[shopSel_ - 100] != NO_ITEM;
        if (can) session->sendAction({ActionType::Sell, uint8_t(shopSel_ - 100), 0});
        audio.play(can ? "menu_select" : "menu_back", 0.7f);
        return;
    }
    bool can = simx::itemCheck(content.bal, gm, h.items, float(h.gold), h.shop != 0, shopSel_) == 0;
    if (can) session->sendAction({ActionType::Buy, uint8_t(shopSel_), 0});
    audio.play(can ? "levelup" : "menu_back", 0.6f);
}

void App::drawShop() {
    const Snapshot& v = session->view();
    const SnapHero& h = v.heroes[session->localSlot];
    const Map& m = *session->map;
    const bool arena = m.supportsMode("arena") && m.modes.size() == 1, alive = h.state == uint8_t(HeroState::Alive);
    const GameMode gm = arena ? GameMode::Arena : GameMode::CastleWar;
    const Balance& b = content.bal;
    const int cx = UI_W / 2;
    gfx.fill(fullX(), 0, fullW(), UI_H, rgba(8, 6, 20, 205));
    if (alive && !arena) {
        hotSelect(cx + 5, 36, 135, 34, &radialPage_, 1);
        menuTabs(gfx, cx, 0);
    } else hudText(gfx, cx, 44, T("radial.shop"), 2, rgba(255, 217, 119), Align::Center);
    gfx.hudIcon(0, cx - 250, 40, 24);
    hudTextOutline(gfx, cx - 222, 46, std::to_string(h.gold), 2, rgba(255, 214, 90));
    if (!alive) hudText(gfx, cx + 250, 46, std::to_string((h.respawn10 + 9) / 10) + " s", 1, rgba(255, 130, 130), Align::Right);
    const int rec = simx::nextItem(b, gm, h.cls, h.items);
    int cols = 0;
    for (int l = 0; l < IL_COUNT; l++) cols += simx::itemUseful(gm, l * ITEM_TIERS);
    const int cw = 84, x0 = cx - cols * cw / 2;
    static const Color tierCol[3] = {rgba(150, 160, 185), rgba(95, 180, 255), rgba(255, 190, 70)};
    int col = 0;
    for (int l = 0; l < IL_COUNT; l++) {
        if (!simx::itemUseful(gm, l * ITEM_TIERS)) continue;
        int x = x0 + col++ * cw;
        hudText(gfx, x + cw / 2, 80, T((std::string("item.role.") + itemLineKey(l)).c_str()), 1, rgba(220, 215, 240), Align::Center);
        int owned = simx::itemSlotOfLine(h.items, l);
        for (int t = 0; t < ITEM_TIERS; t++) {
            int it = l * ITEM_TIERS + t, y = 98 + t * 66;
            bool s = shopSel_ == it, has = owned >= 0 && h.items[owned] % ITEM_TIERS >= t;
            bool can = simx::itemCheck(b, gm, h.items, float(h.gold), h.shop != 0, it) == 0;
            hotItem(x + 4, y, cw - 8, 62, &shopSel_, it);
            if (s) gfx.glow(x + cw / 2, y + 24, 44, tierCol[t], 120);
            gfx.fill(x + 10, y, cw - 20, 60, s ? rgba(58, 48, 92, 245) : rgba(24, 20, 42, 235));
            gfx.frame(x + 10, y, cw - 20, 60, s ? rgba(255, 240, 200) : has ? rgba(120, 230, 140) : can ? tierCol[t] : rgba(70, 64, 92));
            gfx.itemIcon(it, x + cw / 2 - 18, y + 3, 36, has || can || s ? 255 : 150);
            if (has) hudText(gfx, x + cw / 2, y + 44, "OK", 1, rgba(120, 230, 140), Align::Center);
            else hudText(gfx, x + cw / 2, y + 44, std::to_string(simx::itemPrice(b, h.items, it)), 1, can ? rgba(255, 230, 140) : rgba(190, 120, 120), Align::Center);
            if (it == rec) gfx.hudIcon(23, x + cw - 24, y - 4, 16, 255, rgba(255, 224, 120));
        }
    }
    // detalhe do escolhido
    uiCard(cx - 250, 300, 500, 66, 240, -1.f);
    std::string name, stats, action;
    Color ac = rgba(140, 255, 140);
    if (shopSel_ >= 100) {
        uint8_t it = h.items[shopSel_ - 100];
        if (it == NO_ITEM) name = T("shop.empty");
        else {
            name = T((std::string("item.") + itemLineKey(it / 3) + "." + std::to_string(it % 3)).c_str());
            stats = itemStatsText(b.items.lines[it / 3], it % 3);
            action = h.shop ? std::string(T("shop.sell")) + " " + std::to_string(int(float(b.items.cost[it % 3]) * b.items.sell)) : T(arena ? "shop.1a" : "shop.1");
            ac = h.shop ? rgba(255, 224, 120) : rgba(255, 130, 130);
        }
    } else {
        name = T((std::string("item.") + itemLineKey(shopSel_ / 3) + "." + std::to_string(shopSel_ % 3)).c_str());
        if (shopSel_ == rec) name += std::string(" (") + T("shop.rec") + ")";
        stats = itemStatsText(b.items.lines[shopSel_ / 3], shopSel_ % 3);
        int c = simx::itemCheck(b, gm, h.items, float(h.gold), h.shop != 0, shopSel_);
        action = T(c == 1 && arena ? "shop.1a" : ("shop." + std::to_string(c)).c_str());
        if (c) ac = rgba(255, 130, 130);
    }
    hudText(gfx, cx, 306, name, 2, rgba(250, 220, 150), Align::Center);
    hudText(gfx, cx, 328, stats, 1, Color{}, Align::Center);
    hudText(gfx, cx, 346, action, 1, ac, Align::Center);
    // mochila
    hudText(gfx, cx - 110, 386, T("shop.bag"), 1, rgba(220, 215, 240), Align::Right);
    for (int i = 0; i < ITEM_SLOTS; i++) {
        int x = cx - 98 + i * 52, y = 372;
        bool s = shopSel_ == 100 + i;
        hotItem(x, y, 46, 44, &shopSel_, 100 + i);
        gfx.fill(x, y, 46, 44, s ? rgba(58, 48, 92, 245) : rgba(24, 20, 42, 235));
        gfx.frame(x, y, 46, 44, s ? rgba(255, 240, 200) : h.items[i] != NO_ITEM ? tierCol[h.items[i] % 3] : rgba(70, 64, 92));
        if (h.items[i] != NO_ITEM) gfx.itemIcon(h.items[i], x + 5, y + 4, 36);
    }
    hint(TK(arena || !alive ? "shop.helpa" : "shop.help"));
}

void App::drawRadial() {
    const Snapshot& v = session->view();
    const SnapHero& h = v.heroes[session->localSlot];
    int cx = UI_W / 2, cy = UI_H / 2 + 10;
    gfx.fill(0, 0, UI_W, UI_H, rgba(10, 8, 24, 110));
    hotSelect(cx - 140, 36, 135, 34, &radialPage_, 0);
    menuTabs(gfx, cx, 1);
    float R = 120;
    for (int i = 0; i < BUILDABLE_COUNT; i++) {
        float a = float(i) * 6.2832f / float(BUILDABLE_COUNT);
        int ix = cx + int(std::sin(a) * R) - 22, iy = cy - int(std::cos(a) * R) - 22;
        bool s = i == radialSel_;
        hotItem(ix - 4, iy - 4, 52, 52, &radialSel_, i);
        int cost = int(float(content.bal.structs[ST_FIRST_BUILDABLE + i].cost) * content.bal.classes[h.cls].buildCost);
        bool afford = v.teams[h.team].supplies >= cost;
        gfx.fill(ix, iy, 44, 44, s ? rgba(250, 200, 90, 240) : rgba(30, 26, 50, 230));
        gfx.frame(ix, iy, 44, 44, afford ? rgba(250, 220, 150) : rgba(120, 80, 80));
        gfx.icon(IC_ST0 + i, ix + 6, iy + 4, 2, afford ? 255 : 120);
        hudText(gfx,ix + 22, iy + 46, std::to_string(cost), 1, afford ? rgba(255, 230, 140) : rgba(255, 120, 120), Align::Center);
    }
    uiCard(cx - 150, cy - 34, 300, 68, 235, -2.f);
    if (radialSel_ >= 0) {
        std::string key = kStructKeys[ST_FIRST_BUILDABLE + radialSel_];
        hudText(gfx,cx, cy - 26, T(key.c_str()), 2, rgba(250, 220, 150), Align::Center);
        hudText(gfx,cx, cy - 4, T((key + "_d").c_str()), 1, Color{}, Align::Center);
        int fk; float gx, gy;
        bool ok = buildPreview(ST_FIRST_BUILDABLE + radialSel_, gx, gy, fk);
        static const char* fails[] = {"build.ok", "build.no_spot", "build.occupied", "build.territory", "build.supplies", "build.castle_only", "build.dead"};
        hudText(gfx,cx, cy + 14, T(fails[fk]), 1, ok ? rgba(140, 255, 140) : rgba(255, 130, 130), Align::Center);
    } else hudText(gfx,cx, cy - 8, T("radial.pick"), 1, Color{}, Align::Center);
    hint(TK("hint.radial"));
}

void App::drawRespawn() {
    const Snapshot& v = session->view();
    const SnapHero& h = v.heroes[session->localSlot];
    // tela escurecida (sem caixa), faixa central e cartoes inclinados
    gfx.fill(fullX(), 0, fullW(), UI_H, rgba(6, 4, 14, 150));
    for (int i = 0; i < 24; i++) {
        Uint8 a = Uint8(150 - i * 6);
        gfx.fill(fullX(), 96 + i, fullW(), 1, rgba(6, 4, 14, a)); gfx.fill(fullX(), 354 - i, fullW(), 1, rgba(6, 4, 14, a));
    }
    gfx.fill(fullX(), 120, fullW(), 210, rgba(6, 4, 14, 140));
    hudTextOutline(gfx,UI_W / 2, 106, T("respawn.title"), 2, rgba(255, 110, 110), Align::Center);
    hudTextOutline(gfx,UI_W / 2, 132, std::string(T("respawn.in")) + " " + std::to_string((h.respawn10 + 9) / 10) + " s", 3, Color{}, Align::Center);
    int pending = h.pendingClass < CL_COUNT ? h.pendingClass : h.cls;
    for (int c = 0; c < CL_COUNT; c++) {
        int row = c / 4, col = c % 4;
        int rowCount = row == 0 ? 4 : CL_COUNT - 4;
        int x = UI_W / 2 - rowCount * 44 + col * 88, y = 164 + row * 64;
        bool s = c == pending;
        Color hc = heroColor(c, 1);
        hotSelect(x, y, 82, 60, &respawnClick_, c);
        if (s) gfx.glow(x + 40, y + 28, 44, hc, 90);
        gfx.skewBar(x - 1, y - 1, 82, 60, 6, s ? rgba(hc.r, hc.g, hc.b, 240) : rgba(60, 56, 84, 220));
        gfx.skewBar(x + 1, y + 1, 78, 56, 6, s ? rgba(34, 28, 54, 245) : rgba(16, 14, 28, 235));
        gfx.icon(IC_HERO0 + c, x + 26, y + 2, 2, 255, Color{});
        hudTextOutline(gfx,x + 42, y + 40, T(kClassKeys[c]), 1, s ? rgba(255, 236, 200) : rgba(190, 190, 210), Align::Center);
    }
    // titulo completo so do heroi escolhido (nos cartoes nao cabe)
    hudTextOutline(gfx,UI_W / 2, 292, std::string(T(kClassKeys[pending])) + " - " + T((std::string("hero.title.") + std::to_string(pending)).c_str()), 1,
                    heroColor(pending, 1), Align::Center);
    Vec2 opts[16];
    int n = snapRespawnOptions(v, *session->map, h.team, opts, 16);
    std::string sp = T("respawn.castle");
    int idx = n > 0 ? respawnSpawn_ % n : 0;
    if (idx > 0) {
        int bars = 0;
        for (auto& st : v.structs) if (st.team == h.team && st.built && st.type == ST_BARRACKS) bars++;
        sp = idx <= bars ? std::string(T("st.barracks")) + " " + std::to_string(idx) : std::string(T("respawn.flag")) + " " + std::to_string(idx - bars);
    }
    if (session->map->supportsMode("arena") && session->map->modes.size() == 1) return;   // arena: um so ponto de renascimento
    hotPad(UI_W / 2 - 200, 304, 200, 28, P_L1);
    hotPad(UI_W / 2, 304, 200, 28, P_R1);
    hudTextOutline(gfx,UI_W / 2, 312, std::string("< ") + T("respawn.at") + ": " + sp + " >", 2, rgba(250, 230, 190), Align::Center);
    hudTextOutline(gfx,UI_W / 2, 336, TK("respawn.help"), 1, rgba(170, 170, 195), Align::Center);
}

void App::drawScoreboard(bool full) {
    const Snapshot& v = session->view();
    (void)full;
    gfx.gradient(26, 70, UI_W - 52, 320, rgba(10, 8, 24, 190), rgba(10, 8, 24, 65));
    gfx.fill(26, 70, 3, 320, rgba(95, 216, 255, 120));
    gfx.fill(26, 70, 62, 2, rgba(255, 179, 71, 205));
    hudText(gfx,UI_W / 2, 80, T("score.title"), 2, rgba(255, 217, 119), Align::Center);
    // pontos por equipe: mesma conta de teamScore em sim.cpp (bandeira 150, portao 200 x vida, nucleo 1000 x vida)
    {
        int pts[MAX_TEAMS] = {0, 0, 0, 0};
        for (int t = 0; t < v.numTeams; t++) {
            float sc = float(v.teams[t].flags) * 150.f;
            for (auto& st : v.structs) {
                if (st.team != t) continue;
                if (st.type == ST_CORE) sc += 1000.f * float(st.hp) / std::max(1.f, float(st.maxHp));
                else if (st.type == ST_GATE) sc += 200.f * float(st.hp) / std::max(1.f, float(st.maxHp));
            }
            pts[t] = int(sc);
        }
        int py = v.numTeams == 2 ? 84 : 96;
        for (int t = 0; t < v.numTeams; t++) {
            char pb[64];
            std::snprintf(pb, sizeof pb, "%s %d %s", teamName(t).c_str(), pts[t], T("hud.points"));
            int x = v.numTeams == 2 ? (t == 0 ? 60 : UI_W - 60) : 30 + t * (UI_W - 60) / std::max(1, int(v.numTeams));
            hudText(gfx, x, py, pb, 0, teamColor(t, 1), v.numTeams == 2 && t == 1 ? Align::Right : Align::Left);
        }
    }
    // mapa tatico maior
    SDL_Texture* mini = wr.minimap(gfx);
    const Map& m = *session->map;
    int mw = UI_W - 100, mh = std::max(24, m.h * mw / m.w);
    SDL_Rect dst{50 + DRAW_OX, 104, mw, mh};
    SDL_RenderCopy(gfx.r(), mini, nullptr, &dst);
    float k = float(mw) / m.pixelW();
    const SnapHero& me = v.heroes[session->localSlot];
    for (int f = 0; f < v.numFlags; f++) gfx.icon(IC_FLAG, 50 + int(v.flags[f].x * k) - 8, 104 + int(v.flags[f].y * k) - 16, 1, 255, v.flags[f].owner < 4 ? teamColor(v.flags[f].owner) : rgba(200, 200, 200));
    for (auto& c : m.castles) if (c.team < v.numTeams) gfx.icon(IC_CASTLE, 50 + int(c.core.x * k) - 8, 104 + int(c.core.y * k) - 16, 1, 255, teamColor(c.team, 1));
    for (auto& o : v.heroes) if (o.active && o.team == me.team && o.state == 0) gfx.fill(50 + int(o.x * k) - 2, 104 + int(o.y * k) - 6, 5, 5, teamColor(o.team, 1));
    int y = 112 + mh + 10;
    const char* cols[] = {"score.player", "K", "D", "A", "score.cap", "score.built", "score.dmg"};
    int cx[] = {60, 300, 340, 380, 430, 490, 560};
    for (int c = 0; c < 7; c++) hudText(gfx,cx[c], y, T(cols[c]), 1, rgba(200, 200, 220));
    y += 16;
    for (auto& o : v.heroes) {
        if (!o.active) continue;
        gfx.fill(50, y - 2, 4, 14, teamColor(o.team));
        gfx.icon(IC_HERO0 + o.cls, 58, y - 3, 1, 255, heroColor(o.cls, 1));
        hudText(gfx,cx[0] + 16, y, std::string(o.name) + " (" + T(kClassKeys[o.cls]) + " " + std::to_string(o.level) + ")", 1, o.slot == session->localSlot ? rgba(255, 230, 140) : Color{});
        int vals[] = {o.stats.kills, o.stats.deaths, o.stats.assists, o.stats.captures, o.stats.builds, int(o.stats.damage)};
        for (int c = 0; c < 6; c++) hudText(gfx,cx[c + 1], y, std::to_string(vals[c]), 1);
        if (o.flags & SH_BOT) gfx.icon(IC_BOT, 270, y - 4, 1);
        y += 18;
    }
}

void App::drawPause() {
    pauseAnim_ = std::min(1.f, pauseAnim_ + 0.12f);
    float e = easeOut(pauseAnim_);
    gfx.fill(fullX(), 0, fullW(), UI_H, rgba(10, 8, 24, 155));
    gfx.gradient(fullX(), 0, fullW(), UI_H, rgba(27, 22, 64, 130), rgba(74, 47, 132, 70));
    gfx.gradient(fullX(), UI_H / 2, fullW(), UI_H / 2, rgba(74, 47, 132, 0), rgba(210, 69, 127, 55));
    hots_.clear();
    if (pauseScore_) { drawScoreboard(true); uiFooter(TK("hint.back")); return; }
    int slide = int((1.f - e) * -420.f);
    uiCard(UI_W / 2 - 160 + slide, 60, 320, 362, 244, 0.0);
    gfx.glow(UI_W / 2 + slide, 92, 82, rgba(255, 121, 168), 40);
    hudText(gfx, UI_W / 2 + slide, 76, T("pause.title"), 2, rgba(255, 217, 119), Align::Center);
    gfx.fill(280 + slide, 104, 80, 2, rgba(255, 179, 71, 205));
    static const char* keysOff[6] = {"pause.resume", "pause.objectives", "pause.settings", "pause.controls", "pause.restart", "pause.leave"};
    static const char* keysNet[5] = {"pause.resume", "pause.objectives", "pause.settings", "pause.controls", "pause.leave"};
    int n = offlinePausable_ ? 6 : 5;
    for (int i = 0; i < n; i++) {
        int y = 122 + i * 40;
        float dy = float(i) - float(pauseSel_);
        int shift = int(6.f * (1.f - std::min(1.f, std::abs(dy))));
        if (pauseConfirm_ < 0) hotItem(184, y - 4, 272, 38, &pauseSel_, i);
        uiListItem(190 + slide + shift, y, 260, 30, T(offlinePausable_ ? keysOff[i] : keysNet[i]), i == pauseSel_, -1, false);
    }
    hudText(gfx, UI_W / 2 + slide, 372, T(offlinePausable_ ? "pause.offline" : "pause.online"), 0, rgba(191, 244, 255), Align::Center);
    uiFooter(TK("hint.menu"));
    if (pauseConfirm_ >= 0) {
        hots_.clear();
        hotItem(194, 232, 252, 32, &pauseConfirm_, 0);
        hotItem(194, 266, 252, 32, &pauseConfirm_, 1);
        gfx.fill(fullX(), 0, fullW(), UI_H, rgba(8, 6, 20, 150));
        uiCard(176, 164, 288, 150, 248, 0.0);
        hudText(gfx, UI_W / 2, 182, T("pause.confirm"), 1, rgba(255, 217, 119), Align::Center);
        hudText(gfx, UI_W / 2, 208, T("pause.confirm_desc"), 0, rgba(200, 196, 226), Align::Center);
        uiListItem(200, 236, 240, 26, T("pause.no"), pauseConfirm_ == 0, -1, true);
        uiListItem(200, 270, 240, 26, T("pause.yes"), pauseConfirm_ == 1, -1, true);
    }
}

void App::drawTutorial() {
    // passos curtos, com o botao certo do jogador e o nome das habilidades do heroi escolhido
    int s = clampi(tutStep_, 0, 9);
    static const GameAction act[10] = {GA_COUNT, GA_JUMP, GA_DASH, GA_ATTACK, GA_SKILL1, GA_SKILL2, GA_SPECIAL, GA_COUNT, GA_MENU, GA_COUNT};
    static const char* pads[GA_COUNT] = {"A", "B", "X", "Y", "R1", "R2", "L1", "L2", "START", "SELECT", ""};
    std::string key;
    if (act[s] != GA_COUNT && !input.usingTouch()) {
        key = input.showKeyboard() ? std::string(keyLabel(act[s])) : std::string(pads[act[s]]);
        if (act[s] == GA_DASH && !input.showKeyboard()) key = T("ctl.double_tap");
    }
    std::string tkey = std::string("tut.n") + std::to_string(s);
    std::string text = input.usingTouch() ? T(tkey.c_str()) : TK(tkey.c_str());
    if (s >= 4 && s <= 6) {
        int cls = session->view().heroes[session->localSlot].cls, ab = s == 4 ? AB_SKILL1 : s == 5 ? AB_SKILL2 : AB_SPECIAL;
        text = std::string(T((std::string("hero.skill.") + std::to_string(cls) + "." + std::to_string(ab)).c_str())) + " - " + text;
    }
    int tw = gfx.textUiWidth(text, 0), kw = key.empty() ? 0 : gfx.textUiWidth(key, 0) + 16;
    int cw = std::max(260, tw + kw + 32);
    uiCard(UI_W / 2 - cw / 2, 92, cw, 48, 232, 0.0);
    hudText(gfx, UI_W / 2 - cw / 2 + 14, 98, std::string(T("tut.step")) + " " + std::to_string(std::min(s + 1, 9)) + "/9", 1, rgba(95, 216, 255));
    int x = UI_W / 2 - (tw + kw) / 2;
    if (!key.empty()) drawButtonGlyph(x, 116, key);
    gfx.textUi(x + kw, 117, text, 0, rgba(255, 244, 230), Align::Left, false);
}

void App::drawResults() {
    const Snapshot& s = session->latest();
    const SnapHero& me = s.heroes[session->localSlot];
    float e = easeOut(std::min(1.f, screenTime_ / 0.45f));
    gfx.fill(fullX(), 0, fullW(), UI_H, rgba(15, 11, 36, 175));
    gfx.gradient(fullX(), 0, fullW(), UI_H / 2, rgba(27, 22, 64, 170), rgba(74, 47, 132, 55));
    gfx.gradient(fullX(), UI_H / 2, fullW(), UI_H / 2, rgba(74, 47, 132, 20), rgba(210, 69, 127, 80));
    std::string title;
    Color tc = rgba(255, 217, 119);
    if (s.winner == NO_TEAM) title = T("results.draw");
    else if (me.active && s.winner == me.team) { title = T("results.victory"); tc = rgba(95, 216, 255); }
    else { title = T("results.defeat"); tc = rgba(255, 59, 92); }
    int bannerY = int((1.f - e) * -86.f);
    gfx.glow(UI_W / 2, bannerY + 38, 190, tc, 60);
    uiBand(fullX(), bannerY, fullW(), 76, rgba(tc.r, tc.g, tc.b, 210));
    hudText(gfx,UI_W / 2, bannerY + 22, title, 2, rgba(15, 11, 36), Align::Center, false);
    if (s.winner != NO_TEAM)
        hudText(gfx,UI_W / 2, 86, std::string(T("results.winner")) + ": " + teamName(s.winner), 1, teamColor(s.winner, 1), Align::Center);
    // motivo do fim: nucleo destruido (todos os adversarios eliminados), pontos (tempo/surto) ou tempo esgotado
    bool coreWin = s.winner != NO_TEAM;
    for (int t = 0; t < s.numTeams; t++)
        if (t != s.winner && s.teams[t].active && !s.teams[t].eliminated) coreWin = false;
    const char* reasonKey = s.winner == NO_TEAM ? "results.reason.time" : (coreWin ? "results.reason.core" : "results.reason.points");
    hudText(gfx,UI_W / 2, 104, std::string(T("results.reason")) + ": " + T(reasonKey), 0, rgba(191, 244, 255), Align::Center);
    hudText(gfx,UI_W / 2, 118, std::string(T("results.time")) + " " + std::to_string(int(s.time) / 60) + ":" + (int(s.time) % 60 < 10 ? "0" : "") + std::to_string(int(s.time) % 60),
            0, rgba(220, 216, 240), Align::Center);
    // experiencia ganha pelo heroi local nesta partida (rotulo no topo, sem competir com o MVP)
    hudText(gfx,UI_W - 24, 118, std::string(T("results.xp")) + ": " + std::to_string(me.active ? int(me.xp) : 0), 0,
            rgba(176, 108, 255), Align::Right);
    gfx.gradient(20, 128, UI_W - 40, 232, rgba(10, 8, 24, 190), rgba(10, 8, 24, 60));
    gfx.fill(20, 128, 3, 232, rgba(95, 216, 255, 120));
    gfx.fill(20, 128, 62, 2, rgba(255, 179, 71, 205));
    const char* cols[] = {"score.player", "K", "D", "A", "score.cap", "score.dmg", "score.heal", "score.built", "score.destroyed", "score.total"};
    int cx[] = {34, 236, 270, 304, 340, 386, 442, 494, 534, 584};
    for (int c = 0; c < 10; c++) hudText(gfx,cx[c], 138, T(cols[c]), 0, rgba(191, 244, 255), Align::Left, false);
    // MVP: mais pontos de eliminacao + captura + destruicao
    int best = -1, bestScore = -1;
    for (auto& o : s.heroes) if (o.active) {
        int mvpScore = o.stats.kills * 100 + o.stats.captures * 60 + o.stats.destroys * 50;
        if (mvpScore > bestScore) { bestScore = mvpScore; best = o.slot; }
    }
    int activeCount = 0;
    for (auto& o : s.heroes) if (o.active) activeCount++;
    int rowH = activeCount <= 4 ? 42 : 24;   // 5-8 jogadores cabem sem invadir o MVP
    int y = 156;
    for (auto& o : s.heroes) {
        if (!o.active) continue;
        gfx.fill(26, y - 4, 4, 30, teamColor(o.team));
        if (o.slot == best) gfx.icon(IC_STAR, cx[0], y - 4, 1);
        gfx.icon(IC_HERO0 + o.cls, cx[0] + 16, y + 8, 1, 255, heroColor(o.cls, 1));
        hudText(gfx,cx[0] + 34, y, o.name, 0, o.slot == session->localSlot ? rgba(255, 230, 140) : rgba(255, 244, 230));
        hudText(gfx,cx[0] + 34, y + 13, std::string(T((std::string("hero.title.") + std::to_string(o.cls)).c_str())) + " - " +
                 std::string(T(kClassKeys[o.cls])) + " " + std::to_string(o.level), 0, rgba(154, 147, 184));
        int vals[] = {o.stats.kills, o.stats.deaths, o.stats.assists, o.stats.captures, int(o.stats.damage), int(o.stats.healing), o.stats.builds, o.stats.destroys, o.stats.score()};
        for (int c = 0; c < 9; c++) hudText(gfx,cx[c + 1], y + 4, std::to_string(vals[c]), 0, rgba(220, 216, 240));
        y += rowH;
    }
    int mvpY = std::max(330, 156 + activeCount * rowH + 4);
    if (best >= 0) {
        gfx.glow(UI_W / 2, mvpY + 14, 90, rgba(255, 217, 119), 55);
        uiBand(UI_W / 2 - 124, mvpY, 248, 24, rgba(255, 179, 71, 205));
        hudText(gfx,UI_W / 2, mvpY + 6, std::string(T("results.mvp")) + ": " + s.heroes[best].name, 0, rgba(15, 11, 36), Align::Center, false);
    }
    static const char* buttons[2] = {"results.wait_host_btn", "results.menu"};
    static const char* rematch = "results.rematch";
    for (int i = 0; i < 2; i++) {
        bool sl = i == resultsSel_;
        int bx = UI_W / 2 - 230 + i * 240;
        hotItem(bx, 378, 220, 44, &resultsSel_, i);
        if (sl) uiBand(bx, 382, 220, 36, rgba(255, 179, 71, 235));
        else gfx.textUi(bx + 110, 391, T(i == 0 && !client() ? rematch : buttons[i]), 0, rgba(154, 147, 184, 230), Align::Center, false);
        if (sl) hudText(gfx,bx + 110, 391, T(i == 0 && !client() ? rematch : buttons[i]), 0, rgba(15, 11, 36), Align::Center, false);
    }
    hint(TK("hint.results"));
}
