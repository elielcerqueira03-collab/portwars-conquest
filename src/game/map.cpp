#include "map.h"

#include <algorithm>
#include <cstring>
#include <limits>
#include <queue>

#include "../core/json.h"
#include "../core/paths.h"

#ifdef _WIN32
#include <io.h>
#else
#include <dirent.h>
#endif

// Mapas mais baixos que a tela do mundo (30 linhas de 16 px = 480 px) ganham linhas de ceu em cima;
// todas as posicoes do JSON sao deslocadas juntas.
static constexpr int MIN_ROWS = 0;    // sem linhas extras de ceu (mundo em 320x240)
static constexpr int BOTTOM_ROWS = 0;  // sem rocha extra embaixo
static int sPad = 0;

static Vec2 tilePos(const Json& j) {
    // [tx, ty]: pes no topo da linha ty, centro da coluna tx
    return Vec2(float(j.at(0).asNumber() * TILE + TILE / 2), float((j.at(1).asNumber() + sPad) * TILE));
}

bool Map::supportsMode(const std::string& mode) const {
    return std::find(modes.begin(), modes.end(), mode) != modes.end();
}

bool loadMap(const std::string& path, Map& m, std::string& err) {
    Json j;
    if (!loadJsonFile(path, j, err)) return false;
    m = Map();
    m.id = j.str("id");
    m.nameKey = j.str("nameKey", m.id);
    m.theme = j.str("theme", "valley");
    m.advancedRespawn = j.flag("advancedRespawn", false);
    for (auto& e : j["modes"].elements()) m.modes.push_back(e.asString());
    const Json& rows = j["rows"];
    if (!rows.isArray() || rows.size() < 8) { err = path + ": 'rows' invalido"; return false; }
    sPad = std::max(0, MIN_ROWS - int(rows.size()));
    m.h = int(rows.size()) + sPad + BOTTOM_ROWS;
    m.w = int(rows.at(0).asString().size());
    if (m.w < 20) { err = path + ": mapa estreito demais"; return false; }
    m.tiles.assign(size_t(m.w * m.h), T_EMPTY);
    for (int y = sPad; y < m.h; y++) {
        // as linhas extras de baixo repetem a ultima linha do mapa (chao/rocha continuos)
        const std::string& r = rows.at(size_t(std::min(y - sPad, int(rows.size()) - 1))).asString();
        if (int(r.size()) != m.w) { err = path + ": linha " + std::to_string(y) + " com largura diferente"; return false; }
        for (int x = 0; x < m.w; x++) {
            uint8_t t = T_EMPTY;
            switch (r[size_t(x)]) {
                case '#': t = T_DIRT; break; case 'S': t = T_STONE; break; case '=': t = T_PLATFORM; break;
                case 'B': t = T_BRIDGE; break; case 'R': t = T_ROCK; break; case 'W': t = T_WOOD; break;
                case 'T': t = T_TRAP; break;
                default: t = T_EMPTY;
            }
            m.tiles[size_t(y * m.w + x)] = t;
        }
    }
    for (auto& c : j["castles"].elements()) {
        CastleDef cd;
        cd.team = int(c.num("team", 0));
        cd.x1 = float(c.num("x1", 0) * TILE);
        cd.x2 = float((c.num("x2", 0) + 1) * TILE);
        cd.core = tilePos(c["core"]);
        cd.spawn = tilePos(c["spawn"]);
        cd.barracks = c.has("barracks") ? tilePos(c["barracks"]) : cd.spawn;
        cd.facing = int(c.num("facing", 1));
        for (auto& g : c["gates"].elements()) cd.gates.push_back(tilePos(g));
        for (auto& t : c["towers"].elements()) cd.towers.push_back(tilePos(t));
        m.castles.push_back(cd);
    }
    for (auto& f : j["flags"].elements()) m.flags.push_back(tilePos(f));
    if (j["boss"].isArray()) { m.boss = tilePos(j["boss"]); m.hasBoss = true; }
    for (auto& s : j["spots"].elements()) {
        BuildSpot bs;
        bs.pos = tilePos(s["at"]);
        bs.flag = int(s.num("flag", -1));
        bs.team = int(s.num("team", -1));
        bs.castle = s.flag("castle", false);
        m.spots.push_back(bs);
    }
    for (auto& d : j["decor"].elements()) m.decor.push_back({d.str("type"), tilePos(d["at"])});
    m.tileset = j.str("tileset", "");
    m.unitCap = int(j.num("unitCap", 0));
    m.laneCap = int(j.num("laneCap", 0));
    m.structHpMult = float(j.num("structHpMult", 1));
    auto layer = [&](const char* key, std::vector<uint8_t>& out, const char* codes) {
        const Json& lr = j[key];
        if (!lr.isArray()) return;
        out.assign(size_t(m.w * m.h), 0);
        for (int y = 0; y + sPad < m.h && y < int(lr.size()); y++) {
            const std::string& r = lr.at(size_t(y)).asString();
            for (int x = 0; x < m.w && x < int(r.size()); x++) {
                const char* p = std::strchr(codes, r[size_t(x)]);
                out[size_t((y + sPad) * m.w + x)] = (p && r[size_t(x)]) ? uint8_t(p - codes) : 0;
            }
        }
    };
    layer("back", m.back, ".cbw");
    layer("water", m.water, ".~w|");
    for (auto& l : j["lanes"].elements()) {
        std::vector<Vec2> pts;
        for (auto& p : l.elements()) pts.push_back(tilePos(p));
        if (pts.size() >= 2) m.lanes.push_back(pts);
    }
    for (auto& p : j["portals"].elements()) m.portals.push_back({tilePos(p["a"]), tilePos(p["b"])});
    for (auto& p : j["pads"].elements()) { PadDef pd; pd.at = tilePos(p["at"]); pd.to = tilePos(p["to"]); m.pads.push_back(pd); }
    m.trapOf.assign(size_t(m.w * m.h), -1);
    for (auto& t : j["traps"].elements()) {
        TrapDef td;
        td.row = int(t.num("row", 0)) + sPad; td.x0 = int(t.num("x0", 0)); td.x1 = int(t.num("x1", 0));
        td.lever = tilePos(t["lever"]);
        int idx = int(m.traps.size());
        if (idx >= 8) break;
        for (int x = td.x0; x <= td.x1; x++)
            if (x >= 0 && x < m.w && td.row >= 0 && td.row < m.h) m.trapOf[size_t(td.row * m.w + x)] = int8_t(idx);
        m.traps.push_back(td);
    }
    for (size_t i = 0; i < m.tiles.size(); i++)
        if (m.tiles[i] == T_TRAP && m.trapOf[i] < 0) m.tiles[i] = T_PLATFORM;  // 'T' sem alavanca vira plataforma
    for (auto& c : j["camps"].elements()) { CampDef cd; cd.type = c.str("type"); cd.at = tilePos(c["at"]); m.camps.push_back(cd); }
    if (m.castles.size() < 2) { err = path + ": precisa de ao menos 2 castelos"; return false; }
    for (auto& s : m.spots)
        if (s.flag >= int(m.flags.size())) { err = path + ": ponto de construcao com bandeira invalida"; return false; }
    m.buildNav();
    return true;
}

