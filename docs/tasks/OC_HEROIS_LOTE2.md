# Heróis HD, lote 2: Brunor, Vithur, Danyel e Carolyna

Cada tarefa do opencode faz **um** herói (o nome vem no comando). **Leia antes `docs/tasks/OC_HEROIS_LOTE1.md` inteiro.** As seções Contexto, O que fazer, Regras e Estilo comum valem iguais aqui. Este arquivo só traz as lições do lote 1 e as fichas dos 4 heróis.

## Modelos prontos (leia o código)
| Arquivo | O que copiar |
|---|---|
| `tools/art/heroes_hd/leonhart.py` | Peças, capa, juba e coroa |
| `tools/art/heroes_hd/pedragon.py` | `render_ped` com rampas próprias, arma desenhada pixel a pixel (`hammer_px`) e escudo como `PixelPart` |
| `tools/art/heroes_hd/yohann.py` | Cabelo procedural (`_afro_mask`), arma própria (`staff_px`) e projétil/magia |
| `tools/art/heroes_hd/check_pedragon.py` | Base para o seu `check_<id>.py` |

Cópia dos originais (célula 32x32 ampliada 4x, linhas na ordem Brunor, Vithur, Danyel, Carolyna): `art_review/hero_hd/lote2_originais.png`.

## Lições do lote 1 (obrigatório)
1. **O herói precisa ser reconhecido pelo original.** As marcas da ficha (cor dominante, arma, cabelo/capuz) devem ficar **grandes**. No lote 1, cabelo pequeno e martelo pequeno precisaram de nova rodada.
2. **Cor dominante igual à do original.** Se o original é laranja, o corpo novo é laranja, não marrom-acinzentado. Confira, no check, a cor média do corpo comparada com a do original.
3. **Arma em blocos:** cabeça de machado, besta e ponta de lança ficam alinhadas aos eixos ou rasterizadas por "dentro do retângulo". Não use pontos espaçados com `line_pt` na diagonal: isso deixa furos de xadrez.
4. **Adornos** (cabelo, capuz, arma) podem chegar na linha 1 da célula, mas não na 0. Deixe 1 px para o contorno.
5. **Rascunhos e scripts temporários** só em `tools/art/heroes_hd/tmp/`. Não grave nada fora do projeto (temp do Windows, /tmp): a tarefa é abortada.
6. A cor da equipe aparece em todo quadro.

---

## Brunor: "Demolidor" (brutamontes de dois machados)
**Original:** corpo grande e largo, tudo em laranja e couro; capuz/elmo laranja arredondado; **um machado de lâmina dupla de aço em cada mão**.

**Paleta:**
- laranja (roupa e capuz): `#4A1E0A #8A3A12 #C25A1A #E8862C #FFB860`
- couro: `#2A1A10 #4A2E1A #6B4528 #8E5E36`
- pele: `#3A2016 #6B3F2B #9A6040 #C08458`
- aço dos machados: `#3A3F4E #737A8C #B8BECC #F0F3F8`
- barba ruiva: `#5A200E #8E3A16 #C25A22`

**Peças:**
- O mais largo do elenco: ombros e tronco +2 px de cada lado em relação ao Elyel, mesma altura. Braços grossos.
- Capuz/elmo laranja arredondado, barba ruiva cheia e olho claro.
- Cinto de couro largo com fivela e faixa na cor da equipe.
- **Dois machados** (`axe_px` própria), com cabeça de aço de lâmina dupla de ~5x6 px e cabo curto de couro:
  - um na mão da frente;
  - outro na mão de trás, também visível.

**Golpes:** arco largo e grosso, laranja-aço:
- `SLASH_WHITE=(255,244,225)`, `SLASH_LIGHT=(255,184,96)`, `SLASH_MID=(194,90,26)`;
- no `heavy_strike` (Demolidor), poeira no chão como no Pedragon.

**Luz de recorte:** `#C25A1A`.

## Vithur: "Víbora" (assassino de adagas)
**Original:** magro e rápido, **capuz verde-escuro com o olho brilhando verde**, colete de couro marrom, adagas verde-claras.

**Paleta:**
- capuz e manto verde: `#0A1A14 #123A2A #1E5A40 #2E7D58 #4FA77A`
- couro: `#2A1A10 #4A2E1A #6B4528`
- calça e botas escuras: `#0E1210 #1C2420 #2E3A34`
- adagas (veneno): `#1E6B4A #57C48E #A8F0C8 #E8FFF2`
- olho emissivo: `#7CFFB0` + `#E8FFF2`

