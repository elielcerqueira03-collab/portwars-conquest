// PortWars: Conquest - camada de desenho sobre SDL_Renderer (mundo 320x240 ampliado 2x, interface em 640x480)
#pragma once
#include <SDL.h>

#include <string>
#include <vector>

#include "../game/balance.h"

// Largura da interface/mundo: 640x480 (4:3) no PC e portateis; no Switch (ou com PW_WIDE=1 no PC) a tela e 16:9
// (854x480, mundo 427x240): o mapa mostra mais dos lados e o HUD vai para as bordas. A altura nao muda.
// Definidas uma vez em Gfx::configureAspect(), antes de qualquer desenho.
inline int UI_W = 640;
constexpr int UI_H = 480;                   // resolucao fisica / interface
inline int VIEW_W = 320;
inline int VIEW_H = 240;                    // resolucao logica do mundo (ampliado WORLD_TO_UI vezes para a interface)
constexpr int UI_BASE_W = 640;              // largura para a qual os menus foram desenhados
inline int UI_OX = 0;                       // deslocamento horizontal para centralizar um layout de 640 numa tela mais larga
inline int DRAW_OX = 0;                     // deslocamento aplicado a todo desenho (= UI_OX dentro de beginCentered)
// fundos de tela cheia desenhados de dentro de uma tela centralizada (cobrem tambem as laterais)
inline int fullX() { return -DRAW_OX; }
inline int fullW() { return UI_W + 2 * DRAW_OX; }
constexpr int BG_W = 320, BG_H = 240;       // tamanho das imagens de fundo (desenhadas ampliadas para VIEW)
inline float WORLD_TO_UI = 2.f;     // mundo -> interface: 2x; no PC de tela larga 2,5x (camera mais perto)
inline int UI_SS = 1;               // superamostragem do alvo do quadro (2 = cada pixel do mundo vira 5 exatos)

// Layout das folhas geradas por tools/gen_assets.py (manter sincronizado)
enum HeroFrame { HF_IDLE0, HF_IDLE1, HF_RUN0, HF_RUN1, HF_RUN2, HF_RUN3, HF_JUMP, HF_FALL, HF_ATK0, HF_ATK1, HF_ATK2,
                 HF_CAST0, HF_CAST1, HF_BLOCK, HF_HURT, HF_DEAD0, HF_DEAD1, HF_ROLL };
// folha heroes32.png (tools/art/hero_anim.py): 41 quadros de 32x32
enum HeroFrame32 { H2_IDLE = 0, H2_RUN = 4, H2_JUMP = 10, H2_APEX, H2_FALL, H2_LAND, H2_ATKA = 14, H2_ATKB = 18, H2_HEAVY = 22,
                   H2_CAST = 25, H2_BLOCK = 29, H2_HURT = 30, H2_DEAD = 32, H2_ROLL = 35, H2_WALL = 39, H2_DASH = 40,
                   // quadros extras (folha com 48 colunas): preparacao do pulo, derrapagem, virada, arranque,
                   // renascimento (2) e vitoria
                   H2_PREJUMP = 41, H2_SKID, H2_TURN, H2_RUNSTART, H2_RESPAWN0, H2_RESPAWN1, H2_VICTORY, H2_COUNT_EXT,
                   // animacao v2 (folhas com 57 colunas): antecipacao/borrao dos golpes, golpe aereo, dor no ar, corpo voando
                   H2_ATKA_ANTIC = 48, H2_ATKA_SMEAR, H2_ATKB_ANTIC, H2_ATKB_SMEAR, H2_HEAVY_ANTIC, H2_HEAVY_SMEAR,
                   H2_AIR_SLASH, H2_HURT_AIR, H2_DEAD_FLY, H2_AIR_ANTIC, H2_AIR_FOLLOW, H2_COUNT_V2 };