std::vector<std::string> listMapFiles(const std::string& baseDir) {
    std::vector<std::string> out;
    std::string dir = joinPath(baseDir, "data/maps");
#ifdef _WIN32
    _finddata_t fd;
    intptr_t h = _findfirst(joinPath(dir, "*.json").c_str(), &fd);
    if (h != -1) {
        do { out.push_back(joinPath(dir, fd.name)); } while (_findnext(h, &fd) == 0);
        _findclose(h);
    }
#else
    if (DIR* d = opendir(dir.c_str())) {
        while (dirent* e = readdir(d)) {
            std::string n = e->d_name;
            if (n.size() > 5 && n.substr(n.size() - 5) == ".json") out.push_back(joinPath(dir, n));
        }
        closedir(d);
    }
#endif
    std::sort(out.begin(), out.end());
    return out;
}

// ---------------------------------------------------------------- navegacao

static bool bodyFree(const Map& m, int cx, int cy) {
    // corpo ocupa a celula dos pes e a de cima
    return !m.solidAt(cx, cy) && !m.solidAt(cx, cy - 1);
}

int Map::segmentAt(float x, float y) const {
    int cx = int(x) / TILE;
    int r = int((y + 3) / TILE);  // linha de apoio
    if (cx < 0 || cx >= w || r < 1 || r >= h) return -1;
    int s = segAt[size_t((r - 1) * w + cx)];
    if (s >= 0) return s;
    // tolera estar sobre a borda: tenta colunas vizinhas
    int cl = int(x - 5) / TILE, cr = int(x + 5) / TILE;
    if (cl >= 0 && segAt[size_t((r - 1) * w + cl)] >= 0) return segAt[size_t((r - 1) * w + cl)];
    if (cr < w && segAt[size_t((r - 1) * w + cr)] >= 0) return segAt[size_t((r - 1) * w + cr)];
    return -1;
}

int Map::segmentBelow(float x, float y) const {
    int cx = clampi(int(x) / TILE, 0, w - 1);
    for (int cy = std::max(0, int(y - 2) / TILE); cy < h - 1; cy++) {
        int s = segAt[size_t(cy * w + cx)];
        if (s >= 0) return s;
    }
    return -1;
}

