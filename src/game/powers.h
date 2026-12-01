// PortWars: Conquest - poderes v2 (kits proprios por heroi): ultimates com cena, estados e passivas
#pragma once
#include "sim.h"

// codigo do efeito visual em EV_POWER (GameEvent.b)
enum PowerFx : uint8_t {
    PF_NONE,
    PF_ELYEL_CUT,      // corte do Eclipse: (x,y) destino, v = x de origem, c = passo
    PF_ELYEL_END,      // queda final do Eclipse
    PF_YOHANN_ORB,     // esfera de gelo caindo em (x,y)
    PF_YOHANN_HIT,     // impacto da esfera (congela a area); v = raio
    PF_LEAP,           // salto para fora da tela (Pedragon, Carolyna); c = classe
    PF_RETICLE,        // retícula no chao em (x,y); c = classe, v = raio
    PF_PED_IMPACT,     // Juizo do Martelo caiu; v = raio
    PF_LEON_CHARGE,    // leao espectral (investida); c = direcao (0 dir., 1 esq.)
    PF_LEON_BUFF,      // aliado recebeu o Rugido do Rei (x,y do aliado)
    PF_BRUNOR_RAGE,    // Furia do Berserker comecou
    PF_VITHUR_MARK,    // alvo marcado pelas Mil Picadas (x,y do alvo)
    PF_VITHUR_STRIKE,  // picada: (x,y) destino, v = x de origem
    PF_DANYEL_DROP,    // bombas comecaram a cair
    PF_CARO_IMPACT,    // Lanca dos Ceus caiu; v = raio
    PF_POISON_TICK,    // veneno: numero verde; v = dano
    // fase B (passivas, Q e W)
    PF_MARK_BURST,     // 3 marcas do Elyel explodiram no alvo
    PF_STEP,           // teleporte curto (Elyel, Vithur): (x,y) destino, v = x de origem, c = classe
    PF_ICEWALL,        // muralha de cristal: v = duracao * 100
    PF_PILLAR,         // pilar de pedra do Quebra-Terra; c = indice
    PF_TAUNT,          // Provocacao de Ferro: v = raio
    PF_TAUNTED,        // alvo provocado (x,y do alvo)
    PF_LEON_X,         // corte em X do Bote do Leao
    PF_LEON_SPIN,      // giro da Danca do Rei: c = indice, v = raio
    PF_CRATER,         // cratera do Demolidor: v = raio
    PF_POOL,           // poca de veneno: v = duracao * 100
    PF_BOMB,           // virote grudado prestes a explodir: v = duracao * 100
    PF_TURRET_THROW,   // torreta arremessada: (x,y) destino, v = x de origem
    PF_WIND_TRAIL,     // rastro de investida (Carolyna, Leonhart): c = classe
    PF_TORNADO,        // tornado: v = duracao * 100
    PF_SHARD_BURST,    // estilhaco glacial estourou
    PF_CYCLONE,        // giro do Ciclone de Machados (a cada corte)
    // fase C (defesas)
    PF_PARRY,          // aparo perfeito do Elyel: (x,y) destino, v = x de origem
    PF_CLONE,          // clone de gelo do Yohann (explode em 0,6 s); c = 1 virado para a esquerda
    PF_CLONE_BURST,    // clone explodiu; v = raio
    PF_BASTION,        // Bastiao do Pedragon (escudo cravado); v = duracao * 100
    PF_REFLECT,        // projetil devolvido pelo Bastiao
    PF_ROAR_SHORT,     // rugido curto ao bloquear (Leonhart)
    PF_IRON_FURY,      // Ira de Ferro do Brunor (armadura)
    PF_SMOKE,          // Veu Esmeralda do Vithur (fumaca, fica invisivel)
    PF_WOODWALL,       // Muralha Portatil do Danyel: v = duracao * 100
    PF_COUNT
};

namespace simx {

// chamados por combat.cpp / physics.cpp / sim.cpp
void powersOnStart(World& w, Hero& h, int slot);               // EV_ULT, preparacao
bool powersFire(World& w, Hero& h, int slot);                  // true = poder proprio (pula o generico)
bool powersTick(World& w, Hero& h, int slot, float t0, float t1);   // true = poder proprio (pula o generico)
void powersUpdate(World& w, Hero& h);                          // estados (timers, veneno) a cada passo
void powersReset(Hero& h);                                     // morte / renascimento
bool powersMotion(const Hero& h, const ClassDef& cd, Vec2& vel);   // true = o poder controla a velocidade
bool powersUntouchable(const Hero& h);                         // invencivel / fora de cena
float powersAttackMult(const Hero& h);                         // dano causado (furia, rugido, provocado)
float powersTakenMult(const Hero& h);                          // dano recebido (armadura)
float powersSpeedMult(const Hero& h);                          // lentidao, rugido, furia
float powersBasicCdMult(const Hero& h);                        // furia: ataque basico mais rapido
void powersOnDamage(World& w, Hero& victim, DmgInfo& d, bool* forceCrit, bool* guardBreak);   // antes do dano
void powersOnBlock(World& w, Hero& victim, DmgInfo& d);         // dano bloqueado (Inabalavel)
void powersOnHitAny(World& w, int srcHero);                     // acertou qualquer coisa (Furia, Ventania)
void powersOnMove(World& w, Hero& h, bool jumped, bool dashed); // pulo/dash (Ventania)
void powersWorldUpdate(World& w);                               // zonas (veneno, tornado, bomba, muralha...)
void powersProjEnd(World& w, const Projectile& p);              // projetil de poder acabou (estilhaco, dardo, virote)
bool powersProjBlocked(World& w, const Projectile& p);          // bateu na muralha de cristal
bool powersReflect(World& w, int heroSlot, Projectile& p);       // Bastiao devolve o projetil
void powersBlockers(const World& w, std::vector<Blocker>& out); // muralhas de cristal bloqueiam passagem
void powersAfterDamage(World& w, Hero& victim, const DmgInfo& d, float amount);   // roubo de vida etc.

}  // namespace simx
