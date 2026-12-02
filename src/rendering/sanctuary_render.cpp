// Desenho dos mapas com tileset "sanctuary": autotile por vizinhos, profundidade, paredes de fundo com
// oclusao, agua animada, escuridao das cavernas com luzes aditivas e vaga-lumes. Tambem desenha os
// monstros da selva e as engenhocas (portais, geiseres, alavancas) em qualquer mapa.
#include <cmath>

#include "world_render.h"

namespace {
uint32_t hcell(int x, int y) {
    uint32_t v = uint32_t(x) * 374761393u + uint32_t(y) * 668265263u + 1013904223u;
    v = (v ^ (v >> 13)) * 1274126177u;
    return v ^ (v >> 16);
}
int matOf(uint8_t t) {
    switch (t) { case T_DIRT: return 0; case T_ROCK: return 1; case T_STONE: return 2; case T_WOOD: return 3; default: return -1; }
}
const char* kDecor[] = {"tree", "fern", "flowers", "tallgrass", "crystal", "mushroom", "rocks", "roots", "vines", "chains",
                        "torch", "", "", "", "lantern", "", "banner", "", "", "", "statue", "pillar", "shrine", "bones",
                        "pine", "bush", "fence", "crate", "sign"};
// folha de chao e de natureza do mapa: -1 = a do Santuario
int lookOf(const Map& m) {
    if (m.id == "arena") return 3;
    return m.theme == "valley" ? 0 : m.theme == "forest" ? 1 : m.theme == "ruins" ? 2 : -1;
}
SDL_Texture* tilesOf(const Gfx& g, const Map& m) { int l = lookOf(m); return l >= 0 && g.sanctLook[l] ? g.sanctLook[l] : g.sanct; }
SDL_Texture* sheetOf(const Gfx& g, const Map& m) { int l = lookOf(m); return l >= 0 && g.decorLook[l] ? g.decorLook[l] : g.decor2; }
}  // namespace

bool WorldRenderer::sanct() const { return map_ && map_->tileset == "sanctuary"; }

void WorldRenderer::prepareSanct() {
    depth_.clear(); dark_.clear(); decorIdx_.clear();
    padFx_.assign(map_ ? map_->pads.size() : 0, 0.f);
    if (!map_) return;
    const Map& m = *map_;
    for (auto& d : m.decor) {
        int idx = -1;
        for (int i = 0; i < int(sizeof kDecor / sizeof kDecor[0]); i++) if (d.type == kDecor[i]) { idx = i; break; }
        if (idx < 0) {   // nomes da decoracao dos mapas antigos -> pecas equivalentes da folha nova
            static const struct { const char* from; int to; } alias[] = {
                {"grass", 3}, {"rock", 6}, {"column", 21}, {"arch", 21}};
            for (auto& al : alias) if (d.type == al.from) { idx = al.to; break; }
        }
        decorIdx_.push_back(int8_t(idx));
    }
    if (!sanct()) return;
    int W = m.w, H = m.h;
    // profundidade dentro do solido (distancia ate o ar, max 5)
    depth_.assign(size_t(W * H), 0);
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) depth_[size_t(y * W + x)] = Map::isSolid(m.raw(x, y)) ? 5 : 0;
    for (int pass = 0; pass < 5; pass++)
        for (int y = 0; y < H; y++)
            for (int x = 0; x < W; x++) {
                uint8_t& d = depth_[size_t(y * W + x)];
                if (!d) continue;
                uint8_t best = d;
                for (int dy = -1; dy <= 1; dy++)
                    for (int dx = -1; dx <= 1; dx++) {
                        int xx = x + dx, yy = y + dy;
                        if (xx < 0 || yy < 0 || xx >= W || yy >= H) continue;
                        best = std::min<uint8_t>(best, uint8_t(depth_[size_t(yy * W + xx)] + 1));
                    }
                d = best;
            }
    // escuridao: celulas com parede de fundo, mais escuras quanto mais longe do ar livre
    std::vector<int> dist(size_t(W * H), 999);
    std::vector<int> q;
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++)
            if (!Map::isSolid(m.raw(x, y)) && !m.backAt(x, y)) { dist[size_t(y * W + x)] = 0; q.push_back(y * W + x); }
    for (size_t qi = 0; qi < q.size(); qi++) {
        int c = q[qi], x = c % W, y = c / W;
        const int dx[4] = {1, -1, 0, 0}, dy[4] = {0, 0, 1, -1};
        for (int k = 0; k < 4; k++) {
            int xx = x + dx[k], yy = y + dy[k];
            if (xx < 0 || yy < 0 || xx >= W || yy >= H) continue;
            int n = yy * W + xx;
            if (Map::isSolid(m.raw(xx, yy)) || dist[size_t(n)] <= dist[size_t(c)] + 1) continue;
            dist[size_t(n)] = dist[size_t(c)] + 1;
            q.push_back(n);
        }
    }
    dark_.assign(size_t(W * H), 0);
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            int i = y * W + x;
            if (Map::isSolid(m.raw(x, y))) continue;
            int d = dist[size_t(i)];
            if (d == 0 || d == 999) { dark_[size_t(i)] = uint8_t(d == 999 ? 150 : 0); continue; }
            dark_[size_t(i)] = uint8_t(std::min(150, 50 + d * 18));
        }
    // solido herda a escuridao do vizinho mais escuro (bordas das cavernas somem no breu)
    std::vector<uint8_t> cp = dark_;
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            if (!Map::isSolid(m.raw(x, y))) continue;
            int mx = 0, n = 0;
            for (int dy = -1; dy <= 1; dy++)
                for (int dx = -1; dx <= 1; dx++) {
                    int xx = x + dx, yy = y + dy;
                    if (xx < 0 || yy < 0 || xx >= W || yy >= H || Map::isSolid(m.raw(xx, yy))) continue;
                    mx = std::max(mx, int(cp[size_t(yy * W + xx)])); n++;
                }
            if (n) dark_[size_t(y * W + x)] = uint8_t(mx);
            else if (y > 0 && cp[size_t((y - 1) * W + x)] > 0) dark_[size_t(y * W + x)] = 150;
        }
    // fecha o preenchimento do solido profundo entre cavernas
    for (int pass = 0; pass < 2; pass++)
        for (int y = 1; y < H; y++)
            for (int x = 0; x < W; x++)
                if (Map::isSolid(m.raw(x, y)) && !dark_[size_t(y * W + x)] && depth_[size_t(y * W + x)] >= 3 &&
                    dark_[size_t((y - 1) * W + x)] >= 120)
                    dark_[size_t(y * W + x)] = 150;
}

