# Heróis HD, lote 1: Yohann, Pedragon e Leonhart

Cada tarefa do opencode faz **um** herói (o nome vem no comando). Leia este arquivo inteiro antes de começar.

## Contexto
- Jogo 2D em pixel art (C++/SDL2).
- **Escala:** mundo de 320x240 ampliado 2x.
- **Heróis:** células de 32x32, com 48 quadros de animação (lista `FRAMES` em `tools/art/hero_hd.py`) e 4 linhas, uma por equipe.

O **Elyel** já foi refeito no padrão "HD" e é o **modelo de estilo e de código**:
- **Gerador:** `tools/art/hero_hd.py`.
  - Formas suaves desenhadas em 8x e reduzidas para pixel art pela cor dominante.
  - Esqueleto de poses compartilhado.
  - Contorno seletivo, luz de recorte e arco do corte (`slash_arc`).
- **Peças do Elyel:** `elyel_parts(p, team)`. Leia essa função, `render()`, `Part`, `PixelPart`, `sword_px`, `reduce_part` e o comentário "herois (modulos)" no topo do arquivo.

## O que fazer
1. Crie o módulo `tools/art/heroes_hd/<id>.py`, com `<id>` = `yohann`, `pedragon` ou `leonhart`.
   - **Para importar o gerador:**
     ```python
     import sys
     from pathlib import Path
     sys.path.insert(0, str(Path(__file__).resolve().parents[1]))   # pasta tools/art
     import hero_hd as H
     from hero_hd import Part, PixelPart, capsule_pts, ellipse_pts, ik, C, S, CELL, SS, TEAM, RAMPS, snap_dir, line_pt, light_offset, inside, rnd
     ```
   - **Obrigatório:** `parts(p, team) -> (lista de (Part ou PixelPart, largura_px), hip_y)`, como `elyel_parts`. Use os mesmos campos da pose (`p["fhand"]`, `p["bhand"]`, `p["ffoot"]`, `p["sword"]`, que é o ângulo da arma, `p["lean"]`, `p["dx"]`, `p["bob"]`, `p["crouch"]`, `p["head"]`, `p["cape"]`, `p["guard"]`, `p["hurt"]`, `p["glow"]`, `p["arc"]`...) e a mesma geometria do corpo do Elyel (quadril, ombros, cabeça). Assim a altura e as proporções ficam coerentes entre os heróis.
   - **Opcional:**
     - `extra_ramps(team) -> dict` com rampas novas (nome -> lista de `C("#hex")`, do escuro ao claro). Use o nome da rampa no `Part(material)`.
     - `tweak_poses(P)` para ajustar ângulos da arma, arcos etc.
     - `frame_override(name, P, team)` para quadros especiais.
     - As cores `RIM_STEEL`, `RIM_CAPE`, `BLADE_OUT`, `EYE_LEAK`, `SLASH_WHITE`, `SLASH_LIGHT`, `SLASH_MID` como variáveis do módulo. Elas trocam o violeta do Elyel pela cor do herói.
   - **Rampas que `render()` trata de forma especial:** luz de recorte em `RAMPS["steel"]` e `RAMPS["cape"]`; contorno da lâmina em `B_CORE`/`B_EDGE` de `sword_px`. Se o herói não tiver lâmina violeta, escreva a própria função de arma no módulo, com as cores dele.
2. **Gere:** `python tools/art/hero_hd.py <id>`. Isso grava:
   - `assets/sprites/heroes_v3/<id>.png`;
   - `art_review/hero_hd/<id>_review.png`, `_todos.png`, `_ingame_sim.png` e `_teste_fundos.png`.

   Para rodadas rápidas: `python tools/art/hero_hd.py <id> idle0 atkA_strike run1` (só esses quadros; não grava a folha).
