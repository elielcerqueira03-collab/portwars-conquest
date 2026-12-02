// Teclado virtual: direcional move, A digita, B apaga, X espaco, Start confirma, Select cancela
#include <algorithm>

#include "../app.h"
#include "../core/loc.h"

static const char* kRowsText[] = {"ABCDEFGHIJ", "KLMNOPQRST", "UVWXYZÇÃÉ-", "0123456789", "abcdefghij", "klmnopqrst", "uvwxyzçãé_"};
static const char* kRowsIp[] = {"123", "456", "789", ".0:"};
static const char* kRowsHost[] = {"ABCDEFGHIJ", "KLMNOPQRST", "UVWXYZ.:-", "0123456789", "abcdefghij", "klmnopqrst", "uvwxyz_"};

static std::vector<std::string> splitUtf8(const std::string& s) {
    std::vector<std::string> out;
    for (size_t i = 0; i < s.size();) {
        size_t st = i;
        nextCodepoint(s, i);
        out.push_back(s.substr(st, i - st));
    }
    return out;
}

void VKeyboard::open(const std::string& t, const std::string& initial, int maxL, bool ip, bool host) {
    title = t; text = initial; maxLen = maxL; ipMode = ip; hostMode = host && ip; done = cancelled = false; row = col = 0;
}

bool VKeyboard::hit(int x, int y, int& r, int& c) const {
    int rows = hostMode ? 7 : ipMode ? 4 : 7, cols = hostMode ? 10 : ipMode ? 3 : 10;
    int cw = 44, chh = 34, w = cols * cw + 40, x0 = UI_BASE_W / 2 - w / 2 + 20, y0 = 104;
    if (x < x0 || y < y0 || x >= x0 + w - 40) return false;
    r = (y - y0) / chh;
    if (r > rows) return false;
    c = r == rows ? ((x - x0) * 2 < w - 40 ? 0 : cols - 1) : std::min(cols - 1, (x - x0) / cw);
    return true;
}

void VKeyboard::update(Input& in, Audio& au) {
    // teclado fisico: digita direto, Enter confirma, Esc cancela, Backspace apaga
    if (in.typedEscape()) { cancelled = true; au.play("menu_back", 0.8f); return; }
    if (in.typedEnter()) { done = true; au.play("menu_select", 0.8f); return; }
    if (in.typedErase()) {
        auto parts = splitUtf8(text);
        if (!parts.empty()) { parts.pop_back(); text.clear(); for (auto& p : parts) text += p; }
        return;
    }
    if (!in.typed().empty()) {
        for (auto& ch : splitUtf8(in.typed())) {
            unsigned char a = static_cast<unsigned char>(ch[0]);
            bool digit = a >= '0' && a <= '9', alpha = (a >= 'A' && a <= 'Z') || (a >= 'a' && a <= 'z');
            bool ok = hostMode ? digit || alpha || a == '.' || a == ':' || a == '-' || a == '_'
                    : ipMode ? digit || a == '.' || a == ':'
                    : digit || alpha || a == ' ' || a == '-' || a == '_' || (a == 0xC3 && ch.size() == 2);   // acentos do portugues
            if (ok && int(splitUtf8(text).size()) < maxLen) text += ch;
        }
        au.play("menu_move", 0.8f);
        return;
    }
    int rows = hostMode ? 7 : ipMode ? 4 : 7;
    int cols = hostMode ? 10 : ipMode ? 3 : 10;
    // linha extra de acoes: [apagar] [ok]
    if (in.repeat(P_UP)) { row = (row + rows) % (rows + 1); au.play("menu_move", 0.6f); }
    if (in.repeat(P_DOWN)) { row = (row + 1) % (rows + 1); au.play("menu_move", 0.6f); }
    if (in.repeat(P_LEFT)) { col = (col + cols - 1) % cols; au.play("menu_move", 0.6f); }
    if (in.repeat(P_RIGHT)) { col = (col + 1) % cols; au.play("menu_move", 0.6f); }
    auto erase = [&]() {
        auto parts = splitUtf8(text);
        if (!parts.empty()) { parts.pop_back(); text.clear(); for (auto& p : parts) text += p; }
    };
    if (in.pressed(P_A)) {
        if (row == rows) {
            if (col < cols / 2) erase();
            else done = true;
            au.play("menu_select", 0.8f);
        } else {
            auto chars = splitUtf8(hostMode ? kRowsHost[row] : ipMode ? kRowsIp[row] : kRowsText[row]);
            if (col < int(chars.size()) && int(splitUtf8(text).size()) < maxLen) { text += chars[size_t(col)]; au.play("menu_move", 0.8f); }
        }
    }
    if (in.pressed(P_B)) { erase(); au.play("menu_back", 0.6f); }
    if (in.pressed(P_X) && !ipMode && !hostMode && int(splitUtf8(text).size()) < maxLen) text += " ";
    if (in.pressed(P_START)) { done = true; au.play("menu_select", 0.8f); }
    if (in.pressed(P_SELECT)) { cancelled = true; au.play("menu_back", 0.8f); }
}

