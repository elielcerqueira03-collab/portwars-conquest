// Mouse e toque: areas clicaveis dos menus e botoes de toque na partida.
// Cada tela registra suas areas enquanto desenha (hotItem, hotValue...); no quadro seguinte o ponteiro as consulta.
#include <cmath>

#include "../app.h"
#include "../core/loc.h"

void App::updatePointer() {
    std::vector<Hot> hots;
    hots.swap(hots_);
    const bool menu = screen_ != Screen::Game || paused_ || radialOpen_;

    // cursor: aparece quando o mouse se mexe e some depois de 3 s parado
    bool show = input.mouseIdle() < 3.f && !input.usingTouch();
    if (!fullscreen_ && input.mouseIdle() > 90.f) show = true;   // janela: comeca visivel
    if (show != cursorOn_) { cursorOn_ = show; SDL_ShowCursor(show ? SDL_ENABLE : SDL_DISABLE); }

    int ux = 0, uy = 0;
    gfx.windowToUi(input.mouseX(), input.mouseY(), ux, uy);
    bool click = input.mouseClick(0);
    for (auto& f : input.fingers())
        if (f.fresh) {
            int ww = 1, wh = 1;
            SDL_GetWindowSize(gfx.window(), &ww, &wh);
            gfx.windowToUi(int(f.x * float(ww)), int(f.y * float(wh)), ux, uy);
            click = true;
            if (screen_ == Screen::Title) input.inject(P_A);
            break;
        }
    const Hot* over = nullptr;   // a ultima area desenhada fica por cima
    for (auto& h : hots)
        if (ux >= h.x && uy >= h.y && ux < h.x + h.w && uy < h.y + h.h) over = &h;

    // teclado virtual: cada tecla e clicavel
    if (click && vkScreen()) {
        int r, c;
        if (vk_.hit(ux - UI_OX, uy, r, c)) { vk_.row = r; vk_.col = c; input.inject(P_A); return; }
    }
    if (over && input.mouseMoved() && over->hover && over->sel && *over->sel != over->val) {
        *over->sel = over->val;
        audio.play("menu_move", 0.6f);
    }
    if (over && click) {
        switch (over->kind) {
            case HK_ITEM: *over->sel = over->val; input.inject(P_A); break;
            case HK_VALUE: *over->sel = over->val; input.inject(ux < over->x + over->w / 2 ? P_LEFT : P_RIGHT); break;
            case HK_PAD: input.inject(over->pad); break;
            case HK_PICK:
                if (*over->sel == over->val) input.inject(P_A);
                else { *over->sel = over->val; audio.play("menu_move", 0.7f); }
                break;
            case HK_SELECT:
                if (*over->sel != over->val) audio.play("menu_move", 0.7f);
                *over->sel = over->val;
                if (over->sel == &settingsTab_) settingsRow_ = 0;
                if (over->sel == &radialPage_) radialSel_ = -1;
                break;
        }
    }
    if (!menu) return;
    if (input.mouseClick(1) && screen_ != Screen::Title) input.inject(vkScreen() ? P_SELECT : P_B);
    if (input.wheel() != 0) {
        bool value = over && over->kind == HK_VALUE;
        input.inject(value ? (input.wheel() > 0 ? P_RIGHT : P_LEFT) : (input.wheel() > 0 ? P_UP : P_DOWN));
    }
}

// ---------------------------------------------------------------- botoes de toque na partida
struct TouchBtn { GameAction a; int dx, dy, r; };   // dx a partir da borda direita
static const TouchBtn kTouch[] = {
    {GA_ATTACK, 70, 400, 40}, {GA_JUMP, 152, 432, 32}, {GA_DASH, 146, 358, 26}, {GA_SKILL1, 78, 312, 26}, {GA_SKILL2, 28, 344, 24},
    {GA_SPECIAL, 28, 284, 24}, {GA_DEFEND, 206, 388, 24}, {GA_MENU, 226, 444, 22}, {GA_INTERACT, 268, 452, 18}, {GA_PAUSE, 26, 210, 20},
};

