#include "input.h"

#include <algorithm>
#include <cmath>

#include "../core/log.h"

// codigos "crus" usados no remapeamento: botoes do SDL_GameController (0..20) e gatilhos (100, 101)
static constexpr int RAW_LT = 100, RAW_RT = 101;

static int rawSlot(int code) { return code == RAW_LT ? 120 : code == RAW_RT ? 121 : (code >= 0 && code < 100 ? code : 127); }

void Input::init(const Settings* st) {
    st_ = st;
    SDL_GameControllerEventState(SDL_ENABLE);
    SDL_JoystickEventState(SDL_ENABLE);
    for (int i = 0; i < SDL_NumJoysticks(); i++) open(i);
}

void Input::open(int index) {
    if (SDL_IsGameController(index)) {
        SDL_GameController* c = SDL_GameControllerOpen(index);
        if (c) { pads_.push_back(c); logInfo("controle: %s", SDL_GameControllerName(c)); return; }
    }
    SDL_Joystick* j = SDL_JoystickOpen(index);
    if (j) { joys_.push_back(j); logInfo("joystick sem mapeamento (modo generico): %s", SDL_JoystickName(j)); }
}

void Input::releaseAll() {
    for (int i = 0; i < 3; i++) mHeld_[i] = false;
    fingers_.clear();
    clearTouch();
    for (int i = 0; i < 128; i++) rawHeld_[i] = false;
    for (int p = 0; p < P_COUNT; p++) keyHeld_[p] = false;
}

void Input::beginFrame() {
    for (int i = 0; i < 128; i++) rawPressed_[i] = false;
    dashTap_ = false;
    for (int i = 0; i < 3; i++) mClick_[i] = false;
    mouseMoved_ = enter_ = escape_ = erase_ = false;
    wheel_ = 0;
    typed_.clear();
    // dedo levantado vive um quadro a mais: um toque muito curto tambem conta
    fingers_.erase(std::remove_if(fingers_.begin(), fingers_.end(), [](const Finger& f) { return f.up; }), fingers_.end());
    for (auto& f : fingers_) f.fresh = false;
}

void Input::clearTouch() {
    for (int a = 0; a < GA_COUNT; a++) tHeld_[a] = tPressed_[a] = false;
    tax_ = tay_ = 0;
}

void Input::touchAction(GameAction a, bool h) {
    tPressed_[a] = h && !tHeld_[a];
    tHeld_[a] = h;
}

void Input::setRaw(int code, bool down) {
    int s = rawSlot(code);
    if (down && !rawHeld_[s]) { rawPressed_[s] = true; lastRaw_ = code; }
    rawHeld_[s] = down;
    keyboardLast_ = false;
    touchLast_ = false;
}