3. **Você não enxerga imagens.** Confira com números, criando `tools/art/heroes_hd/check_<id>.py`. O script deve:
   - medir a **caixa ocupada** (altura e largura em px) de idle0, run1, atkA_strike e heavy_strike e comparar com o Elyel (`assets/sprites/heroes_v3/elyel.png`, linha 0). Diferença máxima de **±2 px na altura do corpo**; adornos como cabelo, coroa ou arma podem passar;
   - contar **cores por quadro**: meta de ~20 e máximo de 28;
   - contar **pixels soltos**: pixel opaco sem vizinho opaco = 0;
   - conferir que **nenhum quadro fica vazio**, que o corpo não encosta nas bordas da célula (fora a arma) e que as 4 equipes diferem só nas cores da equipe;
   - medir o **contraste**: diferença de luminância entre o tom mais claro e o mais escuro do corpo de pelo menos 120.

   Rode o check depois de cada mudança e corrija até passar.
4. **Regras:**
   - NÃO altere `tools/art/hero_hd.py` (outros heróis usam ao mesmo tempo). Tudo que for específico do herói vai no módulo; se precisar de uma função diferente, copie para o módulo.
   - Não altere `src/`, `data/` nem a arte de outros heróis.
   - Não faça commit.
   - Escreva no fim um relatório curto em `docs/tasks/OC_HERO_<id>_RESULTADO.md`: o que foi feito, os números do check e as dúvidas.

## Estilo comum (vale para os 3)
- Mesma altura de corpo do Elyel e o mesmo esqueleto de poses. Os pés ficam no fundo da célula (linha ~31).
- Paleta enxuta, com rampas de 4 a 6 tons por material e matiz deslocado: sombras mais frias e luzes mais quentes.
- Silhueta legível em 1x, com a arma separada do corpo.
- 1 ou 2 focos de luz bem claros: cristal, olho, gume, ouro.
- **Cor da equipe** (`TEAM[team]`): faixa, cachecol, tabardo ou forro, pequena mas sempre visível.
- **Golpes:** use `p.get("arc")` e a função `slash_arc` do gerador (ela é chamada no `render`). Ajuste as cores com `SLASH_*` do módulo. Os arcos já estão definidos nas poses `atkA_strike`/`atkA_follow`/`atkB_strike`/`atkB_follow`/`heavy_strike`/`heavy_recover`; ajuste em `tweak_poses` se a arma do herói pedir.

---

## Yohann: "Arauto do Inverno" (mago do gelo)
**Original:** pele negra, black power grande e redondo, casaco azul-marinho e cajado de madeira com cristal de gelo ciano no topo.

**Paleta:**
- pele: `#2A1712 #4A2A1E #6B3F2B #8A5638 #A8704A`
- cabelo: `#0E0A0C #1C1418 #2C2026 #3D2E36` (textura com 2 tons nos cachos, sem chapado)
- casaco: `#0C1630 #16264D #22396E #335296 #4F74BE`
- detalhes de gelo e bordas: `#3FA7D6 #7FD4F0 #C8F2FF`
- madeira: `#3A2414 #5C3A20 #7E5430 #A0703F`
- cristal (emissivo, sem sombra): `#4FC3F7 #9BE8FF #E6FBFF #FFFFFF`
- botas: `#141220 #22203A #34304F`

**Silhueta e peças:**
- **Black power:** volume redondo, mais largo que a cabeça (~9-10 px), passando 1-2 px acima de onde fica o elmo do Elyel. Brilho suave em arco no topo.
- **Rosto:** de perfil para a direita, pele com olho (1 px escuro) e boca discreta.
- **Casaco:** longo, abrindo abaixo do quadril como uma saia de manto até a canela. Gola alta e faixa na cor da equipe (cachecol ou faixa na cintura).
- **Cajado:** mais alto que o corpo, na mão da frente, com o cristal acima da cabeça. Use `p["sword"]` como ângulo do cajado; no repouso fica perto de vertical (-80 a -95°), via `tweak_poses`.
- **Mão de trás:** livre, com uma bolinha de gelo brilhando nos quadros de magia (`cast_*`).