void WorldRenderer::ensureSanctDark(Gfx& g) {
    if (!g.r() || !map_ || dark_.empty()) return;
    if (darkTex_ && darkFor_ == map_) return;
    if (darkTex_) { SDL_DestroyTexture(darkTex_); darkTex_ = nullptr; }
    // 1 texel por tile, ampliado 16x com filtro linear: textura minuscula (cabe em qualquer GPU do RK3326),
    // escuridao suave e UMA copia por quadro (antes eram ~1.300 retangulos)
    const Map& m = *map_;
    int W = m.w, H = m.h;
    if (W <= 0 || H <= 0) return;
    std::vector<Uint8> pixels(size_t(W * H * 4), 0);
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            size_t i = size_t(y * W + x) * 4;
            pixels[i] = 10; pixels[i + 1] = 6; pixels[i + 2] = 26;   // RGBA32: bytes na ordem R,G,B,A
            pixels[i + 3] = dark_[size_t(y * W + x)];
        }
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1");   // a qualidade e lida na criacao da textura
    darkTex_ = SDL_CreateTexture(g.r(), SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, W, H);
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");
    if (!darkTex_) return;
    SDL_SetTextureBlendMode(darkTex_, SDL_BLENDMODE_BLEND);
    SDL_UpdateTexture(darkTex_, nullptr, pixels.data(), W * 4);
    darkFor_ = map_;
}

