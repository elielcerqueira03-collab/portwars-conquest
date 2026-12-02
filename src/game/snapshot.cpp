#include "snapshot.h"

#include "sim.h"

#include <algorithm>
#include <cstring>

static uint8_t pct(float v, float max) {
    if (max <= 0) return 0;
    return uint8_t(clampf(v / max, 0, 1) * 255.f + 0.5f);
}

void buildSnapshot(const World& w, Snapshot& s, bool withEvents) {
    s.tick = w.tick;
    s.time = w.time;
    s.timeLeft = w.timeLeft;
    s.suddenLeft = w.suddenLeft;
    s.state = uint8_t(w.state);
    s.winner = w.winner;
    s.numTeams = uint8_t(w.numTeams);
    s.numFlags = uint8_t(w.numFlags);
    s.unitCap = uint8_t(w.unitCap);
    const Balance& b = *w.bal;
    for (int i = 0; i < MAX_HEROES; i++) {
        const Hero& h = w.heroes[i];
        SnapHero& o = s.heroes[i];
        o = SnapHero();
        o.active = h.active;
        if (!h.active) continue;
        o.slot = h.slot; o.team = h.team; o.cls = h.cls; o.state = uint8_t(h.state); o.level = uint8_t(h.level);
        o.cosmetic = h.cosmetic; o.order = uint8_t(h.order);
        o.flags = (h.body.onGround ? SH_GROUND : 0) | (h.blocking ? SH_BLOCK : 0) | (h.invuln > 0 ? SH_INVULN : 0) |
                  (h.stun > 0 ? SH_STUN : 0) | (h.freeze > 0 ? SH_FROZEN : 0) | (h.barrier > 0 ? SH_BARRIER : 0) |
                  (h.body.jumpHeld ? SH_JUMPHELD : 0) | (h.bot ? SH_BOT : 0);
        o.status = uint16_t((h.slow > 0 ? SS_SLOW : 0) | (h.poison > 0 ? SS_POISON : 0) | (h.berserk > 0 ? SS_BERSERK : 0) |
                            (h.roar > 0 ? SS_ROAR : 0) | (h.stealth > 0 ? SS_STEALTH : 0) | (h.taunt > 0 ? SS_TAUNT : 0) |
                            (h.armor > 0 ? SS_ARMOR : 0) | (h.hidden ? SS_HIDDEN : 0) | (h.critNext ? SS_CRITNEXT : 0));
        o.marks = h.marks; o.chill = h.chill; o.wind = h.wind; o.fury = h.fury;
        o.facing = h.facing; o.act = int8_t(h.act);
        o.x = h.body.pos.x; o.y = h.body.pos.y; o.vx = h.body.vel.x; o.vy = h.body.vel.y;
        o.actTime = h.actTime; o.coyote = h.body.coyote; o.jumpBuffer = h.body.jumpBuffer; o.dropTimer = h.body.dropTimer;
        o.hp = uint16_t(std::max(0.f, h.hp) + 0.5f); o.maxHp = uint16_t(h.maxHp + 0.5f);
        o.gold = uint16_t(h.gold); o.xp = uint16_t(std::min(65535.f, h.xp));
        const ClassDef& cd = b.classes[h.cls];
        for (int a = 0; a < AB_COUNT; a++) o.cd[a] = pct(h.cd[a], std::max(0.01f, cd.ab[a].cooldown));
        o.respawn10 = uint8_t(clampf(h.respawn * 10.f, 0, 255));
        o.buffEmber = uint8_t(clampf(h.buffEmber + 0.99f, 0, 255)); o.buffSap = uint8_t(clampf(h.buffSap + 0.99f, 0, 255));
        o.launch = uint8_t(clampf(h.body.launch * 60.f, 0, 255));
        bool cling = !h.body.onGround && h.body.wallDir != 0 && h.body.wallCoyote >= 0.11f;
        o.fxFlags = uint8_t((h.hurtFlash > 0 ? 1 : 0) | (h.hitstop > 0 ? 2 : 0) | (cling ? 4 : 0) | (h.body.wallDir > 0 ? 8 : 0) | (h.actAir ? 16 : 0));
        o.comboStep = uint8_t(h.comboStep);
        o.pendingClass = h.pendingClass; o.spawnChoice = h.spawnChoice;
        o.lastSeq = h.lastSeq;
        for (int k = 0; k < ITEM_SLOTS; k++) o.items[k] = h.items[k];
        o.itemSpeed = uint8_t(h.itemSpeed * 200.f + 0.5f);
        o.shop = simx::inShop(w, h) ? 1 : 0;
        o.stats = h.stats;
        std::memcpy(o.name, h.name, sizeof o.name);
        o.name[15] = 0;
    }
    s.units.clear();
    for (auto& u : w.units) {
        if (!u.active) continue;
        SnapUnit su;
        su.id = u.id; su.type = u.type; su.team = u.team; su.anim = u.anim;
        su.flags = uint8_t((u.freeze > 0 ? 1 : 0) | (u.stun > 0 ? 2 : 0) | (u.boost > 0 ? 4 : 0) | (u.windup > 0 ? 8 : 0) |
                           (u.hurtFlash > 0 ? 16 : 0) | (u.hitstop > 0 ? 32 : 0));
        su.hpPct = pct(u.hp, u.maxHp);
        su.facing = u.facing; su.owner = u.owner;
        su.x = u.body.pos.x; su.y = u.body.pos.y;
        s.units.push_back(su);
    }
    s.structs.clear();
    for (auto& st : w.structs) {
        if (!st.active) continue;
        SnapStruct ss;
        ss.id = st.id; ss.type = st.type; ss.team = st.team; ss.built = st.built ? 1 : 0;
        ss.progress = pct(st.progress, 1.f);
        ss.flags = uint8_t((st.hurtFlash > 0 ? 1 : 0) | (st.boost > 0 ? 2 : 0) | (st.cd < 0.2f ? 4 : 0));
        ss.spot = int8_t(st.spot);
        ss.x = st.pos.x; ss.y = st.pos.y;
        ss.hp = uint16_t(std::max(0.f, st.hp) + 0.5f); ss.maxHp = uint16_t(st.maxHp + 0.5f);
        s.structs.push_back(ss);
    }
    s.projs.clear();
    for (auto& p : w.projs) {
        if (!p.active) continue;
        s.projs.push_back({p.id, p.type, p.team, p.pos.x, p.pos.y, p.vel.x, p.vel.y});
    }
    for (int f = 0; f < MAX_FLAGS; f++) {
        SnapFlag& sf = s.flags[f];
        sf = SnapFlag();
        if (f >= w.numFlags) continue;
        const Flag& fl = w.flags[f];
        sf.owner = fl.owner; sf.capTeam = fl.capTeam; sf.progress = pct(fl.progress, 1.f); sf.contested = fl.contested;
        sf.x = fl.pos.x; sf.y = fl.pos.y;
    }
    for (int t = 0; t < MAX_TEAMS; t++) {
        const TeamState& ts = w.teams[t];
        SnapTeam& st = s.teams[t];
        st.active = ts.active; st.eliminated = ts.eliminated; st.ai = ts.ai; st.flags = uint8_t(ts.flags);
        st.alarm = ts.coreAlarm > 0 ? 1 : 0;
        st.supplies = uint16_t(std::max(0.f, ts.supplies));
        st.castle = int8_t(ts.castle);
        st.bossBuff = uint8_t(clampf(ts.bossBuff + 0.99f, 0, 255));
        st.abyssBuff = uint8_t(clampf(ts.abyssBuff + 0.99f, 0, 255));
    }
    {
        const Boss& b = w.boss;
        SnapBoss& sb = s.boss;
        sb = SnapBoss();
        sb.phase = b.phase; sb.cast = b.cast;
        sb.castPct = b.cast != BC_NONE && b.castTotal > 0 ? pct(1.f - b.castLeft / b.castTotal, 1.f) : 0;
        sb.flags = uint8_t((b.hurtFlash > 0 ? 1 : 0) | (b.resetting ? 2 : 0));
        sb.facing = b.facing;
        sb.x = b.pos.x; sb.y = b.pos.y; sb.homeX = b.home.x; sb.homeY = b.home.y;
        sb.hp = uint16_t(clampf(b.hp, 0, 65535)); sb.maxHp = uint16_t(clampf(b.maxHp, 0, 65535));
        sb.hpPct = b.maxHp > 0 ? pct(b.hp, b.maxHp) : 0;
        sb.spawnIn = b.phase != BP_ALIVE && b.nextSpawn >= 0 ? uint16_t(clampf(b.nextSpawn - w.time + 0.99f, 0, 65535)) : 0;
        sb.numMarks = b.cast == BC_RAIN ? b.numMarks : 0;
        for (int i = 0; i < sb.numMarks; i++) { sb.mx[i] = b.marks[i].x; sb.my[i] = b.marks[i].y; }
    }
    s.creatures.clear();
    for (auto& c : w.creatures) {
        if (!c.active) continue;
        SnapCreature sc;
        sc.camp = uint8_t(c.camp); sc.type = c.type; sc.anim = c.anim; sc.facing = c.facing;
        sc.flags = uint8_t((c.hurtFlash > 0 ? 1 : 0) | (c.resetting ? 2 : 0) | (c.windup > 0 ? 4 : 0) | (c.angryTeam != NO_TEAM ? 8 : 0));
        sc.hpPct = pct(c.hp, c.maxHp);
        sc.x = c.body.pos.x; sc.y = c.body.pos.y; sc.animTime = c.animTime;
        s.creatures.push_back(sc);
    }
    for (int i = 0; i < MAX_TRAPS; i++) s.trapOpen[i] = w.trapOpen[i];
    if (withEvents) s.events = w.events;
    else s.events.clear();
}

