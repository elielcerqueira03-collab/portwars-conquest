// Loja da partida: compra, venda e efeitos somados dos itens (data/items.json)
#include "sim.h"

namespace simx {

ItemMods itemMods(const Balance& b, const uint8_t* items) {
    ItemMods m;
    for (int i = 0; i < ITEM_SLOTS; i++) {
        if (items[i] == NO_ITEM || items[i] >= ITEM_COUNT) continue;
        const ItemLine& l = b.items.lines[items[i] / ITEM_TIERS];
        int t = items[i] % ITEM_TIERS;
        for (int s = 0; s < IS_COUNT; s++) m.v[s] += l.stat[s][t];
    }
    return m;
}

int itemSlotOfLine(const uint8_t* items, int line) {
    for (int i = 0; i < ITEM_SLOTS; i++) if (items[i] != NO_ITEM && items[i] / ITEM_TIERS == line) return i;
    return -1;
}

int itemPrice(const Balance& b, const uint8_t* items, int item) {
    int s = itemSlotOfLine(items, item / ITEM_TIERS);
    int paid = s >= 0 ? b.items.cost[items[s] % ITEM_TIERS] : 0;
    return b.items.cost[item % ITEM_TIERS] - paid;
}

bool itemUseful(GameMode mode, int item) {
    return !(mode == GameMode::Arena && item / ITEM_TIERS == IL_HAMMER);   // sem castelos na Arena, o martelo nao serve
}

// 0 = pode; 1 = fora da loja; 2 = sem ouro; 3 = ja tem; 4 = sem espaco
int itemCheck(const Balance& b, GameMode mode, const uint8_t* items, float gold, bool inShop, int item) {
    if (item < 0 || item >= ITEM_COUNT || !itemUseful(mode, item)) return 1;
    int s = itemSlotOfLine(items, item / ITEM_TIERS);
    if (s >= 0 && items[s] % ITEM_TIERS >= item % ITEM_TIERS) return 3;
    if (s < 0) {
        bool room = false;
        for (int i = 0; i < ITEM_SLOTS; i++) room = room || items[i] == NO_ITEM;
        if (!room) return 4;
    }
    if (!inShop) return 1;
    return gold < float(itemPrice(b, items, item)) ? 2 : 0;
}

bool inShop(const World& w, const Hero& h) {
    if (h.state == HeroState::Dead) return true;
    if (h.state != HeroState::Alive) return false;
    if (w.settings.mode == GameMode::Training) return true;
    if (w.settings.mode == GameMode::Arena) return h.fightT <= 0;
    return inOwnCastle(w, h.team, h.body.pos.x);
}

static void itemsChanged(World& w, Hero& h) {
    float old = h.maxHp;
    h.maxHp = heroMaxHp(w, h);
    if (h.state == HeroState::Alive) h.hp = clampf(h.hp + std::max(0.f, h.maxHp - old), 1.f, h.maxHp);
    h.itemSpeed = itemMods(*w.bal, h.items).v[IS_SPEED];
}

bool buyItem(World& w, int slot, int item) {
    Hero& h = w.heroes[slot];
    if (itemCheck(*w.bal, w.settings.mode, h.items, h.gold, inShop(w, h), item) != 0) return false;
    int s = itemSlotOfLine(h.items, item / ITEM_TIERS);
    int price = itemPrice(*w.bal, h.items, item);
    for (int i = 0; s < 0 && i < ITEM_SLOTS; i++) if (h.items[i] == NO_ITEM) s = i;
    if (s < 0) return false;
    h.gold -= float(price);
    h.items[s] = uint8_t(item);
    itemsChanged(w, h);
    w.emit(EV_ITEM, h.body.pos.x, h.body.pos.y - 24, h.slot, uint8_t(item));
    return true;
}

bool sellItem(World& w, int slot, int idx) {
    Hero& h = w.heroes[slot];
    if (idx < 0 || idx >= ITEM_SLOTS || h.items[idx] == NO_ITEM || !inShop(w, h)) return false;
    h.gold = std::min(float(w.bal->goldMax), h.gold + float(w.bal->items.cost[h.items[idx] % ITEM_TIERS]) * w.bal->items.sell);
    h.items[idx] = NO_ITEM;
    itemsChanged(w, h);
    return true;
}

int nextItem(const Balance& b, GameMode mode, int cls, const uint8_t* items) {
    // primeiro os basicos e medios das duas linhas principais, depois sobe na ordem do heroi
    static const uint8_t order[][2] = {{0, 0}, {1, 0}, {0, 1}, {1, 1}, {0, 2}, {2, 0}, {1, 2}, {2, 1}, {3, 0}, {2, 2}, {3, 1}, {3, 2}};
    for (auto& o : order) {
        int item = int(b.items.build[cls < CL_COUNT ? cls : 0][o[0]]) * ITEM_TIERS + o[1];
        if (itemCheck(b, mode, items, 1e9f, true, item) == 0) return item;
    }
    // trocou de heroi e a mochila lotou: melhora o que tem
    for (int i = 0; i < ITEM_SLOTS; i++)
        if (items[i] != NO_ITEM && items[i] % ITEM_TIERS < ITEM_TIERS - 1 && itemUseful(mode, items[i])) return items[i] + 1;
    return -1;
}

}  // namespace simx