void WorldRenderer::drawSanctBack(Gfx& g, float time) {
    if (!g.sanct) return;
    const Map& m = *map_;
    SDL_Texture* tiles = tilesOf(g, m);
    int x0 = int(camX) / TILE, y0 = int(camY) / TILE;
    for (int ty = y0; ty <= y0 + VIEW_H / TILE + 1; ty++)
        for (int tx = x0; tx <= x0 + VIEW_W / TILE + 1; tx++) {
            uint8_t b = m.backAt(tx, ty);
            if (!b || Map::isSolid(m.raw(tx, ty))) continue;
            int sx = tx * TILE - int(camX), sy = ty * TILE - int(camY);
            int col = (b - 1) * 4 + int(hcell(tx, ty) & 3);
            g.sprite(tiles, col * 16, 9 * 16, 16, 16, sx, sy, false, 255, rgba(142, 138, 174));
            // oclusao junto aos solidos
            if (Map::isSolid(m.raw(tx, ty - 1))) { g.fill(sx, sy, 16, 3, rgba(8, 4, 16, 120)); g.fill(sx, sy + 3, 16, 2, rgba(8, 4, 16, 60)); }
            if (Map::isSolid(m.raw(tx - 1, ty))) g.fill(sx, sy, 3, 16, rgba(8, 4, 16, 90));
            if (Map::isSolid(m.raw(tx + 1, ty))) g.fill(sx + 13, sy, 3, 16, rgba(8, 4, 16, 90));
            if (Map::isSolid(m.raw(tx, ty + 1))) g.fill(sx, sy + 14, 16, 2, rgba(8, 4, 16, 70));
        }
    // cachoeiras atras dos tiles
    for (int ty = y0; ty <= y0 + VIEW_H / TILE + 1; ty++)
        for (int tx = x0; tx <= x0 + VIEW_W / TILE + 1; tx++) {
            if (m.waterAt(tx, ty) != 3) continue;
            int sx = tx * TILE - int(camX), sy = ty * TILE - int(camY);
            int f = (int(time * 12) + ty) % 4;
            g.sprite(tiles, (6 + f) * 16, 13 * 16, 16, 16, sx, sy, false, 210);
            uint8_t below = m.raw(tx, ty + 1);
            if (m.waterAt(tx, ty + 1) != 3 && (Map::isSolid(below) || Map::isPlatform(below)))
                g.sprite(tiles, (10 + (int(time * 10) % 4)) * 16, 13 * 16, 16, 16, sx, sy, false, 230);
        }
}

void WorldRenderer::drawSanctTiles(Gfx& g, float time) {
    (void)time;
    const Map& m = *map_;
    if (!g.sanct) { drawTiles(g); return; }
    SDL_Texture* tiles = tilesOf(g, *map_);
    int x0 = int(camX) / TILE, y0 = int(camY) / TILE;
    for (int ty = y0 - 1; ty <= y0 + VIEW_H / TILE + 1; ty++)
        for (int tx = x0; tx <= x0 + VIEW_W / TILE + 1; tx++) {
            if (tx < 0 || tx >= m.w || ty < 0 || ty >= m.h) continue;
            uint8_t t = m.raw(tx, ty);
            if (t == T_EMPTY) continue;
            int sx = tx * TILE - int(camX), sy = ty * TILE - int(camY);
            uint32_t hv = hcell(tx, ty);
            int mat = matOf(t);
            if (mat >= 0) {
                auto solid = [&](int x, int y) { return Map::isSolid(m.raw(x, y)); };
                bool n = !solid(tx, ty - 1), e = !solid(tx + 1, ty), s = !solid(tx, ty + 1), w = !solid(tx - 1, ty);
                int mask = (n ? 1 : 0) | (e ? 2 : 0) | (s ? 4 : 0) | (w ? 8 : 0);
                int dep = depth_.empty() ? 1 : depth_[size_t(ty * m.w + tx)];
                int k = dep <= 1 ? 255 : std::max(120, 255 - (dep - 1) * 30);
                Color tint = rgba(k, k, std::min(255, k + 12));
                g.sprite(tiles, mask * 16, (mat * 2 + int(hv & 1)) * 16, 16, 16, sx, sy, false, 255, tint);
                // cantos internos
                if (!n && !w && !solid(tx - 1, ty - 1)) g.sprite(tiles, (mat * 4 + 0) * 16, 12 * 16, 16, 16, sx, sy);
                if (!n && !e && !solid(tx + 1, ty - 1)) g.sprite(tiles, (mat * 4 + 1) * 16, 12 * 16, 16, 16, sx, sy);
                if (!s && !w && !solid(tx - 1, ty + 1)) g.sprite(tiles, (mat * 4 + 2) * 16, 12 * 16, 16, 16, sx, sy);
                if (!s && !e && !solid(tx + 1, ty + 1)) g.sprite(tiles, (mat * 4 + 3) * 16, 12 * 16, 16, 16, sx, sy);
                // capim por cima e raizes por baixo (desenhados nas celulas vizinhas)
                if (n && m.raw(tx, ty - 1) == T_EMPTY) g.sprite(tiles, (mat * 4 + int((hv >> 3) & 3)) * 16, 10 * 16, 16, 16, sx, sy - 16);
                if (s && m.raw(tx, ty + 1) == T_EMPTY) g.sprite(tiles, (mat * 4 + int((hv >> 5) & 3)) * 16, 11 * 16, 16, 16, sx, sy + 16);
                continue;
            }
            auto same = [&](int x) { uint8_t o = m.raw(x, ty); return o == t; };
            bool l = !same(tx - 1), r = !same(tx + 1);
            int part = l && r ? 4 : l ? 0 : r ? 3 : 1 + int(hv & 1);
            if (t == T_PLATFORM) g.sprite(tiles, part * 16, 8 * 16, 16, 16, sx, sy);
            else if (t == T_BRIDGE) g.sprite(tiles, (5 + part) * 16, 8 * 16, 16, 16, sx, sy);
            else if (t == T_TRAP) {
                int ti = m.trapOf.empty() ? -1 : m.trapOf[size_t(ty * m.w + tx)];
                bool open = ti >= 0 && m.trapOpen[ti & 7];
                int p = l ? 0 : r ? 2 : 1;
                g.sprite(tiles, ((open ? 13 : 10) + p) * 16, 8 * 16, 16, 16, sx, sy);
            }
        }
    // agua parada (lagos e rio) por cima dos tiles
    for (int ty = y0; ty <= y0 + VIEW_H / TILE + 1; ty++)
        for (int tx = x0; tx <= x0 + VIEW_W / TILE + 1; tx++) {
            uint8_t wv = m.waterAt(tx, ty);
            if (wv != 1 && wv != 2) continue;
            int sx = tx * TILE - int(camX), sy = ty * TILE - int(camY);
            if (wv == 1) g.sprite(tiles, (int(time * 5 + tx * 0.5f) % 4) * 16, 13 * 16, 16, 16, sx, sy);
            else g.sprite(tiles, (4 + ((tx + ty) & 1)) * 16, 13 * 16, 16, 16, sx, sy);
        }
}

