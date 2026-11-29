#include "world_render.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "../audio/audio.h"
#include "../core/loc.h"
#include "../game/sim.h"

void WorldRenderer::reset(const Map* m) {
    map_ = m;
    prepareSanct();
    parts.clear();
    ghost = BuildGhost();
    messages.clear();
    levelUps.clear();
    shake_ = 0;
}

void WorldRenderer::clampCam() {
    if (!map_) return;
    camX = clampf(camX, 0, std::max(0.f, map_->pixelW() - VIEW_W));
    camY = clampf(camY, 0, std::max(0.f, map_->pixelH() - VIEW_H));
}

void WorldRenderer::follow(float tx, float ty, int facing, float peek, float dt) {
    // desenvolvimento: PW_CAM="col,linha" fixa a camera (capturas de tela de partes do mapa)
    static const char* fixedCam = std::getenv("PW_CAM");
    if (fixedCam) {
        int cx = 0, cy = 0;
        if (std::sscanf(fixedCam, "%d,%d", &cx, &cy) == 2) { lookAt(float(cx * TILE), float(cy * TILE)); return; }
    }
    float wantX = tx - VIEW_W / 2 + facing * 28.f + peek * 90.f;
    float wantY = ty - VIEW_H / 2 - 20.f;
    float k = 1.f - std::exp(-dt * 6.f);
    camX += (wantX - camX) * k;
    camY += (wantY - camY) * (1.f - std::exp(-dt * 4.f));
    clampCam();
}

void WorldRenderer::update(float dt) {
    parts.update(dt);
    for (auto& f : padFx_) if (f > 0) f -= dt;
    if (shake_ > 0) {
        shake_ = std::max(0.f, shake_ - dt * 10.f);
        rng_ = rng_ * 1664525u + 1013904223u;
        shakeX_ = int((float((rng_ >> 8) & 255) / 255.f - 0.5f) * shake_ * 2);
        rng_ = rng_ * 1664525u + 1013904223u;
        shakeY_ = int((float((rng_ >> 8) & 255) / 255.f - 0.5f) * shake_ * 2);
    } else shakeX_ = shakeY_ = 0;
}

float WorldRenderer::soundVol(float x, float y) const {
    float dx = x - (camX + VIEW_W / 2), dy = y - (camY + VIEW_H / 2);
    float d = std::sqrt(dx * dx + dy * dy);
    return clampf(1.f - (d - 120.f) / 360.f, 0, 1);
}

SDL_Texture* WorldRenderer::minimap(Gfx& g) {
    if (!map_) return nullptr;
    if (mini_ && miniFor_ == map_) return mini_;
    if (mini_) SDL_DestroyTexture(mini_);
    mini_ = SDL_CreateTexture(g.r(), SDL_PIXELFORMAT_RGBA8888, SDL_TEXTUREACCESS_STATIC, map_->w, map_->h);
    std::vector<uint32_t> px(size_t(map_->w * map_->h));
    for (int y = 0; y < map_->h; y++)
        for (int x = 0; x < map_->w; x++) {
            uint8_t t = map_->at(x, y);
            uint32_t c = 0;
            if (t == T_STONE) c = 0x9A9AAAFFu;
            else if (Map::isSolid(t)) c = (y > 0 && !map_->solidAt(x, y - 1)) ? 0x5C9A50FFu : 0x4A3C3CFFu;
            else if (Map::isPlatform(t)) c = 0xB08850FFu;
            else c = 0x10141E90u;
            px[size_t(y * map_->w + x)] = c;
        }
    SDL_UpdateTexture(mini_, nullptr, px.data(), map_->w * 4);
    SDL_SetTextureBlendMode(mini_, SDL_BLENDMODE_BLEND);
    miniFor_ = map_;
    return mini_;
}

// ---------------------------------------------------------------- escolha de quadros