void Input::event(const SDL_Event& e) {
    switch (e.type) {
        case SDL_QUIT: quit_ = true; break;
        case SDL_CONTROLLERDEVICEADDED: {
            bool known = false;
            for (auto* p : pads_) if (SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(p)) == SDL_JoystickGetDeviceInstanceID(e.cdevice.which)) known = true;
            if (!known) open(e.cdevice.which);
            break;
        }
        case SDL_CONTROLLERDEVICEREMOVED:
            for (size_t i = 0; i < pads_.size(); i++)
                if (SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(pads_[i])) == e.cdevice.which) {
                    SDL_GameControllerClose(pads_[i]); pads_.erase(pads_.begin() + long(i));
                    logInfo("controle desconectado");
                    releaseAll(); focusLost_ = true;
                    break;
                }
            break;
        case SDL_JOYDEVICEADDED: {
            // joystick sem mapeamento de GameController (os mapeados chegam por CONTROLLERDEVICEADDED)
            if (SDL_IsGameController(e.jdevice.which)) break;
            bool known = false;
            for (auto* j : joys_) if (SDL_JoystickInstanceID(j) == SDL_JoystickGetDeviceInstanceID(e.jdevice.which)) known = true;
            if (!known) open(e.jdevice.which);
            break;
        }
        case SDL_JOYDEVICEREMOVED:
            for (size_t i = 0; i < joys_.size(); i++)
                if (SDL_JoystickInstanceID(joys_[i]) == e.jdevice.which) {
                    SDL_JoystickClose(joys_[i]); joys_.erase(joys_.begin() + long(i));
                    logInfo("joystick desconectado");
                    releaseAll(); focusLost_ = true;
                    break;
                }
            break;
        case SDL_WINDOWEVENT:
            if (e.window.event == SDL_WINDOWEVENT_FOCUS_LOST) { releaseAll(); focusLost_ = true; }
            break;
        case SDL_CONTROLLERBUTTONDOWN: case SDL_CONTROLLERBUTTONUP:
            setRaw(e.cbutton.button, e.type == SDL_CONTROLLERBUTTONDOWN);
            break;
        case SDL_CONTROLLERAXISMOTION:
            if (e.caxis.axis == SDL_CONTROLLER_AXIS_TRIGGERLEFT) setRaw(RAW_LT, e.caxis.value > 12000);
            if (e.caxis.axis == SDL_CONTROLLER_AXIS_TRIGGERRIGHT) setRaw(RAW_RT, e.caxis.value > 12000);
            break;
        case SDL_JOYBUTTONDOWN: case SDL_JOYBUTTONUP: {
            // so para joysticks sem mapeamento: ordem comum A,B,X,Y,L1,R1,Select,Start,L2,R2
            bool generic = false;
            for (auto* j : joys_) if (SDL_JoystickInstanceID(j) == e.jbutton.which) generic = true;
            if (!generic) break;
            static const int map[] = {SDL_CONTROLLER_BUTTON_A, SDL_CONTROLLER_BUTTON_B, SDL_CONTROLLER_BUTTON_X, SDL_CONTROLLER_BUTTON_Y,
                                      SDL_CONTROLLER_BUTTON_LEFTSHOULDER, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, SDL_CONTROLLER_BUTTON_BACK,
                                      SDL_CONTROLLER_BUTTON_START, RAW_LT, RAW_RT};
            int b = e.jbutton.button;
            if (b < 10) setRaw(map[b], e.type == SDL_JOYBUTTONDOWN);
            break;
        }
        case SDL_MOUSEMOTION:
            if (e.motion.which == SDL_TOUCH_MOUSEID) break;
            mouseMoved_ = true; mouseIdle_ = 0;
            break;
        case SDL_MOUSEBUTTONDOWN: case SDL_MOUSEBUTTONUP: {
            if (e.button.which == SDL_TOUCH_MOUSEID) break;   // o toque chega pelos eventos de dedo
            int b = e.button.button == SDL_BUTTON_LEFT ? 0 : e.button.button == SDL_BUTTON_RIGHT ? 1 : e.button.button == SDL_BUTTON_MIDDLE ? 2 : -1;
            if (b < 0) break;
            mHeld_[b] = e.type == SDL_MOUSEBUTTONDOWN;
            if (mHeld_[b]) { mClick_[b] = true; mouseIdle_ = 0; touchLast_ = false; keyboardLast_ = true; }
            break;
        }
        case SDL_MOUSEWHEEL: wheel_ += e.wheel.y; mouseIdle_ = 0; break;
        case SDL_FINGERDOWN: {
            Finger f; f.id = e.tfinger.fingerId; f.x = e.tfinger.x; f.y = e.tfinger.y; f.sx = f.x; f.sy = f.y; f.fresh = true;
            fingers_.push_back(f);
            touchLast_ = true;
            break;
        }
        case SDL_FINGERMOTION:
            for (auto& f : fingers_) if (f.id == e.tfinger.fingerId && !f.up) { f.x = e.tfinger.x; f.y = e.tfinger.y; }
            break;
        case SDL_FINGERUP:
            for (auto& f : fingers_) if (f.id == e.tfinger.fingerId) f.up = true;
            break;
        case SDL_TEXTINPUT: typed_ += e.text.text; break;
        case SDL_KEYDOWN: case SDL_KEYUP: {
            if (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_BACKSPACE) erase_ = true;   // com repeticao
            if (e.key.repeat) break;
            if (e.type == SDL_KEYDOWN) {
                touchLast_ = false;
                if (e.key.keysym.sym == SDLK_RETURN || e.key.keysym.sym == SDLK_KP_ENTER) enter_ = true;
                if (e.key.keysym.sym == SDLK_ESCAPE) escape_ = true;
            }
            bool d = e.type == SDL_KEYDOWN;
            // teclas para navegar nos menus; as acoes de jogo usam a tabela kKeyActions
            int pad = -1;
            switch (e.key.keysym.sym) {
                case SDLK_UP: pad = P_UP; break; case SDLK_DOWN: pad = P_DOWN; break;
                case SDLK_LEFT: pad = P_LEFT; break; case SDLK_RIGHT: pad = P_RIGHT; break;
                case SDLK_SPACE: case SDLK_RETURN: case SDLK_KP_ENTER: pad = P_A; break;
                case SDLK_ESCAPE: case SDLK_BACKSPACE: pad = P_B; break;
                case SDLK_c: pad = P_X; break; case SDLK_v: pad = P_Y; break;
                case SDLK_PAGEUP: case SDLK_1: pad = P_L1; break; case SDLK_PAGEDOWN: case SDLK_2: pad = P_R1; break;
                case SDLK_TAB: pad = P_SELECT; break;
                default: break;
            }
            if (pad >= 0) keyHeld_[pad] = d;
            keyboardLast_ = true;
            if (e.key.keysym.sym == SDLK_RETURN) keyHeld_[P_START] = d;
            break;
        }
        default: break;
    }
}

