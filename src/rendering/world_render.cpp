#include "world_render.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "../audio/audio.h"
#include "../core/loc.h"
#include "../core/log.h"
#include "../game/sim.h"

void WorldRenderer::reset(const Map* m) {
    map_ = m;
    prepareSanct();
    parts.clear();
    fx.reset();
    pfx.reset();
    for (auto& hf : hfx_) hf = HeroFx();
    std::memset(whiteHero_, 0, sizeof whiteHero_);
    std::memset(whiteUnit_, 0, sizeof whiteUnit_);
    std::memset(whiteStruct_, 0, sizeof whiteStruct_);
    std::memset(whiteCreature_, 0, sizeof whiteCreature_);
    if (darkTex_) SDL_DestroyTexture(darkTex_);
    darkTex_ = nullptr;
    darkFor_ = nullptr;
    ghost = BuildGhost();
    messages.clear();
    levelUps.clear();
    shake_ = 0;
    camSlowT_ = 0;
}

void WorldRenderer::shake(float amount, float dx, float dy) {
    shake_ = std::max(shake_, amount);
    float len = std::sqrt(dx * dx + dy * dy);
    if (len > 0.001f) { shakeDirX_ = dx / len; shakeDirY_ = dy / len; }
    else { shakeDirX_ = shakeDirY_ = 0.f; }
}

void WorldRenderer::clampCam() {
    if (!map_) return;
    camX = clampf(camX, 0, std::max(0.f, map_->pixelW() - VIEW_W));
    camY = clampf(camY, -26.f, std::max(0.f, map_->pixelH() - VIEW_H));   // folga em cima: o heroi nao some sob o HUD
}

void WorldRenderer::follow(float tx, float ty, int facing, float peek, float dt) {
    // desenvolvimento: PW_CAM="col,linha" fixa a camera (capturas de tela de partes do mapa)
    static const char* fixedCam = std::getenv("PW_CAM");
    if (fixedCam) {
        int cx = 0, cy = 0;
        if (std::sscanf(fixedCam, "%d,%d", &cx, &cy) == 2) { lookAt(float(cx * TILE), float(cy * TILE)); return; }
    }
    float wantX = tx - VIEW_W / 2 + facing * 28.f + peek * 90.f;
    float wantY = ty - float(VIEW_H) * 0.64f;   // mais ceu que chao: os pes ficam acima do HUD de baixo
    float cdt = dt * (camSlowT_ > 0 ? 0.38f : 1.f);
    float k = 1.f - std::exp(-cdt * 6.f);
    camX += (wantX - camX) * k;
    camY += (wantY - camY) * (1.f - std::exp(-cdt * 4.f));
    clampCam();
}

void WorldRenderer::update(float dt) {
    parts.update(dt);
    if (ninaT_ >= 0.f) ninaT_ += dt;
    fx.update(dt);
    pfx.update(dt);
    for (float& c : voiceCd_) if (c > 0) c -= dt;
    if (camSlowT_ > 0) camSlowT_ = std::max(0.f, camSlowT_ - dt);
    for (auto& f : padFx_) if (f > 0) f -= dt;
    if (shake_ > 0) {
        shake_ = std::max(0.f, shake_ - dt * 13.f);
        rng_ = rng_ * 1664525u + 1013904223u;
        float jx = (float((rng_ >> 8) & 255) / 255.f - 0.5f);
        rng_ = rng_ * 1664525u + 1013904223u;
        float jy = (float((rng_ >> 8) & 255) / 255.f - 0.5f);
        bool directional = shakeDirX_ != 0.f || shakeDirY_ != 0.f;
        if (directional) {
            float ax = shakeDirX_ * shake_ * (1.3f + 0.4f * std::fabs(jx));
            float ay = shakeDirY_ * shake_ * (1.3f + 0.4f * std::fabs(jy));
            shakeX_ = int(ax + jx * shake_ * 0.45f);
            shakeY_ = int(ay + jy * shake_ * 0.45f);
        } else {
            shakeX_ = int(jx * shake_ * 2.f);
            shakeY_ = int(jy * shake_ * 2.f);
        }
    } else shakeX_ = shakeY_ = 0;
}

float WorldRenderer::soundVol(float x, float y) const {
    float dx = x - (camX + VIEW_W / 2), dy = y - (camY + VIEW_H / 2);
    float d = std::sqrt(dx * dx + dy * dy);
    return clampf(1.f - (d - 120.f) / 360.f, 0, 1);
}

namespace {
Color floorDust(const Map& m, float x, float y) {
    if (m.tileset == "sanctuary") return rgba(150, 138, 182);
    uint8_t t = m.at(int(x / TILE), int((y + 3.f) / TILE));
    if (t == T_STONE || t == T_ROCK) return rgba(178, 176, 204);
    if (t == T_WOOD || t == T_BRIDGE) return rgba(205, 158, 108);
    if (t == T_PLATFORM) return rgba(216, 184, 130);
    if (t == T_TRAP) return rgba(190, 150, 110);
    return rgba(196, 154, 112);
}

Color lighter(Color c, int k) {
    return rgba(std::min(255, int(c.r) + k), std::min(255, int(c.g) + k), std::min(255, int(c.b) + k));
}

void teamOutline(Gfx& g, SDL_Texture* t, int sx, int sy, int sw, int sh, int dx, int dy, bool flip, Uint8 alpha,
                 Color tint, double angle, int dw, int dh) {
    if (!t || alpha == 0) return;
    static const int off[4][2] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}};
    for (auto& o : off)
        g.sprite(t, sx, sy, sw, sh, dx + o[0], dy + o[1], flip, alpha, tint, angle, dw, dh);
}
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

// poder usado no ar: coluna da folha heroes_air (ou -1 quando o quadro comum ja serve)
int heroAirFrame(const SnapHero& h, const Balance& b) {
    if (h.state != uint8_t(HeroState::Alive) || (h.flags & (SH_GROUND | SH_FROZEN | SH_STUN)) || (h.fxFlags & 4)) return -1;
    if (h.act < 0 || h.act >= AB_COUNT) return -1;
    const AbilityDef& a = b.classes[h.cls].ab[h.act];
    float t = h.actTime, s = a.startup, e = a.startup + a.active;
    switch (a.kind) {
        case AbKind::Melee: case AbKind::Slam: case AbKind::Dodge: case AbKind::Spin: case AbKind::Dash: case AbKind::Block: return -1;
        case AbKind::Projectile: {
            bool physical = a.proj == PJ_ARROW || a.proj == PJ_CHARGED || a.proj == PJ_ROCK || a.proj == PJ_BALLISTA;
            if (physical) return t < s ? HA_SHOOT_WIND : t < e + a.recovery * 0.5f ? HA_SHOOT : HA_CAST_FOLLOW;
            return t < s ? HA_CAST_WIND : t < e ? HA_CAST_RELEASE : HA_CAST_FOLLOW;
        }
        case AbKind::Ultimate:
            if (t < s) return HA_ULT_CHARGE;
            if (t >= e) return HA_CAST_FOLLOW;
            if (h.cls == CL_LEONHART || h.cls == CL_ELYEL || h.cls == CL_VITHUR) return -1;   // investida e rajada ja sao proprias do ar
            return h.cls == CL_YOHANN || h.cls == CL_DANYEL ? HA_CAST_RELEASE : h.cls == CL_BRUNOR ? HA_ULT_CHARGE : HA_ULT;
        default: return t < s ? HA_CAST_WIND : t < e ? HA_CAST_RELEASE : HA_CAST_FOLLOW;
    }
}

