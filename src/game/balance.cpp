#include "balance.h"

#include "../core/json.h"
#include "../core/paths.h"

static const char* kClassIds[CL_COUNT] = {"elyel", "yohann", "pedragon", "leonhart", "brunor", "vithur", "danyel", "carolyna"};
static const char* kUnitIds[UT_COUNT] = {"soldier", "archer", "spearman", "knight", "healer", "siege"};
static const char* kStructIds[ST_COUNT] = {"gate", "core", "castle_tower", "turret", "barricade", "archer_tower",
                                           "magic_tower", "catapult", "ballista", "heal_post", "barracks", "reinforced_gate"};

const char* classKey(int c) { return (c >= 0 && c < CL_COUNT) ? kClassIds[c] : "?"; }
const char* heroKey(int c) {
    static const char* keys[CL_COUNT] = {"class.elyel", "class.yohann", "class.pedragon", "class.leonhart",
                                         "class.brunor", "class.vithur", "class.danyel", "class.carolyna"};
    return (c >= 0 && c < CL_COUNT) ? keys[c] : "?";
}
const char* unitKey(int u) { return (u >= 0 && u < UT_COUNT) ? kUnitIds[u] : "?"; }
const char* structKey(int s) { return (s >= 0 && s < ST_COUNT) ? kStructIds[s] : "?"; }

static int projFromName(const std::string& s) {
    static const char* names[PJ_COUNT] = {"arrow", "charged", "fireball", "ice", "bolt", "rock", "ballista", "tower_arrow", "orb", "rain",
                                            "wave", "shard", "dart", "boltx", "windblade"};
    for (int i = 0; i < PJ_COUNT; i++) if (s == names[i]) return i;
    return PJ_ARROW;
}
static AbKind kindFromName(const std::string& s) {
    struct { const char* n; AbKind k; } t[] = {
        {"melee", AbKind::Melee}, {"slam", AbKind::Slam}, {"projectile", AbKind::Projectile}, {"dash", AbKind::Dash},
        {"block", AbKind::Block}, {"dodge", AbKind::Dodge}, {"spin", AbKind::Spin}, {"rain", AbKind::Rain},
        {"explosion", AbKind::Explosion}, {"barrier", AbKind::Barrier}, {"repair", AbKind::Repair},
        {"turret", AbKind::Turret}, {"siege_boost", AbKind::SiegeBoost}, {"ultimate", AbKind::Ultimate}, {"power", AbKind::Power}};
    for (auto& e : t) if (s == e.n) return e.k;
    return AbKind::Melee;
}

const char* abilityKindKey(AbKind k) {
    switch (k) {
        case AbKind::Ultimate: return "ab.kind.ultimate";
        case AbKind::Power: return "ab.kind.power";
        case AbKind::Melee: return "ab.kind.melee";
        case AbKind::Slam: return "ab.kind.slam";
        case AbKind::Projectile: return "ab.kind.projectile";
        case AbKind::Dash: return "ab.kind.dash";
        case AbKind::Block: return "ab.kind.block";
        case AbKind::Dodge: return "ab.kind.dodge";
        case AbKind::Spin: return "ab.kind.spin";
        case AbKind::Rain: return "ab.kind.rain";
        case AbKind::Explosion: return "ab.kind.explosion";
        case AbKind::Barrier: return "ab.kind.barrier";
        case AbKind::Repair: return "ab.kind.repair";
        case AbKind::Turret: return "ab.kind.turret";
        case AbKind::SiegeBoost: return "ab.kind.siege_boost";
    }
    return "ab.kind.melee";
}

// FNV-1a sobre o texto dos arquivos (detecta dados diferentes entre aparelhos)
static void hashText(uint32_t& h, const std::string& s) {
    for (unsigned char c : s) { if (c == '\r') continue; h ^= c; h *= 16777619u; }
}

static bool loadFile(const std::string& path, Json& j, std::string& err, uint32_t& h) {
    std::string text;
    if (!readTextFile(path, text)) { err = "arquivo ausente: " + path; return false; }
    hashText(h, text);
    if (!Json::parse(text, j, err)) { err = path + ": " + err; return false; }
    return true;
}

#define F(obj, field, key) out.field = float(obj.num(key, out.field))
#define I(obj, field, key) out.field = int(obj.num(key, out.field))