static int logicalToRaw(Pad p) {
    switch (p) {
        case P_A: return SDL_CONTROLLER_BUTTON_A; case P_B: return SDL_CONTROLLER_BUTTON_B;
        case P_X: return SDL_CONTROLLER_BUTTON_X; case P_Y: return SDL_CONTROLLER_BUTTON_Y;
        case P_L1: return SDL_CONTROLLER_BUTTON_LEFTSHOULDER; case P_R1: return SDL_CONTROLLER_BUTTON_RIGHTSHOULDER;
        case P_L2: return RAW_LT; case P_R2: return RAW_RT;
        case P_START: return SDL_CONTROLLER_BUTTON_START; case P_SELECT: return SDL_CONTROLLER_BUTTON_BACK;
        case P_UP: return SDL_CONTROLLER_BUTTON_DPAD_UP; case P_DOWN: return SDL_CONTROLLER_BUTTON_DPAD_DOWN;
        case P_LEFT: return SDL_CONTROLLER_BUTTON_DPAD_LEFT; case P_RIGHT: return SDL_CONTROLLER_BUTTON_DPAD_RIGHT;
        default: return -1;
    }
}

void Input::endFrame(float dt) {
    updateKeys();
    if (!mouseMoved_) mouseIdle_ += dt;
    SDL_GetMouseState(&mx_, &my_);
    // toque duplo esquerda/direita para dash (janela de 0.22 s)
    if (dashTapT_ >= 0.f) {
        dashTapT_ -= dt;
        if (dashTapT_ < 0.f) { dashTapT_ = -1.f; dashTapDir_ = 0; }
    }
    auto tapDir = [&](int dir, bool just) {
        if (!just) return;
        if (dashTapDir_ == dir && dashTapT_ >= 0.f) { dashTap_ = true; dashTapT_ = -1.f; dashTapDir_ = 0; }
        else { dashTapDir_ = dir; dashTapT_ = 0.22f; }
    };
    // analogicos e direcionais
    ax_ = ay_ = rx_ = 0;
    for (auto* c : pads_) {
        float x = SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_LEFTX) / 32767.f;
        float y = SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_LEFTY) / 32767.f;
        float r = SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_RIGHTX) / 32767.f;
        if (std::fabs(x) > std::fabs(ax_)) ax_ = x;
        if (std::fabs(y) > std::fabs(ay_)) ay_ = y;
        if (std::fabs(r) > std::fabs(rx_)) rx_ = r;
    }
    bool hatU = false, hatD = false, hatL = false, hatR = false;
    for (auto* j : joys_) {
        Uint8 h = SDL_JoystickNumHats(j) > 0 ? SDL_JoystickGetHat(j, 0) : 0;
        hatU |= (h & SDL_HAT_UP) != 0; hatD |= (h & SDL_HAT_DOWN) != 0; hatL |= (h & SDL_HAT_LEFT) != 0; hatR |= (h & SDL_HAT_RIGHT) != 0;
        if (SDL_JoystickNumAxes(j) >= 2) {
            float x = SDL_JoystickGetAxis(j, 0) / 32767.f, y = SDL_JoystickGetAxis(j, 1) / 32767.f;
            if (std::fabs(x) > std::fabs(ax_)) ax_ = x;
            if (std::fabs(y) > std::fabs(ay_)) ay_ = y;
        }
    }
    if (std::fabs(tax_) > std::fabs(ax_)) ax_ = tax_;
    if (std::fabs(tay_) > std::fabs(ay_)) ay_ = tay_;
    const float dz = 0.35f;
    for (int p = 0; p < P_COUNT; p++) {
        int raw = logicalToRaw(Pad(p));
        bool h = keyHeld_[p] || (raw >= 0 && rawHeld_[rawSlot(raw)]);
        if (p == P_UP) h = h || ay_ < -dz * 1.6f || hatU;
        if (p == P_DOWN) h = h || ay_ > dz * 1.6f || hatD;
        if (p == P_LEFT) h = h || ax_ < -dz * 1.6f || hatL;
        if (p == P_RIGHT) h = h || ax_ > dz * 1.6f || hatR;
        pressed_[p] = h && !prevHeld_[p];
        held_[p] = h;
        prevHeld_[p] = h;
        repeatFire_[p] = false;
        if (h) {
            repeatT_[p] += dt;
            if (repeatT_[p] > 0.38f) { repeatT_[p] -= 0.09f; repeatFire_[p] = true; }
        } else repeatT_[p] = 0;
    }
    tapDir(-1, pressed_[P_LEFT]);
    tapDir(1, pressed_[P_RIGHT]);
    if (std::fabs(ax_) < dz) ax_ = 0;
    if (std::fabs(ay_) < dz) ay_ = 0;
    if (std::fabs(rx_) < dz) rx_ = 0;
}