// posicoes em pixels com 1/4 de precisao (int16 cobre mapas ate 8191 px)
static void wpos(ByteWriter& o, float v) { o.i16(int16_t(clampf(v * 4.f, -32767, 32767))); }
static float rpos(ByteReader& r) { return float(r.i16()) / 4.f; }

void writeSnapshot(const Snapshot& s, ByteWriter& o) {
    o.u32(s.tick); o.f32(s.time); o.f32(s.timeLeft); o.f32(s.suddenLeft);
    o.u8(s.state); o.u8(s.winner); o.u8(s.numTeams); o.u8(s.numFlags); o.u8(s.unitCap);
    uint8_t mask = 0;
    for (int i = 0; i < MAX_HEROES; i++) if (s.heroes[i].active) mask |= uint8_t(1 << i);
    o.u8(mask);
    for (int i = 0; i < MAX_HEROES; i++) {
        const SnapHero& h = s.heroes[i];
        if (!h.active) continue;
        o.u8(h.team); o.u8(h.cls); o.u8(h.state); o.u8(h.level); o.u8(h.flags); o.u8(h.cosmetic); o.u8(h.order);
        o.i8(h.facing); o.i8(h.act);
        o.f32(h.x); o.f32(h.y); o.f32(h.vx); o.f32(h.vy);
        o.u16(uint16_t(clampf(h.actTime * 100.f, 0, 65535)));
        o.u16(h.status); o.u8(uint8_t((h.marks & 3) | ((h.chill & 3) << 2) | ((h.wind & 3) << 4))); o.u8(h.fury);
        o.u8(uint8_t(clampf(h.coyote * 1000.f / 4.f, 0, 255)));
        o.u8(uint8_t(clampf(h.jumpBuffer * 1000.f / 4.f, 0, 255)));
        o.u8(uint8_t(clampf(h.dropTimer * 1000.f / 4.f, 0, 255)));
        o.u16(h.hp); o.u16(h.maxHp); o.u16(h.gold); o.u16(h.xp);
        for (int a = 0; a < AB_COUNT; a++) o.u8(h.cd[a]);
        o.u8(h.respawn10); o.u8(h.comboStep); o.u8(h.pendingClass); o.u8(h.spawnChoice);
        o.u8(h.buffEmber); o.u8(h.buffSap); o.u8(h.launch); o.u8(h.fxFlags);
        o.u32(h.lastSeq);
        for (uint8_t k : h.items) o.u8(k);
        o.u8(h.itemSpeed); o.u8(h.shop);
        o.u16(h.stats.kills); o.u16(h.stats.deaths); o.u16(h.stats.assists); o.u16(h.stats.captures);
        o.u16(h.stats.builds); o.u16(h.stats.destroys); o.u16(h.stats.unitKills);
        o.u32(h.stats.damage); o.u32(h.stats.healing);
        o.str(h.name);
    }
    o.u8(uint8_t(s.units.size()));
    for (auto& u : s.units) {
        o.u16(u.id); o.u8(u.type); o.u8(u.team); o.u8(u.anim); o.u8(u.flags); o.u8(u.hpPct); o.i8(u.facing); o.i8(u.owner);
        wpos(o, u.x); wpos(o, u.y);
    }
    o.u8(uint8_t(s.structs.size()));
    for (auto& st : s.structs) {
        o.u16(st.id); o.u8(st.type); o.u8(st.team); o.u8(st.built); o.u8(st.progress); o.u8(st.flags); o.i8(st.spot);
        wpos(o, st.x); wpos(o, st.y); o.u16(st.hp); o.u16(st.maxHp);
    }
    o.u8(uint8_t(s.projs.size()));
    for (auto& p : s.projs) {
        o.u16(p.id); o.u8(p.type); o.u8(p.team); wpos(o, p.x); wpos(o, p.y);
        o.i16(int16_t(clampf(p.vx, -32000, 32000))); o.i16(int16_t(clampf(p.vy, -32000, 32000)));
    }
    for (int f = 0; f < s.numFlags && f < MAX_FLAGS; f++) {
        const SnapFlag& fl = s.flags[f];
        o.u8(fl.owner); o.u8(fl.capTeam); o.u8(fl.progress); o.u8(fl.contested); wpos(o, fl.x); wpos(o, fl.y);
    }
    for (int t = 0; t < MAX_TEAMS; t++) {
        const SnapTeam& tm = s.teams[t];
        o.u8(uint8_t(tm.active | (tm.eliminated << 1) | (tm.ai << 2) | (tm.alarm << 3)));
        o.u8(tm.flags); o.u16(tm.supplies); o.i8(tm.castle); o.u8(tm.bossBuff); o.u8(tm.abyssBuff);
    }
    {
        const SnapBoss& b = s.boss;
        o.u8(b.phase);
        if (b.phase != BP_OFF) {
            o.u8(b.cast); o.u8(b.castPct); o.u8(b.flags); o.i8(b.facing);
            wpos(o, b.x); wpos(o, b.y); wpos(o, b.homeX); wpos(o, b.homeY);
            o.u16(b.hp); o.u16(b.maxHp); o.u16(b.spawnIn);
            o.u8(b.numMarks);
            for (int i = 0; i < b.numMarks && i < BOSS_MAX_MARKS; i++) { wpos(o, b.mx[i]); wpos(o, b.my[i]); }
        }
    }
    o.u8(uint8_t(std::min<size_t>(s.creatures.size(), MAX_CREATURES)));
    for (size_t i = 0; i < s.creatures.size() && i < size_t(MAX_CREATURES); i++) {
        const SnapCreature& c = s.creatures[i];
        o.u8(c.camp); o.u8(c.type); o.u8(c.anim); o.u8(c.flags); o.u8(c.hpPct); o.i8(c.facing);
        wpos(o, c.x); wpos(o, c.y); o.u8(uint8_t(clampf(c.animTime * 100.f, 0, 255)));
    }
    {
        uint8_t bits = 0;
        for (int i = 0; i < MAX_TRAPS; i++) if (s.trapOpen[i]) bits |= uint8_t(1u << i);
        o.u8(bits);
    }
        size_t ne = std::min<size_t>(s.events.size(), 200);
    o.u8(uint8_t(ne));
    for (size_t i = 0; i < ne; i++) {
        const GameEvent& e = s.events[i];
        o.u8(e.type); o.u8(e.a); o.u8(e.b); o.u8(e.c); o.i16(e.x); o.i16(e.y); o.u16(e.v);
    }
}