void WorldRenderer::drawSanctDecor(Gfx& g, float time, bool hanging) {
    if (!g.decor2) return;
    const Map& m = *map_;
    SDL_Texture* sheet = sheetOf(g, m);
    for (size_t i = 0; i < m.decor.size() && i < decorIdx_.size(); i++) {
        int idx = decorIdx_[i];
        if (idx < 0) continue;
        bool hang = idx >= 7 && idx <= 9;
        if (hang != hanging) continue;
        const Decor& d = m.decor[i];
        int x = int(d.pos.x - camX) - 32, y = int(d.pos.y - camY) - (hang ? 0 : 64);
        if (x < -64 || x > VIEW_W || y < -64 || y > VIEW_H) continue;
        float ph = d.pos.x * 0.37f;
        int cell = idx;
        if (idx == 10) cell = 10 + int(time * 10 + ph) % 4;
        else if (idx == 14) cell = 14 + int(time * 2 + ph) % 2;
        else if (idx == 16) cell = 16 + int(time * 5 + ph) % 4;
        g.sprite(sheet, (cell % 8) * 64, (cell / 8) * 64, 64, 64, x, y);
    }
}

void WorldRenderer::drawGadgets(Gfx& g, const Snapshot& s, float time) {
    const Map& m = *map_;
    if (!g.gadgets) return;
    for (auto& p : m.portals)
        for (Vec2 v : {p.a, p.b}) {
            int x = int(v.x - camX) - 16, y = int(v.y - camY) - 48;
            if (x < -40 || x > VIEW_W + 8 || y < -48 || y > VIEW_H) continue;
            g.sprite(g.gadgets, (int(time * 10) % 6) * 32, 0, 32, 48, x, y);
        }
    for (size_t i = 0; i < m.pads.size(); i++) {
        const PadDef& p = m.pads[i];
        int x = int(p.at.x - camX), y = int(p.at.y - camY);
        if (x < -40 || x > VIEW_W + 40 || y < -60 || y > VIEW_H + 16) continue;
        g.sprite(g.gadgets, (int(time * 6 + i) % 4) * 32, 48, 32, 16, x - 16, y - 16);
        float fx = i < padFx_.size() ? padFx_[i] : 0.f;
        if (fx > 0) {
            Uint8 a = Uint8(std::min(1.f, fx * 2.f) * 255);
            g.sprite(g.gadgets, 128 + (int(time * 14) % 3) * 16, 48, 16, 48, x - 8, y - 56, false, a);
        }
    }
    for (size_t i = 0; i < m.traps.size(); i++) {
        Vec2 lv = m.traps[i].lever;
        int x = int(lv.x - camX) - 8, y = int(lv.y - camY) - 24;
        if (x < -16 || x > VIEW_W || y < -24 || y > VIEW_H) continue;
        bool on = i < MAX_TRAPS && s.trapOpen[i];
        g.fill(x + 7, y + 22, 2, 18, rgba(60, 50, 60));   // haste presa ao chao/teto
        g.sprite(g.gadgets, on ? 16 : 0, 96, 16, 24, x, y);
    }
}