float Map::groundBelow(float x, float y) const {
    int cx = clampi(int(x) / TILE, 0, w - 1);
    for (int cy = std::max(0, int(y) / TILE); cy < h; cy++)
        if (supportAt(cx, cy) && !solidAt(cx, cy - 1)) return float(cy * TILE);
    return pixelH();
}

const NavEdge* Map::nextEdge(int from, int to) const {
    int n = int(segs.size());
    if (from < 0 || to < 0 || from >= n || to >= n || from == to) return nullptr;
    int hop = nextHop[size_t(from * n + to)];
    if (hop < 0) return nullptr;
    return &edges[size_t(from)][hopEdge[size_t(from * n + to)]];
}

float Map::pathCost(int from, int to) const {
    int n = int(segs.size());
    if (from < 0 || to < 0 || from >= n || to >= n) return std::numeric_limits<float>::max();
    return dist[size_t(from * n + to)];
}

void Map::buildNav() {
    segs.clear(); edges.clear();
    segAt.assign(size_t(w * h), -1);
    for (int r = 2; r < h; r++) {
        int x = 0;
        while (x < w) {
            auto walk = [&](int cx) { return supportAt(cx, r) && bodyFree(*this, cx, r - 1); };
            if (!walk(x)) { x++; continue; }
            int x0 = x;
            while (x < w && walk(x)) x++;
            NavSeg s{r, x0, x - 1};
            int id = int(segs.size());
            segs.push_back(s);
            for (int cx = x0; cx <= x - 1; cx++) segAt[size_t((r - 1) * w + cx)] = int16_t(id);
        }
    }
    int n = int(segs.size());
    edges.assign(size_t(n), {});
    auto addEdge = [&](int a, int b, uint8_t kind, float tx, float lx, float cost) {
        if (a == b || b < 0) return;
        for (auto& e : edges[size_t(a)]) if (e.to == b) { if (cost < e.cost) e = {b, kind, tx, lx, cost}; return; }
        edges[size_t(a)].push_back({b, kind, tx, lx, cost});
    };
    auto fallTarget = [&](int cx, int fromRow) -> int {
        if (cx < 0 || cx >= w) return -1;
        for (int rr = fromRow; rr < h; rr++) {
            if (solidAt(cx, rr - 1)) return -1;
            int s = segAt[size_t((rr - 1) * w + cx)];
            if (s >= 0 && rr >= fromRow) return s;
        }
        return -1;
    };
    for (int a = 0; a < n; a++) {
        const NavSeg& A = segs[size_t(a)];
        // passos de um tile (subida automatica) e quedas nas pontas
        for (int dir = -1; dir <= 1; dir += 2) {
            int ex = dir > 0 ? A.x1 + 1 : A.x0 - 1;
            if (ex < 0 || ex >= w) continue;
            float edgePx = dir > 0 ? float((A.x1 + 1) * TILE) : float(A.x0 * TILE);
            // subida de um degrau
            int up = segAt[size_t(std::max(0, A.row - 2) * w + ex)];
            if (A.row - 2 >= 0 && up >= 0 && segs[size_t(up)].row == A.row - 1)
                addEdge(a, up, NE_WALK, edgePx - dir * 4.f, edgePx + dir * 6.f, 18);
            if (bodyFree(*this, ex, A.row - 1) && !supportAt(ex, A.row)) {
                int t = fallTarget(ex, A.row + 1);
                if (t >= 0) addEdge(a, t, NE_DROP, edgePx + dir * 2.f, edgePx + dir * 8.f, 10 + float(segs[size_t(t)].row - A.row) * 2);
            }
        }
        // atravessar plataforma para baixo
        for (int cx = A.x0; cx <= A.x1; cx++) {
            if (!platformAt(cx, A.row)) continue;
            int t = fallTarget(cx, A.row + 2);
            if (t >= 0) addEdge(a, t, NE_DROPTHROUGH, float(cx * TILE + TILE / 2), float(cx * TILE + TILE / 2), 14 + float(segs[size_t(t)].row - A.row) * 2);
        }
        // saltos
        for (int b = 0; b < n; b++) {
            if (b == a) continue;
            const NavSeg& B = segs[size_t(b)];
            int dy = A.row - B.row;  // positivo = B mais alto
            if (dy > 3 || dy < -6) continue;
            bool overlap = B.x0 <= A.x1 && B.x1 >= A.x0;
            if (overlap) {
                if (dy <= 0) continue;
                // pular atraves de plataforma de mao unica acima
                int ox0 = std::max(A.x0, B.x0), ox1 = std::min(A.x1, B.x1);
                int mid = (ox0 + ox1) / 2;
                if (!platformAt(mid, B.row)) continue;
                bool clear = true;
                for (int yy = B.row + 1; yy < A.row - 1; yy++) if (solidAt(mid, yy)) clear = false;
                if (!clear) continue;
                addEdge(a, b, NE_JUMP, float(mid * TILE + TILE / 2), float(mid * TILE + TILE / 2), 30 + dy * 6.f);
                continue;
            }
            int gap; float tx, lx;
            if (B.x0 > A.x1) { gap = B.x0 - A.x1 - 1; tx = float((A.x1 + 1) * TILE - 3); lx = float(B.x0 * TILE + 8); }
            else { gap = A.x0 - B.x1 - 1; tx = float(A.x0 * TILE + 3); lx = float((B.x1 + 1) * TILE - 8); }
            int maxGap = dy > 1 ? 3 : 4;
            if (gap < 0 || gap > maxGap) continue;
            if (gap == 0 && dy <= 1) continue;  // coberto por passo/queda
            // altura livre na decolagem e no pouso
            int tcx = clampi(int(tx) / TILE, 0, w - 1), lcx = clampi(int(lx) / TILE, 0, w - 1);
            bool clear = true;
            int top = std::min(A.row, B.row) - 4;
            for (int yy = std::max(0, top); yy < A.row - 1; yy++) if (solidAt(tcx, yy)) { clear = false; break; }
            for (int yy = std::max(0, top); yy < B.row - 1 && clear; yy++) if (solidAt(lcx, yy)) { clear = false; break; }
            if (!clear) continue;
            addEdge(a, b, NE_JUMP, tx, lx, 26 + float(gap * TILE) + std::max(0, dy) * 6.f);
        }
    }
    // portais (ida e volta) e geiseres
    for (auto& p : portals) {
        int sa = segmentBelow(p.a.x, p.a.y), sb = segmentBelow(p.b.x, p.b.y);
        if (sa >= 0 && sb >= 0) { addEdge(sa, sb, NE_PORTAL, p.a.x, p.b.x, 24); addEdge(sb, sa, NE_PORTAL, p.b.x, p.a.x, 24); }
    }
    for (auto& p : pads) {
        int sa = segmentBelow(p.at.x, p.at.y), sb = segmentBelow(p.to.x, p.to.y);
        if (sa >= 0 && sb >= 0) addEdge(sa, sb, NE_LAUNCH, p.at.x, p.to.x, 20);
    }
    // caminhos minimos a partir de cada segmento (Dijkstra); custo dentro do segmento aproximado
    nextHop.assign(size_t(n * n), -1);
    hopEdge.assign(size_t(n * n), 0);
    dist.assign(size_t(n * n), std::numeric_limits<float>::max());
    const size_t nn = size_t(n);
    std::vector<float> d(nn);
    std::vector<int> first(nn), firstEdge(nn);
    std::vector<float> posX(nn);
    for (int s = 0; s < n; s++) {
        std::fill(d.begin(), d.end(), std::numeric_limits<float>::max());
        std::fill(first.begin(), first.end(), -1);
        using QE = std::pair<float, int>;
        std::priority_queue<QE, std::vector<QE>, std::greater<QE>> pq;
        d[size_t(s)] = 0;
        posX[size_t(s)] = float((segs[size_t(s)].x0 + segs[size_t(s)].x1 + 1) * TILE) * 0.5f;
        pq.push({0, s});
        while (!pq.empty()) {
            auto [cd, u] = pq.top(); pq.pop();
            if (cd > d[size_t(u)]) continue;
            for (size_t ei = 0; ei < edges[size_t(u)].size(); ei++) {
                const NavEdge& e = edges[size_t(u)][ei];
                float walk = absf(posX[size_t(u)] - e.takeoffX);
                float nd = cd + walk + e.cost;
                if (nd < d[size_t(e.to)]) {
                    d[size_t(e.to)] = nd;
                    posX[size_t(e.to)] = e.landX;
                    first[size_t(e.to)] = u == s ? e.to : first[size_t(u)];
                    firstEdge[size_t(e.to)] = u == s ? int(ei) : firstEdge[size_t(u)];
                    pq.push({nd, e.to});
                }
            }
        }
        for (int t = 0; t < n; t++) {
            dist[size_t(s * n + t)] = d[size_t(t)];
            if (t != s && first[size_t(t)] >= 0) {
                nextHop[size_t(s * n + t)] = int16_t(first[size_t(t)]);
                hopEdge[size_t(s * n + t)] = uint16_t(firstEdge[size_t(t)]);
            }
        }
    }
}
