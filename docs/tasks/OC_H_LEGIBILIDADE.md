# Tarefa H: legibilidade "neon" do mundo (visual, só cliente)

Leia antes:
- `docs/REVISAO_0.14.md`, seção 3.6;
- `docs/ART_DIRECTION_V2.md`;
- `docs/tasks/OC_B_RESULTADO.md`, sobre o que já existe: decalques FX2, poeira, squash/stretch, rastro, números de dano, impactos, graduação de cor e vinheta.

Mundo lógico de 320x240, desenhado em `src/rendering/world_render.cpp` (`WorldRenderer::draw` e `onEvents`), mais `sanctuary_render.cpp`, `fx_effects.*`, `fx_assets.*` e `particles.*`.

Referência de sensação: Neon Abyss.
- Fundo escuro e dessaturado, de onde personagens, golpes e projéteis **saltam aos olhos**.
- Brilho aditivo nos efeitos.
- Silhuetas sempre legíveis.

## Arquivos que VOCÊ pode alterar ou criar
- `src/rendering/world_render.*`, `src/rendering/sanctuary_render.cpp`, `src/rendering/fx_effects.*`, `src/rendering/fx_assets.*`, `src/rendering/particles.*`;
- novos `tools/art/fx3_*.py` e novos `assets/sprites/fx3_*.png`;
- `CMakeLists.txt` e `scripts/build_cross.py`, só para incluir arquivos novos.

## Arquivos PROIBIDOS
Outras duas tarefas mexem neles agora:
- `src/game/*`, `data/*`, `src/ui/*`, `src/app.*`, `src/input/*`, `src/save/*`, `src/rendering/gfx.*`;
- `src/net/*`, `src/server/*`.

Se precisar de uma função nova de desenho, crie-a nos seus arquivos usando `g.r()` (o `SDL_Renderer`) e as funções públicas de `gfx.h`.

Regras gerais:
- Não faça commit.
- Não grave fora da pasta do projeto.
- NÃO rode `scripts/build_windows.ps1`.
- Compile com `powershell -ExecutionPolicy Bypass -File scripts\dev\build_to.ps1 -Out builds\oc_h`.

## Entregas

1. **Fundo recua:**
   - escurecer e dessaturar as camadas de fundo (parallax) e a parede de fundo do Santuário: cerca de −25% de brilho e −30% de saturação, com tinta fria (azul/violeta) via `SDL_SetTextureColorMod`/alpha ou uma camada escura translúcida entre o fundo e o terreno;
   - o terreno jogável (tiles sólidos e plataformas) continua nítido;
   - meta: herói e tropa devem ter contraste claro com qualquer fundo dos 4 mapas.
2. **Contorno de equipe:**
   - heróis e tropas ganham contorno de 1 px na cor da equipe (vermelho, azul, verde, amarelo: use as cores de equipe já usadas no código);
   - técnica barata: desenhar o mesmo quadro 4 vezes deslocado ±1 px com a textura em modo "silhueta" (color mod na cor da equipe, alpha ~200) antes do sprite normal;
   - herói local: contorno um pouco mais claro;
   - inimigos: contorno sempre visível, mesmo atrás de efeitos.
3. **Brilho aditivo:**
   - projéteis de herói, golpes (`EV_SLASH`) e habilidades com `SDL_BLENDMODE_ADD` e um halo pequeno (a textura `light.png` já é carregada no `Gfx`);
   - projéteis inimigos do herói local têm halo avermelhado, já existente: mantenha;
   - nada pode ficar mais escuro que o fundo.
4. **Efeito do dash:**
   - outra tarefa está criando o evento `EV_DASH` (`a` = slot do herói, `b` = 1 se no ar), acrescentado no FINAL do enum `EventType` em `src/game/world.h`;
   - enquanto ele não existir no seu build, escreva o código condicionado assim: `#ifdef PW_HAS_EV_DASH` (`#define` em `world_render.cpp` checando por `EV_SLASH + 1`). O mais simples é tratar o caso `case EventType(EV_SLASH + 1):` no `switch` de `onEvents`, com comentário;
   - efeito: rastro fantasma de 3-4 cópias, linhas de velocidade, um anel pequeno de poeira se `b == 0` e o som `jump` em volume baixo;
   - reaproveite o que já existe para Dash/Dodge.
5. **Tremor direcional:** hoje `shake()` sorteia direção. Passe a aceitar uma direção (do atacante para a vítima) e tremer principalmente nesse eixo, com decaimento rápido. No `EV_HIT` a direção pode ser estimada pela posição do herói local em relação ao impacto, ou pelo lado do golpe; use o que for confiável com os dados do evento.
6. **Clarão de dano:**
   - herói ou tropa atingido fica **branco puro** por 2 quadros (silhueta branca por cima, aditiva);
   - já existe `flash` com alpha: deixe-o mais forte e mais curto;
   - estrutura atingida dá um brilho rápido e faíscas na direção do golpe.
7. **Nomes acima dos bots:**
   - aparecem só quando o herói está a menos de ~90 px do herói local, ou quando é o alvo mais próximo;
   - o nome do jogador humano de outra equipe continua sempre visível.
8. **Desempenho (meta: RK3326):**
   - a escuridão do Santuário (`sanctuary_render.cpp`, ~1.300 `fill` por quadro em `dark_`) deve virar UMA textura alfa pré-renderizada por mapa: criar uma vez, desenhar com um `SDL_RenderCopy`;
   - mantenha o resultado visual igual ou mais suave;
   - meça o tempo de `WorldRenderer::draw` antes e depois (`SDL_GetPerformanceCounter`, média de 300 quadros, só com uma variável de ambiente `PW_PROFILE=1`) e anote no relatório.

## Como conferir
Gere capturas antes e depois em `art_review/neon/`:
```
builds\oc_h\portwarsconquest.exe --data . --save <pasta dentro do projeto, ex. builds\oc_h\save> --demo castle --map vale --screenshot art_review\neon\vale.png
```
- Repita para `floresta` e `santuario`.
- Para "antes", use o executável de `builds\iter` com o mesmo comando.
- Você não enxerga imagens; descreva no relatório o que mudou em cada etapa, e quem coordena revisa as capturas.

## Relatório
Escreva `docs/tasks/OC_H_RESULTADO.md` com:
- arquivos alterados;
- o que cada entrega faz;
- as medições de desempenho;
- o caminho das capturas;
- o que ficou de fora.