enum HeroAirFrame { HA_CAST_WIND, HA_CAST_RELEASE, HA_CAST_FOLLOW, HA_SHOOT_WIND, HA_SHOOT, HA_ULT_CHARGE, HA_ULT, HA_COUNT };
enum UnitFrame { UF_IDLE0, UF_IDLE1, UF_WALK0, UF_WALK1, UF_WALK2, UF_WALK3, UF_ATK0, UF_ATK1, UF_ATK2, UF_HURT, UF_DEAD };
enum DecorIdx { DC_TREE, DC_PINE, DC_BUSH, DC_ROCK, DC_BANNER, DC_TORCH = 8, DC_MUSHROOM = 12, DC_COLUMN, DC_ARCH, DC_STATUE,
                DC_GRASS, DC_FENCE, DC_CRATE, DC_SIGN };
enum FxIdx { FX_SPARK, FX_DUST, FX_STAR, FX_SMOKE, FX_FIRE, FX_ICE, FX_HEAL, FX_CHIP, FX_COIN };
enum IconIdx {
    IC_GOLD, IC_SUPPLIES, IC_HEART, IC_SKULL, IC_SWORD, IC_FLAG, IC_CASTLE, IC_CLOCK,
    IC_CLASS0 = 8, IC_AB0 = 72, IC_UNIT0 = 32, IC_ST0 = 38, IC_CMD0 = 46,
    IC_LOCK = 50, IC_STAR, IC_WIFI, IC_BOT, IC_CROWN, IC_CAPE, IC_PLUME, IC_SHIELD,
    IC_HERO0 = 64, IC_ICON_COUNT = 128
};

struct Color { uint8_t r = 255, g = 255, b = 255, a = 255; };
inline Color rgba(int r, int g, int b, int a = 255) { return Color{uint8_t(r), uint8_t(g), uint8_t(b), uint8_t(a)}; }
Color teamColor(int team, int shade = 0);   // shade: 0 normal, 1 claro, 2 escuro
Color heroColor(int cls, int shade = 0);

enum class Align { Left, Center, Right };

// Celulas de 48x48 da folha assets/ui/ui_kit.png (gerada por tools/art/ui_art.py)
enum UiKitIdx {
    UK_CORNER_TL, UK_CORNER_TR, UK_CORNER_BL, UK_CORNER_BR,
    UK_MARKER, UK_ARROW_R, UK_ARROW_L, UK_TOGGLE_OFF, UK_TOGGLE_ON,
    UK_SLIDER_TRACK, UK_SLIDER_KNOB, UK_MODE_CASTLE, UK_MODE_DUEL, UK_MODE_FFA,
    UK_MODE_COOP, UK_MODE_TRAINING, UK_SPARK, UK_KEY_A, UK_KEY_B, UK_KEY_L,
    UK_CHECK, UK_LOCK
};

struct UiGlyph { int x = 0, y = 0, w = 0, h = 0, adv = 0, yoff = 0; };   // yoff: deslocamento a partir do topo das maiusculas
struct UiFontData {
    std::vector<UiGlyph> glyphs;
    int lineHeight = 12, baseline = 9;
    int scale = 1;   // supersampling: a folha tem 'scale' vezes a resolucao da interface (fica nitida na janela ampliada)
};

class Gfx {
public:
    bool init(const std::string& baseDir, bool fullscreen, bool vsync, std::string& err, bool fixedSize = false);
    void shutdown();
    SDL_Renderer* r() const { return ren_; }
    SDL_Window* window() const { return win_; }
    void requestWindowShot(const std::string& p) { windowShot_ = p; }   // captura no proximo present (o que aparece na janela)
    bool saveBackbuffer(const std::string& path);
    void setScaleFill(bool fill);   // Video: Inteira/Preencher
    // tela larga (16:9): ligada no Switch ou com PW_WIDE=1; chamada no inicio de init()
    static void configureAspect();
    static bool wide() { return UI_OX > 0; }   // vale tambem dentro de beginCentered (onde UI_W = 640)
    // telas desenhadas para 640x480 (menus, pausa, resultados): numa tela larga ficam numa janela
    // centralizada, com UI_W = 640 la dentro; o fundo deve ser pintado antes, na largura toda
    void beginCentered();
    void endCentered();
    void dimSides(Color c);   // pinta so as faixas laterais da tela larga (fora da janela centralizada)
    bool scaleFill() const { return scaleFill_; }
#ifdef __SWITCH__
    bool useTarget() const { return true; }        // Switch: sempre desenha no alvo 640x480 e amplia no present
#else
    bool useTarget() const { return scaleFill_ || UI_SS > 1; }
#endif

