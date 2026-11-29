// Tela de partida: entrada do jogador, camera, HUD, menu radial, renascimento, placar, pausa, tutorial e resultados
#include <algorithm>
#include <cmath>
#include <cstdio>

#include "../app.h"
#include "../core/loc.h"
#include "../core/log.h"

static const char* kClassKeys[] = {"class.elyel", "class.yohann", "class.pedragon", "class.leonhart", "class.brunor", "class.vithur", "class.danyel"};
static const char* kUnitKeys[] = {"unit.soldier", "unit.archer", "unit.spearman", "unit.knight", "unit.healer", "unit.siege"};
static const char* kStructKeys[] = {"st.gate", "st.core", "st.tower", "st.turret", "st.barricade", "st.archer_tower", "st.magic_tower",
                                    "st.catapult", "st.ballista", "st.heal_post", "st.barracks", "st.reinforced_gate"};
static const char* kCmdKeys[] = {"cmd.attack", "cmd.defend", "cmd.follow", "cmd.regroup"};
static const char* kAbButtons[AB_COUNT] = {"B", "X", "Y", "R1", "R2"};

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
    switch (tutStep_) {
        case 0: done = absf(h.x - tutStartX_) > 60; break;
        case 1: done = !(h.flags & SH_GROUND) && h.vy < 0; break;
        case 2: done = h.act == AB_BASIC; break;
        case 3: done = h.act == AB_SKILL1 || h.act == AB_SKILL2 || h.act == AB_SPECIAL; break;
        case 4: for (int f = 0; f < v.numFlags; f++) if (v.flags[f].owner == h.team) done = true; break;
        case 5: for (auto& s : v.structs) if (s.team == h.team && s.spot >= 0) done = true; break;
        case 6: for (auto& u : v.units) if (u.owner == session->localSlot) done = true; break;
        case 7: done = v.state == uint8_t(MatchState::Ended); break;
        default: break;
    }
    if (done && tutStep_ < 8) { tutStep_++; tutTimer_ = 0; audio.play("levelup", 0.8f); }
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
    if (input.actionPressed(GA_PAUSE) && !radialOpen_) { paused_ = !paused_; pauseSel_ = 0; pauseToggled = true; audio.play(paused_ ? "menu_select" : "menu_back"); }
    if (paused_) {
        if (input.repeat(P_UP) || input.repeat(P_DOWN)) { pauseSel_ ^= 1; audio.play("menu_move", 0.6f); }
        if (input.pressed(P_B) && !pauseToggled) paused_ = false;
        if (input.pressed(P_A)) {
            if (pauseSel_ == 0) paused_ = false;
            else { leaveSession(); go(Screen::Main); return; }
        }
    }

    // menu radial (L2)
    if (!paused_ && alive && input.actionPressed(GA_MENU)) {
        radialOpen_ = !radialOpen_;
        radialSel_ = -1;
        audio.play(radialOpen_ ? "menu_select" : "menu_back", 0.7f);
    }
    if (!alive) radialOpen_ = false;
    wr.ghost.on = false;
    if (radialOpen_) {
        if (input.pressed(P_L1)) { radialPage_ = (radialPage_ + 2) % 3; radialSel_ = -1; audio.play("menu_move", 0.6f); }
        if (input.pressed(P_R1)) { radialPage_ = (radialPage_ + 1) % 3; radialSel_ = -1; audio.play("menu_move", 0.6f); }
        int n = radialPage_ == 0 ? UT_COUNT : radialPage_ == 1 ? BUILDABLE_COUNT : 4;
        float dx = float(input.held(P_RIGHT) - input.held(P_LEFT)), dy = float(input.held(P_DOWN) - input.held(P_UP));
        if (dx != 0 || dy != 0) {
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
        if (input.pressed(P_A) && radialSel_ >= 0) {
            if (radialPage_ == 0) session->sendAction({ActionType::Recruit, uint8_t(radialSel_), 0});
            else if (radialPage_ == 1) { session->sendAction({ActionType::Build, uint8_t(ST_FIRST_BUILDABLE + radialSel_), 0}); radialOpen_ = false; }
            else { session->sendAction({ActionType::Command, uint8_t(radialSel_), 0}); radialOpen_ = false; toast(T(kCmdKeys[radialSel_]), 1.5f); }
            audio.play("menu_select", 0.7f);
        }
        if (input.pressed(P_B)) { radialOpen_ = false; audio.play("menu_back", 0.6f); }
    }

    // tela de renascimento: classe (cima/baixo) e ponto (esquerda/direita)
    if (dead && !paused_) {
        if (input.repeat(P_UP) || input.repeat(P_DOWN)) {
            respawnClass_ = (respawnClass_ + (input.repeat(P_DOWN) ? 1 : 3)) % CL_COUNT;
            session->sendAction({ActionType::ChangeClass, uint8_t(respawnClass_), 0});
            settings.prefClass = respawnClass_;
            audio.play("menu_move", 0.7f);
        }
        if (input.repeat(P_LEFT) || input.repeat(P_RIGHT)) {
            Vec2 opts[16];
            int n = snapRespawnOptions(session->view(), *session->map, mh.team, opts, 16);
            if (n > 0) {
                respawnSpawn_ = (respawnSpawn_ + (input.repeat(P_RIGHT) ? 1 : n - 1)) % n;
                session->sendAction({ActionType::SpawnPoint, uint8_t(respawnSpawn_), 0});
                audio.play("menu_move", 0.7f);
            }
        }
    }
    if (alive && lastAlive_ == 0) { respawnClass_ = mh.cls; }
    lastAlive_ = alive ? 1 : 0;

    // entradas do heroi
    local_.mx = local_.my = 0;
    local_.held = 0;
    if (alive && !paused_ && !radialOpen_) {
        float ax = input.axisX(), ay = input.axisY();
        int mx = input.held(P_RIGHT) - input.held(P_LEFT);
        int my = input.held(P_DOWN) - input.held(P_UP);
        if (mx == 0 && absf(ax) > 0.35f) mx = ax > 0 ? 1 : -1;
        if (my == 0 && absf(ay) > 0.5f) my = ay > 0 ? 1 : -1;
        local_.mx = int8_t(mx); local_.my = int8_t(my);
        struct { GameAction a; uint16_t b; } map[] = {{GA_JUMP, BTN_JUMP}, {GA_ATTACK, BTN_ATTACK}, {GA_SKILL1, BTN_SKILL1}, {GA_SKILL2, BTN_SKILL2},
                                                     {GA_SPECIAL, BTN_SPECIAL}, {GA_DEFEND, BTN_DEFEND}, {GA_INTERACT, BTN_INTERACT}};
        for (auto& e : map) {
            if (input.actionHeld(e.a)) local_.held |= e.b;
            if (input.actionPressed(e.a)) local_.latched |= e.b;
        }
    }

    if (!(paused_ && offlinePausable_)) session->update(dt, local_);
    if (!session) return;
    if (session->phase == Session::Phase::Lobby && !session->isHost()) { go(Screen::Lobby); return; }
    const Snapshot& v = session->view();
    wr.onEvents(session->fx, v, audio, me, settings.shake);
    session->fx.clear();
    handleFeed();
    for (auto& m : wr.messages) toast(T(m.c_str()), 2.5f);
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
    if (h.active && h.state == uint8_t(HeroState::Dead)) drawRespawn();
    if (radialOpen_) drawRadial();
    if (input.actionHeld(GA_MAP) && !paused_) drawScoreboard(true);
    if (tutorial_) drawTutorial();
    if (paused_) drawPause();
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
    // canto superior esquerdo: classe, nivel, vida, experiencia
    gfx.panel(6, 6, 200, 56, rgba(20, 18, 34, 200));
    gfx.icon(IC_HERO0 + h.cls, 10, 10, 3);
    gfx.text(62, 12, h.name, 1, teamColor(h.team, 1));
    gfx.icon(IC_STAR, 160, 8, 1);
    gfx.text(196, 12, std::to_string(h.level), 1, rgba(255, 230, 120), Align::Right);
    gfx.icon(IC_HEART, 58, 24, 1);
    bar(gfx, 76, 27, 124, 12, float(h.hp) / std::max(1.f, float(h.maxHp)), h.hp * 3 < h.maxHp ? rgba(240, 70, 70) : rgba(90, 220, 100));
    gfx.text(138, 29, std::to_string(h.hp) + "/" + std::to_string(h.maxHp), 1, Color{}, Align::Center);
    const auto& th = content.bal.levelXp;
    float xpFrac = 1.f;
    if (h.level < int(th.size())) xpFrac = float(h.xp - th[size_t(h.level - 1)]) / float(std::max(1, th[size_t(h.level)] - th[size_t(h.level - 1)]));
    bar(gfx, 76, 44, 124, 6, xpFrac, rgba(250, 210, 90));

    // centro: tempo, bandeiras e nucleos
    char tbuf[32];
    if (v.state == uint8_t(MatchState::SuddenDeath)) std::snprintf(tbuf, sizeof tbuf, "%s %d", T("hud.sudden"), int(v.suddenLeft));
    else if (v.timeLeft < 0) std::snprintf(tbuf, sizeof tbuf, "%s", T("time.unlimited"));
    else std::snprintf(tbuf, sizeof tbuf, "%d:%02d", int(v.timeLeft) / 60, int(v.timeLeft) % 60);
    int cw = 60 + v.numFlags * 22;
    gfx.panel(UI_W / 2 - cw / 2, 6, cw, 58, rgba(20, 18, 34, 200));
    gfx.text(UI_W / 2, 12, tbuf, 2, v.state == uint8_t(MatchState::SuddenDeath) ? rgba(255, 120, 100) : Color{}, Align::Center);
    for (int f = 0; f < v.numFlags; f++) {
        int fx = UI_W / 2 - v.numFlags * 11 + f * 22;
        Color c = v.flags[f].owner < 4 ? teamColor(v.flags[f].owner) : rgba(170, 170, 170);
        gfx.icon(IC_FLAG, fx, 30, 1, 255, c);
        if (v.flags[f].contested && int(time_ * 6) % 2) gfx.frame(fx, 30, 16, 16, rgba(255, 255, 255));
    }
    for (int t = 0; t < v.numTeams; t++) {
        float hp = 0;
        for (auto& st : v.structs) if (st.type == ST_CORE && st.team == t) hp = float(st.hp) / std::max(1.f, float(st.maxHp));
        int bw = (cw - 16) / v.numTeams;
        bar(gfx, UI_W / 2 - cw / 2 + 8 + t * bw, 52, bw - 4, 6, hp, teamColor(t));
    }
    // canto superior direito: recursos
    gfx.panel(UI_W - 176, 6, 170, 58, rgba(20, 18, 34, 200));
    gfx.icon(IC_GOLD, UI_W - 170, 10, 1);
    gfx.text(UI_W - 150, 14, std::to_string(h.gold), 2, rgba(255, 220, 90));
    gfx.icon(IC_SUPPLIES, UI_W - 92, 10, 1);
    gfx.text(UI_W - 72, 14, std::to_string(v.teams[h.team].supplies), 2, rgba(220, 190, 140));
    int myUnits = 0;
    for (auto& u : v.units) if (u.team == h.team) myUnits++;
    gfx.icon(IC_UNIT0, UI_W - 170, 36, 1);
    gfx.text(UI_W - 150, 40, std::to_string(myUnits) + "/" + std::to_string(v.unitCap), 1);
    gfx.icon(IC_CMD0 + h.order, UI_W - 110, 36, 1);
    if (session->networked() && !session->isHost()) {
        gfx.icon(IC_WIFI, UI_W - 60, 34, 1, 255, session->pingMs > 150 ? rgba(255, 120, 100) : rgba(150, 255, 150));
        gfx.text(UI_W - 10, 40, std::to_string(session->pingMs), 1, Color{}, Align::Right);
    }
    // mensagens (abates, capturas)
    int fy = 72;
    for (auto& f : feed_) {
        Color c = f.color;
        c.a = Uint8(255 * clampf(f.time, 0, 1));
        gfx.text(UI_W - 8, fy, f.text, 1, c, Align::Right);
        fy += 14;
    }
    // Colosso de Basalto: contagem antes de despertar, barra de vida quando perto e bencao ativa
    {
        const SnapBoss& b = v.boss;
        int by = 70;
        if (b.phase != BP_OFF && b.phase != BP_ALIVE && b.spawnIn > 0 && b.spawnIn <= 30) {
            gfx.panel(UI_W / 2 - 150, by, 300, 22, rgba(40, 16, 10, 210), rgba(255, 140, 60));
            gfx.text(UI_W / 2, by + 6, withNum(T("boss.countdown"), b.spawnIn), 1, rgba(255, 190, 120), Align::Center);
        } else if (b.phase == BP_ALIVE && absf(b.x - h.x) < 360.f && absf(b.y - h.y) < 200.f) {
            gfx.panel(UI_W / 2 - 150, by, 300, 30, rgba(40, 16, 10, 210), rgba(255, 140, 60));
            gfx.text(UI_W / 2, by + 4, T(b.flags & 2 ? "boss.resetting" : "boss.name"), 1, rgba(255, 200, 140), Align::Center);
            bar(gfx, UI_W / 2 - 140, by + 17, 280, 8, b.hpPct / 255.f, rgba(255, 120, 40));
        }
        for (int t = 0; t < v.numTeams; t++) {
            if (!v.teams[t].bossBuff) continue;
            bool mine = t == h.team;
            std::string txt = std::string(T(mine ? "boss.buff_mine" : "boss.buff_enemy")) + " " + std::to_string(v.teams[t].bossBuff) + " s";
            if (!mine) txt = teamName(t) + ": " + txt;
            gfx.panel(6, by, 200, 18, rgba(20, 18, 34, 200), mine ? rgba(255, 200, 90) : teamColor(t, 1));
            gfx.text(12, by + 4, txt, 1, mine ? rgba(255, 220, 120) : teamColor(t, 1));
            by += 20;
        }
        // bencaos da selva
        auto chip = [&](const char* key, int secs, Color c) {
            if (secs <= 0) return;
            gfx.panel(6, by, 200, 18, rgba(20, 18, 34, 200), c);
            gfx.text(12, by + 4, std::string(T(key)) + " " + std::to_string(secs) + " s", 1, c);
            by += 20;
        };
        chip("buff.ember", h.buffEmber, rgba(255, 150, 70));
        chip("buff.sap", h.buffSap, rgba(140, 240, 120));
        for (int t = 0; t < v.numTeams; t++)
            if (v.teams[t].abyssBuff) chip(t == h.team ? "buff.abyss_mine" : "buff.abyss_enemy", v.teams[t].abyssBuff, t == h.team ? rgba(90, 240, 220) : teamColor(t, 1));
    }
    // alerta de nucleo
    if (v.teams[h.team].alarm && int(time_ * 4) % 2) {
        gfx.frame(0, 0, UI_W, UI_H, rgba(255, 60, 60));
        gfx.frame(1, 1, UI_W - 2, UI_H - 2, rgba(255, 60, 60));
    }
    // habilidades
    if (h.state == uint8_t(HeroState::Alive)) {
        for (int a = 0; a < AB_COUNT; a++) {
            int x = 8 + a * 42, y = UI_H - 52;
            gfx.fill(x, y, 38, 38, rgba(20, 18, 34, 210));
            gfx.icon(IC_AB0 + h.cls * 5 + a, x + 3, y + 3, 2);
            if (h.cd[a] > 0) gfx.fill(x + 1, y + 1 + 36 - 36 * h.cd[a] / 255, 36, 36 * h.cd[a] / 255, rgba(10, 8, 20, 170));
            gfx.frame(x, y, 38, 38, h.cd[a] == 0 ? rgba(250, 210, 120) : rgba(90, 80, 110));
            static const GameAction abAct[AB_COUNT] = {GA_ATTACK, GA_SKILL1, GA_SKILL2, GA_SPECIAL, GA_DEFEND};
            gfx.text(x + 19, y - 12, input.showKeyboard() ? keyLabel(abAct[a]) : kAbButtons[a], 1, rgba(230, 230, 240), Align::Center);
        }
    }
    // minimapa
    SDL_Texture* mini = wr.minimap(gfx);
    int mw = 220, mh = std::max(20, m.h * mw / m.w);
    int mx = UI_W - mw - 8, my = UI_H - mh - 8;
    gfx.fill(mx - 2, my - 2, mw + 4, mh + 4, rgba(10, 8, 20, 200));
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
        if (fl.owner != NO_TEAM) continue;   // capturada: travada para sempre
        int ci = v.teams[h.team].castle;
        if (ci >= 0 && ci < int(m.castles.size())) {
            uint8_t owners[MAX_FLAGS]; float xs[MAX_FLAGS], ys[MAX_FLAGS];
            for (int i = 0; i < v.numFlags; i++) { owners[i] = v.flags[i].owner; xs[i] = v.flags[i].x; ys[i] = v.flags[i].y; }
            const CastleDef& cd = m.castles[size_t(ci)];
            if (!flagCapturable(f, h.team, owners, xs, ys, v.numFlags, (cd.x1 + cd.x2) * 0.5f, m.lanes.empty() ? 0.f : 96.f)) {
                gfx.panel(UI_W / 2 - 230, UI_H - 112, 460, 30, rgba(20, 18, 34, 210));
                gfx.text(UI_W / 2, UI_H - 102, T("hud.flag_locked"), 1, rgba(255, 200, 140), Align::Center);
                continue;
            }
        }
        int bw = 200;
        gfx.panel(UI_W / 2 - bw / 2 - 8, UI_H - 112, bw + 16, 40, rgba(20, 18, 34, 210));
        std::string label = fl.contested ? T("hud.contested") : (fl.owner != NO_TEAM && fl.owner != h.team) ? T("hud.neutralizing") : T("hud.capturing");
        gfx.text(UI_W / 2, UI_H - 106, label, 1, Color{}, Align::Center);
        bar(gfx, UI_W / 2 - bw / 2, UI_H - 92, bw, 12, fl.progress / 255.f, teamColor(fl.capTeam < 4 ? fl.capTeam : h.team));
    }
    // nivel novo
    if (!wr.levelUps.empty()) {
        static float lvT = 0;
        lvT += 1.f / 60.f;
        gfx.text(UI_W / 2, 150, std::string(T("hud.level")) + " " + std::to_string(wr.levelUps.back()) + "!", 3, rgba(255, 230, 100), Align::Center);
        if (lvT > 1.6f) { wr.levelUps.clear(); lvT = 0; }
    }
    if (h.state == 0 && !radialOpen_ && !input.actionHeld(GA_MAP) && screenTime_ < 12)
        gfx.text(UI_W / 2, UI_H - 128, TK("hud.hint"), 1, rgba(230, 230, 240), Align::Center);
}

