# Tarefa B - Game feel, VFX de movimento e atmosfera do mundo

Leia antes: `docs/ART_DIRECTION_V2.md`. O mundo e desenhado em `src/rendering/world_render.cpp`
(`WorldRenderer::draw`, eventos em `onEvents`, herois no laco "herois", tropas, projeteis),
`src/rendering/sanctuary_render.cpp` (tiles/luzes/escuridao do mapa Santuario) e
`src/rendering/particles.*` (particulas, `anim` para folhas animadas, `sparks`). Mundo logico 320x240.
Ja existem: hitstop, clarao, tremor (`shake`), rastro de golpe (`EV_SLASH`), impactos (`impact`),
deformacao de pouso/salto (`hf.land`, kx/ky), rastro fantasma, brilho de equipe. Melhore e complete.

## Arquivos que VOCE pode alterar/criar
`src/rendering/world_render.*`, `src/rendering/particles.*`, `src/rendering/sanctuary_render.cpp`,
novos `src/rendering/fx_*.cpp/.h`, `tools/art/fx_*.py`, novos `assets/sprites/fx2_*.png`,
`CMakeLists.txt` e `scripts/build_cross.py` (so para incluir arquivos novos).
NAO altere `src/rendering/gfx.*` nem `src/ui/*` nem `src/app.*` (outra tarefa esta mexendo neles agora).
Para carregar texturas novas, crie seu proprio carregador (ex.: `fx_assets.cpp`) com `IMG_Load` +
`SDL_CreateTextureFromSurface(g.r(), ...)`, carregado uma vez (preguicoso) no `WorldRenderer`.
NAO altere `src/game/*` (regras/simulacao) - tudo aqui e visual, no cliente.
Nao faca commit, nao grave fora do projeto, NAO rode `scripts/build_windows.ps1`.

## Entregas (todas visuais, no cliente, derivadas do retrato `Snapshot` e dos eventos)
1. **Particulas de movimento dos herois** (detecte mudancas de estado por heroi no renderizador):
   poeira ritmada ao correr (pes no chao, a cada ~14 px), nuvem de decolagem no pulo, anel/nuvem de pouso
   proporcional a velocidade de queda, derrapagem com poeira ao inverter a direcao em velocidade,
   faiscas ao escorregar na parede (ja ha poeira simples), cor da poeira conforme o piso.
2. **Animacao procedural**: inclinar levemente o sprite na aceleracao (rotacao de 3-6 graus na direcao),
   achatar 1-2 quadros na decolagem antes de esticar, "squash" curto ao virar de lado, respiracao no idle
   ja existe nos quadros; suavize transicoes (sem pulos bruscos de escala).
3. **Linhas de velocidade** no dash/rolamento e em queda rapida; brilho/rastro mais forte no dash.
4. **Morte e renascimento**: na morte, estilhacos na cor do heroi + anel de choque + "alma" subindo;
   se for o heroi local, flash branco curto na tela e leve camera lenta visual (so efeito). No renascer,
   coluna de luz + anel no chao + brilho que se desfaz.
5. **Impactos**: anel de choque expansivo (sprite aditivo) nos golpes fortes e explosoes, alem dos
   impactos existentes; nada exagerado em golpes fracos.
6. **Atmosfera de cada tema** (`vale`, `floresta`, `ruinas`, `sanctuary`): particulas ambientais em 2-3
   profundidades com parallax (petalas/polen no vale, vaga-lumes e folhas na floresta, poeira de luz e
   brasas nas ruinas, ja existe algo no santuario - unifique), faixas de nevoa suaves, e uma
   **gradacao de cor** final do mundo: degrade vertical leve (topo frio violeta, base levemente magenta)
   + vinheta suave nas bordas, desenhados sobre o mundo antes do HUD, com intensidade baixa (legibilidade!).
7. **Feedback de interacoes**: captura de bandeira (anel de progresso brilhando e estouro ao concluir),
   construcao concluida (brilho subindo), subir de nivel (pilar de luz e anel), moedas ao ganhar ouro
   (se houver evento), bencaos (aura sutil colorida no heroi com bencao ativa: brasa, seiva, abismo, colosso).
8. Desempenho: respeite `parts.limit` (qualidade baixa) e nao aloque por quadro; o jogo roda no R36S.

## Validacao
- Compile: `powershell -ExecutionPolicy Bypass -File scripts\dev\build_to.ps1 -Out builds\oc_b`
- Capturas: `set PW_SHOT_FRAME=2000` e `builds\oc_b\portwarsconquest.exe --data . --demo castle --map vale --hero 3 --screenshot art_review\fx\vale.png`
  (repita para `floresta`, `santuario` e quadros diferentes; crie `art_review/fx/`).
- Ao terminar, escreva `docs/tasks/OC_B_RESULTADO.md` (o que foi feito, arquivos, pendencias).
