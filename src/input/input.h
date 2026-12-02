// PortWars: Conquest - controles: SDL GameController, joystick generico e teclado (desktop)
#pragma once
#include <SDL.h>

#include <string>
#include <vector>

#include "../save/save.h"

// teclado: setas + QWED (padrao) ou WASD + mouse (Settings::wasd)
const char* keyLabel(GameAction a);   // nome da tecla do teclado para a acao

// Botoes logicos do aparelho
enum Pad { P_UP, P_DOWN, P_LEFT, P_RIGHT, P_A, P_B, P_X, P_Y, P_L1, P_R1, P_L2, P_R2, P_START, P_SELECT, P_COUNT };

class Input {
public:
    void init(const Settings* st);
    void beginFrame();
    void inject(Pad p) { pressed_[p] = true; }   // clique/toque vira botao neste quadro (menus)
    void debugClick(int x, int y) { mx_ = x; my_ = y; mClick_[0] = mouseMoved_ = true; mouseIdle_ = 0; }
    void consume(Pad p) { pressed_[p] = repeatFire_[p] = false; }
    // mouse e toque, em coordenadas da janela (Gfx::windowToUi converte)
    int mouseX() const { return mx_; }
    int mouseY() const { return my_; }
    bool mouseMoved() const { return mouseMoved_; }
    bool mouseClick(int b) const { return b >= 0 && b < 3 && mClick_[b]; }   // 0 esquerdo 1 direito 2 meio (neste quadro)
    int wheel() const { return wheel_; }
    float mouseIdle() const { return mouseIdle_; }   // segundos desde o ultimo movimento ou clique
    struct Finger { SDL_FingerID id = 0; float x = 0, y = 0, sx = 0, sy = 0; bool fresh = false, up = false; };   // x,y de 0 a 1 na janela
    const std::vector<Finger>& fingers() const { return fingers_; }
    bool usingTouch() const { return touchLast_; }
    const std::string& typed() const { return typed_; }   // texto digitado no teclado fisico neste quadro
    bool typedEnter() const { return enter_; }
    bool typedEscape() const { return escape_; }
    bool typedErase() const { return erase_; }
    // botoes de toque na partida (App::updateTouch)
    void touchAction(GameAction a, bool held);
    void touchAxis(float x, float y) { tax_ = x; tay_ = y; }
    void clearTouch();
    void event(const SDL_Event& e);
    void endFrame(float dt);

    bool held(Pad p) const { return held_[p]; }
    bool pressed(Pad p) const { return pressed_[p]; }
    bool repeat(Pad p) const { return pressed_[p] || repeatFire_[p]; }   // com repeticao para menus
    float axisX() const { return ax_; }
    float axisY() const { return ay_; }
    float rightX() const { return rx_; }
    bool quitRequested() const { return quit_; }
    bool hotkeyExit() const { return held_[P_START] && held_[P_SELECT]; }
    int lastRawButton() const { return lastRaw_; }      // para remapeamento (codigo de Settings::buttons)
    void clearRaw() { lastRaw_ = -1; }
    bool usingKeyboard() const { return keyboardLast_; }
    int controllers() const { return int(pads_.size() + joys_.size()); }

    // estado de jogo: acao -> segurada/apertada (respeita o remapeamento)
    bool actionHeld(GameAction a) const;
    bool actionPressed(GameAction a) const;
    bool dashDoubleTap() const { return dashTap_; }   // toque duplo em esquerda/direita (0.22 s)

    // mostra teclas do teclado no HUD (ultimo dispositivo usado foi o teclado ou nao ha controle)
    bool showKeyboard() const { return keyboardLast_ || controllers() == 0; }

    // um controle foi desconectado ou a janela perdeu o foco desde a ultima consulta (pausa automatica)
    bool takeFocusLost() { bool v = focusLost_; focusLost_ = false; return v; }

    void rumble(float strength, int ms);   // vibracao do primeiro controle (SDL_GameControllerRumble)

private:
    void releaseAll();   // solta todos os botoes (evita botao "preso" ao desconectar ou perder o foco)
    bool focusLost_ = false;
    void updateKeys();
    bool kbHeld_[GA_COUNT] = {}, kbPressed_[GA_COUNT] = {};
    void open(int index);
    void setRaw(int code, bool down);
    const Settings* st_ = nullptr;
    bool held_[P_COUNT] = {}, pressed_[P_COUNT] = {}, prevHeld_[P_COUNT] = {}, repeatFire_[P_COUNT] = {};
    float repeatT_[P_COUNT] = {};
    bool rawHeld_[128] = {}, rawPressed_[128] = {};
    bool keyHeld_[P_COUNT] = {};
    float ax_ = 0, ay_ = 0, rx_ = 0;
    bool quit_ = false, keyboardLast_ = false;
    int lastRaw_ = -1;
    float dashTapT_ = -1.f;
    int dashTapDir_ = 0;
    bool dashTap_ = false;
    int mx_ = 0, my_ = 0, wheel_ = 0;
    bool mouseMoved_ = false, mClick_[3] = {}, mHeld_[3] = {};
    float mouseIdle_ = 99.f;
    std::vector<Finger> fingers_;
    bool touchLast_ = false, enter_ = false, escape_ = false, erase_ = false;
    std::string typed_;
    bool tHeld_[GA_COUNT] = {}, tPressed_[GA_COUNT] = {};
    float tax_ = 0, tay_ = 0;
    std::vector<SDL_GameController*> pads_;
    std::vector<SDL_Joystick*> joys_;
};
