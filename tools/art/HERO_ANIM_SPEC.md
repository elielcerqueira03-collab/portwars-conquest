# Especificacao: reanimacao dos 7 herois (assets/sprites/heroes32.png)

Objetivo: animacao de combate de nivel profissional (referencias: Dead Cells, Blasphemous, TowerFall,
Owlboy), em pixel art. Hoje os herois sao 24x24 com 18 quadros simples (`hero_frame` em
`tools/art/generate_art.py`) e parecem rigidos. Crie um gerador NOVO, sem mexer no antigo.

## Entrega
- `tools/art/hero_anim.py` (Python 3 + Pillow). Pode importar de `generate_art.py` os dados `HEROES`,
  `TEAMS`, `NEUTRAL`, as cores e helpers (`Pix`, `outline`, `C`, `shade`, `mix`), e de `sanct_common.py`
  (`Cv`, `dither`, `h2`). `python tools/art/hero_anim.py` grava:
  - `assets/sprites/heroes32.png`: celulas **32x32**, **41 colunas** (quadros) x **28 linhas**
    (linha = equipe*7 + heroi, mesma ordem de `HEROES`/`TEAMS` de hoje: 4 equipes x 7 herois). 1312x896 RGBA.
  - `art_review/heroes32_review.png`: equipe 0, os 7 herois x 41 quadros, ampliado 3x sobre fundo #2a2438,
    com o nome do quadro em cima de cada coluna (pode usar ImageFont padrao).
- NAO altere outros arquivos (nada em src/, data/, generate_art.py, outros PNGs). Nao faca commit.

## Regras de desenho
- Personagem virado para a DIREITA. **Pes sempre no fundo da celula (y = 31), centro do corpo em x = 16**
  (o jogo ancora pelos pes). Corpo com ~20-22 px de altura em pe; o espaco extra e para armas e golpes.
- Proporcao e silhueta CONSTANTES entre quadros (mesma cabeca, mesmo tronco); so a pose muda.
- Contorno de 1 px escuro (seletivo: mais claro onde a luz bate), luz vindo de cima-esquerda, 3 tons por
  material (sombra/base/luz) + 1 brilho especular em metal. Nada de pixel solto ou "sujeira".
- Cor da equipe (`TEAMS[t]`: base, clara, escura) nas partes de tecido (tabardo/capa/faixa), igual ao
  gerador atual. O resto usa a paleta do heroi (`HEROES[h]["palette"]` e `attributes`).
- Armas e identidade de cada heroi (leia `HEROES` e `data/classes/<key>.json` para o estilo de ataque):
  elyel = cavaleiro sombrio com espada de duas maos (violeta); yohann = conjurador com cajado de cristal
  de gelo; pedragon = paladino com martelo e escudo grande; leonhart = espadachim real com espada
  ornamentada e capa; brunor = brutamonte com dois machados; vithur = assassino encapuzado com duas adagas;
  danyel = engenheiro com besta e mochila de ferramentas. A arma deve ser bem legivel.
- Animacao com principios: antecipacao, golpe com **smear** (a arma vira um borrão/arco de 2-4 px da cor
  clara do metal no quadro do golpe), follow-through, recuperacao; movimento secundario (capa, cabelo,
  capuz e cauda do tabardo atrasam 1 quadro); peso (agachar antes de pular, achatar ao pousar).

## Quadros (ordem obrigatoria das 41 colunas)
| col | nome | descricao |
|---|---|---|
| 0-3 | idle0..3 | respiracao: peito sobe 1 px, capa balanca |
| 4-9 | run0..5 | corrida com contato/passagem, braco oposto a perna, corpo inclinado para frente |
| 10 | jump | subindo: pernas encolhidas, braco para cima |
| 11 | apex | topo do pulo, corpo solto |
| 12 | fall | caindo: pernas estendidas, capa para cima |
| 13 | land | pouso: agachado, joelhos dobrados |
| 14-17 | atkA_wind, atkA_strike, atkA_follow, atkA_recover | ataque basico 1 (corte horizontal / disparo / estocada conforme a arma) |
| 18-21 | atkB_wind, atkB_strike, atkB_follow, atkB_recover | ataque basico 2 do combo (corte de baixo para cima / segundo disparo) |
| 22-24 | heavy_wind, heavy_strike, heavy_recover | golpe pesado: arma bem atras/acima da cabeca, desce no chao com impacto |
| 25-28 | cast_wind, cast_release, cast_hold, cast_recover | conjurar/usar habilidade: mao/arma a frente com brilho na cor do heroi no release |
| 29 | block | guarda (escudo/arma na frente, base firme) |
| 30-31 | hurt0, hurt1 | recebendo golpe: corpo jogado para tras, rosto contraido |
| 32-34 | dead0, dead1, dead2 | caindo de joelhos, tombando, deitado no chao |
| 35-38 | roll0..3 | rolamento: bola compacta girando 90 graus por quadro |
| 39 | wall | agarrado na parede A DIREITA dele: mao e pe encostados na borda direita da celula, corpo virado para a esquerda/olhando para fora |
| 40 | dash | investida: corpo quase horizontal, arma a frente, linhas de velocidade atras |

Para herois a distancia (danyel com besta, yohann com cajado, elyel se a classe dele for de arco):
atkA/atkB mostram mirar-disparar-recuo (coice); o projetil NAO e desenhado (o jogo desenha).

## Conferencia antes de terminar
- Imprimir as dimensoes do PNG e checar que nenhuma celula esta vazia e que os pes tocam y=31
  (exceto jump/apex/fall/roll/wall/dead2).
- Voce nao consegue ver imagens: valide por metricas (largura/altura da silhueta por quadro, centro de
  massa, pixels de contorno) para garantir constancia entre quadros e herois diferentes entre si.