int heroFrame32(const SnapHero& h, const Balance& b, float time, float deadT, bool landing, bool v2) {
    if (h.state != uint8_t(HeroState::Alive)) return H2_DEAD + (deadT < 0.18f ? 0 : deadT < 0.4f ? 1 : 2);
    if (v2 && (h.flags & SH_STUN) && !(h.flags & SH_GROUND)) return H2_HURT_AIR;   // lancado pelo golpe
    if (h.flags & (SH_FROZEN | SH_STUN)) return H2_HURT + (int(time * 8) % 2);
    if (h.act >= 0 && h.act < AB_COUNT) {
        const AbilityDef& a = b.classes[h.cls].ab[h.act];
        float t = h.actTime, s = a.startup, e = a.startup + a.active, tot = std::max(e + a.recovery, 0.01f);
        // fases: preparacao, golpe, continuacao (1a metade da recuperacao), volta
        auto phase = [&](int base, bool hasFollow) {
            if (t < s) return base;
            if (t < e) return base + 1;
            if (hasFollow && t < e + a.recovery * 0.5f) return base + 2;
            return base + (hasFollow ? 3 : 2);
        };
        bool heavy = a.kind == AbKind::Slam || a.dmg >= 1.5f;
        switch (a.kind) {
            case AbKind::Dodge: return H2_ROLL + clampi(int(t / tot * 4.f), 0, 3);
            case AbKind::Spin: return (int(t * 16) % 2) ? H2_ATKA + 1 : H2_ATKB + 1;
            case AbKind::Dash: return t >= s && t < e ? H2_DASH : phase(H2_ATKA, true);
            case AbKind::Ultimate: {
                if (t < s) return (int(t * 10) % 2) ? H2_CAST + 1 : H2_CAST;   // cena: carregando
                float u = t - s;
                if (t >= e) return phase(H2_HEAVY, false);
                switch (h.cls) {
                    case CL_ELYEL: case CL_VITHUR: return (int(u / 0.2f) % 2) ? H2_ATKB + 1 : H2_ATKA + 1;
                    case CL_LEONHART: return H2_DASH;
                    case CL_BRUNOR: return H2_VICTORY;
                    case CL_YOHANN: case CL_DANYEL: return H2_CAST + 1;
                    default: return H2_HEAVY + 1;   // Pedragon e Carolyna caindo
                }
            }
            case AbKind::Melee: case AbKind::Slam: {
                int base = (heavy && h.act != AB_BASIC) ? H2_HEAVY : ((h.comboStep % 2) ? H2_ATKB : H2_ATKA);
                if (v2) {
                    // mais quadros: antecipacao exagerada -> preparacao -> borrao -> golpe -> continuacao -> volta
                    int antic = base == H2_HEAVY ? H2_HEAVY_ANTIC : base == H2_ATKB ? H2_ATKB_ANTIC : H2_ATKA_ANTIC;
                    // no ar (comecou no ar ou ainda nao pousou): golpe aereo inteiro, sempre de pernas encolhidas
                    bool air = !(h.flags & SH_GROUND) || (h.fxFlags & 16);
                    if (air) {
                        if (t < s) return H2_AIR_ANTIC;
                        if (t < e) return H2_AIR_SLASH;
                        return H2_AIR_FOLLOW;
                    }
                    if (t < s * 0.45f) return antic;
                    if (t < s) return base;
                    if (t < s + a.active * 0.4f) return antic + 1;   // borrao
                    if (t < e) return air ? H2_AIR_SLASH : base + 1;
                }
                if (base == H2_HEAVY) return phase(H2_HEAVY, false);
                return phase(base, true);
            }
            case AbKind::Projectile: {
                bool physical = a.proj == PJ_ARROW || a.proj == PJ_CHARGED || a.proj == PJ_ROCK || a.proj == PJ_BALLISTA;
                if (physical) return phase((h.comboStep % 2) ? H2_ATKB : H2_ATKA, true);
                return phase(H2_CAST, true);
            }
            default: return phase(H2_CAST, true);
        }
    }
    if (h.fxFlags & 4) return H2_WALL;
    if (h.flags & SH_BLOCK) return H2_BLOCK;
    if (h.fxFlags & 1) return H2_HURT;
    if (!(h.flags & SH_GROUND)) return h.vy < -60.f ? H2_JUMP : h.vy <= 70.f ? H2_APEX : H2_FALL;
    if (landing) return H2_LAND;
    if (std::fabs(h.vx) > 12) return H2_RUN + (int(std::fabs(h.x) / 6.f) % 6);
    return H2_IDLE + (int(time * 5.f) % 4);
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
    const char* prof = std::getenv("PW_PROFILE");
    const bool doProfile = prof && std::strcmp(prof, "1") == 0;
    const Uint64 profStart = doProfile ? SDL_GetPerformanceCounter() : 0;
    // desenvolvimento: PW_CAM="coluna,linha" centraliza a camera num ponto do mapa
    if (const char* pc = std::getenv("PW_CAM")) {
        float px = 0, py = 0;
        if (std::sscanf(pc, "%f,%f", &px, &py) == 2) { camX = px * TILE - VIEW_W * 0.5f; camY = py * TILE - VIEW_H * 0.5f; }
    }
    const Map& m = *map_;
    int th = themeIndex(m.theme);
    // fundo em camadas (parallax)
    static const float fac[4] = {0.f, 0.12f, 0.3f, 0.55f};
    float camMaxY = std::max(0.f, m.pixelH() - VIEW_H);
    for (int l = 0; l < 4; l++) {
        if (!parallax && l > 1) break;
        float f = fac[l];
        int ox = -int(std::fmod(camX * f, float(BG_W)));   // imagem repetida no tamanho original (tela larga nao estica)
        int oy = int((camMaxY - camY) * f * 0.6f);
        // fundo apagado e frio: personagens e efeitos saltam na leitura do combate
        Color bgTint = l == 0 ? rgba(172, 172, 198) : rgba(142, 144, 178);
        for (int k = 0; k * BG_W + ox < VIEW_W; k++) g.sprite(g.bg[th][l], 0, 0, BG_W, BG_H, ox + k * BG_W, oy + VIEW_H - BG_H, false, 255, bgTint);
    }
    fx.ensure(g);
    fx.ambient(g, th, time, camX, camY, 0);
    fx.fog(g, th, time, camX, camY);   // bruma so no fundo, atras do cenario (na frente lavava as cores)
    g.fill(0, 0, VIEW_W, VIEW_H, rgba(12, 10, 34, 42));   // tinta fria entre o parallax e o terreno jogavel
    if (g.landmarks) {
        static const struct { const char* id; float tx, ty; } LM[] = {{"vale", 57, 14}, {"floresta", 84, 13}, {"santuario", 99, 30}, {"ruinas", 107, 25}, {"arena", -1, 10}};
        for (int i = 0; i < 5; i++) {
            if (m.id != LM[i].id) continue;
            float lx = LM[i].tx < 0 ? float(m.pixelW()) * 0.5f : LM[i].tx * TILE;
            float ly = m.groundBelow(lx, LM[i].ty * TILE);
            int x = int(lx - camX) - 96, y = int(ly - camY) - 175;
            if (x > -192 && x < VIEW_W && y > -176 && y < VIEW_H) g.sprite(g.landmarks, i * 192, 0, 192, 176, x, y, false, 255, rgba(176, 172, 204));
        }
    }
    m.setTraps(s.trapOpen);
    int myTeam = -1;
    for (auto& h : s.heroes) if (h.active && h.slot == localSlot) myTeam = h.team;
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
    fx.ambient(g, th, time, camX, camY, 1);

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
        fx.capture(g, fl, time, camX, camY);
    }

    // pontos de construcao livres (placa com a cor de quem controla o territorio)
    for (size_t i = 0; i < m.spots.size(); i++) {
        const BuildSpot& sp = m.spots[i];
        bool used = false;
        for (auto& st : s.structs) if (st.spot == int(i)) { used = true; break; }
        if (used) continue;
        int x = int(sp.pos.x - camX) - 24, y = int(sp.pos.y - camY) - 48;
        if (x < -48 || x > VIEW_W || y < -48 || y > VIEW_H) continue;
        float near = 1e9f;
        for (auto& h : s.heroes) if (h.active && h.slot == localSlot && h.state == uint8_t(HeroState::Alive)) near = absf(h.x - sp.pos.x) + absf(h.y - sp.pos.y);
        if (near > 72.f) continue;   // placa de construir so aparece quando o heroi chega perto
        int owner = sp.flag >= 0 ? s.flags[sp.flag].owner : sp.team;
        Color c = owner >= 0 && owner < 4 ? teamColor(owner, 1) : rgba(200, 200, 200);
        g.sprite(g.decor, DC_SIGN * 48, 0, 48, 48, x, y, false, Uint8(200.f * clampf((72.f - near) / 24.f, 0.f, 1.f)), c);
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
    for (size_t si = 0; si < s.structs.size() && si < MAX_STRUCTS; si++) {
        const SnapStruct& st = s.structs[si];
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
        if ((st.flags & 1) || whiteStruct_[si]) g.flash(g.structs, st.type * 48, (team * 3 + state) * 64, 48, 64, x, y, false, 255);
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
    for (size_t ui = 0; ui < s.units.size() && ui < MAX_UNITS; ui++) {
        const SnapUnit& u = s.units[ui];
        int x = int(u.x - camX) - 16, y = int(u.y - camY) - 24;
        if (x < -32 || x > VIEW_W || y < -24 || y > VIEW_H) continue;
        int f;
        if (u.flags & 3) f = UF_HURT;
        else if (u.anim == 2) f = (u.flags & 8) ? UF_ATK0 + (int(time * 10) % 2) : UF_ATK2;
        else if (u.anim == 1) f = UF_WALK0 + (int(std::fabs(u.x) / 5.f) % 4);
        else f = (int(time * 2 + u.id) % 2) ? UF_IDLE1 : UF_IDLE0;
        // tropas um pouco mais escuras e frias que os herois: ficam no segundo plano da leitura
        Color tint = (u.flags & 1) ? rgba(140, 210, 255) : rgba(200, 200, 215);
        if (u.flags & 32) x += (int(time * 60) & 1) ? 1 : -1;   // tremida na parada de impacto
        Uint8 outlineA = (myTeam >= 0 && u.team != myTeam) ? 218 : 176;
        teamOutline(g, g.units, f * 32, (u.team * 6 + u.type) * 24, 32, 24, x, y, u.facing < 0, outlineA, teamColor(u.team, 1), 0, 32, 24);
        g.sprite(g.units, f * 32, (u.team * 6 + u.type) * 24, 32, 24, x, y, u.facing < 0, 235, tint);
        if ((u.flags & 1) || whiteUnit_[ui]) g.flash(g.units, f * 32, (u.team * 6 + u.type) * 24, 32, 24, x, y, u.facing < 0, 255);
        if (u.flags & 16) g.flash(g.units, f * 32, (u.team * 6 + u.type) * 24, 32, 24, x, y, u.facing < 0, 200);
        if (u.flags & 4 && int(time * 6) % 2) g.flash(g.units, f * 32, (u.team * 6 + u.type) * 24, 32, 24, x, y, u.facing < 0, 70);
        if (u.hpPct < 250) {
            g.fill(x + 10, y - 2, 12, 2, rgba(20, 16, 30, 200));
            g.fill(x + 10, y - 2, std::max(1, 12 * u.hpPct / 255), 2, teamColor(u.team, 1));
        }
    }

    pfx.drawUnder(g, camX, camY);   // ultimate: tela escura por tras dos herois
    // herois (o local por ultimo, por cima)
    for (auto& hf : hfx_) hf.lastDrawn = false;
    for (int pass = 0; pass < 2; pass++) {
        for (auto& h : s.heroes) {
            if (!h.active || h.state == uint8_t(HeroState::Eliminated)) continue;
            if ((h.slot == localSlot) != (pass == 1)) continue;
            // folha nova (32x32, 41 quadros) se existir; senao a antiga (24x24)
            const int skin = (h.cosmetic >> 2) & 7;
            SDL_Texture* v3 = h.cls < CL_COUNT ? g.heroSkin(h.cls, skin) : nullptr;
            const bool big = v3 != nullptr || g.heroes32 != nullptr;
            SDL_Texture* htex = v3 ? v3 : big ? g.heroes32 : g.heroes;
            const int cs = v3 ? g.heroesV3Cell[h.cls] : big ? 32 : 24;
            int x = int(h.x - camX) - cs / 2, y = int(h.y - camY) - cs;
            int sy = v3 ? h.team * cs : (h.team * CL_COUNT + h.cls) * cs;
            HeroFx& hf = hfx_[h.slot % MAX_HEROES];
            hf.lastDrawn = false;
            float fdt = clampf(time - hf.lastT, 0.f, 0.1f);
            if (!hf.init) { hf.lastT = time; hf.lastX = h.x; hf.lastVx = h.vx; hf.lastFacing = h.facing; hf.init = true; }
            hf.lastT = time;
            bool ground = (h.flags & SH_GROUND) != 0;
            bool alive = h.state == uint8_t(HeroState::Alive);
            Color accent = heroColor(h.cls, 1);
            Color dc = floorDust(m, h.x, h.y);
            float acc = fdt > 0.0001f ? (h.vx - hf.lastVx) / fdt : 0.f;
            if (alive && ground && std::fabs(h.vx) > 35.f) {
                hf.runDist += std::fabs(h.x - hf.lastX);
                while (hf.runDist >= 14.f) {
                    hf.runDist -= 14.f;
                    parts.spawn(FX_DUST, h.x - h.facing * 3.f, h.y - 1.f,
                                -h.facing * (16.f + std::fabs(h.vx) * 0.12f), -8.f - float((int(time * 60) + h.slot * 7) % 14), 0.32f, -25.f, dc);
                }
            } else if (hf.runDist > 7.f) hf.runDist = 7.f;
            if (alive && hf.wasGround && !ground && h.vy < -20.f) {
                hf.takeoffT = 0.1f;
                // correndo: cambalhota para frente ate o topo do pulo
                if (std::fabs(h.vx) > 55.f && h.act < 0) { hf.flipT = 0.f; hf.flipDir = h.vx > 0 ? 1.f : -1.f; }
                parts.burst(FX_DUST, h.x, h.y - 1.f, 6, 46.f, 0.38f, -30.f, dc);
                fx.ring(h.x, h.y, 3.f, 12.f, 0.24f, dc, 105, true);
            }
            if (alive && !hf.wasGround && ground && hf.lastVy > 140.f) {
                hf.land = 0.14f;
                float force = clampf(hf.lastVy / 520.f, 0.f, 1.f);
                parts.burst(FX_DUST, h.x, h.y - 1.f, 3 + int(5.f * force), 40.f + 60.f * force, 0.42f, -20.f, dc);
                fx.ring(h.x, h.y, 4.f, 13.f + 17.f * force, 0.32f, dc, Uint8(120 + 90 * force), true);
            }
            if (alive && ground && h.vx * hf.lastVx < 0.f && std::fabs(h.vx) > 85.f) {
                hf.turnT = 0.18f;
                parts.burst(FX_DUST, h.x + hf.lastFacing * 4.f, h.y - 1.f, 5, 55.f, 0.34f, -12.f, dc);
                parts.sparks(h.x - h.facing * 2.f, h.y - 5.f, 2, 80.f, hf.lastFacing, 1.f, 0.2f, rgba(255, 220, 150));
            }
            hf.wasGround = ground;
            hf.lastVy = h.vy;
            hf.lastX = h.x;
            hf.lastVx = h.vx;
            hf.lastFacing = h.facing;
            hf.wallT -= fdt;
            hf.lineT -= fdt;
            hf.buffT -= fdt;
            hf.ghostT -= fdt;
            if (hf.dashBurst > 0) hf.dashBurst -= fdt;
            if (hf.land > 0) hf.land -= fdt;
            if (hf.takeoffT > 0) hf.takeoffT -= fdt;
            if (hf.turnT > 0) hf.turnT -= fdt;
            if (hf.flipT < 9.f) {
                hf.flipT += fdt;
                if (ground || h.act >= 0 || !alive || (h.flags & (SH_STUN | SH_FROZEN))) hf.flipT = 9.f;   // pousou ou atacou: acaba o giro
            }
            if (hf.hurtT < 9.f) hf.hurtT += fdt;
            if (alive) hf.deadT = 0;
            else {
                if (hf.deadT == 0.f) hf.dieDir = hf.hurtDir != 0.f ? hf.hurtDir : -float(h.facing);   // lado para onde o corpo voa
                hf.deadT += fdt;
            }
            float leanTarget = alive ? clampf(acc / 1300.f, -1.f, 1.f) * 5.f : 0.f;
            if (!ground) leanTarget *= 0.35f;
            hf.lean += (leanTarget - hf.lean) * (1.f - std::exp(-fdt * 11.f));
            float sqTarget = 0.f;
            if (alive && hf.takeoffT > 0.055f) sqTarget = 1.f;
            else if (alive && !ground && h.vy < -70.f) sqTarget = -0.65f;
            else if (alive && !ground && h.vy > 210.f) sqTarget = -0.45f;
            else if (hf.land > 0) sqTarget = clampf(hf.land / 0.14f, 0.f, 1.f);
            else if (hf.turnT > 0) sqTarget = 0.6f * (hf.turnT / 0.18f);
            hf.squash += (sqTarget - hf.squash) * (1.f - std::exp(-fdt * 24.f));
            // moedas so em ganhos que importam (abates, monstros, recompensas); a renda passiva de 1 em 1 nao aparece
            if (alive && hf.lastGold >= 0 && int(h.gold) >= hf.lastGold + 10) {
                int gain = int(h.gold) - hf.lastGold;
                parts.burst(FX_COIN, h.x, h.y - 10.f, 3, 42.f, 0.5f, 120.f, rgba(255, 215, 105));
                if (h.slot == localSlot) {
                    char gb[12];
                    std::snprintf(gb, sizeof gb, "+%d", gain);
                    parts.number(h.x, h.y - 15.f, gb, rgba(255, 228, 140), 0);
                }
            }
            if (alive) hf.lastGold = int(h.gold);
            // quadros extras (transicoes: 48 colunas; animacao v2: 57 colunas) - conta a folha de cada heroi
            int sheetCols = 0;
            if (big) { int tw = 0, th = 0; SDL_QueryTexture(htex, nullptr, nullptr, &tw, &th); sheetCols = tw / cs; }
            const bool v2 = big && sheetCols >= H2_COUNT_V2;
            if (alive) hf.dieOx = 0.f;
            int f = big ? heroFrame32(h, bal, time, hf.deadT, hf.land > 0.06f, v2) : heroFrameFor(h, bal, time);
            if (alive) hf.aliveT += fdt; else hf.aliveT = 0;
            hf.skidDir = 0;
            if (big && sheetCols >= H2_COUNT_EXT && h.act < 0) {
                bool won = s.state == uint8_t(MatchState::Ended) && s.winner == h.team;
                bool idleish = f < H2_RUN + 6 || f == H2_LAND;   // idle, corrida ou pouso: pode trocar pela transicao
                if (won && alive) f = H2_VICTORY;
                else if (alive && hf.aliveT < 0.5f) f = hf.aliveT < 0.25f ? H2_RESPAWN0 : H2_RESPAWN1;
                else if (alive && !ground && hf.takeoffT > 0.06f && h.vy < 0) f = H2_PREJUMP;
                else if (alive && ground && idleish && std::fabs(h.vx) > 30.f && (h.vx > 0) != (h.facing > 0)) {
                    f = H2_SKID; hf.skidDir = h.vx > 0 ? 1.f : -1.f;   // vira para onde ainda desliza
                } else if (alive && ground && idleish && hf.turnT > 0.1f && std::fabs(h.vx) < 30.f) f = H2_TURN;
                else if (alive && ground && f >= H2_RUN && f < H2_RUN + 6 && std::fabs(h.vx) < 55.f) f = H2_RUNSTART;
            }
            // cambalhota do pulo e reacao ao golpe (so no desenho; a simulacao nao muda)
            float spin = 0.f, hurtK = 0.f;
            int hurtOff = 0;
            if (big && alive && hf.flipT < 0.42f) {
                float u = hf.flipT / 0.42f, e = u * u * (3.f - 2.f * u);
                spin = hf.flipDir * 360.f * e;
                f = H2_APEX;   // pernas encolhidas durante o giro
            }
            if (alive && (h.fxFlags & 1) && hf.hurtT > 0.18f) {
                hf.hurtT = 0.f;
                hf.hurtDir = std::fabs(h.vx) > 5.f ? (h.vx > 0 ? 1.f : -1.f) : -float(h.facing);
                hf.flipT = 9.f;
            }
            // morte: o corpo e arremessado para tras girando e cai deitado mais adiante
            int dieOy = 0;
            if (v2 && !alive && h.state == uint8_t(HeroState::Dead)) {
                const float flight = 0.55f;
                float t = std::min(hf.deadT, flight);
                float u = t / flight, e = u * u * (3.f - 2.f * u);
                hf.dieOx = hf.dieDir * 62.f * (1.f - (1.f - u) * (1.f - u));
                dieOy = int(std::min(0.f, -190.f * t + 0.5f * 690.f * t * t));
                if (hf.deadT < flight) {
                    f = H2_DEAD_FLY;
                    spin = hf.dieDir * 360.f * e;
                    if (hf.deadT + fdt >= flight)
                        parts.burst(FX_DUST, h.x + hf.dieOx, h.y - 1.f, 8, 60.f, 0.45f, -20.f, dc);
                }
            }
            if (alive && hf.hurtT < 0.32f) {
                hurtK = 1.f - hf.hurtT / 0.32f;
                spin += hf.hurtDir * 16.f * hurtK;                 // tronco jogado para tras
                hurtOff = int(hf.hurtDir * 3.f * hurtK);
                if (big && h.act < 0) f = H2_HURT + (hf.hurtT < 0.12f ? 0 : 1);
            }
            const bool rolling = big ? (f >= H2_ROLL && f < H2_ROLL + 4) : f == HF_ROLL;
            const bool dash = alive && (rolling || (big && f == H2_DASH) || hf.dashBurst > 0);
            bool fast = alive && (dash || std::fabs(h.vx) > 150.f || (hf.flipT < 0.42f && std::fabs(spin) > 1.f));
            if (dash && hf.lineT <= 0) {
                fx.line(h.x - h.vx * 0.05f, h.y - 12.f, h.vx, h.vy, 24.f, 0.16f, accent, 160);
                hf.lineT = 0.035f;
            } else if (alive && !ground && h.vy > 230.f && hf.lineT <= 0) {
                fx.line(h.x + float((int(time * 37) + h.slot * 13) % 24 - 12), h.y - 22.f, 0, h.vy, 17.f, 0.14f, rgba(190, 220, 255), 110);
                hf.lineT = 0.055f;
            }
            float kx = 1.f + 0.2f * hf.squash, ky = 1.f - 0.16f * hf.squash;
            if (fast && hf.ghostT <= 0) {
                Ghost& gh = hf.ghosts[hf.gi]; hf.gi = (hf.gi + 1) % 6;
                gh.x = h.x; gh.y = h.y; gh.age = 0; gh.frame = f; gh.flip = h.facing < 0; gh.angle = hf.lean + spin;
                hf.ghostT = hf.dashBurst > 0 ? 0.012f : dash ? 0.028f : 0.035f;
            }
            for (auto& gh : hf.ghosts) {
                gh.age += fdt;
                float life = dash ? 0.3f : 0.22f;
                if (gh.age > life) continue;
                Uint8 ga = Uint8((dash ? 195 : 150) * (1.f - gh.age / life));
                int gx = int(gh.x - camX) - cs / 2, gy = int(gh.y - camY) - cs;
                g.sprite(htex, gh.frame * cs, sy, cs, cs, gx, gy, gh.flip, ga, accent, gh.angle);
                if (dash && gh.age < 0.12f)
                    g.flash(htex, gh.frame * cs, sy, cs, cs, gx, gy, gh.flip, Uint8(70 * (1.f - gh.age / 0.12f)));
            }
            // dano no heroi local: tremida da camera
            if (h.slot == localSlot) {
                if (hf.lastHp >= 0 && h.hp + 3 < hf.lastHp && h.state == uint8_t(HeroState::Alive)) shake(std::min(5.f, 1.5f + float(hf.lastHp - h.hp) * 0.08f));
                hf.lastHp = h.hp;
            }
            if (x < -cs || x > VIEW_W || y < -cs || y > VIEW_H) continue;
            if (h.status & SS_HIDDEN) continue;   // saltou para fora da tela (ultimate)
            // invisivel: aliados veem translucido, inimigos nao veem
            bool stealth = (h.status & SS_STEALTH) != 0;
            bool ally = h.slot == localSlot || (myTeam >= 0 && h.team == myTeam);
            if (stealth && !ally) continue;
            Uint8 a = 255;
            if ((h.flags & SH_INVULN) && !rolling && int(time * 16) % 2) a = 110;
            Color tint = (h.flags & SH_FROZEN) ? rgba(140, 210, 255) : Color{};
            if (!(h.flags & SH_FROZEN)) {
                if (h.status & SS_POISON) tint = rgba(170, 255, 170);
                else if (h.chill > 0) tint = rgba(185, 225, 255);
                else if (h.status & SS_BERSERK) tint = rgba(255, 190, 170);
            }
            if (stealth) a = 90;
            pfx.drawHeroAura(g, h, camX, camY, time);
            int jx = (h.fxFlags & 2) ? ((int(time * 60) & 1) ? 1 : -1) : 0;
            // brilho da cor da equipe sob o heroi: fica facil achar quem e quem no meio da briga
            if (g.light && h.state == uint8_t(HeroState::Alive)) {
                Color tc = teamColor(h.team, 1);
                g.sprite(g.light, 0, 0, 64, 64, int(h.x - camX) - 16, int(h.y - camY) - 12, false, h.slot == localSlot ? 120 : 80, tc, 0, 32, 16);
            }
            // bencaos ativas viram pets: bichinhos redondos que flutuam atras do heroi, com olhos na cor do monstro
            if (alive) {
                const SnapTeam& tm = s.teams[h.team < MAX_TEAMS ? h.team : 0];
                const bool on[4] = {h.buffEmber > 0, h.buffSap > 0, tm.abyssBuff > 0, tm.bossBuff > 0};
                static const Color eye[4] = {rgba(255, 150, 60), rgba(150, 255, 110), rgba(90, 240, 255), rgba(255, 215, 110)};
                int k = 0;
                for (int b = 0; b < 4; b++) {
                    if (!on[b]) { hf.petOn[b] = false; continue; }
                    float tx = h.x - float(h.facing) * (13.f + float(k) * 11.f);
                    float ty = h.y - 28.f - float(k % 2) * 6.f + std::sin(time * 3.f + float(b) * 1.7f) * 2.5f;
                    if (!hf.petOn[b]) { hf.petX[b] = h.x; hf.petY[b] = h.y - 20.f; hf.petOn[b] = true; }
                    float kk = 1.f - std::exp(-fdt * (7.f - float(k)));
                    hf.petX[b] += (tx - hf.petX[b]) * kk;
                    hf.petY[b] += (ty - hf.petY[b]) * kk;
                    int px = int(hf.petX[b] - camX), py = int(hf.petY[b] - camY);
                    if (g.light) g.sprite(g.light, 0, 0, 64, 64, px - 9, py - 9, false, 60, eye[b], 0, 18, 18);
                    if (fx.assets.pets) g.sprite(fx.assets.pets, (int(time * 5.f + b) % 4) * 16, b * 16, 16, 16, px - 8, py - 8, h.facing < 0);
                    else g.fill(px - 3, py - 3, 6, 6, eye[b]);
                    k++;
                }
            }
            if (h.fxFlags & 4) {
                // agarrado na parede: quadro de queda, poeira e faiscas raspando na parede
                if (h.act < 0 && !big) f = HF_FALL;
                float wx = h.x + ((h.fxFlags & 8) ? 5.f : -5.f);
                if (hf.wallT <= 0) {
                    parts.spawn(FX_DUST, wx, h.y - 4, 0, -14.f, 0.3f, -20.f, dc);
                    parts.sparks(wx, h.y - 6.f, 1, 110.f, (h.fxFlags & 8) ? 1.f : -1.f, 0.8f, 0.2f, rgba(255, 215, 150));
                    hf.wallT = 0.055f;
                }
            }
            float gk = (h.status & SS_BERSERK) ? 1.3f : 1.f;   // furia: fica maior
            int dw = int(cs * kx * gk * (1.f + 0.12f * hurtK) + 0.5f), dh = int(cs * ky * gk * (1.f - 0.1f * hurtK) + 0.5f);
            int hx = int(h.x - camX + hf.dieOx) - dw / 2 + jx + hurtOff, hy = int(h.y - camY) - dh + dieOy;
            if (std::fabs(spin) > 0.5f && hf.flipT < 0.42f) hy -= 4;   // gira em torno do meio do corpo
            // quadro de parede: o desenho tem a parede a direita; espelha quando a parede esta a esquerda
            bool flip = (big && f == H2_WALL) ? !(h.fxFlags & 8) : (big && f == H2_SKID) ? hf.skidDir < 0 : h.facing < 0;
            // poder no ar: troca so o desenho (rastro e efeitos continuam com o quadro comum)
            SDL_Texture* dtex = htex;
            int df = f;
            if (v2 && alive && v3 && g.heroesAir[h.cls] && cs == 32 && std::fabs(spin) < 0.5f) {
                int af = heroAirFrame(h, bal);
                if (af >= 0) { dtex = g.heroSkin(h.cls, skin, true); df = af; }
            }
            Color outline = teamColor(h.team, 1);
            if (h.slot == localSlot) outline = lighter(outline, 45);
            Uint8 outlineA = h.slot == localSlot ? 238 : (myTeam >= 0 && h.team != myTeam ? 220 : 176);
            if (!stealth) teamOutline(g, dtex, df * cs, sy, cs, cs, hx, hy, flip, outlineA, outline, hf.lean + spin, dw, dh);
            g.sprite(dtex, df * cs, sy, cs, cs, hx, hy, flip, a, tint, hf.lean + spin, dw, dh);
            if ((h.fxFlags & 1) || whiteHero_[h.slot]) g.flash(dtex, df * cs, sy, cs, cs, hx, hy, flip, 255, hf.lean + spin, dw, dh);
            pfx.drawHeroStatus(g, h, camX, camY, time, dh, h.slot == localSlot);
            hf.lastFrame = f; hf.lastW = dw; hf.lastH = dh;
            hf.lastDX = float(hx); hf.lastDY = float(hy); hf.lastFlip = flip; hf.lastDrawn = true;
            if (big) { x += (cs - 24) / 2; y += cs - 24; }   // enfeites abaixo foram posicionados para a celula 24x24
            if (h.flags & SH_BARRIER) {
                g.sprite(g.fx, FX_ICE * 8, 0, 8, 8, x + 8 + int(std::cos(time * 6) * 9), y + 8 + int(std::sin(time * 6) * 9), false, 200, accent);
                g.sprite(g.fx, FX_ICE * 8, 0, 8, 8, x + 8 - int(std::cos(time * 6) * 9), y + 8 - int(std::sin(time * 6) * 9), false, 200, accent);
            }
            if (h.state == uint8_t(HeroState::Alive) && !rolling) {
                g.fill(x + 8, y + 21, 8, 1, accent);
                if (h.cosmetic & 3) {
                    static const int cic[4] = {0, IC_CROWN, IC_CAPE, IC_PLUME};
                    int icx = h.facing < 0 ? x + 9 : x + 7;
                    g.sprite(g.icons, (cic[h.cosmetic & 3] % 16) * 16, (cic[h.cosmetic & 3] / 16) * 16, 16, 16, icx, y - 4 - (v3 ? cs - 24 : 0), h.facing < 0, 255, accent, 0, 8, 8);
                }
            }
            if (h.slot == localSlot && h.state == uint8_t(HeroState::Alive)) {
                int bob = int(std::sin(time * 6) * 1.5f);
                g.sprite(g.fx, FX_STAR * 8, 0, 8, 8, x + 8, y - 12 + bob - (v3 ? cs - 24 : 0), false, 220, teamColor(h.team, 1));   // v3: heroi mais alto
            }
        }
    }

    // projeteis
    for (auto& p : s.projs) {
        if (p.type >= PJ_WAVE) continue;   // poderes v2: desenhados em pfx.drawProjectiles
        int x = int(p.x - camX) - 8, y = int(p.y - camY) - 8;
        if (x < -16 || x > VIEW_W || y < -16 || y > VIEW_H) continue;
        double ang = std::atan2(p.vy, p.vx) * 180.0 / 3.14159;
        bool hostile = myTeam >= 0 && p.team != myTeam;
        if (hostile && g.light) {
            // cor de perigo: todo projetil inimigo tem halo vermelho pulsante
            int hr = 11 + int(std::sin(time * 18 + p.id) * 2);
            g.sprite(g.light, 0, 0, 64, 64, int(p.x - camX) - hr, int(p.y - camY) - hr, false, 170, rgba(255, 50, 60), 0, hr * 2, hr * 2);
        } else if (g.light) {
            Color pc = p.team < MAX_TEAMS ? lighter(teamColor(p.team, 1), 30) : rgba(200, 235, 255);
            int pr = 8 + int(std::sin(time * 14 + p.id) * 1.5f);
            g.sprite(g.light, 0, 0, 64, 64, int(p.x - camX) - pr, int(p.y - camY) - pr, false, 125, pc, 0, pr * 2, pr * 2);
        }
        if (g.vfx && p.type < 10) {
            // projetil animado + brilho + rastro
            int fr = int(time * 14 + p.id) % 4;
            g.sprite(g.vfx, fr * 24, 272 + p.type * 24, 24, 24, int(p.x - camX) - 12, int(p.y - camY) - 12, false, 255, Color{}, ang);
            Color gc; int gr = 0; int tfx = -1; Color tc;
            switch (p.type) {
                case PJ_FIREBALL: gc = rgba(255, 130, 40); gr = 16; tfx = FX_FIRE; tc = rgba(255, 200, 120); break;
                case PJ_ICE: gc = rgba(110, 200, 255); gr = 13; tfx = FX_ICE; tc = rgba(200, 240, 255); break;
                case PJ_ORB: gc = rgba(220, 100, 255); gr = 15; tfx = FX_STAR; tc = rgba(230, 160, 255); break;
                case PJ_BOLT: gc = rgba(170, 110, 255); gr = 13; tfx = FX_SPARK; tc = rgba(210, 180, 255); break;
                case PJ_CHARGED: gc = rgba(120, 220, 255); gr = 14; tfx = FX_STAR; tc = rgba(190, 240, 255); break;
                default: break;
            }
            if (gr && g.light) g.sprite(g.light, 0, 0, 64, 64, int(p.x - camX) - gr, int(p.y - camY) - gr, false, 150, gc, 0, gr * 2, gr * 2);
            if (hostile) tc = rgba(255, 120, 110);
            if (tfx >= 0 || hostile) {
                // rastro: copias esmaecidas do proprio projetil + uma faisca de vez em quando
                for (int k = 3; k >= 1; k--) {
                    float bx = p.x - p.vx * 0.014f * k, by = p.y - p.vy * 0.014f * k;
                    g.sprite(g.vfxAdd ? g.vfxAdd : g.vfx, fr * 24, 272 + p.type * 24, 24, 24, int(bx - camX) - 12 + k * 3 / 2,
                             int(by - camY) - 12 + k * 3 / 2, false, Uint8(90 - k * 25), tc, ang, 24 - k * 3, 24 - k * 3);
                }
                if ((int(time * 60) + p.id) % 5 == 0)
                    parts.spawn(FX_SPARK, p.x - p.vx * 0.02f, p.y - p.vy * 0.02f, -p.vx * 0.05f, -10.f, 0.25f, 0, tc);
            }
            continue;
        }
        int cell = p.type;
        if (p.type == PJ_FIREBALL && int(time * 12) % 2) cell = 10;
        if (p.type == PJ_ORB && int(time * 12) % 2) cell = 11;
        g.sprite(g.proj, cell * 16, 0, 16, 16, x, y, false, 255, Color{}, ang);
    }
    drawSanctFront(g, s, time);
    fx.ambient(g, th, time, camX, camY, 2);
    fx.draw(g, camX, camY);
    parts.drawAnims(g, camX, camY);
    parts.draw(g, camX, camY);
    pfx.drawOver(g, s, camX, camY, time);
    // (removido: o passe que redesenhava inimigos tingidos POR CIMA cobria o sprite com a cor da equipe e
    //  apagava o heroi; o contorno de equipe ja e desenhado por tras do sprite no laco dos herois e tropas)
    fx.grade(g);
    for (auto& v : whiteHero_) if (v) --v;
    for (auto& v : whiteUnit_) if (v) --v;
    for (auto& v : whiteStruct_) if (v) --v;
    for (auto& v : whiteCreature_) if (v) --v;
    if (doProfile) {
        static Uint64 profTicks = 0;
        static int profFrames = 0;
        profTicks += SDL_GetPerformanceCounter() - profStart;
        if (++profFrames == 300) {
            double ms = double(profTicks) * 1000.0 / double(SDL_GetPerformanceFrequency()) / double(profFrames);
            logInfo("PW_PROFILE WorldRenderer::draw: %.3f ms/frame (300 frames)", ms);
            profTicks = 0;
            profFrames = 0;
        }
    }
}

// Nina, a curandeira: aparece no centro da tela de todos enquanto cura
void WorldRenderer::drawNina(Gfx& g) {
    if (ninaT_ < 0.f) return;
    const float dur = 3.6f;
    float t = ninaT_;
    if (t > dur) { ninaT_ = -1.f; return; }
    float in = std::min(1.f, t / 0.35f), out = std::min(1.f, (dur - t) / 0.4f);
    float pop = in < 1.f ? 0.6f + 0.55f * std::sin(in * 1.57f) : 1.f;   // entra com leve quique
    Uint8 a = Uint8(255 * std::max(0.f, std::min(in, out)));
    int cx = UI_W / 2, cy = UI_H / 2 - 30;
    // halo verde de cura e aneis subindo
    g.glow(cx, cy + 10, int(110 * pop), rgba(120, 255, 160), Uint8(a * 0.55f));
    g.glow(cx, cy + 10, int(60 * pop), rgba(255, 255, 220), Uint8(a * 0.5f));
    int frame = t < 0.6f ? int(t * 6) % 2 : t < 2.7f ? 4 + int(t * 5) % 2 : (t < 3.1f ? 6 : 7);
    int sz = int(48 * 3 * pop);
    if (fx.assets.nina) g.sprite(fx.assets.nina, frame * 48, 0, 48, 48, cx - sz / 2, cy - sz / 2, false, a, Color{}, 0, sz, sz);
    else g.fill(cx - 30, cy - 30, 60, 60, rgba(150, 150, 160, a));
    for (int k = 0; k < 10; k++) {   // coracoes/cruzes de cura flutuando em volta
        float ph = std::fmod(t * 0.7f + k * 0.1f, 1.f);
        float ang = k * 0.628f + t * 0.8f;
        int x = cx + int(std::cos(ang) * (70 + 10 * std::sin(t * 3 + k)));
        int y = cy + 40 - int(ph * 120);
        Uint8 pa = Uint8(a * (1.f - ph));
        g.fill(x - 1, y - 3, 3, 7, rgba(140, 255, 170, pa));
        g.fill(x - 3, y - 1, 7, 3, rgba(140, 255, 170, pa));
    }
    g.textOutline(cx, cy + sz / 2 + 4, T("nina.title"), 2, rgba(170, 255, 190, a), Align::Center, rgba(8, 6, 16, a));
    g.textOutline(cx, cy + sz / 2 + 30, T("nina.heal"), 1, rgba(240, 255, 245, a), Align::Center, rgba(8, 6, 16, a));
}

void WorldRenderer::drawOverlay(Gfx& g, const Snapshot& s, int localSlot) {
    const SnapHero* local = localSlot >= 0 && localSlot < MAX_HEROES && s.heroes[localSlot].active ? &s.heroes[localSlot] : nullptr;
    int nearest = -1;
    float nearestD2 = 1e9f;
    for (auto& h : s.heroes) {
        if (!h.active || h.state != uint8_t(HeroState::Alive) || h.slot == localSlot || !local) continue;
        float dx = h.x - local->x, dy = h.y - local->y;
        float d2 = dx * dx + dy * dy;
        if (d2 < nearestD2) { nearestD2 = d2; nearest = int(h.slot); }
    }
    int usedX[MAX_HEROES], usedY[MAX_HEROES], used = 0;
    for (auto& h : s.heroes) {
        if (!h.active || h.state != uint8_t(HeroState::Alive) || h.slot == localSlot) continue;
        bool human = !(h.flags & SH_BOT);
        bool near = local && (h.x - local->x) * (h.x - local->x) + (h.y - local->y) * (h.y - local->y) < 90.f * 90.f;
        if (!human && !near && int(h.slot) != nearest) continue;
        float top = (h.cls < CL_COUNT && g.heroesV3[h.cls]) ? float(g.heroesV3Cell[h.cls]) + 5.f : 29.f;   // herois v3 sao mais altos
        int x = int((h.x - camX) * WORLD_TO_UI), y = int((h.y - camY - top) * WORLD_TO_UI);
        if (x < -40 || x > UI_W + 40 || y < -20 || y > UI_H) continue;
        bool clash = false;
        for (int k = 0; k < used; k++) if (std::abs(usedX[k] - x) < 70 && std::abs(usedY[k] - y) < 14) clash = true;
        if (!clash && used < MAX_HEROES) { usedX[used] = x; usedY[used] = y; used++; }
        const char* shown = h.name;
        if (!human && std::strncmp(h.name, "Bot ", 4) == 0) shown += 4;
        if (!clash && (human || !local || h.team != local->team)) g.text(x, y, shown, 1, teamColor(h.team, 1), Align::Center);
        int bw = 26;
        g.fill(x - bw / 2, y + 10, bw, 3, rgba(20, 16, 30, 200));
        g.fill(x - bw / 2, y + 10, std::max(1, bw * h.hp / std::max<int>(1, h.maxHp)), 3, teamColor(h.team));
    }
    parts.drawText(g, camX, camY);
    pfx.drawUi(g, s);
    drawNina(g);
}

void WorldRenderer::impact(float x, float y, int type, float scale, bool crit) {
    type = clampi(type, 0, 5);
    bool flip = (int(x * 7 + y * 3) & 1) != 0;
    float ang = type == IFX_CUT ? float(int(x * 13 + y * 5) % 60 - 30) : 0.f;
    parts.anim(0, 32 + type * 32, 32, 32, 6, 26.f, x, y, flip, ang, scale);
    static const Color sc[6] = {rgba(255, 240, 170), rgba(240, 220, 190), rgba(180, 230, 255), rgba(255, 170, 70), rgba(220, 150, 255), rgba(170, 255, 150)};
    parts.sparks(x, y, crit ? 10 : (type == IFX_HEAL ? 0 : 5), crit ? 220.f : 150.f, 0, 6.28f, 0.28f, sc[type]);
    if (crit) parts.anim(384, 224, 32, 32, 4, 30.f, x, y, false, 0, 1.1f, rgba(255, 230, 150), true);
}

void WorldRenderer::onEvents(const std::vector<GameEvent>& evs, const Snapshot& s, Audio& au, int localSlot, bool shakeOn) {
    int localTeam = s.heroes[localSlot].active ? s.heroes[localSlot].team : 0;
    char buf[16];
    // voz do heroi: o proprio jogador sempre ouve a sua; os outros pela distancia
    auto say = [&](int slot, const char* cat, float chance, float cd, bool force, float vol0) {
        if (slot < 0 || slot >= MAX_HEROES || !s.heroes[slot].active) return;
        if (!force && voiceCd_[slot] > 0) return;
        if (chance < 1.f && float(rng_ % 1000) / 1000.f > chance) { rng_ = rng_ * 1103515245u + 12345u; return; }
        rng_ = rng_ * 1103515245u + 12345u;
        const SnapHero& vh = s.heroes[slot];
        float v = slot == localSlot ? 1.f : vol0;
        std::string name = std::string("vo_") + classKey(vh.cls) + "_" + cat;
        if (au.voice(slot, name, v * 0.95f, force)) voiceCd_[slot] = cd;
    };
    for (auto& e : evs) {
        float x = e.x, y = e.y;
        float vol = soundVol(x, y);
        bool near = vol > 0.05f;
        const SnapHero& lh = s.heroes[localSlot];
        float hdx = lh.active ? x - lh.x : 0.f, hdy = lh.active ? (y + 10.f) - lh.y : 0.f;
        auto markFlash = [&]() {
            auto nearest = [](float ax, float ay, float tx, float ty, float radius) {
                float dx = tx - ax, dy = ty - ay;
                return dx * dx + dy * dy < radius * radius;
            };
            for (auto& h : s.heroes)
                if (h.active && h.state == uint8_t(HeroState::Alive) && nearest(x, y - 12.f, h.x, h.y, 18.f)) whiteHero_[h.slot] = 2;
            for (size_t i = 0; i < s.units.size() && i < MAX_UNITS; i++)
                if (nearest(x, y - 8.f, s.units[i].x, s.units[i].y, 16.f)) whiteUnit_[i] = 2;
            for (size_t i = 0; i < s.structs.size() && i < MAX_STRUCTS; i++)
                if (nearest(x, y, s.structs[i].x, s.structs[i].y, 30.f)) whiteStruct_[i] = 2;
            for (size_t i = 0; i < s.creatures.size() && i < MAX_CREATURES; i++)
                if (nearest(x, y, s.creatures[i].x, s.creatures[i].y, 28.f)) whiteCreature_[i] = 2;
        };
        fx.onEvent(e, s, parts, localSlot, vol);
        pfx.reduceFlashes = fx.reduceFlashes;
        { float sh = pfx.onEvent(e, s, fx, parts, au, localSlot, vol); if (sh > 0 && shakeOn) shake(sh); }
        switch (e.type) {
            case EV_HIT:
                if (e.a == 2) {   // projetil no chao/parede ou dissipando no ar
                    parts.burst(FX_DUST, x, y, 3, 30, 0.3f, 0);
                    if (e.c) impact(x, y, e.c - 1, 0.7f, false);
                    break;
                }
                if (e.a != 1) impact(x, y, e.c ? e.c - 1 : (e.b == 3 ? IFX_BLUNT : IFX_CUT), clampf(0.9f + float(e.v) * 0.013f, 0.9f, 1.6f), false);
                if (e.a != 1 && e.a != 2) {
                    markFlash();
                    if (e.b == 3) {
                        fx.glow(x, y, 3.f, 14.f, 0.16f, rgba(255, 220, 150), 170);
                        parts.sparks(x, y, 6, 115.f, hdx >= 0.f ? -1.f : 1.f, 1.f, 0.24f, rgba(255, 225, 160));
                    }
                }
                // peso na tela: o tremor acompanha a linha atacante -> vitima e decai rapido
                if (shakeOn && near && e.a != 1) {
                    bool heavy = e.v >= 25 || (e.c && e.c - 1 == IFX_BLUNT);
                    // a briga do proprio jogador treme mais; a dos outros, de longe, quase nada
                    float mine = lh.active && absf(hdx) < 70.f && absf(hdy) < 48.f ? 1.35f : 0.4f;
                    shake((heavy ? 2.4f + std::min<float>(e.v, 60.f) * 0.055f : 0.8f) * vol * mine, hdx, hdy);
                    if (e.b == 1 && heavy) {   // golpe pesado em heroi: onda de choque e faiscas na direcao do golpe
                        fx.glow(x, y, 4.f, 20.f, 0.14f, rgba(255, 244, 214), 190);
                        parts.sparks(x, y, 7, 190.f, hdx >= 0.f ? 0.f : 3.14f, 0.7f, 0.26f, rgba(255, 236, 190));
                        parts.burst(FX_DUST, x, y + 10, 3, 60, 0.35f, 0);
                    }
                }
                if (e.a == 1) break;  // bloqueado (efeito em EV_BLOCK)
                parts.spawn(FX_STAR, x, y, 0, 0, 0.15f);
                parts.burst(e.b == 3 ? FX_CHIP : FX_SPARK, x, y, e.b == 3 ? 4 : 3, 70, 0.3f, 200);
                if (near && e.v > 0 && (e.v >= 12 || e.b == 1)) {   // pequenos em tropas nao poluem a tela
                    std::snprintf(buf, sizeof buf, "%d", int(e.v));
                    Color nc = e.b == 1 ? rgba(255, 120, 110) : e.b == 3 ? rgba(210, 210, 220) : rgba(255, 240, 200);
                    parts.number(x, y - 6, buf, nc, e.v >= 30 ? 1 : 0);
                }
                {
                    // impacto pelo material: corte, pancada, gelo, fogo, magia; estrutura e sempre pancada
                    int ifx = e.c ? e.c - 1 : (e.b == 3 ? IFX_BLUNT : IFX_CUT);
                    if (e.b == 3) ifx = IFX_BLUNT;
                    static const char* hs[] = {"hit_cut", "hit_blunt", "hit_ice", "hit_fire", "hit_magic", "heal"};
                    float hv = vol * (e.b == 2 ? 0.55f : 0.85f);   // tropas mais baixas que herois
                    if (ifx != IFX_HEAL) au.play(hs[clampi(ifx, 0, 5)], hv);
                    if (e.b == 1) au.play("hit_low", hv * clampf(0.35f + float(e.v) * 0.016f, 0.35f, 1.f));   // grave embaixo de todo golpe em heroi
                    if (e.v >= 30 && ifx != IFX_BLUNT) au.play("hit_blunt", hv * 0.6f);   // golpe pesado: peso embaixo
                }
                break;
            case EV_CRIT:
                impact(x, y, e.c ? e.c - 1 : IFX_CUT, 1.5f, true);
                markFlash();
                if (shakeOn && near) shake(3.5f * vol, hdx, hdy);
                parts.burst(FX_STAR, x, y, 4, 90, 0.3f, 0, rgba(255, 230, 120));
                std::snprintf(buf, sizeof buf, "%d!", int(e.v));
                parts.number(x, y - 8, buf, rgba(255, 210, 60), 1);
                au.play("crit", vol);
                au.play("hit_low", vol);
                if (shakeOn && near) shake(4.2f * vol, hdx, hdy);
                break;
            case EV_BLOCK:
                parts.burst(FX_SPARK, x, y, 5, 110, 0.25f, 150, rgba(200, 230, 255));
                au.play("block", vol);
                break;
            case EV_HERO_DIE:
                parts.burst(FX_SMOKE, x, y - 10, 8, 50, 0.7f, -30);
                parts.burst(FX_STAR, x, y - 10, 5, 80, 0.4f, 0);
                au.play("death", std::max(vol, e.a == localSlot ? 1.f : 0.f));
                au.play("ko", std::max(vol, e.a == localSlot ? 1.f : 0.f));
                parts.sparks(x, y - 10, 14, 240.f, 0, 6.28f, 0.4f, rgba(255, 236, 190));
                fx.glow(x, y - 10, 6.f, 34.f, 0.22f, rgba(255, 220, 170), 210);
                if (shakeOn && near) shake(5.f * vol, hdx, hdy);
                say(e.a, "death", 1.f, 2.5f, true, vol);
                if (e.a == localSlot) {
                    if (shakeOn) { shake(4); camSlowT_ = 0.55f; }
                    else camSlowT_ = 0.35f;
                }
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
                {
                    Color mc = e.a == PJ_FIREBALL ? rgba(255, 170, 80) : e.a == PJ_ICE ? rgba(170, 230, 255)
                             : (e.a == PJ_ORB || e.a == PJ_BOLT) ? rgba(220, 150, 255) : rgba(255, 240, 200);
                    parts.anim(384, 224, 32, 32, 4, 30.f, x, y, false, 0, 0.6f, mc, true);
                    fx.glow(x, y, 4.f, 15.f, 0.14f, mc, 130);
                }
                if (!near) break;
                const char* snd = "arrow";
                if (e.a == PJ_FIREBALL) snd = "fireball";
                else if (e.a == PJ_ICE) snd = "ice";
                else if (e.a == PJ_BOLT || e.a == PJ_ORB) snd = "magic";
                else if (e.a == PJ_ROCK) snd = "swing";
                else if (e.a == PJ_WAVE) snd = "swing_heavy";
                else if (e.a == PJ_SHARD) snd = "ice";
                else if (e.a == PJ_DART) snd = "swing_dagger";
                else if (e.a == PJ_BOLTX) snd = "xbow";
                else if (e.a == PJ_WINDBLADE) snd = "pw_wind";
                au.play(snd, vol * 0.6f);
                break;
            }
            case EV_EXPLODE:
                if (e.a >= 20) parts.anim(0, 224, 48, 48, 8, 20.f, x, y - e.a * 0.25f, false, 0, clampf(e.a / 26.f, 0.6f, 2.6f));
                else impact(x, y, IFX_FIRE, 0.8f, false);
                if (shakeOn && near) shake(std::min(6.f, 1.f + e.a * 0.1f) * vol);
                for (int k = 0; k < 10; k++) {
                    float a = k * 0.628f;
                    parts.spawn(FX_FIRE, x, y, std::cos(a) * e.a * 2.5f, std::sin(a) * e.a * 2.5f, 0.35f, 0);
                }
                parts.burst(FX_SMOKE, x, y, 6, 40, 0.8f, -30);
                au.play("explosion", vol);
                if (shakeOn && near) shake(e.c ? 4 : 2.5f);
                break;
            case EV_HEAL:
                if (e.a != 2) impact(x, y, IFX_HEAL, 0.9f, false);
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
                say(e.a, "respawn", 0.7f, 2.f, false, vol);
                break;
            case EV_SWING:
                // o chiado da arma sai no EV_SLASH (quando o golpe e desferido); aqui so a besta do Danyel
                if (near && e.c == CL_DANYEL && e.b == AB_BASIC) au.play("xbow", vol * (e.a == localSlot ? 0.9f : 0.6f));
                // aviso de golpe forte: brilho na arma durante a preparacao (habilidades, nao o basico)
                if (e.a < MAX_HEROES && e.b != AB_BASIC) {
                    float gx = x + (s.heroes[e.a].facing < 0 ? -8.f : 8.f);
                    parts.anim(384, 224, 32, 32, 4, 14.f, gx, y - 6, false, 0, 0.7f, heroColor(e.c < CL_COUNT ? e.c : 0, 1), true);
                }
                break;
            case EV_SLASH: {
                // rastro do golpe (folha vfx: y 0, 5 quadros 48x32 por estilo)
                bool flip = e.a < MAX_HEROES && s.heroes[e.a].facing < 0;
                Color acc = heroColor(e.c < CL_COUNT ? e.c : 0, 1);
                Color tint = rgba((acc.r + 255 * 2) / 3, (acc.g + 255 * 2) / 3, (acc.b + 255 * 2) / 3);
                float sc = clampf(float(e.v) / 30.f, 0.8f, 1.7f);
                int style = e.b > 2 ? 0 : e.b;
                auto slash = [&](float sx, bool fl) {
                    parts.anim(style * 5 * 48, 0, 48, 32, 5, 32.f, sx, y, fl, 0, sc, tint, false);
                    parts.anim(style * 5 * 48, 0, 48, 32, 5, 32.f, sx, y, fl, 0, sc, rgba(120, 110, 90), true);
                };
                fx.glow(x, y - 4.f, 5.f, e.b == 1 ? 22.f : 16.f, 0.14f, lighter(acc, 35), 140);
                if (near) {
                    // chiado da arma de cada heroi; golpe pesado ganha a camada grave
                    static const char* ws[CL_COUNT] = {"swing_sword", "swing_staff", "swing_hammer", "swing_sword",
                                                       "swing_axe", "swing_dagger", "swing_staff", "swing_spear"};
                    float sv = vol * (e.a == localSlot ? 0.85f : 0.55f);
                    au.play(ws[e.c < CL_COUNT ? e.c : 0], sv);
                    if (e.b == 1 || e.b == 3) au.play("swing_heavy", sv * 0.7f);
                }
                if (e.b == 1 && shakeOn && near) shake(1.2f * vol);
                // arco de corte desenhado na hora, centrado no corpo do heroi (estilo: 0 leve, 1 pesado, 2 estocada, 3 giro)
                (void)slash;
                if (e.a < MAX_HEROES && s.heroes[e.a].active) {
                    const SnapHero& sh = s.heroes[e.a];
                    float r = clampf(float(e.v) * 1.05f, 22.f, 46.f);
                    float ox = e.b == 2 ? sh.facing * 6.f : sh.facing * 4.f;
                    pfx.addSlash(sh.x + ox, sh.y - 13.f, flip ? -1 : 1, e.b, e.c, r);
                    if (e.b == 3) parts.sparks(sh.x, sh.y - 12, 6, 160, 0, 3.f, 0.25f, lighter(acc, 40));
                    else parts.sparks(sh.x + sh.facing * r, sh.y - 12, 4, 140, float(sh.facing), 0.6f, 0.22f, lighter(acc, 40));
                } else {
                    if (e.b == 3) { slash(x + 14, false); slash(x - 14, true); }
                    else slash(x, flip);
                }
                break;
            }
            case EV_JUMP:
                if (e.a == 0 && near) parts.burst(FX_DUST, x, y, 2, 25, 0.3f, 0);
                break;
            case EV_ITEM:
                parts.burst(FX_DUST, x, y, 4, 40, 0.4f, 0);
                if (e.a == localSlot) au.play("coin", 1.f);
                break;
            case EV_FREEZE:
                parts.burst(FX_ICE, x, y, 6, 50, 0.6f, 0);
                au.play("ice", vol);
                break;
            case EV_NINA:
                ninaT_ = 0.f;
                au.play("heal", 1.f);
                au.play("levelup", 0.6f);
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
            case EV_DASH:
                // dash universal: rastro fantasma denso + linhas de velocidade (no laco dos herois) e poeira no chao
                if (e.a < MAX_HEROES) hfx_[e.a].dashBurst = 0.2f;
                if (e.b == 0) parts.burst(FX_DUST, x, y, 5, 55, 0.3f, 0);
                fx.glow(x, y - 12.f, 3.f, 12.f, 0.12f, rgba(200, 235, 255), 120);
                au.play("dodge", vol * 0.6f);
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