void VKeyboard::draw(Gfx& g) const {
    int rows = hostMode ? 7 : ipMode ? 4 : 7;
    int cols = hostMode ? 10 : ipMode ? 3 : 10;
    int cw = 44, chh = 34;
    int w = cols * cw + 40, x0 = UI_W / 2 - w / 2, y0 = 70;
    int ph = (rows + 1) * chh + 110;
    g.shadowRounded(x0, y0 - 47, w, ph, 7, 5, 110);
    g.fillRounded(x0, y0 - 50, w, ph, 7, rgba(15, 11, 36, 242));
    g.frameRounded(x0, y0 - 50, w, ph, 7, 1, rgba(191, 244, 255, 90));
    g.fill(x0 + 8, y0 - 50, 34, 1, rgba(255, 179, 71, 220));
    g.textUi(UI_W / 2, y0 - 38, title, 1, rgba(255, 217, 119), Align::Center, false);
    g.fillRounded(x0 + 20, y0 - 12, w - 40, 30, 5, rgba(8, 6, 20, 235));
    g.frameRounded(x0 + 20, y0 - 12, w - 40, 30, 5, 1, rgba(191, 244, 255, 80));
    g.textUi(x0 + 30, y0 - 5, text + ((int(SDL_GetTicks() / 400) % 2) ? "_" : ""), 0, rgba(255, 244, 230), Align::Left, false);
    for (int r = 0; r <= rows; r++) {
        int y = y0 + 34 + r * chh;
        if (r == rows) {
            const char* labels[2] = {T("vk.erase"), T("vk.ok")};
            for (int k = 0; k < 2; k++) {
                int bx = x0 + 20 + k * (w - 40) / 2, bw = (w - 40) / 2 - 6;
                bool selb = row == rows && ((col < cols / 2) == (k == 0));
                g.fillRounded(bx, y, bw, chh - 6, 5, selb ? rgba(255, 179, 71, 235) : rgba(27, 22, 64, 235));
                g.frameRounded(bx, y, bw, chh - 6, 5, 1, selb ? rgba(255, 244, 230, 210) : rgba(191, 244, 255, 70));
                g.textUi(bx + bw / 2, y + 9, labels[k], 0, selb ? rgba(15, 11, 36) : rgba(255, 244, 230), Align::Center, false);
            }
            continue;
        }
        auto chars = splitUtf8(hostMode ? kRowsHost[r] : ipMode ? kRowsIp[r] : kRowsText[r]);
        for (int c = 0; c < cols && c < int(chars.size()); c++) {
            int x = x0 + 20 + c * cw;
            bool s = r == row && c == col;
            if (s) g.sprite(g.uiKitTex, (UK_MARKER % 8) * 48, (UK_MARKER / 8) * 48, 48, 48, x - 4, y - 4, false, 220, Color{}, 0, cw + 2, chh - 2);
            g.fillRounded(x, y, cw - 6, chh - 6, 5, s ? rgba(255, 179, 71, 220) : rgba(27, 22, 64, 230));
            g.frameRounded(x, y, cw - 6, chh - 6, 5, 1, s ? rgba(255, 244, 230, 200) : rgba(191, 244, 255, 60));
            g.textUi(x + (cw - 6) / 2, y + 9, chars[size_t(c)], 0, s ? rgba(15, 11, 36) : rgba(255, 244, 230), Align::Center, false);
        }
    }
    g.textUi(UI_W / 2, y0 + (rows + 1) * chh + 46, T(hostMode ? "vk.help_host" : "vk.help"), 0, rgba(191, 244, 255), Align::Center, false);
}
