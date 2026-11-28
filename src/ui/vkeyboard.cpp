// Teclado virtual: direcional move, A digita, B apaga, X espaco, Start confirma, Select cancela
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

void VKeyboard::update(Input& in, Audio& au) {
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
    g.panel(x0, y0 - 50, w, (rows + 1) * chh + 110);
    g.text(UI_W / 2, y0 - 38, title, 2, rgba(250, 220, 140), Align::Center);
    g.fill(x0 + 20, y0 - 12, w - 40, 30, rgba(10, 8, 20, 230));
    g.text(x0 + 30, y0 - 4, text + ((int(SDL_GetTicks() / 400) % 2) ? "_" : ""), 2);
    for (int r = 0; r <= rows; r++) {
        int y = y0 + 34 + r * chh;
        if (r == rows) {
            const char* labels[2] = {T("vk.erase"), T("vk.ok")};
            for (int k = 0; k < 2; k++) {
                int bx = x0 + 20 + k * (w - 40) / 2, bw = (w - 40) / 2 - 6;
                bool selb = row == rows && ((col < cols / 2) == (k == 0));
                g.fill(bx, y, bw, chh - 6, selb ? rgba(250, 200, 90) : rgba(60, 54, 90));
                g.text(bx + bw / 2, y + 8, labels[k], 2, selb ? rgba(30, 20, 30) : Color{}, Align::Center, !selb);
            }
            continue;
        }
        auto chars = splitUtf8(hostMode ? kRowsHost[r] : ipMode ? kRowsIp[r] : kRowsText[r]);
        for (int c = 0; c < cols && c < int(chars.size()); c++) {
            int x = x0 + 20 + c * cw;
            bool s = r == row && c == col;
            g.fill(x, y, cw - 6, chh - 6, s ? rgba(250, 200, 90) : rgba(60, 54, 90));
            g.text(x + (cw - 6) / 2, y + 8, chars[size_t(c)], 2, s ? rgba(30, 20, 30) : Color{}, Align::Center, !s);
        }
    }
    g.text(UI_W / 2, y0 + (rows + 1) * chh + 44, T(hostMode ? "vk.help_host" : "vk.help"), 1, rgba(200, 200, 220), Align::Center);
}