    void windowToUi(int wx, int wy, int& ux, int& uy) const;   // ponto da janela (mouse) -> interface
    void beginFrame();             // prepara o alvo do quadro (uiTarget_ no modo Preencher)
    void beginWorld();             // desenha no alvo 320x240
    void endWorld(int shakeX, int shakeY);   // copia o mundo ampliado para a tela
    void present();                // copia o alvo intermediario para a tela (Preencher) ou apresenta
    bool screenshot(const std::string& path);

    // primitivas (no alvo atual)
    void fill(int x, int y, int w, int h, Color c);
    void frame(int x, int y, int w, int h, Color c);
    void sprite(SDL_Texture* t, int sx, int sy, int sw, int sh, int dx, int dy, bool flip = false, Uint8 alpha = 255,
                Color tint = Color{}, double angle = 0, int dw = 0, int dh = 0);
    void flash(SDL_Texture* t, int sx, int sy, int sw, int sh, int dx, int dy, bool flip, Uint8 amount,
               double angle = 0, int dw = 0, int dh = 0);   // clarao branco (mesmo giro/tamanho do sprite)

    // texto UTF-8 com a fonte bitmap (escala inteira)
    int text(int x, int y, const std::string& s, int scale = 2, Color c = Color{}, Align a = Align::Left, bool shadow = true);
    int textWidth(const std::string& s, int scale = 2) const;
    // fonte de interface nova (largura variavel, acentos completos). size: 0 corpo, 1 titulo.
    int textUi(int x, int y, const std::string& s, int size = 0, Color c = Color{}, Align a = Align::Left, bool shadow = true);
    int textUiWidth(const std::string& s, int size = 0) const;
    int textUiOutline(int x, int y, const std::string& s, int size = 0, Color c = Color{}, Align a = Align::Left,
                      Color ol = rgba(8, 6, 16, 230));
    void uiKit(int idx, int x, int y, Uint8 alpha = 255, Color tint = Color{});
    // cortina diagonal das transicoes de tela: t em [0,1] (0/1 = sem cortina, 0.5 = tela coberta)
    void transitionCurtain(float t, Color c = rgba(15, 11, 36, 255));
    void icon(int idx, int x, int y, int scale = 2, Uint8 alpha = 255, Color tint = Color{});
    void panel(int x, int y, int w, int h, Color fillC = rgba(20, 18, 34, 220), Color border = rgba(220, 200, 150));
    // vetor (SDL_RenderGeometry, sem nova dependencia): gradiente vertical, cantos arredondados, moldura arredondada
    void gradient(int x, int y, int w, int h, Color top, Color bottom);
    void fillRounded(int x, int y, int w, int h, int r, Color c);
    void frameRounded(int x, int y, int w, int h, int r, int thick, Color c);
    // sombra suave arredondada sob um painel
    void shadowRounded(int x, int y, int w, int h, int r, int blur, Uint8 alpha);
    // HUD moderno: barra inclinada (paralelogramo; skew > 0 inclina o topo para a direita), texto com
    // contorno escuro e icones de 24 px (hud_icons.png; sem a folha usa os icones antigos)
    void skewBar(int x, int y, int w, int h, int skew, Color c);
    int textOutline(int x, int y, const std::string& s, int scale = 1, Color c = Color{}, Align a = Align::Left, Color ol = rgba(8, 6, 16, 230));
    void itemIcon(int item, int x, int y, int size = 24, Uint8 alpha = 255);
    SDL_Texture* items = nullptr;
    void hudIcon(int idx, int x, int y, int size = 24, Uint8 alpha = 255, Color tint = Color{});
    void glow(int cx, int cy, int r, Color c, Uint8 alpha);