// acao de jogo -> estado considerando o remapeamento do Settings (e o teclado pelo layout padrao)
static Pad defaultPadFor(GameAction a) {
    switch (a) {
        case GA_JUMP: return P_A; case GA_ATTACK: return P_B; case GA_SKILL1: return P_X; case GA_SKILL2: return P_Y;
        case GA_SPECIAL: return P_R1; case GA_DEFEND: return P_R2; case GA_INTERACT: return P_L1; case GA_MENU: return P_L2;
        case GA_PAUSE: return P_START; case GA_MAP: return P_SELECT; case GA_DASH: return P_A; default: return P_A; // dash: sem pad padrao (-1 no settings)
    }
}

// teclado no jogo: Espaco pula; Q W E D F seguem a ordem das habilidades no HUD
static const SDL_Scancode kKeyActions[GA_COUNT] = {
    SDL_SCANCODE_SPACE,   // GA_JUMP
    SDL_SCANCODE_Q,       // GA_ATTACK   (ataque basico)
    SDL_SCANCODE_W,       // GA_SKILL1
    SDL_SCANCODE_E,       // GA_SKILL2
    SDL_SCANCODE_D,       // GA_SPECIAL
    SDL_SCANCODE_F,       // GA_DEFEND
    SDL_SCANCODE_S,       // GA_INTERACT (reparar)
    SDL_SCANCODE_R,       // GA_MENU     (recrutar/construir)
    SDL_SCANCODE_ESCAPE,  // GA_PAUSE
    SDL_SCANCODE_TAB,     // GA_MAP
    SDL_SCANCODE_LSHIFT,  // GA_DASH
};