bool readSnapshot(ByteReader& r, Snapshot& s) {
    s.tick = r.u32(); s.time = r.f32(); s.timeLeft = r.f32(); s.suddenLeft = r.f32();
    s.state = r.u8(); s.winner = r.u8(); s.numTeams = r.u8(); s.numFlags = r.u8(); s.unitCap = r.u8();
    if (s.numTeams > MAX_TEAMS || s.numFlags > MAX_FLAGS || s.state > 2) return false;
    uint8_t mask = r.u8();
    for (int i = 0; i < MAX_HEROES; i++) {
        SnapHero& h = s.heroes[i];
        h = SnapHero();
        if (!(mask & (1 << i))) continue;
        h.active = true; h.slot = uint8_t(i);
        h.team = r.u8(); h.cls = r.u8(); h.state = r.u8(); h.level = r.u8(); h.flags = r.u8(); h.cosmetic = r.u8(); h.order = r.u8();
        h.facing = r.i8(); h.act = r.i8();
        h.x = r.f32(); h.y = r.f32(); h.vx = r.f32(); h.vy = r.f32();
        h.actTime = r.u16() / 100.f;
        h.status = r.u16();
        { uint8_t st = r.u8(); h.marks = st & 3; h.chill = (st >> 2) & 3; h.wind = (st >> 4) & 3; }
        h.fury = r.u8();
        h.coyote = r.u8() * 4.f / 1000.f; h.jumpBuffer = r.u8() * 4.f / 1000.f; h.dropTimer = r.u8() * 4.f / 1000.f;
        h.hp = r.u16(); h.maxHp = r.u16(); h.gold = r.u16(); h.xp = r.u16();
        for (int a = 0; a < AB_COUNT; a++) h.cd[a] = r.u8();
        h.respawn10 = r.u8(); h.comboStep = r.u8(); h.pendingClass = r.u8(); h.spawnChoice = r.u8();
        h.buffEmber = r.u8(); h.buffSap = r.u8(); h.launch = r.u8(); h.fxFlags = r.u8();
        h.lastSeq = r.u32();
        for (uint8_t& k : h.items) { k = r.u8(); if (k != NO_ITEM && k >= ITEM_COUNT) return false; }
        h.itemSpeed = r.u8(); h.shop = r.u8();
        h.stats.kills = r.u16(); h.stats.deaths = r.u16(); h.stats.assists = r.u16(); h.stats.captures = r.u16();
        h.stats.builds = r.u16(); h.stats.destroys = r.u16(); h.stats.unitKills = r.u16();
        h.stats.damage = r.u32(); h.stats.healing = r.u32();
        std::string nm = r.str(15);
        std::strncpy(h.name, nm.c_str(), 15);
        if (h.team >= MAX_TEAMS || h.cls >= CL_COUNT || h.state > 2 || h.act >= AB_COUNT) return false;
        if (h.pendingClass != 255 && h.pendingClass >= CL_COUNT) return false;
    }
    size_t nu = r.u8();
    if (nu > MAX_UNITS) return false;
    s.units.resize(nu);
    for (auto& u : s.units) {
        u.id = r.u16(); u.type = r.u8(); u.team = r.u8(); u.anim = r.u8(); u.flags = r.u8(); u.hpPct = r.u8();
        u.facing = r.i8(); u.owner = r.i8(); u.x = rpos(r); u.y = rpos(r);
        if (u.type >= UT_COUNT || u.team >= MAX_TEAMS) return false;
    }
    size_t ns = r.u8();
    if (ns > MAX_STRUCTS) return false;
    s.structs.resize(ns);
    for (auto& st : s.structs) {
        st.id = r.u16(); st.type = r.u8(); st.team = r.u8(); st.built = r.u8(); st.progress = r.u8(); st.flags = r.u8(); st.spot = r.i8();
        st.x = rpos(r); st.y = rpos(r); st.hp = r.u16(); st.maxHp = r.u16();
        if (st.type >= ST_COUNT || st.team >= MAX_TEAMS) return false;
    }
    size_t np = r.u8();
    if (np > MAX_PROJ) return false;
    s.projs.resize(np);
    for (auto& p : s.projs) {
        p.id = r.u16(); p.type = r.u8(); p.team = r.u8(); p.x = rpos(r); p.y = rpos(r);
        p.vx = float(r.i16()); p.vy = float(r.i16());
        if (p.type >= PJ_COUNT) return false;
    }
    for (int f = 0; f < MAX_FLAGS; f++) {
        SnapFlag& fl = s.flags[f];
        fl = SnapFlag();
        if (f >= s.numFlags) continue;
        fl.owner = r.u8(); fl.capTeam = r.u8(); fl.progress = r.u8(); fl.contested = r.u8(); fl.x = rpos(r); fl.y = rpos(r);
    }
    for (int t = 0; t < MAX_TEAMS; t++) {
        SnapTeam& tm = s.teams[t];
        uint8_t bits = r.u8();
        tm.active = bits & 1; tm.eliminated = (bits >> 1) & 1; tm.ai = (bits >> 2) & 1; tm.alarm = (bits >> 3) & 1;
        tm.flags = r.u8(); tm.supplies = r.u16(); tm.castle = r.i8(); tm.bossBuff = r.u8(); tm.abyssBuff = r.u8();
    }
    {
        SnapBoss& b = s.boss;
        b = SnapBoss();
        b.phase = r.u8();
        if (b.phase > BP_DEAD) return false;
        if (b.phase != BP_OFF) {
            b.cast = r.u8(); b.castPct = r.u8(); b.flags = r.u8(); b.facing = r.i8();
            b.x = rpos(r); b.y = rpos(r); b.homeX = rpos(r); b.homeY = rpos(r);
            b.hp = r.u16(); b.maxHp = r.u16(); b.spawnIn = r.u16();
            b.hpPct = b.maxHp ? uint8_t(std::min(255u, unsigned(b.hp) * 255u / b.maxHp)) : 0;
            b.numMarks = r.u8();
            if (b.cast > BC_RAIN || b.numMarks > BOSS_MAX_MARKS) return false;
            for (int i = 0; i < b.numMarks; i++) { b.mx[i] = rpos(r); b.my[i] = rpos(r); }
        }
    }
    size_t nc = r.u8();
    if (nc > size_t(MAX_CREATURES)) return false;
    s.creatures.resize(nc);
    for (auto& c : s.creatures) {
        c.camp = r.u8(); c.type = r.u8(); c.anim = r.u8(); c.flags = r.u8(); c.hpPct = r.u8(); c.facing = r.i8();
        c.x = rpos(r); c.y = rpos(r); c.animTime = r.u8() / 100.f;
    }
    {
        uint8_t bits = r.u8();
        for (int i = 0; i < MAX_TRAPS; i++) s.trapOpen[i] = (bits >> i) & 1;
    }
    size_t ne = r.u8();
    s.events.resize(ne);
    for (auto& e : s.events) {
        e.type = r.u8(); e.a = r.u8(); e.b = r.u8(); e.c = r.u8(); e.x = r.i16(); e.y = r.i16(); e.v = r.u16();
    }
    return r.ok && r.atEnd();
}