int heroFrameFor(const SnapHero& h, const Balance& b, float time) {
    if (h.state != uint8_t(HeroState::Alive)) return h.respawn10 > 55 ? HF_DEAD0 : HF_DEAD1;
    if (h.flags & (SH_FROZEN | SH_STUN)) return HF_HURT;
    if (h.act >= 0 && h.act < AB_COUNT) {
        const AbilityDef& a = b.classes[h.cls].ab[h.act];
        float t = h.actTime;
        switch (a.kind) {
            case AbKind::Dodge: return HF_ROLL;
            case AbKind::Spin: return (int(t * 14) % 2) ? HF_ATK1 : HF_ATK2;
            case AbKind::Melee: case AbKind::Slam: case AbKind::Dash:
                return t < a.startup ? HF_ATK0 : t < a.startup + a.active ? HF_ATK1 : HF_ATK2;
            case AbKind::Projectile: {
                bool physical = a.proj == PJ_ARROW || a.proj == PJ_CHARGED || a.proj == PJ_ROCK || a.proj == PJ_BALLISTA;
                return physical ? (t < a.startup ? HF_ATK0 : HF_ATK1) : (t < a.startup ? HF_CAST0 : HF_CAST1);
            }
            default:
                return t < a.startup ? HF_CAST0 : HF_CAST1;
        }
    }
    if (h.flags & SH_BLOCK) return HF_BLOCK;
    if (!(h.flags & SH_GROUND)) return h.vy < 0 ? HF_JUMP : HF_FALL;
    if (std::fabs(h.vx) > 12) return HF_RUN0 + (int(std::fabs(h.x) / 7.f) % 4);
    return (int(time * 2.5f) % 2) ? HF_IDLE1 : HF_IDLE0;
}

static int decorIndex(const std::string& t, float time) {
    if (t == "tree") return DC_TREE;
    if (t == "pine") return DC_PINE;
    if (t == "bush") return DC_BUSH;
    if (t == "rock") return DC_ROCK;
    if (t == "banner") return DC_BANNER + int(time * 6) % 4;
    if (t == "torch") return DC_TORCH + int(time * 10) % 4;
    if (t == "mushroom") return DC_MUSHROOM;
    if (t == "column") return DC_COLUMN;
    if (t == "arch") return DC_ARCH;
    if (t == "statue") return DC_STATUE;
    if (t == "grass") return DC_GRASS;
    if (t == "fence") return DC_FENCE;
    if (t == "crate") return DC_CRATE;
    return DC_SIGN;
}

void WorldRenderer::drawTiles(Gfx& g) {
    const Map& m = *map_;
    int th = themeIndex(m.theme);
    int x0 = int(camX) / TILE, y0 = int(camY) / TILE;
    for (int ty = y0; ty <= y0 + VIEW_H / TILE + 1; ty++) {
        for (int tx = x0; tx <= x0 + VIEW_W / TILE + 1; tx++) {
            uint8_t t = m.at(tx, ty);
            if (t == T_EMPTY || ty >= m.h || tx < 0 || tx >= m.w) continue;
            bool top = !Map::isSolid(m.at(tx, ty - 1));
            int col = 0;
            switch (t) {
                case T_DIRT: col = top ? 0 : 1; break;
                case T_STONE: col = top ? 2 : 3; break;
                case T_PLATFORM: col = 4; break;
                case T_BRIDGE: col = 5; break;
                case T_ROCK: col = top ? 6 : 7; break;
                case T_WOOD: col = top ? 8 : 9; break;
                default: break;
            }
            // terra funda escurece levemente para dar profundidade
            Color tint;
            if (Map::isSolid(t) && !top && Map::isSolid(m.at(tx, ty - 2))) tint = rgba(210, 210, 215);
            g.sprite(g.tiles, col * TILE, th * TILE, TILE, TILE, tx * TILE - int(camX), ty * TILE - int(camY), false, 255, tint);
        }
    }
}

