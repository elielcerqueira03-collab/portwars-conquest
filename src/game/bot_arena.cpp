// IA de combate da Arena PvP: um "jogador" de luta, nao um soldado de castelo.
//
// Camadas (de cima para baixo, a cada passo):
//  1. Alvo: pontuacao por distancia real, vida do alvo, alvo ocupado com outro (terceiro na briga), vinganca
//     (quem bateu por ultimo), alvo travado (atordoado/congelado) e anti-bando (bots nao caem todos no mesmo).
//  2. Leitura do oponente: sabe a fase do golpe dele (preparacao, ativo, recuperacao) e o alcance da arma
//     (caixa do golpe, raio, projetil). Na preparacao defende/esquiva/troca; na recuperacao pune.
//  3. Ultimate inimiga: a cena de 0,6 s e o aviso; o bot foge, se defende ou some.
//  4. Ataque: escolhe a habilidade pronta que alcanca agora; mira projetil prevendo a altura do alvo na chegada;
//     cancela o basico na habilidade quando acerta; guarda a ultimate para o golpe que mata, o alvo travado ou o grupo.
//  5. Distancia: corpo a corpo cola no alcance da arma e dança (entra/sai); atirador mantem 110-150 px e foge de quem
//     encosta; com pouca vida e em desvantagem, desengaja usando as fugas do kit.
//  6. Imperfeicao humana: tempo de reacao e chance de aproveitar a chance dependem da dificuldade.
#include <cmath>

#include "sim.h"