void App::drawRadial() {
    const Snapshot& v = session->view();
    const SnapHero& h = v.heroes[session->localSlot];
    int cx = UI_W / 2, cy = UI_H / 2 + 10;
    gfx.fill(0, 0, UI_W, UI_H, rgba(10, 8, 24, 110));
    static const char* pages[3] = {"radial.recruit", "radial.build", "radial.orders"};
    for (int p = 0; p < 3; p++) {
        bool s = p == radialPage_;
        int px = cx - 210 + p * 140;
        gfx.fill(px, 40, 130, 26, s ? rgba(250, 200, 90) : rgba(40, 36, 64, 220));
        gfx.text(px + 65, 46, T(pages[p]), 1, s ? rgba(30, 20, 30) : Color{}, Align::Center, !s);
    }
    gfx.text(cx - 220, 72, "L1", 1, rgba(200, 200, 220));
    gfx.text(cx + 220, 72, "R1", 1, rgba(200, 200, 220), Align::Right);
    int n = radialPage_ == 0 ? UT_COUNT : radialPage_ == 1 ? BUILDABLE_COUNT : 4;
    float R = 120;
    for (int i = 0; i < n; i++) {
        float a = float(i) * 6.2832f / float(n);
        int ix = cx + int(std::sin(a) * R) - 22, iy = cy - int(std::cos(a) * R) - 22;
        bool s = i == radialSel_;
        bool afford = true;
        int cost = 0;
        if (radialPage_ == 0) { cost = content.bal.units[i].cost; afford = h.gold >= cost; }
        else if (radialPage_ == 1) { cost = int(float(content.bal.structs[ST_FIRST_BUILDABLE + i].cost) * content.bal.classes[h.cls].buildCost); afford = v.teams[h.team].supplies >= cost; }
        gfx.fill(ix, iy, 44, 44, s ? rgba(250, 200, 90, 240) : rgba(30, 26, 50, 230));
        gfx.frame(ix, iy, 44, 44, afford ? rgba(250, 220, 150) : rgba(120, 80, 80));
        int icon = radialPage_ == 0 ? IC_UNIT0 + i : radialPage_ == 1 ? IC_ST0 + i : IC_CMD0 + i;
        gfx.icon(icon, ix + 6, iy + 4, 2, afford ? 255 : 120);
        if (radialPage_ < 2) gfx.text(ix + 22, iy + 46, std::to_string(cost), 1, afford ? rgba(255, 230, 140) : rgba(255, 120, 120), Align::Center);
    }
    gfx.panel(cx - 150, cy - 34, 300, 68, rgba(20, 18, 34, 235));
    if (radialSel_ >= 0) {
        std::string name, desc;
        if (radialPage_ == 0) { name = T(kUnitKeys[radialSel_]); desc = T((std::string(kUnitKeys[radialSel_]) + "_d").c_str()); }
        else if (radialPage_ == 1) { name = T(kStructKeys[ST_FIRST_BUILDABLE + radialSel_]); desc = T((std::string(kStructKeys[ST_FIRST_BUILDABLE + radialSel_]) + "_d").c_str()); }
        else { name = T(kCmdKeys[radialSel_]); desc = T((std::string(kCmdKeys[radialSel_]) + "_d").c_str()); }
        gfx.text(cx, cy - 26, name, 2, rgba(250, 220, 150), Align::Center);
        gfx.text(cx, cy - 4, desc, 1, Color{}, Align::Center);
        if (radialPage_ == 1) {
            int fk; float gx, gy;
            bool ok = buildPreview(ST_FIRST_BUILDABLE + radialSel_, gx, gy, fk);
            static const char* fails[] = {"build.ok", "build.no_spot", "build.occupied", "build.territory", "build.supplies", "build.castle_only", "build.dead"};
            gfx.text(cx, cy + 14, T(fails[fk]), 1, ok ? rgba(140, 255, 140) : rgba(255, 130, 130), Align::Center);
        } else if (radialPage_ == 0) {
            int mine = 0;
            for (auto& u : v.units) if (u.team == h.team) mine++;
            gfx.text(cx, cy + 14, std::to_string(mine) + "/" + std::to_string(v.unitCap) + " " + T("hud.units"), 1, mine >= v.unitCap ? rgba(255, 130, 130) : rgba(200, 200, 220), Align::Center);
        }
    } else gfx.text(cx, cy - 8, T("radial.pick"), 1, Color{}, Align::Center);
    hint(TK("hint.radial"));
}

