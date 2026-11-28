// PortWars: Conquest - mapa em tiles carregado de JSON, com grafo de navegacao
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "../core/math.h"

constexpr int TILE = 16;

enum TileType : uint8_t { T_EMPTY = 0, T_DIRT, T_STONE, T_PLATFORM, T_BRIDGE, T_ROCK, T_WOOD };

struct CastleDef {
    int team = 0;
    float x1 = 0, x2 = 0;               // limites horizontais (pixels) da area do castelo
    Vec2 core, spawn, barracks;          // posicoes dos pes (pixels)
    std::vector<Vec2> gates, towers;
    int facing = 1;                      // direcao do inimigo principal
};

struct BuildSpot {
    Vec2 pos;
    int flag = -1;       // indice da bandeira que controla o ponto (-1 = castelo)
    int team = -1;       // castelo dono (se flag == -1)
    bool castle = false; // permite portao reforcado
};

struct Decor { std::string type; Vec2 pos; };

// Segmento de piso continuo (para navegacao)
struct NavSeg { int row; int x0, x1; };  // row = linha do tile de apoio; celulas x0..x1 andaveis
enum NavEdgeKind : uint8_t { NE_WALK, NE_JUMP, NE_DROP, NE_DROPTHROUGH };
struct NavEdge { int to; uint8_t kind; float takeoffX; float landX; float cost; };

struct Map {
    std::string id, nameKey, theme;
    std::vector<std::string> modes;
    int w = 0, h = 0;
    std::vector<uint8_t> tiles;
    std::vector<CastleDef> castles;
    std::vector<Vec2> flags;
    std::vector<BuildSpot> spots;
    std::vector<Decor> decor;
    bool advancedRespawn = false;

    // navegacao
    std::vector<NavSeg> segs;
    std::vector<std::vector<NavEdge>> edges;
    std::vector<int16_t> segAt;     // celula (x + y*w) -> segmento cujo apoio e a linha y+1
    std::vector<int16_t> nextHop;   // segs x segs
    std::vector<uint16_t> hopEdge;  // indice da aresta usada
    std::vector<float> dist;        // custo do caminho

    float pixelW() const { return float(w * TILE); }
    float pixelH() const { return float(h * TILE); }
    uint8_t at(int cx, int cy) const {
        if (cx < 0 || cx >= w) return T_STONE;
        if (cy < 0) return T_EMPTY;
        if (cy >= h) return T_STONE;
        return tiles[size_t(cy * w + cx)];
    }
    static bool isSolid(uint8_t t) { return t == T_DIRT || t == T_STONE || t == T_ROCK || t == T_WOOD; }
    static bool isPlatform(uint8_t t) { return t == T_PLATFORM || t == T_BRIDGE; }
    bool solidAt(int cx, int cy) const { return isSolid(at(cx, cy)); }
    bool platformAt(int cx, int cy) const { return isPlatform(at(cx, cy)); }
    bool supportAt(int cx, int cy) const { uint8_t t = at(cx, cy); return isSolid(t) || isPlatform(t); }
    bool supportsMode(const std::string& mode) const;

    // Segmento em que um corpo com os pes em (x, y) esta apoiado (ou -1)
    int segmentAt(float x, float y) const;
    // Segmento mais proximo abaixo de um ponto
    int segmentBelow(float x, float y) const;
    // Altura (y dos pes) do chao abaixo de um ponto
    float groundBelow(float x, float y) const;
    const NavEdge* nextEdge(int from, int to) const;
    float pathCost(int from, int to) const;

    void buildNav();
};

bool loadMap(const std::string& path, Map& out, std::string& err);
std::vector<std::string> listMapFiles(const std::string& baseDir);