void interpolateSnapshot(const Snapshot& a, const Snapshot& b, float t, Snapshot& out) {
    out = b;
    out.events.clear();
    t = clampf(t, 0, 1);
    for (int i = 0; i < MAX_HEROES; i++) {
        const SnapHero& ha = a.heroes[i];
        SnapHero& ho = out.heroes[i];
        if (!ha.active || !ho.active || ha.state != ho.state) continue;
        if (absf(ha.x - ho.x) > 64 || absf(ha.y - ho.y) > 64) continue;  // teleporte (renascimento)
        ho.x = lerpf(ha.x, ho.x, t); ho.y = lerpf(ha.y, ho.y, t);
    }
    // ids ordenados por indice de pool: busca linear com cursor e suficiente para <= 96 itens
    for (auto& u : out.units)
        for (auto& ua : a.units)
            if (ua.id == u.id) { if (absf(ua.x - u.x) < 64) { u.x = lerpf(ua.x, u.x, t); u.y = lerpf(ua.y, u.y, t); } break; }
    for (auto& p : out.projs)
        for (auto& pa : a.projs)
            if (pa.id == p.id) { p.x = lerpf(pa.x, p.x, t); p.y = lerpf(pa.y, p.y, t); break; }
    if (a.boss.phase == BP_ALIVE && out.boss.phase == BP_ALIVE) out.boss.x = lerpf(a.boss.x, out.boss.x, t);
    for (auto& c : out.creatures)
        for (auto& ca : a.creatures)
            if (ca.camp == c.camp) { if (absf(ca.x - c.x) < 48) { c.x = lerpf(ca.x, c.x, t); c.y = lerpf(ca.y, c.y, t); } break; }
    out.time = lerpf(a.time, b.time, t);
    if (a.timeLeft >= 0 && b.timeLeft >= 0) out.timeLeft = lerpf(a.timeLeft, b.timeLeft, t);
}