void App::drawRespawn() {
    const Snapshot& v = session->view();
    const SnapHero& h = v.heroes[session->localSlot];
    gfx.panel(UI_W / 2 - 280, 96, 560, 260, rgba(20, 18, 34, 225));
    gfx.text(UI_W / 2, 110, T("respawn.title"), 2, rgba(255, 150, 130), Align::Center);
    gfx.text(UI_W / 2, 136, std::string(T("respawn.in")) + " " + std::to_string((h.respawn10 + 9) / 10) + " s", 3, Color{}, Align::Center);
    int pending = h.pendingClass < CL_COUNT ? h.pendingClass : h.cls;
    for (int c = 0; c < CL_COUNT; c++) {
        int row = c / 4, col = c % 4;
        int rowCount = row == 0 ? 4 : CL_COUNT - 4;
        int x = UI_W / 2 - rowCount * 44 + col * 88, y = 164 + row * 64;
        bool s = c == pending;
        gfx.fill(x, y, 80, 58, s ? rgba(250, 200, 90, 230) : rgba(40, 36, 64, 220));
        gfx.icon(IC_HERO0 + c, x + 32, y + 2, 2, 255, heroColor(c, 1));
        gfx.text(x + 40, y + 24, T((std::string("hero.title.") + std::to_string(c)).c_str()), 1,
                 s ? rgba(60, 30, 20) : rgba(250, 220, 150), Align::Center, !s);
        gfx.text(x + 40, y + 38, T(kClassKeys[c]), 1, s ? rgba(30, 20, 30) : Color{}, Align::Center, !s);
    }
    Vec2 opts[16];
    int n = snapRespawnOptions(v, *session->map, h.team, opts, 16);
    std::string sp = T("respawn.castle");
    int idx = n > 0 ? respawnSpawn_ % n : 0;
    if (idx > 0) {
        int bars = 0;
        for (auto& st : v.structs) if (st.team == h.team && st.built && st.type == ST_BARRACKS) bars++;
        sp = idx <= bars ? std::string(T("st.barracks")) + " " + std::to_string(idx) : std::string(T("respawn.flag")) + " " + std::to_string(idx - bars);
    }
    gfx.text(UI_W / 2, 300, std::string("< ") + T("respawn.at") + ": " + sp + " >", 2, rgba(250, 220, 150), Align::Center);
    gfx.text(UI_W / 2, 324, T("respawn.help"), 1, rgba(200, 200, 220), Align::Center);
}