**Golpes:** o básico é projétil. Os quadros `atkA/atkB` são estocadas ou giros do cajado com rastro de gelo:
- `SLASH_WHITE=(235,252,255)`, `SLASH_LIGHT=(155,232,255)`, `SLASH_MID=(79,195,247)`;
- 2-3 pixels de "estrela" de cristal no rastro;
- no `heavy` (Liquefazer), o cristal brilha forte.

**Luz de recorte:** azul-gelo `#2E6FA8` no casaco.

## Pedragon: "Guardião de Ferro" (tanque)
**Original:** armadura clara (aço e prata), elmo grande de topo reto com listra dourada vertical, martelo enorme de cabeça quadrada e escudo com dourado.

**Paleta:**
- aço claro: `#2B2E38 #4A4F5E #737A8C #A3AABA #D2D7E2 #F4F6FA`
- dourado: `#7A5322 #B98830 #E5BC57 #FFE7A1`
- couro: `#2A1A10 #4A2E1A #6B4528`
- malha escura: `#17181F #262833 #383B4A`

**Silhueta e peças:**
- **Proporção:** mais largo que o Elyel (ombros +1-2 px de cada lado), atarracado. Mesma altura.
- **Elmo:** grande, de topo reto e quinas chanfradas, fenda em T escura (`#0B0912`) com 1 px de brilho azul-claro `#9BD7FF` (olho), listra dourada vertical no centro.
- **Ombreiras:** grandes e redondas.
- **Escudo:** retangular (~7x10 px) no braço de trás, aparecendo à frente do corpo no bloqueio. Borda dourada, centro na cor da equipe e um rebite claro.
- **Martelo de guerra:** cabo de madeira longo e cabeça quadrada grande (~6x5 px) de aço com faixa dourada. Escreva a própria função de arma no lugar de `sword_px`, usando `p["sword"]` como ângulo.

**Golpes:** arco de impacto mais grosso e curto que o do Elyel:
- `SLASH_WHITE=(250,250,255)`, `SLASH_LIGHT=(210,216,232)`, `SLASH_MID=(229,188,87)`;
- no `heavy_strike` (Quebra-Terra), 3-5 pixels de poeira e pedra no chão à frente.

**Luz de recorte:** `#5B6B8C` no aço.

## Leonhart: "Leão Dourado" (cavaleiro nobre)
**Original:** armadura dourada, coroa de pontas no topo, capa vermelha e espada dourada.

**Paleta:**
- ouro (armadura): `#3B2511 #7A5322 #B98830 #E5BC57 #FFE7A1 #FFF8DC`
- vermelho (capa): `#3A0D12 #6E1620 #A3242E #D2443F #F07A5A`
- juba (laranja-dourado): `#5A2A0E #9A4F17 #D08A2A #F2B648`
- lâmina: aço claro `#4A4F5E #A3AABA #E6EAF2 #FFFFFF`, guarda e pomo dourados.

**Silhueta e peças:**
- **Elmo e coroa:** elmo dourado com coroa de 3 a 4 pontas no topo, cada uma com uma joia vermelha de 1 px. **Juba** em volta do rosto e da nuca (tufos de laranja-dourado), virando a marca do leão.
- **Visor:** fenda vermelha clara `#F07A5A` (o original tinha visor vermelho).
- **Armadura e capa:** peitoral dourado com um símbolo de leão simplificado (2-3 px claros) e capa vermelha longa com forro na cor da equipe.
- **Espada:** lâmina clara, guarda dourada larga e pomo dourado. Use `sword_px` com as cores trocadas ou uma cópia no módulo.

**Golpes:**
- arco dourado: `SLASH_WHITE=(255,250,226)`, `SLASH_LIGHT=(255,213,106)`, `SLASH_MID=(229,154,46)`;
- giro (`spin`) e investida com a mesma cor.

**Luz de recorte:** `#C77A2A` no ouro e `#8A1E2A` na capa.