void WorldRenderer::drawCreatures(Gfx& g, const Snapshot& s, const Balance& bal, float time) {
    for (size_t ci = 0; ci < s.creatures.size() && ci < MAX_CREATURES; ci++) {
        const SnapCreature& c = s.creatures[ci];
        int x = int(c.x - camX), y = int(c.y - camY);
        if (x < -60 || x > VIEW_W + 60 || y < -60 || y > VIEW_H + 20) continue;
        int row = 0; float hh = 20;
        if (c.type < bal.creatures.size()) { row = int(bal.creatures[c.type].sprite); hh = bal.creatures[c.type].h; }
        int frame;
        if (c.anim == 2) frame = (c.flags & 4) ? 4 : 5;
        else if (c.anim == 1) frame = 2 + int(time * 8) % 2;
        else frame = int(time * 2.5f + c.camp) % 2;
        bool flip = c.facing < 0;
        Uint8 a = (c.flags & 2) ? 160 : 255;
        if (g.creatures) {
            g.sprite(g.creatures, frame * 80, row * 56, 80, 56, x - 40, y - 56 + 1, flip, a);
            if ((c.flags & 1) || whiteCreature_[ci]) g.flash(g.creatures, frame * 80, row * 56, 80, 56, x - 40, y - 56 + 1, flip, 255);
        } else g.fill(x - 8, y - int(hh), 16, int(hh), rgba(120, 90, 60));
        if (c.hpPct < 255 || (c.flags & 8)) {
            int bw = std::max(18, int(hh * 1.2f));
            int by = y - int(hh) - 10;
            g.fill(x - bw / 2 - 1, by, bw + 2, 4, rgba(20, 10, 20, 220));
            g.fill(x - bw / 2, by + 1, bw * c.hpPct / 255, 2, rgba(240, 200, 80));
        }
    }
}

void WorldRenderer::drawSanctFront(Gfx& g, const Snapshot& s, float time) {
    if (!sanct() || dark_.empty()) return;
    ensureSanctDark(g);
    const Map& m = *map_;
    if (darkTex_) {
        // ampliada 16x, o centro do texel (tx,ty) cai no centro do tile (tx,ty)
        SDL_Rect dst{-int(camX), -int(camY), m.w * TILE, m.h * TILE};
        SDL_RenderCopy(g.r(), darkTex_, nullptr, &dst);
    }
    if (!g.light) return;

    auto glow = [&](float wx, float wy, int r, Color c, Uint8 a) {
        int x = int(wx - camX), y = int(wy - camY);
        if (x < -r || x > VIEW_W + r || y < -r || y > VIEW_H + r) return;
        g.sprite(g.light, 0, 0, 64, 64, x - r, y - r, false, a, c, 0, r * 2, r * 2);
    };
    float fl = 0.85f + 0.15f * std::sin(time * 9.f) * std::sin(time * 3.7f);
    for (size_t i = 0; i < m.decor.size() && i < decorIdx_.size(); i++) {
        int idx = decorIdx_[i];
        const Vec2& p = m.decor[i].pos;
        if (idx == 10) glow(p.x, p.y - 24, 44, rgba(255, 150, 60), Uint8(150 * fl));
        else if (idx == 14) glow(p.x, p.y - 35, 40, rgba(110, 220, 255), 130);
        else if (idx == 4) glow(p.x, p.y - 12, 36, rgba(90, 200, 255), Uint8(110 + 30 * std::sin(time * 2 + p.x)));
        else if (idx == 5) glow(p.x, p.y - 8, 22, rgba(80, 255, 200), 90);
        else if (idx == 22) glow(p.x, p.y - 20, 30, rgba(120, 220, 255), 110);
    }
    for (auto& p : m.portals) { glow(p.a.x, p.a.y - 24, 46, rgba(170, 100, 255), 150); glow(p.b.x, p.b.y - 24, 46, rgba(170, 100, 255), 150); }
    for (auto& p : m.pads) glow(p.at.x, p.at.y - 8, 26, rgba(140, 220, 255), 90);
    for (auto& c : s.creatures) {
        if (c.type >= 3) glow(c.x, c.y - 16, 34, c.type == 4 ? rgba(80, 255, 220) : rgba(140, 255, 120), 40);
        else if (c.type == 2) glow(c.x, c.y - 6, 36, rgba(255, 120, 40), 120);
    }
}