void App::drawScoreboard(bool full) {
    const Snapshot& v = session->view();
    (void)full;
    gfx.panel(30, 70, UI_W - 60, 320, rgba(16, 14, 30, 235));
    gfx.text(UI_W / 2, 80, T("score.title"), 2, rgba(250, 210, 90), Align::Center);
    // mapa tatico maior
    SDL_Texture* mini = wr.minimap(gfx);
    const Map& m = *session->map;
    int mw = UI_W - 100, mh = std::max(24, m.h * mw / m.w);
    SDL_Rect dst{50, 104, mw, mh};
    SDL_RenderCopy(gfx.r(), mini, nullptr, &dst);
    float k = float(mw) / m.pixelW();
    const SnapHero& me = v.heroes[session->localSlot];
    for (int f = 0; f < v.numFlags; f++) gfx.icon(IC_FLAG, 50 + int(v.flags[f].x * k) - 8, 104 + int(v.flags[f].y * k) - 16, 1, 255, v.flags[f].owner < 4 ? teamColor(v.flags[f].owner) : rgba(200, 200, 200));
    for (auto& c : m.castles) if (c.team < v.numTeams) gfx.icon(IC_CASTLE, 50 + int(c.core.x * k) - 8, 104 + int(c.core.y * k) - 16, 1, 255, teamColor(c.team, 1));
    for (auto& o : v.heroes) if (o.active && o.team == me.team && o.state == 0) gfx.fill(50 + int(o.x * k) - 2, 104 + int(o.y * k) - 6, 5, 5, teamColor(o.team, 1));
    int y = 112 + mh + 10;
    const char* cols[] = {"score.player", "K", "D", "A", "score.cap", "score.built", "score.dmg"};
    int cx[] = {60, 300, 340, 380, 430, 490, 560};
    for (int c = 0; c < 7; c++) gfx.text(cx[c], y, T(cols[c]), 1, rgba(200, 200, 220));
    y += 16;
    for (auto& o : v.heroes) {
        if (!o.active) continue;
        gfx.fill(50, y - 2, 4, 14, teamColor(o.team));
        gfx.icon(IC_HERO0 + o.cls, 58, y - 3, 1, 255, heroColor(o.cls, 1));
        gfx.text(cx[0] + 16, y, std::string(o.name) + " (" + T(kClassKeys[o.cls]) + " " + std::to_string(o.level) + ")", 1, o.slot == session->localSlot ? rgba(255, 230, 140) : Color{});
        int vals[] = {o.stats.kills, o.stats.deaths, o.stats.assists, o.stats.captures, o.stats.builds, int(o.stats.damage)};
        for (int c = 0; c < 6; c++) gfx.text(cx[c + 1], y, std::to_string(vals[c]), 1);
        if (o.flags & SH_BOT) gfx.icon(IC_BOT, 270, y - 4, 1);
        y += 18;
    }
}

