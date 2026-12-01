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
void powersOnDamage(World& w, Hero& victim, DmgInfo& d);       // antes do dano: imunidade da furia
void powersAfterDamage(World& w, Hero& victim, const DmgInfo& d, float amount);   // roubo de vida etc.

}  // namespace simx