void WorldRenderer::drawDecor(Gfx& g, float time) {
    for (auto& d : map_->decor) {
        int x = int(d.pos.x - camX) - 24, y = int(d.pos.y - camY) - 48;
        if (x < -48 || x > VIEW_W || y < -48 || y > VIEW_H) continue;
        int idx = decorIndex(d.type, time + d.pos.x * 0.01f);
        g.sprite(g.decor, idx * 48, 0, 48, 48, x, y);
    }
}

void WorldRenderer::draw(Gfx& g, const Snapshot& s, const Balance& bal, int localSlot, float time, bool parallax) {
    if (!map_) return;
    const Map& m = *map_;
    int th = themeIndex(m.theme);
    // fundo em camadas (parallax)
    static const float fac[4] = {0.f, 0.12f, 0.3f, 0.55f};
    float camMaxY = std::max(0.f, m.pixelH() - VIEW_H);
    for (int l = 0; l < 4; l++) {
        if (!parallax && l > 1) break;
        float f = fac[l];
        int ox = -int(std::fmod(camX * f, float(VIEW_W)));
        int oy = int((camMaxY - camY) * f * 0.6f);
        for (int k = 0; k < 2; k++) g.sprite(g.bg[th][l], 0, 0, VIEW_W, VIEW_H, ox + k * VIEW_W, oy);
    }
    m.setTraps(s.trapOpen);
    if (sanct()) {
        drawSanctBack(g, time);
        drawSanctDecor(g, time, false);
        drawSanctTiles(g, time);
        drawSanctDecor(g, time, true);
    } else {
        drawDecor(g, time);
        drawTiles(g);
    }
    drawGadgets(g, s, time);

    // bandeiras
    for (int f = 0; f < s.numFlags; f++) {
        const SnapFlag& fl = s.flags[f];
        int row = fl.owner < 4 ? fl.owner : 4;
        int x = int(fl.x - camX) - 3, y = int(fl.y - camY) - 32;
        g.sprite(g.flags, (int(time * 6 + f) % 4) * 16, row * 32, 16, 32, x, y);
        bool capturing = fl.capTeam != NO_TEAM && (fl.owner == NO_TEAM || fl.progress < 255);
        if (capturing || fl.contested) {
            int bw = 22;
            g.fill(x - 3, y - 6, bw, 4, rgba(20, 16, 30, 220));
            Color c = teamColor(fl.owner != NO_TEAM ? fl.owner : fl.capTeam);
            if (fl.contested && int(time * 6) % 2) c = rgba(255, 255, 255);
            g.fill(x - 2, y - 5, (bw - 2) * fl.progress / 255, 2, c);
        }
    }

    // pontos de construcao livres (placa com a cor de quem controla o territorio)
    for (size_t i = 0; i < m.spots.size(); i++) {
        const BuildSpot& sp = m.spots[i];
        bool used = false;
        for (auto& st : s.structs) if (st.spot == int(i)) { used = true; break; }
        if (used) continue;
        int x = int(sp.pos.x - camX) - 24, y = int(sp.pos.y - camY) - 48;
        if (x < -48 || x > VIEW_W || y < -48 || y > VIEW_H) continue;
        int owner = sp.flag >= 0 ? s.flags[sp.flag].owner : sp.team;
        Color c = owner >= 0 && owner < 4 ? teamColor(owner, 1) : rgba(200, 200, 200);
        g.sprite(g.decor, DC_SIGN * 48, 0, 48, 48, x, y, false, 200, c);
    }

    // boss neutro (Colosso de Basalto): marcas no chao antes dos golpes, corpo e barra de vida
    {
        const SnapBoss& b = s.boss;
        bool dormant = b.phase == BP_WAITING || (b.phase == BP_DEAD && b.spawnIn > 0);
        if (b.phase == BP_ALIVE || dormant) {
            float bx = b.phase == BP_ALIVE ? b.x : b.homeX, by = b.phase == BP_ALIVE ? b.y : b.homeY;
            int x = int(bx - camX), y = int(by - camY);
            if (x > -120 && x < VIEW_W + 120 && y > -80 && y < VIEW_H + 80) {
                const Balance::BossDef& bd = bal.boss;
                float k = b.castPct / 255.f;
                Uint8 warnA = Uint8(70 + 150 * k);
                if (b.cast == BC_SLAM) {
                    int r = int(bd.slamRadius);
                    g.fill(x - r, y - 3, r * 2, 3, rgba(255, 70, 40, warnA));
                    g.fill(x - int(r * k), y - 2, int(r * k) * 2, 2, rgba(255, 220, 120, 230));
                    g.frame(x - r, y - 10, r * 2, 10, rgba(255, 90, 50, warnA));
                }
                if (b.cast == BC_RAIN)
                    for (int i = 0; i < b.numMarks; i++) {
                        int mx = int(b.mx[i] - camX), my = int(b.my[i] - camY), r = int(bd.rainRadius);
                        g.fill(mx - r, my - 3, r * 2, 3, rgba(255, 120, 30, warnA));
                        g.frame(mx - r, my - 8, r * 2, 8, rgba(255, 150, 60, warnA));
                        if (k > 0.55f) {   // pedra de magma caindo
                            int fy = my - int(90 * (1.f - (k - 0.55f) / 0.45f)) - 6;
                            g.fill(mx - 3, fy, 6, 6, rgba(255, 140, 40));
                            g.fill(mx - 2, fy - 6, 4, 6, rgba(255, 210, 90, 160));
                        }
                    }
                int frame = int(time * 2.5f) % 2;
                if (dormant) frame = 5;
                else if (b.cast == BC_PUNCH) frame = k < 0.7f ? 2 : 4;
                else if (b.cast == BC_SLAM) frame = k < 0.85f ? 2 : 3;
                else if (b.cast == BC_RAIN) frame = 2;
                Uint8 alpha = dormant ? Uint8(110 + 60 * std::sin(time * 3.f)) : (b.flags & 2 ? 170 : 255);
                bool flip = b.facing < 0;
                int sx = x - 24, sy = y - 56;
                if (g.boss) {
                    Color glow = (b.flags & 2) ? rgba(170, 230, 170) : Color{};
                    g.sprite(g.boss, frame * 48, 0, 48, 56, sx, sy, flip, alpha, glow);
                    if (b.flags & 1) g.flash(g.boss, frame * 48, 0, 48, 56, sx, sy, flip, 150);
                } else {
                    g.fill(x - 18, y - 46, 36, 46, rgba(70, 60, 70, alpha));
                    g.fill(x - 6, y - 34, 12, 10, rgba(255, 120, 40, alpha));
                }
                if (b.phase == BP_ALIVE) {
                    g.fill(x - 22, y - 62, 44, 5, rgba(20, 10, 10, 220));
                    g.fill(x - 21, y - 61, 42 * b.hpPct / 255, 3, rgba(255, 120, 40));
                }
            }
        }
    }

    drawCreatures(g, s, bal, time);

    // estruturas
    for (auto& st : s.structs) {
        int x = int(st.x - camX) - 24, y = int(st.y - camY) - 64;
        if (x < -48 || x > VIEW_W || y < -64 || y > VIEW_H + 4) continue;
        int state = !st.built ? 1 : (st.hp * 10 < st.maxHp * 4 ? 2 : 0);
        int team = st.team < 4 ? st.team : 0;
        Color tint;
        if (st.type == ST_CORE) {
            float pulse = 0.85f + 0.15f * std::sin(time * 4.f);
            tint = rgba(int(255 * pulse), int(255 * pulse), 255);
        }
        g.sprite(g.structs, st.type * 48, (team * 3 + state) * 64, 48, 64, x, y, false, 255, tint);
        if (st.flags & 1) g.flash(g.structs, st.type * 48, (team * 3 + state) * 64, 48, 64, x, y, false, 160);
        if (st.flags & 2 && int(time * 8) % 2) g.flash(g.structs, st.type * 48, (team * 3 + state) * 64, 48, 64, x, y, false, 60);
        const StructDef& d = bal.structs[st.type];
        bool showBar = !st.built || st.hp < st.maxHp;
        if (showBar) {
            int bw = std::max(16, int(d.w) + 4);
            int bx = int(st.x - camX) - bw / 2, by = int(st.y - camY) - int(d.h) - 6;
            g.fill(bx, by, bw, 3, rgba(20, 16, 30, 220));
            if (!st.built) g.fill(bx + 1, by + 1, (bw - 2) * st.progress / 255, 1, rgba(250, 210, 90));
            else g.fill(bx + 1, by + 1, std::max(1, (bw - 2) * st.hp / std::max<int>(1, st.maxHp)), 1, teamColor(st.team, 1));
        }
        if (st.type == ST_CORE && st.built && int(time * 3) % 2 == 0)
            g.sprite(g.fx, FX_SPARK * 8, 0, 8, 8, int(st.x - camX) - 4 + int(std::sin(time * 2) * 6), int(st.y - camY) - 34, false, 200, teamColor(st.team, 1));
    }

    // fantasma de construcao
    if (ghost.on) {
        int x = int(ghost.x - camX) - 24, y = int(ghost.y - camY) - 64;
        int team = 0;
        for (auto& h : s.heroes) if (h.active && h.slot == localSlot) team = h.team;
        Color c = ghost.valid ? rgba(140, 255, 140) : rgba(255, 110, 110);
        g.sprite(g.structs, ghost.type * 48, (team * 3) * 64, 48, 64, x, y, false, Uint8(120 + 60 * std::sin(time * 8)), c);
    }

    // tropas
    for (auto& u : s.units) {
        int x = int(u.x - camX) - 16, y = int(u.y - camY) - 24;
        if (x < -32 || x > VIEW_W || y < -24 || y > VIEW_H) continue;
        int f;
        if (u.flags & 3) f = UF_HURT;
        else if (u.anim == 2) f = (u.flags & 8) ? UF_ATK0 + (int(time * 10) % 2) : UF_ATK2;
        else if (u.anim == 1) f = UF_WALK0 + (int(std::fabs(u.x) / 5.f) % 4);
        else f = (int(time * 2 + u.id) % 2) ? UF_IDLE1 : UF_IDLE0;
        Color tint = (u.flags & 1) ? rgba(140, 210, 255) : Color{};
        g.sprite(g.units, f * 32, (u.team * 6 + u.type) * 24, 32, 24, x, y, u.facing < 0, 255, tint);
        if (u.flags & 4 && int(time * 6) % 2) g.flash(g.units, f * 32, (u.team * 6 + u.type) * 24, 32, 24, x, y, u.facing < 0, 70);
        if (u.hpPct < 250) {
            g.fill(x + 10, y - 2, 12, 2, rgba(20, 16, 30, 200));
            g.fill(x + 10, y - 2, std::max(1, 12 * u.hpPct / 255), 2, teamColor(u.team, 1));
        }
    }

    // herois (o local por ultimo, por cima)
    for (int pass = 0; pass < 2; pass++) {
        for (auto& h : s.heroes) {
            if (!h.active || h.state == uint8_t(HeroState::Eliminated)) continue;
            if ((h.slot == localSlot) != (pass == 1)) continue;
            int x = int(h.x - camX) - 12, y = int(h.y - camY) - 24;
            if (x < -24 || x > VIEW_W || y < -24 || y > VIEW_H) continue;
            int f = heroFrameFor(h, bal, time);
            Uint8 a = 255;
            if ((h.flags & SH_INVULN) && f != HF_ROLL && int(time * 16) % 2) a = 110;
            Color tint = (h.flags & SH_FROZEN) ? rgba(140, 210, 255) : Color{};
            int sy = (h.team * CL_COUNT + h.cls) * 24;
            g.sprite(g.heroes, f * 24, sy, 24, 24, x, y, h.facing < 0, a, tint);
            Color accent = heroColor(h.cls, 1);
            if (h.flags & SH_BARRIER) {
                g.sprite(g.fx, FX_ICE * 8, 0, 8, 8, x + 8 + int(std::cos(time * 6) * 9), y + 8 + int(std::sin(time * 6) * 9), false, 200, accent);
                g.sprite(g.fx, FX_ICE * 8, 0, 8, 8, x + 8 - int(std::cos(time * 6) * 9), y + 8 - int(std::sin(time * 6) * 9), false, 200, accent);
            }
            if (h.state == uint8_t(HeroState::Alive) && f != HF_ROLL) {
                g.fill(x + 8, y + 21, 8, 1, accent);
                if (h.cosmetic > 0) {
                    static const int cic[4] = {0, IC_CROWN, IC_CAPE, IC_PLUME};
                    int icx = h.facing < 0 ? x + 9 : x + 7;
                    g.sprite(g.icons, (cic[h.cosmetic] % 16) * 16, (cic[h.cosmetic] / 16) * 16, 16, 16, icx, y - 4, h.facing < 0, 255, accent, 0, 8, 8);
                }
            }
            if (h.slot == localSlot && h.state == uint8_t(HeroState::Alive)) {
                int bob = int(std::sin(time * 6) * 1.5f);
                g.sprite(g.fx, FX_STAR * 8, 0, 8, 8, x + 8, y - 12 + bob, false, 220, teamColor(h.team, 1));
            }
        }
    }

    // projeteis
    for (auto& p : s.projs) {
        int x = int(p.x - camX) - 8, y = int(p.y - camY) - 8;
        if (x < -16 || x > VIEW_W || y < -16 || y > VIEW_H) continue;
        int cell = p.type;
        if (p.type == PJ_FIREBALL && int(time * 12) % 2) cell = 10;
        if (p.type == PJ_ORB && int(time * 12) % 2) cell = 11;
        double ang = std::atan2(p.vy, p.vx) * 180.0 / 3.14159;
        g.sprite(g.proj, cell * 16, 0, 16, 16, x, y, false, 255, Color{}, ang);
    }
    drawSanctFront(g, s, time);
    parts.draw(g, camX, camY);
}