// WASD + mouse: a mao direita fica no mouse (esquerdo ataca, direito habilidade 1, meio ultimate)
static const SDL_Scancode kKeyWasd[GA_COUNT] = {
    SDL_SCANCODE_SPACE, SDL_SCANCODE_J, SDL_SCANCODE_Q, SDL_SCANCODE_E, SDL_SCANCODE_R, SDL_SCANCODE_F,
    SDL_SCANCODE_G, SDL_SCANCODE_C, SDL_SCANCODE_ESCAPE, SDL_SCANCODE_TAB, SDL_SCANCODE_LSHIFT};
static bool gWasd = false;
static const SDL_Scancode* keyTable() { return gWasd ? kKeyWasd : kKeyActions; }

const char* keyLabel(GameAction a) {
    if (gWasd && a == GA_ATTACK) return "Mouse";
    return SDL_GetScancodeName(keyTable()[a]);
}

void Input::updateKeys() {
    const Uint8* ks = SDL_GetKeyboardState(nullptr);
    bool was = gWasd;
    gWasd = st_ && st_->wasd;
    // direcao pelo WASD (as setas continuam valendo nos dois esquemas)
    static const SDL_Scancode dir[4] = {SDL_SCANCODE_W, SDL_SCANCODE_S, SDL_SCANCODE_A, SDL_SCANCODE_D};
    static const SDL_Scancode arrow[4] = {SDL_SCANCODE_UP, SDL_SCANCODE_DOWN, SDL_SCANCODE_LEFT, SDL_SCANCODE_RIGHT};
    if (gWasd || was) for (int i = 0; i < 4; i++) keyHeld_[P_UP + i] = (gWasd && ks[dir[i]]) || ks[arrow[i]];
    for (int a = 0; a < GA_COUNT; a++) {
        bool h = ks[keyTable()[a]] != 0;
        if (a == GA_ATTACK) h = h || mHeld_[0] || mClick_[0];
        if (a == GA_SKILL1) h = h || mHeld_[1] || mClick_[1];
        if (a == GA_SPECIAL) h = h || mHeld_[2] || mClick_[2];
        kbPressed_[a] = h && !kbHeld_[a];
        kbHeld_[a] = h;
    }
}

bool Input::actionHeld(GameAction a) const {
    if (kbHeld_[a] || tHeld_[a]) return true;
    int raw = st_ ? st_->buttons[a] : -1;
    if (raw < 0) return false;
    return rawHeld_[rawSlot(raw)];
}

bool Input::actionPressed(GameAction a) const {
    if (kbPressed_[a] || tPressed_[a]) return true;
    int raw = st_ ? st_->buttons[a] : -1;
    if (raw < 0) return false;
    return rawPressed_[rawSlot(raw)];
}

void Input::rumble(float strength, int ms) {
    if (!st_ || !st_->rumble || pads_.empty()) return;
    Uint16 lo = Uint16(std::max(0.f, std::min(1.f, strength * 0.6f)) * 65535.f);
    Uint16 hi = Uint16(std::max(0.f, std::min(1.f, strength)) * 65535.f);
    SDL_GameControllerRumble(pads_[0], lo, hi, Uint32(std::max(0, ms)));
}