static void readAbility(const Json& j, AbilityDef& a) {
    a.id = j.str("id", a.id);
    a.kind = kindFromName(j.str("kind", "melee"));
    a.cooldown = float(j.num("cooldown", a.cooldown));
    a.startup = float(j.num("startup", a.startup));
    a.active = float(j.num("active", a.active));
    a.recovery = float(j.num("recovery", a.recovery));
    a.dmg = float(j.num("damage", a.dmg));
    a.hitW = float(j.num("hitW", a.hitW));
    a.hitH = float(j.num("hitH", a.hitH));
    a.hitX = float(j.num("hitX", a.hitX));
    a.hitY = float(j.num("hitY", a.hitY));
    a.knock = float(j.num("knock", a.knock));
    a.knockUp = float(j.num("knockUp", a.knockUp));
    a.stun = float(j.num("stun", a.stun));
    if (j.has("proj")) a.proj = projFromName(j.str("proj"));
    a.speed = float(j.num("speed", a.speed));
    a.gravity = float(j.num("gravity", a.gravity));
    a.count = int(j.num("count", a.count));
    a.spread = float(j.num("spread", a.spread));
    a.radius = float(j.num("radius", a.radius));
    a.duration = float(j.num("duration", a.duration));
    a.value = float(j.num("value", a.value));
    a.dashSpeed = float(j.num("dashSpeed", a.dashSpeed));
    a.combo = int(j.num("combo", a.combo));
    a.structMult = float(j.num("structMult", a.structMult));
    a.moveMult = float(j.num("moveMult", a.moveMult));
    a.pierce = j.flag("pierce", a.pierce);
}

static const char* kItemLines[IL_COUNT] = {"sword", "shield", "orb", "dagger", "chalice", "hammer", "boots"};
static const char* kItemStats[IS_COUNT] = {"attack", "power", "hp", "defense", "crit", "lifesteal", "haste", "regen", "speed", "siege", "troops", "thorns", "slow"};
const char* itemLineKey(int l) { return kItemLines[l >= 0 && l < IL_COUNT ? l : 0]; }
const char* itemStatKey(int s) { return kItemStats[s >= 0 && s < IS_COUNT ? s : 0]; }