void App::drawPause() {
    gfx.fill(0, 0, UI_W, UI_H, rgba(10, 8, 24, 150));
    std::vector<std::string> it = {T("pause.resume"), T("pause.leave")};
    gfx.text(UI_W / 2, 150, T("pause.title"), 3, rgba(250, 210, 90), Align::Center);
    drawList(it, pauseSel_, UI_W / 2 - 150, 220, 300);
    gfx.text(UI_W / 2, 320, T(offlinePausable_ ? "pause.offline" : "pause.online"), 1, rgba(220, 220, 240), Align::Center);
}

void App::drawTutorial() {
    static const char* steps[] = {"tut.1", "tut.2", "tut.3", "tut.4", "tut.5", "tut.6", "tut.7", "tut.8", "tut.done"};
    int s = std::min(tutStep_, 8);
    gfx.panel(UI_W / 2 - 250, 74, 500, 46, rgba(30, 26, 60, 225), rgba(140, 220, 255));
    gfx.text(UI_W / 2 - 240, 80, std::string(T("tut.step")) + " " + std::to_string(std::min(s + 1, 8)) + "/8", 1, rgba(140, 220, 255));
    gfx.text(UI_W / 2, 98, TK(steps[s]), 1, Color{}, Align::Center);
}

void App::drawResults() {
    const Snapshot& s = session->latest();
    const SnapHero& me = s.heroes[session->localSlot];
    gfx.fill(0, 0, UI_W, UI_H, rgba(10, 8, 24, 170));
    std::string title;
    Color tc = rgba(250, 210, 90);
    if (s.winner == NO_TEAM) title = T("results.draw");
    else if (me.active && s.winner == me.team) { title = T("results.victory"); tc = rgba(140, 255, 140); }
    else { title = T("results.defeat"); tc = rgba(255, 130, 120); }
    int bob = int(std::sin(time_ * 3) * 3);
    gfx.text(UI_W / 2, 26 + bob, title, 5, tc, Align::Center);
    if (s.winner != NO_TEAM) gfx.text(UI_W / 2, 84, std::string(T("results.winner")) + ": " + teamName(s.winner), 2, teamColor(s.winner, 1), Align::Center);
    gfx.text(UI_W / 2, 106, std::string(T("results.time")) + " " + std::to_string(int(s.time) / 60) + ":" + (int(s.time) % 60 < 10 ? "0" : "") + std::to_string(int(s.time) % 60), 1, Color{}, Align::Center);
    gfx.panel(20, 126, UI_W - 40, 236, rgba(16, 14, 30, 235));
    const char* cols[] = {"score.player", "K", "D", "A", "score.cap", "score.dmg", "score.heal", "score.built", "score.destroyed", "score.total"};
    int cx[] = {34, 236, 270, 304, 340, 386, 442, 494, 534, 584};
    for (int c = 0; c < 10; c++) gfx.text(cx[c], 136, T(cols[c]), 1, rgba(200, 200, 220));
    int best = -1, bestScore = -1;
    for (auto& o : s.heroes) if (o.active && o.stats.score() > bestScore) { bestScore = o.stats.score(); best = o.slot; }
    int y = 156;
    for (auto& o : s.heroes) {
        if (!o.active) continue;
        gfx.fill(26, y - 4, 4, 30, teamColor(o.team));
        if (o.slot == best) gfx.icon(IC_STAR, cx[0], y - 4, 1);
        gfx.icon(IC_HERO0 + o.cls, cx[0] + 16, y + 8, 1, 255, heroColor(o.cls, 1));
        gfx.text(cx[0] + 34, y, o.name, 1, o.slot == session->localSlot ? rgba(255, 230, 140) : Color{});
        gfx.text(cx[0] + 34, y + 12, std::string(T((std::string("hero.title.") + std::to_string(o.cls)).c_str())) + " - " +
                 std::string(T(kClassKeys[o.cls])) + " " + std::to_string(o.level), 1, rgba(190, 190, 210));
        int vals[] = {o.stats.kills, o.stats.deaths, o.stats.assists, o.stats.captures, int(o.stats.damage), int(o.stats.healing), o.stats.builds, o.stats.destroys, o.stats.score()};
        for (int c = 0; c < 9; c++) gfx.text(cx[c + 1], y + 4, std::to_string(vals[c]), 1);
        y += 46;
    }
    if (best >= 0) gfx.text(UI_W / 2, 340, std::string(T("results.mvp")) + ": " + s.heroes[best].name, 1, rgba(255, 230, 120), Align::Center);
    std::vector<std::string> it = {T(client() ? "results.wait_host_btn" : "results.rematch"), T("results.menu")};
    for (int i = 0; i < 2; i++) {
        bool sl = i == resultsSel_;
        int bx = UI_W / 2 - 230 + i * 240;
        gfx.fill(bx, 384, 220, 34, sl ? rgba(250, 200, 90) : rgba(50, 44, 80));
        gfx.text(bx + 110, 393, it[size_t(i)], 2, sl ? rgba(30, 20, 30) : Color{}, Align::Center, !sl);
    }
    hint(TK("hint.results"));
}