void WorldRenderer::drawOverlay(Gfx& g, const Snapshot& s, int localSlot) {
    for (auto& h : s.heroes) {
        if (!h.active || h.state != uint8_t(HeroState::Alive) || h.slot == localSlot) continue;
        int x = int((h.x - camX) * 2), y = int((h.y - camY) * 2) - 58;
        if (x < -40 || x > UI_W + 40 || y < -20 || y > UI_H) continue;
        g.text(x, y, h.name, 1, teamColor(h.team, 1), Align::Center);
        int bw = 26;
        g.fill(x - bw / 2, y + 10, bw, 3, rgba(20, 16, 30, 200));
        g.fill(x - bw / 2, y + 10, std::max(1, bw * h.hp / std::max<int>(1, h.maxHp)), 3, teamColor(h.team));
    }
    parts.drawText(g, camX, camY);
}

void WorldRenderer::onEvents(const std::vector<GameEvent>& evs, const Snapshot& s, Audio& au, int localSlot, bool shakeOn) {
    int localTeam = s.heroes[localSlot].active ? s.heroes[localSlot].team : 0;
    char buf[16];
    for (auto& e : evs) {
        float x = e.x, y = e.y;
        float vol = soundVol(x, y);
        bool near = vol > 0.05f;
        switch (e.type) {
            case EV_HIT:
                if (e.a == 2) { parts.burst(FX_DUST, x, y, 3, 30, 0.3f, 0); break; }  // projetil no chao
                if (e.a == 1) break;  // bloqueado (efeito em EV_BLOCK)
                parts.spawn(FX_STAR, x, y, 0, 0, 0.15f);
                parts.burst(e.b == 3 ? FX_CHIP : FX_SPARK, x, y, e.b == 3 ? 4 : 3, 70, 0.3f, 200);
                if (near && e.v > 0) {
                    std::snprintf(buf, sizeof buf, "%d", int(e.v));
                    parts.number(x, y - 6, buf, e.b == 3 ? rgba(220, 220, 220) : rgba(255, 240, 200));
                }
                au.play(e.v >= 30 ? "hit_heavy" : "hit", vol * 0.8f);
                break;
            case EV_CRIT:
                parts.burst(FX_STAR, x, y, 4, 90, 0.3f, 0, rgba(255, 230, 120));
                std::snprintf(buf, sizeof buf, "%d!", int(e.v));
                parts.number(x, y - 8, buf, rgba(255, 210, 60), 1);
                au.play("crit", vol);
                if (shakeOn && near) shake(1.5f);
                break;
            case EV_BLOCK:
                parts.burst(FX_SPARK, x, y, 5, 110, 0.25f, 150, rgba(200, 230, 255));
                au.play("block", vol);
                break;
            case EV_HERO_DIE:
                parts.burst(FX_SMOKE, x, y - 10, 8, 50, 0.7f, -30);
                parts.burst(FX_STAR, x, y - 10, 5, 80, 0.4f, 0);
                au.play("death", std::max(vol, e.a == localSlot ? 1.f : 0.f));
                if (e.a == localSlot && shakeOn) shake(4);
                break;
            case EV_UNIT_DIE:
                parts.burst(FX_DUST, x, y - 6, 5, 50, 0.5f, -20);
                au.play("unit_die", vol * 0.7f);
                break;
            case EV_STRUCT_DIE:
                parts.burst(FX_CHIP, x, y - 16, 14, 140, 0.9f, 300);
                parts.burst(FX_SMOKE, x, y - 16, 10, 60, 1.0f, -40);
                au.play("destroy", vol);
                if (shakeOn && near) shake(e.a == ST_CORE || e.a == ST_GATE ? 6 : 3);
                break;
            case EV_CAPTURE:
                parts.burst(FX_COIN, x, y - 20, 8, 90, 0.8f, 250);
                au.play("capture", e.b == localTeam ? 1.f : vol * 0.7f);
                break;
            case EV_NEUTRAL:
                au.play("neutral", vol);
                break;
            case EV_BUILD_START:
                if (e.c != BF_OK) {
                    if (e.v == localSlot) {
                        static const char* keys[] = {"", "build.no_spot", "build.occupied", "build.territory", "build.supplies", "build.castle_only", "build.dead"};
                        if (e.c < 7) messages.push_back(keys[e.c]);
                        au.play("error", 1.f);
                    }
                } else {
                    parts.burst(FX_DUST, x, y - 4, 6, 60, 0.5f, 0);
                    au.play("build_start", vol);
                }
                break;
            case EV_BUILD_DONE:
                parts.burst(FX_STAR, x, y - 20, 6, 70, 0.5f, 0, rgba(255, 240, 160));
                au.play("build_done", vol);
                break;
            case EV_FIRE: {
                if (!near) break;
                const char* snd = "arrow";
                if (e.a == PJ_FIREBALL) snd = "fireball";
                else if (e.a == PJ_ICE) snd = "ice";
                else if (e.a == PJ_BOLT || e.a == PJ_ORB) snd = "magic";
                else if (e.a == PJ_ROCK) snd = "swing";
                au.play(snd, vol * 0.6f);
                break;
            }
            case EV_EXPLODE:
                for (int k = 0; k < 10; k++) {
                    float a = k * 0.628f;
                    parts.spawn(FX_FIRE, x, y, std::cos(a) * e.a * 2.5f, std::sin(a) * e.a * 2.5f, 0.35f, 0);
                }
                parts.burst(FX_SMOKE, x, y, 6, 40, 0.8f, -30);
                au.play("explosion", vol);
                if (shakeOn && near) shake(e.c ? 4 : 2.5f);
                break;
            case EV_HEAL:
                parts.burst(FX_HEAL, x, y, 3, 25, 0.7f, -40);
                if (e.a != 2) au.play("heal", vol * 0.5f);
                break;
            case EV_LEVELUP:
                parts.burst(FX_STAR, x, y, 10, 70, 0.8f, -20, rgba(255, 230, 100));
                if (e.a == localSlot) { au.play("levelup", 1.f); levelUps.push_back(e.b); }
                break;
            case EV_RESPAWN:
                parts.burst(FX_STAR, x, y - 12, 8, 60, 0.6f, -40, teamColor(e.b, 1));
                if (e.a == localSlot) au.play("respawn", 1.f);
                break;
            case EV_SWING:
                if (near) au.play("swing", vol * (e.a == localSlot ? 0.9f : 0.5f));
                break;
            case EV_JUMP:
                if (e.a == 0 && near) parts.burst(FX_DUST, x, y, 2, 25, 0.3f, 0);
                break;
            case EV_RECRUIT:
                parts.burst(FX_DUST, x, y, 4, 40, 0.4f, 0);
                if (e.c == localSlot) au.play("coin", 1.f);
                break;
            case EV_FREEZE:
                parts.burst(FX_ICE, x, y, 6, 50, 0.6f, 0);
                au.play("ice", vol);
                break;
            case EV_PORTAL:
                for (int k = 0; k < 10; k++) {
                    float a = k * 0.628f;
                    parts.spawn(FX_STAR, x + std::cos(a) * 6, y - 20 + std::sin(a) * 12, std::cos(a) * 50, std::sin(a) * 50, 0.45f, 0, rgba(200, 150, 255));
                }
                if (e.a == 0) au.play("magic", vol * 0.8f);
                break;
            case EV_LAUNCH:
                for (size_t i = 0; i < map_->pads.size() && i < padFx_.size(); i++)
                    if (absf(map_->pads[i].at.x - x) < 4 && absf(map_->pads[i].at.y - y) < 4) padFx_[i] = 0.6f;
                parts.burst(FX_ICE, x, y - 6, 8, 90, 0.5f, 200, rgba(170, 230, 255));
                au.play("jump", vol);
                break;
            case EV_TRAP:
                parts.burst(FX_DUST, x, y, 10, 60, 0.6f, 120);
                parts.burst(FX_CHIP, x, y, 5, 80, 0.5f, 300);
                au.play(e.b ? "build_start" : "block", vol);
                if (e.b && near && shakeOn) shake(2);
                break;
            case EV_CAMP_ATTACK:
                parts.burst(FX_DUST, x, y - 4, 3, 40, 0.3f, 0);
                au.play("swing", vol * 0.6f);
                break;
            case EV_BOSS_CAST:
                // grito do Colosso antes dos golpes telegrafados (soco e so poeira)
                if (e.a == BC_PUNCH) parts.burst(FX_DUST, x, y, 3, 30, 0.3f, 0);
                else { parts.burst(FX_SMOKE, x, y - 30, 5, 30, 0.6f, -20); au.play("magic", vol); }
                break;
            case EV_CORE_ALARM:
                if (e.a == localTeam) { messages.push_back(e.b == ST_CORE ? "hud.core_attack" : "hud.gate_attack"); au.play("alarm", 1.f); }
                break;
            case EV_DODGE:
                parts.burst(FX_DUST, x, y, 4, 40, 0.3f, 0);
                au.play("dodge", vol * 0.7f);
                break;
            case EV_BARRIER:
                for (int k = 0; k < 12; k++) {
                    float a = k * 0.5236f;
                    parts.spawn(FX_ICE, x + std::cos(a) * 14, y + std::sin(a) * 14, std::cos(a) * 40, std::sin(a) * 40, 0.5f, 0, rgba(160, 230, 255));
                }
                au.play("magic", vol);
                break;
            default: break;
        }
    }
}