bool loadBalance(const std::string& baseDir, Balance& out, std::string& err) {
    uint32_t h = 2166136261u;
    Json b;
    if (!loadFile(joinPath(baseDir, "data/balance.json"), b, err, h)) return false;
    out.version = int(b.num("version", 1));
    const Json& ph = b["physics"];
    F(ph, gravity, "gravity"); F(ph, fallGravityMult, "fallGravityMult"); F(ph, apexGravityMult, "apexGravityMult");
    F(ph, maxFall, "maxFall"); F(ph, groundAccel, "groundAccel"); F(ph, airAccel, "airAccel");
    F(ph, friction, "friction"); F(ph, jumpCut, "jumpCut"); F(ph, coyote, "coyote"); F(ph, jumpBuffer, "jumpBuffer");
    const Json& da = b["dash"];
    F(da, dash.speed, "speed"); F(da, dash.time, "time"); F(da, dash.iframes, "iframes");
    F(da, dash.cooldown, "cooldown"); I(da, dash.airDashes, "airDashes");
    const Json& cb = b["combat"];
    F(cb, respawnTime, "respawnTime"); F(cb, spawnProtect, "spawnProtect"); F(cb, stunImmunity, "stunImmunity");
    F(cb, backstabMult, "backstabMult"); F(cb, critChance, "critChance"); F(cb, critMult, "critMult");
    F(cb, assistWindow, "assistWindow"); F(cb, castleRegen, "castleRegen"); F(cb, blockReduction, "blockReduction");
    F(cb, maxStun, "maxStun"); F(cb, defenseK, "defenseK"); F(cb, unitVsHero, "unitVsHero");
    F(cb, blockMaxHold, "blockMaxHold");
    if (cb["botDamage"].size() == 3)
        for (int k = 0; k < 3; k++) out.botDamage[k] = float(cb["botDamage"].at(size_t(k)).asNumber(out.botDamage[k]));
    const Json& cp = b["capture"];
    F(cp, captureTime, "time"); F(cp, neutralizeTime, "neutralizeTime"); F(cp, captureMaxMult, "maxMult");
    F(cp, capturePerExtra, "perExtra"); F(cp, captureDecay, "decayRate"); F(cp, captureRadiusX, "radiusX");
    F(cp, captureRadiusY, "radiusY"); F(cp, comebackAfter, "comebackAfter");
    const Json& ec = b["economy"];
    F(ec, arenaGoldPerSec, "arenaGoldPerSec"); F(ec, goldPerSec, "goldPerSec"); F(ec, goldPerFlag, "goldPerFlag"); F(ec, suppliesBase, "suppliesBase");
    F(ec, suppliesPerFlag, "suppliesPerFlag"); I(ec, goldKillUnit, "killUnit"); I(ec, goldKillHero, "killHero");
    I(ec, goldCapture, "capture"); I(ec, goldAssist, "assist"); I(ec, goldDestroy, "destroyStructure");
    I(ec, goldCastlePart, "destroyCastlePart"); I(ec, goldMax, "goldMax"); I(ec, suppliesMax, "suppliesMax");
    I(ec, startGold, "startGold"); I(ec, startSupplies, "startSupplies"); F(ec, comebackGold, "comebackGold");
    F(ec, comebackSupplies, "comebackSupplies"); F(ec, repairCostPerHp, "repairCostPerHp"); F(ec, repairRate, "repairRate");
    const Json& pr = b["progression"];
    if (pr["thresholds"].isArray()) {
        out.levelXp.clear();
        for (auto& e : pr["thresholds"].elements()) out.levelXp.push_back(int(e.asNumber()));
        if (out.levelXp.empty()) out.levelXp.push_back(0);
    }
    F(pr, lvlHp, "hp"); F(pr, lvlDmg, "damage"); F(pr, lvlCd, "cooldown"); F(pr, lvlDef, "defense"); F(pr, lvlBuild, "build");
    const Json& xp = pr["xp"];
    I(xp, xpKillHero, "killHero"); I(xp, xpAssist, "assist"); I(xp, xpKillUnit, "killUnit"); I(xp, xpCapture, "capture");
    I(xp, xpDefend, "defend"); I(xp, xpBuild, "build"); I(xp, xpDestroy, "destroy");
    F(xp, xpRepairPer100, "repairPer100"); F(xp, xpHealPer100, "healPer100");
    const Json& cs = b["castle"];
    F(cs, gateHp, "gateHp"); F(cs, coreHp, "coreHp"); F(cs, towerHp, "towerHp");
    F(cs, fortifyUntil, "fortifyUntil"); F(cs, fortifyMult, "fortifyMult");
    const Json& tr = b["troops"];
    I(tr, unitCap, "unitCap"); F(tr, aggroRange, "aggroRange"); F(tr, retreatHp, "retreatHp");
    F(tr, freeWaveInterval, "freeWaveInterval"); I(tr, freeWaveCount, "freeWaveCount");
    const Json& mt = b["match"];
    F(mt, suddenDeath, "suddenDeath");
    F(cb, respawnPerMin, "respawnPerMin");
    const Json& bo = b["boss"];
    {
        out.boss.enabled = bo.isObject() ? bo.flag("enabled", true) : false;
        F(bo, boss.spawnFraction, "spawnFraction"); F(bo, boss.minSpawn, "minSpawn"); F(bo, boss.unlimitedSpawn, "unlimitedSpawn");
        F(bo, boss.warn, "warn"); F(bo, boss.respawn, "respawn"); F(bo, boss.minLeft, "minLeft");
        F(bo, boss.hp, "hp"); F(bo, boss.hpPerHero, "hpPerHero");
        F(bo, boss.punchDamage, "punchDamage"); F(bo, boss.punchRange, "punchRange"); F(bo, boss.punchCd, "punchCd");
        F(bo, boss.punchWindup, "punchWindup"); F(bo, boss.slamDamage, "slamDamage"); F(bo, boss.slamRadius, "slamRadius");
        F(bo, boss.slamWindup, "slamWindup"); F(bo, boss.slamStun, "slamStun"); F(bo, boss.rainDamage, "rainDamage");
        F(bo, boss.rainRadius, "rainRadius"); F(bo, boss.rainWindup, "rainWindup"); F(bo, boss.abilityCd, "abilityCd");
        F(bo, boss.aggroX, "aggroX"); F(bo, boss.aggroY, "aggroY"); F(bo, boss.leash, "leash"); F(bo, boss.roam, "roam");
        F(bo, boss.speed, "speed"); F(bo, boss.healPct, "healPct"); F(bo, boss.resetDelay, "resetDelay");
        F(bo, boss.vsUnitMult, "vsUnitMult"); F(bo, boss.buffTime, "buffTime"); F(bo, boss.buffUnitDmg, "buffUnitDmg");
        F(bo, boss.buffUnitArmor, "buffUnitArmor"); F(bo, boss.buffStructMult, "buffStructMult");
        I(bo, boss.goldTeam, "goldTeam"); I(bo, boss.xpTeam, "xpTeam");
    }
    const Json& jg = b["jungle"];
    F(jg, emberDamage, "emberDamage"); F(jg, sapCooldown, "sapCooldown"); F(jg, sapRegen, "sapRegen");
    F(jg, abyssSpeed, "abyssSpeed"); F(jg, abyssArmor, "abyssArmor");
    out.creatures.clear();
    for (auto& c : jg["creatures"].elements()) {
        Balance::CreatureDef d;
        d.id = c.str("id");
        d.hp = float(c.num("hp", d.hp)); d.damage = float(c.num("damage", d.damage)); d.range = float(c.num("range", d.range));
        d.cooldown = float(c.num("cooldown", d.cooldown)); d.windup = float(c.num("windup", d.windup));
        d.area = float(c.num("area", d.area)); d.speed = float(c.num("speed", d.speed));
        d.w = float(c.num("w", d.w)); d.h = float(c.num("h", d.h)); d.leash = float(c.num("leash", d.leash));
        d.respawn = float(c.num("respawn", d.respawn)); d.firstSpawn = float(c.num("firstSpawn", d.firstSpawn));
        d.sprite = float(c.num("sprite", d.sprite));
        d.gold = int(c.num("gold", d.gold)); d.xp = int(c.num("xp", d.xp));
        std::string bf = c.str("buff", "none");
        d.buff = bf == "ember" ? Balance::BUFF_EMBER : bf == "sap" ? Balance::BUFF_SAP : bf == "abyss" ? Balance::BUFF_ABYSS : Balance::BUFF_NONE;
        d.buffTime = float(c.num("buffTime", d.buffTime));
        d.big = c.flag("big", false);
        out.creatures.push_back(d);
    }

    for (int c = 0; c < CL_COUNT; c++) {
        Json j;
        if (!loadFile(joinPath(baseDir, std::string("data/classes/") + kClassIds[c] + ".json"), j, err, h)) return false;
        ClassDef& d = out.classes[c];
        d.id = kClassIds[c];
        d.hp = float(j.num("hp", d.hp)); d.attack = float(j.num("attack", d.attack));
        d.speed = float(j.num("speed", d.speed)); d.defense = float(j.num("defense", d.defense));
        d.jump = float(j.num("jump", d.jump));
        d.buildSpeed = float(j.num("buildSpeed", d.buildSpeed)); d.buildCost = float(j.num("buildCost", d.buildCost));
        static const char* slots[AB_COUNT] = {"basic", "skill1", "skill2", "special", "defense"};
        const Json& abs = j["abilities"];
        for (int s = 0; s < AB_COUNT; s++) {
            if (!abs.has(slots[s])) { err = std::string("classe ") + kClassIds[c] + " sem habilidade " + slots[s]; return false; }
            readAbility(abs[slots[s]], d.ab[s]);
        }
    }

    Json uj;
    if (!loadFile(joinPath(baseDir, "data/units/units.json"), uj, err, h)) return false;
    for (int u = 0; u < UT_COUNT; u++) {
        const Json& j = uj[kUnitIds[u]];
        if (!j.isObject()) { err = std::string("unidade ausente: ") + kUnitIds[u]; return false; }
        UnitDef& d = out.units[u];
        d.id = kUnitIds[u];
        std::string role = j.str("role", "melee");
        d.role = role == "ranged" ? UnitRole::Ranged : role == "reach" ? UnitRole::Reach : role == "heavy" ? UnitRole::Heavy
               : role == "healer" ? UnitRole::Healer : role == "siege" ? UnitRole::Siege : UnitRole::Melee;
        d.hp = float(j.num("hp", d.hp)); d.attack = float(j.num("attack", d.attack)); d.range = float(j.num("range", d.range));
        d.speed = float(j.num("speed", d.speed)); d.cooldown = float(j.num("cooldown", d.cooldown));
        d.windup = float(j.num("windup", d.windup)); d.cost = int(j.num("cost", d.cost));
        d.structMult = float(j.num("structMult", d.structMult)); d.unitMult = float(j.num("unitMult", d.unitMult));
        if (j.has("proj")) d.proj = projFromName(j.str("proj"));
        d.projSpeed = float(j.num("projSpeed", d.projSpeed));
        d.w = float(j.num("w", d.w)); d.h = float(j.num("h", d.h)); d.heal = float(j.num("heal", d.heal));
    }

    Json sj;
    if (!loadFile(joinPath(baseDir, "data/structures/structures.json"), sj, err, h)) return false;
    for (int s = 0; s < ST_COUNT; s++) {
        const Json& j = sj[kStructIds[s]];
        if (!j.isObject()) { err = std::string("estrutura ausente: ") + kStructIds[s]; return false; }
        StructDef& d = out.structs[s];
        d.id = kStructIds[s];
        std::string role = j.str("role", "blocker");
        d.role = role == "gate" ? StructRole::Gate : role == "core" ? StructRole::Core : role == "tower" ? StructRole::Tower
               : role == "magic_tower" ? StructRole::MagicTower : role == "catapult" ? StructRole::Catapult
               : role == "ballista" ? StructRole::Ballista : role == "heal_post" ? StructRole::HealPost
               : role == "barracks" ? StructRole::Barracks : StructRole::Blocker;
        d.hp = float(j.num("hp", d.hp)); d.buildTime = float(j.num("buildTime", d.buildTime));
        d.w = float(j.num("w", d.w)); d.h = float(j.num("h", d.h)); d.cost = int(j.num("cost", d.cost));
        d.range = float(j.num("range", d.range)); d.damage = float(j.num("damage", d.damage));
        d.cooldown = float(j.num("cooldown", d.cooldown)); d.heal = float(j.num("heal", d.heal));
        d.radius = float(j.num("radius", d.radius)); d.lifetime = float(j.num("lifetime", d.lifetime));
        if (j.has("proj")) d.proj = projFromName(j.str("proj"));
        d.projSpeed = float(j.num("projSpeed", d.projSpeed));
        d.blocks = j.flag("blocks", d.blocks); d.castleOnly = j.flag("castleOnly", d.castleOnly);
    }
    Json it;
    if (!loadFile(joinPath(baseDir, "data/items.json"), it, err, h)) return false;
    for (int k = 0; k < ITEM_TIERS; k++) out.items.cost[k] = int(it["cost"].at(size_t(k)).asNumber(out.items.cost[k]));
    out.items.sell = float(it.num("sell", out.items.sell));
    out.items.fightDelay = float(it.num("fightDelay", out.items.fightDelay));
    if (it["lines"].size() != IL_COUNT) { err = "items.json: linhas"; return false; }
    for (int l = 0; l < IL_COUNT; l++) {
        const Json& j = it["lines"].at(size_t(l));
        if (j.str("id", "") != kItemLines[l]) { err = std::string("items.json: esperado ") + kItemLines[l]; return false; }
        for (int s = 0; s < IS_COUNT; s++)
            if (j[kItemStats[s]].size() == ITEM_TIERS)
                for (int k = 0; k < ITEM_TIERS; k++) out.items.lines[l].stat[s][k] = float(j[kItemStats[s]].at(size_t(k)).asNumber(0));
    }
    for (int c = 0; c < CL_COUNT; c++)
        for (int k = 0; k < 4; k++) {
            const Json& bj = it["builds"][out.classes[c].id];
            if (bj.size() != 4) { err = "items.json: builds"; return false; }
            std::string id = bj.at(size_t(k)).asString();
            for (int l = 0; l < IL_COUNT; l++) if (id == kItemLines[l]) out.items.build[c][k] = uint8_t(l);
        }
    out.structs[ST_GATE].hp = out.gateHp;
    out.structs[ST_CORE].hp = out.coreHp;
    out.structs[ST_CTOWER].hp = out.towerHp;
    out.hash = h;
    return true;
}