void heroFromSnap(const SnapHero& sh, Hero& h) {
    h.active = sh.active;
    h.slot = sh.slot; h.team = sh.team; h.cls = sh.cls; h.state = HeroState(sh.state);
    h.level = sh.level;
    h.facing = sh.facing; h.act = sh.act; h.actTime = sh.actTime;
    h.body.pos = Vec2(sh.x, sh.y); h.body.vel = Vec2(sh.vx, sh.vy);
    h.body.w = 10; h.body.h = 20;
    h.body.onGround = (sh.flags & SH_GROUND) != 0;
    h.body.jumpHeld = (sh.flags & SH_JUMPHELD) != 0;
    h.body.coyote = sh.coyote; h.body.jumpBuffer = sh.jumpBuffer; h.body.dropTimer = sh.dropTimer;
    h.body.launch = sh.launch / 60.f;
    h.buffEmber = sh.buffEmber; h.buffSap = sh.buffSap;
    h.actAir = (sh.fxFlags & 16) != 0;
    h.blocking = (sh.flags & SH_BLOCK) != 0;
    h.stun = (sh.flags & SH_STUN) ? 0.1f : 0.f;
    // estados dos poderes que mexem no movimento previsto do cliente
    h.slow = (sh.status & SS_SLOW) ? 0.1f : 0.f; h.slowAmt = h.slow > 0 ? 0.15f * std::max<int>(1, sh.chill) : 0.f;
    h.roar = (sh.status & SS_ROAR) ? 0.1f : 0.f; h.berserk = (sh.status & SS_BERSERK) ? 0.1f : 0.f;
    h.hidden = (sh.status & SS_HIDDEN) != 0;
    h.marks = sh.marks; h.chill = sh.chill; h.wind = sh.wind; h.fury = sh.fury;
    h.freeze = (sh.flags & SH_FROZEN) ? 0.1f : 0.f;
    h.hp = sh.hp; h.maxHp = sh.maxHp;
    for (int k = 0; k < ITEM_SLOTS; k++) h.items[k] = sh.items[k];
    h.itemSpeed = sh.itemSpeed / 200.f;
}

int snapRespawnOptions(const Snapshot& s, const Map& m, int team, Vec2* out, int maxOut) {
    int n = 0;
    if (team < 0 || team >= MAX_TEAMS) return 0;
    int c = s.teams[team].castle;
    if (c >= 0 && c < int(m.castles.size()) && n < maxOut) out[n++] = m.castles[size_t(c)].spawn;
    std::vector<const SnapStruct*> bar;
    for (auto& st : s.structs) if (st.team == team && st.built && st.type == ST_BARRACKS) bar.push_back(&st);
    std::sort(bar.begin(), bar.end(), [](const SnapStruct* a, const SnapStruct* b) { return a->id < b->id; });
    for (auto* b : bar) if (n < maxOut) out[n++] = Vec2(b->x, b->y);
    if (m.advancedRespawn)
        for (int f = 0; f < s.numFlags && n < maxOut; f++)
            if (s.flags[f].owner == team) out[n++] = Vec2(s.flags[f].x, s.flags[f].y);
    return n;
}