    SDL_Texture* heroes = nullptr, * units = nullptr, * structs = nullptr, * tiles = nullptr, * decor = nullptr,
               * flags = nullptr, * proj = nullptr, * fx = nullptr, * icons = nullptr, * font = nullptr;
    SDL_Texture* boss = nullptr;   // Colosso de Basalto: 6 quadros 48x56 (opcional)
    SDL_Texture* portraits[CL_COUNT] = {};
    SDL_Texture* emblems[CL_COUNT] = {};
    SDL_Texture* bg[4][4] = {};   // tema x camada
    SDL_Texture* heroes32 = nullptr;
    // herois v3 (tools/art/hero_v3.py): folha propria por heroi, celulas 40x40, 48 quadros, 1 linha por equipe
    SDL_Texture* heroSkin(int cls, int skin, bool air = false);   // folha na cor escolhida (0 = original)
    void freeSkins();
    SDL_Texture* skinTex_[CL_COUNT][5][2] = {};
    bool skinTried_[CL_COUNT][5][2] = {};
    SDL_Texture* heroesV3[CL_COUNT] = {};
    SDL_Texture* landmarks = nullptr;        // marco de cada mapa (tools/art/landmarks.py), celulas de 192x176
    SDL_Texture* heroesAir[CL_COUNT] = {};   // poderes usados no ar (tools/art/hero_air.py), opcional: colunas HeroAirFrame
    int heroesV3Cell[CL_COUNT] = {};      // lado da celula de cada folha v3 (altura da folha / 4 equipes)
    SDL_Texture* splash[CL_COUNT] = {};   // arte de menu (heroes/<id>/splash.png), opcional
    SDL_Texture* abilityIcons = nullptr;   // icones das habilidades v2 (32x32: colunas = habilidade, linhas = heroi), opcional
    void abilityIcon(int cls, int ab, int x, int y, int size, Uint8 alpha = 255);   // usa a folha nova ou cai no icone antigo
    SDL_Texture* hudIcons = nullptr;   // icones modernos do HUD (24x24, opcional)   // herois reanimados: 41 quadros 32x32 (opcional; sem ele usa heroes)
    SDL_Texture* vfx = nullptr, * vfxAdd = nullptr;   // efeitos de combate (mesma folha, normal e aditiva)
    SDL_Texture* sanctLook[4] = {}, * decorLook[4] = {};   // cara de cada mapa: vale, floresta, ruinas, arena (opcionais)
    SDL_Texture* sanct = nullptr, * decor2 = nullptr, * creatures = nullptr, * gadgets = nullptr, * light = nullptr;   // Santuario (opcionais)
    SDL_Texture* worldTarget = nullptr;
    SDL_Texture* white = nullptr;
    SDL_Texture* uiFontTex[2] = {};      // corpo e titulo
    SDL_Texture* uiKitTex = nullptr, * logo = nullptr, * glassCard = nullptr;
    SDL_Texture* skyStrip = nullptr;   // cor de cada linha do ceu do titulo (laterais da tela larga)
    SDL_Texture* titleSky = nullptr, * titleMountains = nullptr, * titleCastle = nullptr,
               * titleForest = nullptr, * titleForeground = nullptr, * titleWindows = nullptr;

private:
    SDL_Texture* load(const std::string& path, std::string& err);
    int glyph(uint32_t cp) const;
    bool loadUiFont(const std::string& name, UiFontData& out, std::string& err);
    const UiGlyph& uiGlyph(uint32_t cp, int size) const;
    SDL_Window* win_ = nullptr;
    SDL_Renderer* ren_ = nullptr;
    std::string base_;
    std::vector<uint32_t> chars_;
    int cw_ = 6, ch_ = 11, adv_ = 6;
    UiFontData uiFonts_[2];
    bool scaleFill_ = false;
    std::string windowShot_;
    int centeredDepth_ = 0, savedUiW_ = 0;
    SDL_Texture* sharp_ = nullptr;   // alvo 2x da ampliacao nitida (modo Preencher)
    SDL_Texture* uiTarget_ = nullptr;   // alvo intermediario para modo Preencher
};

uint32_t nextCodepoint(const std::string& s, size_t& i);
int themeIndex(const std::string& theme);