namespace simx {

namespace {

struct Reach { float minX = 0, maxX = 20, dy = 14; bool proj = false; float speed = 0, grav = 0, vy0 = 0; bool gap = false; bool self = false; };

struct Skill { float react, rate; };
Skill skillFor(Difficulty d) {
    switch (d) {
        case Difficulty::Easy: return {0.42f, 0.35f};
        case Difficulty::Hard: return {0.11f, 0.95f};
        default: return {0.22f, 0.7f};
    }
}

const AbilityDef& abOf(const World& w, const Hero& h, int s) { return w.bal->classes[h.cls].ab[s]; }

// alcance de cada habilidade, a frente do heroi (px). Para os poderes v2, do desenho de docs/PODERES_v2.md.
Reach reachOf(const World& w, const Hero& h, int s) {
    const AbilityDef& a = abOf(w, h, s);
    Reach r;
    switch (a.kind) {
        case AbKind::Melee: case AbKind::Slam: case AbKind::Dash:
            r.maxX = a.hitX + a.hitW * 0.5f + (a.kind == AbKind::Dash ? a.dashSpeed * a.active : 0.f);
            r.dy = a.hitH * 0.5f + 6.f; r.gap = a.kind == AbKind::Dash; break;
        case AbKind::Spin: r.minX = -a.radius; r.maxX = a.radius + 4.f; r.dy = a.hitH * 0.5f + 6.f; break;
        case AbKind::Projectile: case AbKind::Rain:
            r.maxX = std::min(240.f, a.speed * 0.85f); r.dy = 12.f; r.proj = true; r.speed = a.speed;
            r.grav = a.gravity; r.vy0 = a.gravity > 0 ? -40.f : 0.f;   // mesmo lancamento de fireAbility
            break;
        default: break;
    }
    if (a.kind == AbKind::Ultimate) {
        r.minX = -60.f; r.maxX = a.radius > 0 ? std::min(a.radius, 150.f) : 110.f; r.dy = 70.f;
        if (h.cls == CL_LEONHART) { r.minX = 0; r.maxX = a.dashSpeed * a.active; r.dy = 20.f; }
        if (h.cls == CL_BRUNOR) { r.minX = -50.f; r.maxX = 50.f; r.dy = 30.f; r.self = true; }
    }
    if (a.kind == AbKind::Power) {
        int code = h.cls * 2 + (s == AB_SKILL2 ? 1 : 0);
        if (s == AB_DEFENSE) { r.maxX = 0; return r; }
        switch (code) {
            case CL_ELYEL * 2: r.maxX = 170; r.dy = 10; r.proj = true; r.speed = a.speed; break;           // onda rente ao chao
            case CL_ELYEL * 2 + 1: r.minX = 20; r.maxX = 72; r.dy = 14; r.gap = true; break;               // passo cortante
            case CL_YOHANN * 2: r.maxX = 220; r.dy = 12; r.proj = true; r.speed = a.speed; break;
            case CL_YOHANN * 2 + 1: r.minX = 10; r.maxX = 34; r.dy = 20; break;                            // muralha joga para cima
            case CL_PEDRAGON * 2: r.minX = 10; r.maxX = 66; r.dy = 14; break;                              // pilares
            case CL_PEDRAGON * 2 + 1: r.minX = -a.radius; r.maxX = a.radius; r.dy = 40; r.self = true; break;
            case CL_LEONHART * 2: r.minX = 30; r.maxX = 110; r.dy = 30; r.gap = true; break;               // bote
            case CL_LEONHART * 2 + 1: r.minX = -30; r.maxX = 32; r.dy = 18; break;
            case CL_BRUNOR * 2: r.minX = -10; r.maxX = 46; r.dy = 20; break;
            case CL_BRUNOR * 2 + 1: r.minX = -50; r.maxX = 50; r.dy = 22; break;                           // ciclone puxa
            case CL_VITHUR * 2: r.maxX = 220; r.dy = 14; r.proj = true; r.speed = a.speed; break;
            case CL_VITHUR * 2 + 1: r.minX = -110; r.maxX = 110; r.dy = 50; r.gap = true; break;           // aparece nas costas
            case CL_DANYEL * 2: r.maxX = 260; r.dy = 14; r.proj = true; r.speed = a.speed; break;
            case CL_DANYEL * 2 + 1: r.minX = 30; r.maxX = 140; r.dy = 30; break;                           // torreta
            case CL_CAROLYNA * 2: r.minX = 20; r.maxX = 105; r.dy = 14; r.gap = true; break;               // investida
            case CL_CAROLYNA * 2 + 1: r.minX = 10; r.maxX = 46; r.dy = 30; break;                          // tornado
            default: break;
        }
    }
    return r;
}

float hpRatio(const Hero& h) { return h.hp / std::max(1.f, h.maxHp); }

// dano esperado de uma habilidade no alvo (ataque * multiplicador * defesa)
float estDamage(const World& w, const Hero& h, const Hero& o, int s) {
    const AbilityDef& a = abOf(w, h, s);
    float mult = a.dmg;
    if (a.kind == AbKind::Ultimate && (h.cls == CL_ELYEL)) mult *= 0.55f * 6.f + 1.3f;   // 6 cortes + queda
    if (a.kind == AbKind::Ultimate && h.cls == CL_VITHUR) mult *= 1.25f;                 // critico pelas costas
    float def = heroDefense(w, o);
    return heroAttack(w, h) * mult * w.bal->defenseK / (w.bal->defenseK + def);
}

// o alvo esta dentro da faixa de alcance (a frente) agora?
bool inBand(const Hero& h, const Reach& r, float dx, float dy) {
    // a caixa do golpe pega o corpo inteiro do alvo (20 px de altura e 10 de largura): margem de corpo
    float fwd = dx * float(h.facing);
    return fwd >= r.minX - 6.f && fwd <= r.maxX + 5.f && absf(dy) <= std::max(r.dy, 16.f) + 4.f;
}

// projetil: a altura prevista do alvo quando o tiro chegar bate com a altura do tiro?
// altura do projetil (relativa aos pes de quem atira) apos t segundos: sai a 12 px do chao, com impulso e gravidade
float projY(const Reach& r, float t) { return -12.f + r.vy0 * t + 0.5f * r.grav * t * t; }

bool aimOk(const Hero& o, const Reach& r, float dx, float dy) {
    if (r.speed <= 1.f) return absf(dy) <= r.dy + 6.f;
    float t = absf(dx) / r.speed;
    float g = o.body.onGround ? 0.f : 900.f;
    float predY = dy + o.body.vel.y * t + 0.5f * g * t * t * (o.body.vel.y > 0 ? 1.5f : 1.f);
    float center = predY - 10.f;                       // meio do corpo do alvo (20 px)
    return absf(projY(r, t) - center) <= 10.f;
}

// maior distancia em que o tiro ainda passa na altura do corpo de um alvo no mesmo nivel
float effectiveRange(const Reach& r) {
    if (!r.proj || r.speed <= 1.f) return r.maxX;
    float best = 0;
    for (float x = 8.f; x <= r.maxX; x += 4.f) {
        if (absf(projY(r, x / r.speed) + 10.f) <= 9.f) best = x;
        else if (best > 0) break;
    }
    return best > 0 ? best : r.maxX;
}

}  // namespace

void botArena(World& w, int slot, BotBrain* all, InputCmd& out) {
    BotBrain& br = all[slot];
    Hero& h = w.heroes[slot];
    const Balance& b = *w.bal;
    Skill sk = skillFor(w.settings.difficulty);
    out = InputCmd();
    out.seq = ++br.seq;
    auto press = [&](uint16_t bt) { if (!(br.lastButtons & bt)) out.buttons |= bt; };
    auto done = [&]() { br.lastButtons = out.buttons; };
    if (h.state != HeroState::Alive) { br.aTarget = -1; done(); return; }

    Vec2 pos = h.body.pos;
    float myHp = hpRatio(h);
    br.react -= SIM_DT; br.aRetarget -= SIM_DT; br.aDisengage -= SIM_DT; br.aDance -= SIM_DT;
    if (br.blockHold > 0) br.blockHold -= SIM_DT;
    if (br.jumpHold > 0) br.jumpHold -= SIM_DT;

    // ---------------------------------------------------------------- 1. alvo
    auto visible = [&](const Hero& o) { return o.active && o.state == HeroState::Alive && w.isEnemy(o.team, h.team) && o.stealth <= 0 && !o.hidden; };
    if (br.aTarget < 0 || br.aRetarget <= 0 || !visible(w.heroes[br.aTarget])) {
        br.aRetarget = 0.45f + w.rng.range(0.f, 0.3f);
        float best = 1e9f; int pick = -1;
        for (int j = 0; j < MAX_HEROES; j++) {
            const Hero& o = w.heroes[j];
            if (!visible(o)) continue;
            float dx = o.body.pos.x - pos.x, dy = o.body.pos.y - pos.y;
            float s = absf(dx) + absf(dy) * 1.6f + 20.f;
            s *= 0.5f + 0.5f * hpRatio(o);                                             // fraco atrai
            if (o.stun > 0 || o.freeze > 0) s *= 0.6f;                                 // travado: hora de punir
            if (h.dmgFrom[j] > b.assistWindow - 2.5f) s *= 0.7f;                       // vinganca: quem acabou de bater
            int busy = 0;                                                              // terceiro na briga: alvo ocupado com outro
            for (int k = 0; k < MAX_HEROES; k++)
                if (k != j && k != slot && w.heroes[k].active && w.heroes[k].state == HeroState::Alive &&
                    absf(w.heroes[k].body.pos.x - o.body.pos.x) < 50.f && absf(w.heroes[k].body.pos.y - o.body.pos.y) < 30.f) busy++;
            if (busy) s *= 0.8f;
            int hunters = 0;                                                           // anti-bando
            for (int k = 0; k < MAX_HEROES; k++) if (k != slot && w.heroes[k].active && w.heroes[k].bot && all[k].aTarget == j) hunters++;
            if (hpRatio(o) > 0.35f) s *= 1.f + 0.35f * float(hunters);
            if (j == br.aTarget) s *= 0.85f;                                           // nao fica trocando de alvo a toa
            if (s < best) { best = s; pick = j; }
        }
        br.aTarget = pick;
    }
    if (br.aTarget < 0) {
        // ninguem visivel: patrulha o centro e as plataformas
        NavIntent ni = navToward(*w.map, h.body, float(w.map->pixelW()) * (0.35f + 0.3f * float((w.tick / 300 + slot) % 2)), pos.y - 40.f);
        out.mx = int8_t(ni.mx);
        if (ni.jump) { press(BTN_JUMP); br.jumpHold = 0.3f; }
        done();
        return;
    }
    Hero& t = w.heroes[br.aTarget];
    float dx = t.body.pos.x - pos.x, dy = t.body.pos.y - pos.y;
    float adx = absf(dx);
    int face = dx >= 0 ? 1 : -1;
    const AbilityDef& basic = abOf(w, h, AB_BASIC);
    bool ranged = basic.kind == AbKind::Projectile;
    Reach rb = reachOf(w, h, AB_BASIC);

    // ---------------------------------------------------------------- 2/3. ameacas: golpes e ultimates inimigas
    bool evade = false; int evadeDir = -face;
    const AbilityDef& defA = abOf(w, h, AB_DEFENSE);
    {
        bool anyAct = false;
        for (int j = 0; j < MAX_HEROES; j++) {
            const Hero& o = w.heroes[j];
            if (!o.active || o.state != HeroState::Alive || !w.isEnemy(o.team, h.team) || o.act < 0) continue;
            anyAct = true;
            // percepcao: o golpe so e "visto" depois do tempo de reacao, e uma vez por golpe
            int key = j * 8 + o.act;
            if (key == br.aThreatKey || o.actTime < sk.react * 0.6f) continue;
            const AbilityDef& oa = abOf(w, o, o.act);
            Reach orr = reachOf(w, o, o.act);
            float odx = pos.x - o.body.pos.x, ody = pos.y - o.body.pos.y;
            float fwd = odx * float(o.facing);
            bool ult = oa.kind == AbKind::Ultimate;
            float margin = ult ? 30.f : 10.f;
            bool threat = (ult ? absf(odx) < orr.maxX + margin && absf(ody) < 90.f
                               : fwd >= orr.minX - margin && fwd <= orr.maxX + margin && absf(ody) <= orr.dy + 8.f);
            if (!threat) continue;
            float remain = oa.startup - o.actTime;   // tempo ate o golpe sair
            if (remain > 0.02f) {
                br.aThreatKey = key;
                if (!w.rng.chance(sk.rate)) break;   // nem sempre le a tempo
                // troca: o nosso basico sai antes do dele e o alvo esta no alcance -> interrompe
                if (!ult && h.act < 0 && h.cd[AB_BASIC] <= 0 && basic.startup < remain - 0.03f && inBand(h, rb, dx, dy) && h.facing == face) {
                    press(BTN_ATTACK);
                    break;
                }
                // golpe leve: bloquear (se o kit tem guarda) ou seguir batendo; fugir de basico so perde dano
                bool heavyHit = ult || oa.dmg >= 1.4f || oa.kind == AbKind::Slam || oa.kind == AbKind::Power;
                if (!heavyHit && defA.kind != AbKind::Block) break;
                evade = true; evadeDir = odx >= 0 ? 1 : -1;
                if (defA.kind == AbKind::Block && !ult && h.cd[AB_DEFENSE] <= 0 && h.act < 0) {
                    br.blockHold = remain + oa.active + 0.05f;                      // aparo do Elyel sai natural (bloqueio cedo)
                } else if (h.cd[AB_DEFENSE] <= 0 && defA.kind != AbKind::Block && h.act < 0) {
                    out.mx = int8_t(evadeDir);                                       // esquiva / bastiao / veu / muralha / clone
                    press(BTN_DEFEND);
                } else if (h.dashCd <= 0 && (h.body.onGround || h.airDashLeft > 0)) {
                    out.mx = int8_t(evadeDir); press(BTN_DASH);
                } else if (h.body.onGround) {
                    press(BTN_JUMP); br.jumpHold = 0.3f;                             // pula ondas e pancadas no chao
                }
                break;
            }
            // recuperacao do golpe dele: janela de punicao (tratada no ataque abaixo)
        }
        if (!anyAct) br.aThreatKey = -1;
        // projeteis vindo
        if (!evade && br.react <= 0)
            for (int i = 0; i < MAX_PROJ; i++) {
                const Projectile& p = w.projs[i];
                if (!p.active || !w.isEnemy(p.team, h.team)) continue;
                float pdx = pos.x - p.pos.x, pdy = absf((pos.y - 12.f) - p.pos.y);
                if (absf(pdx) > 90.f || pdy > 20.f || pdx * p.vel.x <= 0) continue;
                br.react = sk.react;
                if (!w.rng.chance(sk.rate)) break;
                bool reflect = h.cls == CL_PEDRAGON && defA.kind == AbKind::Power && h.cd[AB_DEFENSE] <= 0;
                bool wall = h.cls == CL_DANYEL && h.cd[AB_DEFENSE] <= 0;
                if ((reflect || wall) && h.act < 0) { out.mx = int8_t(p.vel.x > 0 ? -1 : 1); press(BTN_DEFEND); }
                else if (h.body.onGround) { press(BTN_JUMP); br.jumpHold = 0.3f; }
                else if (h.dashCd <= 0 && h.airDashLeft > 0) { out.mx = int8_t(p.vel.x > 0 ? 1 : -1); press(BTN_DASH); }
                break;
            }
    }
    if (br.blockHold > 0) {
        // guarda erguida virada para o atacante
        if (h.facing != face && !h.blocking) out.mx = int8_t(face);
        else { out.buttons |= BTN_DEFEND; out.mx = 0; }
        done();
        return;
    }

    // ---------------------------------------------------------------- 5. desengajar com pouca vida
    float tHp = hpRatio(t);
    bool killable = false;
    for (int s = AB_BASIC; s <= AB_SPECIAL; s++)
        if (h.cd[s] <= 0 && estDamage(w, h, t, s) >= t.hp * 0.95f) killable = true;
    // sem cura na arena: fugir de um so adia a morte. Desengaja so quando dois ou mais estao em cima
    int foesNear = 0;
    for (auto& o : w.heroes) if (visible(o) && absf(o.body.pos.x - pos.x) < 110.f && absf(o.body.pos.y - pos.y) < 50.f) foesNear++;
    if (myHp < 0.35f && foesNear >= 2 && !killable && br.aDisengage <= 0) br.aDisengage = 1.6f;
    if (br.aDisengage > 0 && (killable || myHp > 0.5f)) br.aDisengage = 0;
    if (br.aDisengage > 0 && adx < 140.f) {
        int away = -face;
        out.mx = int8_t(away);
        // fugas do kit
        if (h.act < 0) {
            if ((h.cls == CL_VITHUR || h.cls == CL_YOHANN || h.cls == CL_CAROLYNA || h.cls == CL_BRUNOR) && h.cd[AB_DEFENSE] <= 0 && adx < 70) press(BTN_DEFEND);
            else if (h.dashCd <= 0 && adx < 60) press(BTN_DASH);
            else if (h.body.onGround && (w.tick + slot) % 20 == 0) { press(BTN_JUMP); br.jumpHold = 0.35f; }
        }
        // atirador foge atirando: vira e dispara quando abre distancia
        if (ranged && adx > 90 && h.act < 0 && h.cd[AB_BASIC] <= 0 && aimOk(t, rb, dx, dy)) { out.mx = int8_t(face); press(BTN_ATTACK); }
        done();
        return;
    }

    // ---------------------------------------------------------------- 4. ataque
    bool facingOk = h.facing == face;
    bool punish = t.act >= 0 && t.actTime > abOf(w, t, t.act).startup + abOf(w, t, t.act).active;   // ele esta se recuperando
    bool locked = t.stun > 0 || t.freeze > 0;
    bool fired = false;
    if (h.act < 0 || (h.act == AB_BASIC && h.actTime >= basic.startup + basic.active)) {
        // ultimate: golpe que mata, alvo travado ou grupo junto
        if (h.cd[AB_SPECIAL] <= 0) {
            Reach ru = reachOf(w, h, AB_SPECIAL);
            int inRange = 0;
            for (auto& o : w.heroes)
                if (visible(o) && absf(o.body.pos.x - pos.x) < ru.maxX + 10.f && absf(o.body.pos.y - pos.y) < ru.dy) inRange++;
            bool good = inRange >= 2 || (inRange >= 1 && (estDamage(w, h, t, AB_SPECIAL) >= t.hp * 0.9f || locked || tHp < 0.75f));
            if (ru.self) good = adx < 60.f && myHp > 0.3f;   // furia: entra na briga
            if (h.cls == CL_LEONHART) good = good && facingOk && inBand(h, ru, dx, dy);
            if (good && w.rng.chance(sk.rate)) { press(BTN_SPECIAL); fired = true; }
        }
        // habilidades Q/W: a que alcanca agora, priorizando dano, punicao e alvo travado
        if (!fired && facingOk) {
            int bestS = -1; float bestV = 0;
            for (int s = AB_SKILL1; s <= AB_SKILL2; s++) {
                if (h.cd[s] > 0) continue;
                Reach r = reachOf(w, h, s);
                bool ok = r.self ? (adx < r.maxX && absf(dy) < r.dy) : inBand(h, r, dx, dy);
                if (r.proj) ok = ok && aimOk(t, r, dx, dy);
                if (r.gap) ok = ok && adx > r.minX;                       // fechar distancia so quando precisa
                if (!ok) continue;
                float v = estDamage(w, h, t, s) + (punish ? 6.f : 0.f) + (locked ? 8.f : 0.f) + (r.gap && adx > rb.maxX ? 5.f : 0.f);
                if (v > bestV) { bestV = v; bestS = s; }
            }
            // combo: o basico acabou de acertar (alvo piscando) -> cancela na habilidade
            bool comboWindow = h.act == AB_BASIC && t.hurtFlash > 0;
            if (bestS >= 0 && (comboWindow || punish || locked || w.rng.chance(sk.rate * 0.5f))) {
                press(bestS == AB_SKILL1 ? BTN_SKILL1 : BTN_SKILL2);
                fired = true;
            }
        }
    }
    // basico: no alcance e virado; atirador so com a mira prevista certa
    bool basicReady = h.cd[AB_BASIC] <= 0 && (h.act < 0 || h.act == AB_BASIC);
    bool basicHits = inBand(h, rb, dx, dy) && (!ranged || aimOk(t, rb, dx, dy));
    if (!fired && basicReady && facingOk && basicHits && (w.tick + slot) % 2 == 0) { press(BTN_ATTACK); fired = true; }

    // ---------------------------------------------------------------- 5. distancia e movimento
    int mx = 0; bool jump = false, down = false;
    // andar do alvo = o chao onde ele esta ou vai pousar (pulo do alvo nao e "outro andar")
    float tGround = t.body.onGround ? t.body.pos.y : w.map->groundBelow(t.body.pos.x, t.body.pos.y);
    if (tGround - t.body.pos.y > 120.f) tGround = t.body.pos.y;
    float myGround = h.body.onGround ? pos.y : w.map->groundBelow(pos.x, pos.y);
    if (myGround - pos.y > 120.f) myGround = pos.y;
    float ldy = tGround - myGround;
    bool sameLevel = absf(ldy) < 18.f;
    if (absf(ldy) <= 22.f) br.aLevelT = 0.f;
    if (!sameLevel && absf(ldy) > 22.f && h.body.onGround) {
        // outro andar: navegar pelas plataformas ate o alvo
        // atirador tambem muda de andar (dois atiradores esperando um ao outro = impasse)
        NavIntent ni = navToward(*w.map, h.body, t.body.pos.x - face * (ranged ? 70.f : rb.maxX * 0.7f), t.body.pos.y);
        mx = ni.mx; jump = ni.jump; down = ni.down;
        // a navegacao "chegou" pela posicao horizontal mas o alvo esta em outro andar: resolve na mao
        br.aLevelT += SIM_DT;
        if ((mx == 0 && !jump) || br.aLevelT > 1.2f) {
            if (ldy < 0) {                                  // alvo acima: pula na direcao dele
                mx = adx > 6.f ? face : 0;
                if (h.body.onGround) jump = true;
            } else if (h.body.onGround) {                   // alvo abaixo: desce da plataforma ou sai pela borda
                down = true; jump = true;
                mx = face;
            }
            if (br.aLevelT > 2.4f) br.aLevelT = 0.f;
        }
    } else if (ranged) {
        // atirador: distancia ideal pela trajetoria do proprio tiro; quem encosta, ele foge (pulando a parede)
        float eff = effectiveRange(rb);
        float hi = std::min(150.f, eff * 0.9f), lo = std::min(110.f, hi - 25.f), tooClose = std::min(75.f, lo - 15.f);
        if (adx < tooClose) {
            mx = -face;
            if (h.body.wallDir != 0 || pos.x < 40.f || pos.x > float(w.map->pixelW()) - 40.f) { jump = true; mx = face; }
        } else if (adx > hi + 5.f) mx = face;
        else if (br.aDance <= 0) { br.aDance = 0.5f + w.rng.range(0.f, 0.4f); br.aStrafe = int8_t(w.rng.chance(0.5f) ? 1 : -1); }
        else mx = br.aStrafe;
    } else {
        // corpo a corpo: cola no alcance da arma e "dança" (entra e sai) para nao ficar parado na frente do golpe dele
        float want = std::max(10.f, rb.maxX * 0.75f);
        bool recharging = h.cd[AB_BASIC] > 0.05f || (h.act == AB_BASIC && h.actTime > basic.startup);
        if (adx > want + 4.f) {
            mx = face;
            if (adx > 90.f && h.dashCd <= 0 && sameLevel && w.rng.chance(0.03f * sk.rate)) press(BTN_DASH);   // fecha distancia
        } else if (adx < want * 0.4f) mx = -face;
        else if (recharging && br.aDance <= 0 && w.rng.chance(0.04f * sk.rate) && h.body.onGround) {
            br.aDance = 0.6f;
            jump = true;   // de vez em quando um golpe aereo para variar o ritmo (sem sair do alcance)
        }
        (void)recharging;
        if (fired) mx = 0;   // segura o passo no golpe
    }
    // virar para o alvo antes de golpear
    if (!facingOk && adx > 3.f && h.act < 0 && !fired && mx == 0) mx = face;
    // preso em parede: pula
    if (mx != 0 && absf(pos.x - br.lastX) < 0.25f) br.stuck += SIM_DT; else br.stuck = 0;
    br.lastX = pos.x;
    if (br.stuck > 0.5f) { jump = true; br.stuck = 0; }
    if (jump) {
        if (down) { out.my = 1; press(BTN_JUMP); }
        else { press(BTN_JUMP); br.jumpHold = 0.35f; }
    }
    if (br.jumpHold > 0 && h.body.vel.y < 0 && (br.lastButtons & BTN_JUMP)) out.buttons |= BTN_JUMP;
    if (out.mx == 0) out.mx = int8_t(mx);
    done();
}

}  // namespace simx
