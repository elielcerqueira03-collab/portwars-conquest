// PortWars: Conquest - mapa em tiles carregado de JSON, com grafo de navegacao
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "../core/math.h"

constexpr int TILE = 16;

enum TileType : uint8_t { T_EMPTY = 0, T_DIRT, T_STONE, T_PLATFORM, T_BRIDGE, T_ROCK, T_WOOD, T_TRAP };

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

// Elementos especiais do mapa
struct PortalDef { Vec2 a, b; };                    // par ligado (entra com CIMA em qualquer ponta)
struct PadDef { Vec2 at, to; float vx = 0, vy = 0; };  // geiser: lanca os pes de 'at' ate 'to'
struct TrapDef { int row = 0, x0 = 0, x1 = 0; Vec2 lever; };  // alcapao (tiles 'T') e alavanca
struct CampDef { std::string type; Vec2 at; int typeIdx = -1; };

// Segmento de piso continuo (para navegacao)
struct NavSeg { int row; int x0, x1; };  // row = linha do tile de apoio; celulas x0..x1 andaveis
enum NavEdgeKind : uint8_t { NE_WALK, NE_JUMP, NE_DROP, NE_DROPTHROUGH, NE_PORTAL, NE_LAUNCH };
struct NavEdge { int to; uint8_t kind; float takeoffX; float landX; float cost; };

struct Map {
    std::string id, nameKey, theme;
    std::vector<std::string> modes;
    int w = 0, h = 0;
    std::vector<uint8_t> tiles;
    std::vector<CastleDef> castles;
    std::vector<Vec2> flags;
    Vec2 boss;              // arena do boss neutro (pes do Colosso)
    bool hasBoss = false;
    std::vector<BuildSpot> spots;
    std::vector<Decor> decor;
    bool advancedRespawn = false;
    int unitCap = 0;                             // limite de tropas proprio do mapa (0 = balance.json)
    int laneCap = 0;                             // tropas de onda por rota (0 = sem limite)
    float structHpMult = 1.f;                    // vida de portoes, torres e nucleo neste mapa
    std::string tileset;                         // "" = tiles classicos; "sanctuary" = autotile novo
    std::vector<uint8_t> back;                   // parede de fundo (0 nada, 1 caverna, 2 tijolo, 3 madeira)
    std::vector<uint8_t> water;                  // agua decorativa (1 superficie, 2 funda, 3 cachoeira)
    std::vector<std::vector<Vec2>> lanes;        // rotas das tropas (pontos da esquerda para a direita)
    float flagBand() const { return castles.size() > 2 ? -1.f : lanes.empty() ? 0.f : 96.f; }   // regra de ordem das bandeiras
    std::vector<PortalDef> portals;
    std::vector<PadDef> pads;
    std::vector<TrapDef> traps;
    std::vector<int8_t> trapOf;                  // celula -> indice do alcapao (-1)
    mutable uint8_t trapOpen[8] = {0, 0, 0, 0, 0, 0, 0, 0};   // estado dos alcapoes (copiado da partida/retrato)
    void setTraps(const uint8_t* st) const { for (int i = 0; i < 8; i++) trapOpen[i] = st[i]; }
    std::vector<CampDef> camps;

    // navegacao
    std::vector<NavSeg> segs;
    std::vector<std::vector<NavEdge>> edges;
    std::vector<int16_t> segAt;     // celula (x + y*w) -> segmento cujo apoio e a linha y+1
    std::vector<float> dist;        // custo do caminho

    float pixelW() const { return float(w * TILE); }
    float pixelH() const { return float(h * TILE); }
    uint8_t at(int cx, int cy) const {
        if (cx < 0 || cx >= w) return T_STONE;
        if (cy < 0) return T_EMPTY;
        if (cy >= h) return T_STONE;
        uint8_t t = tiles[size_t(cy * w + cx)];
        if (t == T_TRAP && trapOpen[trapOf[size_t(cy * w + cx)] & 7]) return T_EMPTY;
        return t;
    }
    uint8_t raw(int cx, int cy) const { return (cx < 0 || cy < 0 || cx >= w || cy >= h) ? T_STONE : tiles[size_t(cy * w + cx)]; }
    uint8_t backAt(int cx, int cy) const { return (back.empty() || cx < 0 || cy < 0 || cx >= w || cy >= h) ? 0 : back[size_t(cy * w + cx)]; }
    uint8_t waterAt(int cx, int cy) const { return (water.empty() || cx < 0 || cy < 0 || cx >= w || cy >= h) ? 0 : water[size_t(cy * w + cx)]; }
    static bool isSolid(uint8_t t) { return t == T_DIRT || t == T_STONE || t == T_ROCK || t == T_WOOD; }
    static bool isPlatform(uint8_t t) { return t == T_PLATFORM || t == T_BRIDGE || t == T_TRAP; }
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
    std::vector<float> edgeDist;    // arestas x segs: custo exato a partir do pouso de cada aresta ate cada segmento
    std::vector<int> edgeBase;      // primeira aresta de cada segmento em edgeDist
    // melhor saida do segmento para quem esta em x e quer chegar em gx (mesma escolha, espelhada, nos dois lados do mapa)
    const NavEdge* nextEdge(int from, int to, float x, float gx, float* cost = nullptr) const;
    float pathCost(int from, int to) const;

    void buildNav();
};

bool loadMap(const std::string& path, Map& out, std::string& err);
std::vector<std::string> listMapFiles(const std::string& baseDir);