bool App::touchPlaying() const {
    if (!input.usingTouch() || screen_ != Screen::Game || paused_ || radialOpen_ || !session) return false;
    const SnapHero& h = session->view().heroes[session->localSlot];
    return h.active && h.state == uint8_t(HeroState::Alive);
}

void App::updateTouch() {
    if (!touchPlaying()) { input.clearTouch(); return; }
    int ww = 1, wh = 1;
    SDL_GetWindowSize(gfx.window(), &ww, &wh);
    float ax = 0, ay = 0;
    bool on[GA_COUNT] = {};
    for (auto& f : input.fingers()) {
        int x, y, sx, sy;
        gfx.windowToUi(int(f.x * float(ww)), int(f.y * float(wh)), x, y);
        gfx.windowToUi(int(f.sx * float(ww)), int(f.sy * float(wh)), sx, sy);
        if (sx < UI_W * 2 / 5) {   // metade esquerda: direcional que nasce onde o dedo encosta
            float dx = float(x - sx) / 36.f, dy = float(y - sy) / 36.f;
            ax = clampf(dx, -1.f, 1.f); ay = clampf(dy, -1.f, 1.f);
            continue;
        }
        for (auto& b : kTouch) {
            float dx = float(x - (UI_W - b.dx)), dy = float(y - b.dy), r = float(b.r) * 1.2f;
            if (dx * dx + dy * dy <= r * r) { on[b.a] = true; break; }
        }
    }
    input.touchAxis(ax, ay);
    for (auto& b : kTouch) input.touchAction(b.a, on[b.a]);
}

void App::drawTouch() {
    static const char* labels[GA_COUNT] = {"^", "", "", "", "", "", "+", "R", "II", "", ">>"};
    int cls = session->view().heroes[session->localSlot].cls;
    for (auto& b : kTouch) {
        int cx = UI_W - b.dx, cy = b.dy;
        bool dn = input.actionHeld(b.a);
        gfx.fillRounded(cx - b.r, cy - b.r, b.r * 2, b.r * 2, b.r, rgba(15, 11, 36, dn ? 190 : 120));
        gfx.frameRounded(cx - b.r, cy - b.r, b.r * 2, b.r * 2, b.r, 2, dn ? rgba(255, 179, 71, 235) : rgba(191, 244, 255, 130));
        int ab = b.a == GA_ATTACK ? AB_BASIC : b.a == GA_SKILL1 ? AB_SKILL1 : b.a == GA_SKILL2 ? AB_SKILL2
               : b.a == GA_SPECIAL ? AB_SPECIAL : b.a == GA_DEFEND ? AB_DEFENSE : -1;
        if (ab >= 0) { int s = b.r >= 32 ? 40 : 28; gfx.abilityIcon(cls, ab, cx - s / 2, cy - s / 2, s, dn ? 255 : 200); }
        else gfx.textUi(cx, cy - 7, labels[b.a], 1, rgba(255, 244, 230, 220), Align::Center, false);
    }
    // direcional: so aparece com o dedo na metade esquerda
    int ww = 1, wh = 1;
    SDL_GetWindowSize(gfx.window(), &ww, &wh);
    for (auto& f : input.fingers()) {
        int x, y, sx, sy;
        gfx.windowToUi(int(f.x * float(ww)), int(f.y * float(wh)), x, y);
        gfx.windowToUi(int(f.sx * float(ww)), int(f.sy * float(wh)), sx, sy);
        if (sx >= UI_W * 2 / 5) continue;
        gfx.frameRounded(sx - 44, sy - 44, 88, 88, 44, 2, rgba(191, 244, 255, 110));
        int kx = clampi(x, sx - 36, sx + 36), ky = clampi(y, sy - 36, sy + 36);
        gfx.fillRounded(kx - 18, ky - 18, 36, 36, 18, rgba(255, 179, 71, 170));
        break;
    }
}