**Peças:**
- Mais magro que o Elyel (ombros −1 px de cada lado), mesma altura, postura inclinada para a frente (`lean` maior em idle e run via `tweak_poses`).
- **Capuz grande e pontudo** cobrindo a cabeça. O rosto é sombra escura com **1 olho verde brilhando**: é a marca dele.
- Cachecol ou faixa na cor da equipe solto atrás (use `p["cape"]` como balanço).
- **Adagas:** uma em cada mão, lâmina curta de ~4 px, verde-clara com brilho branco na ponta e guarda de couro.

**Golpes:** cortes rápidos e finos, verde-veneno:
- `SLASH_WHITE=(232,255,242)`, `SLASH_LIGHT=(168,240,200)`, `SLASH_MID=(46,125,88)`;
- 1-2 gotas verdes no rastro.

**Luz de recorte:** `#2E7D58`.

## Danyel: "Engenheiro de Cerco" (besteiro construtor)
**Original:** couro marrom, **elmo/gorro marrom com óculos de lente ciano**, mochila de ferramentas, **besta grande branca e dourada apontada para a frente**.

**Paleta:**
- couro e roupa: `#2A1A10 #4A2E1A #6E4626 #94643A #B8864E`
- pano bege (avental): `#5A4A30 #8E7A52 #C2AE80 #E6D6AC`
- latão e metal: `#5A3E16 #9A7228 #D4A63E #F2D27A`
- lente: `#1E6E8C #4FC3F7 #C8F2FF`
- besta (madeira clara e corda): `#6B4528 #A0703F #E6D6AC #FFFFFF`
- pele: `#3A2016 #6B3F2B #9A6040 #C08458`

**Peças:**
- Corpo médio (como o Elyel), um pouco atarracado.
- Gorro/elmo de couro com **óculos de lente ciano** brilhando na testa ou nos olhos: é a marca dele.
- Avental bege com bolsos, cinto de ferramentas com 1-2 pontos de latão, mochila nas costas com uma chave inglesa aparecendo.
- **Besta** (`crossbow_px` própria), com arco **vertical** de ~2x9 px, claro com ponta dourada, coronha horizontal de ~6 px e virote branco:
  - fica na frente do corpo, segurada pelas duas mãos;
  - aponta na direção de `p["sword"]`; no repouso, para a frente (~0°).
- Faixa ou braçadeira na cor da equipe.

**Golpes:** o básico é projétil. Os quadros `atkA/atkB` são disparos:
- recuo de 1 px e um flash branco-dourado de 2-3 px na boca da besta;
- arco curto em `SLASH_WHITE=(255,250,230)`, `SLASH_LIGHT=(242,210,122)`, `SLASH_MID=(212,166,62)`.

**Luz de recorte:** `#B8864E`.

## Carolyna: "Lança do Vento" (lanceira ágil)
**Original:** cabelo preto preso no alto com faixa rosa, ombreiras prateadas, roupa roxo-escura, **lança longa com ponta e fitas rosa**.

**Paleta:**
- cabelo: `#0B0809 #17121C #261E2E #3A2E44`
- faixa e fitas rosa: `#7A1E48 #C23A78 #F06AA6 #FFB3D4`
- roupa roxo-escura: `#1A0E22 #2E1A3C #48295C #66407E`
- prata (ombreiras e braçadeiras): `#4A4F5E #8A91A3 #C4CAD6 #F0F3F8`
- pele clara: `#5A3428 #A0684E #D29A78 #F2C4A0`
- lança: haste `#3A2414 #6B4528 #8E5E36`; ponta `#B8BECC #F0F3F8 #FFFFFF` com fita rosa

**Peças:**
- Corpo esguio (ombros −0,5 px), mesma altura.
- Cabelo preto num rabo alto preso pela faixa rosa no topo, caindo atrás e balançando com `p["cape"]`. Franja escura e rosto de perfil com olho escuro.
- Ombreira prateada grande no ombro da frente, roupa roxa justa e saia curta ou tasset.
- Faixa na cintura na cor da equipe.
- **Lança** (`spear_px` própria): haste fina **mais longa que o corpo** (~22 px), ponta de aço de ~4 px e 2-3 px de fita rosa logo abaixo da ponta. Fica na diagonal no repouso.

**Golpes:** estocadas longas e retas, vento rosa-branco:
- `SLASH_WHITE=(255,240,248)`, `SLASH_LIGHT=(255,179,212)`, `SLASH_MID=(240,106,166)`;
- no `spin` (giro da lança), arco circular completo.

**Luz de recorte:** `#C23A78` na roupa e `#8A91A3` na prata.
