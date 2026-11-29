# Tarefa D - Quadros extras de animacao dos herois

`tools/art/hero_anim.py` gera `assets/sprites/heroes32.png` (41 colunas x 28 linhas de 32x32; linha =
equipe*7 + heroi), reaproveitando as funcoes de desenho de `tools/art/generate_art.py`. Ordem atual das
colunas (NAO mude nenhuma delas): 0-3 idle, 4-9 run, 10 jump, 11 apex, 12 fall, 13 land, 14-17 atkA,
18-21 atkB, 22-24 heavy, 25-28 cast, 29 block, 30-31 hurt, 32-34 dead, 35-38 roll, 39 wall, 40 dash.

## Acrescente 7 colunas NOVAS no fim (41-47), mesma qualidade e identidade de cada heroi:
- 41 `prejump`: antecipacao do pulo - agachado fundo, bracos para tras, capa assentando.
- 42 `skid`: derrapagem ao inverter a direcao - corpo inclinado para tras (contra o movimento), um pe a
  frente travando, bracos abertos para equilibrio. (Ele esta virado para a direita e freando o movimento
  que vinha para a direita.)
- 43 `turn`: meio da virada - corpo quase de frente (3/4), transicao entre olhar a esquerda e a direita.
- 44 `runstart`: primeiro passo da corrida - corpo bem inclinado para frente, impulso.
- 45 `respawn0`: ajoelhado, cabeca baixa, surgindo (o jogo desenha a luz).
- 46 `respawn1`: levantando, punho/arma erguida (pose de retorno confiante).
- 47 `victory`: pose de vitoria propria de cada heroi (arma para o alto, cajado brilhando etc.).
Folha final: 48 colunas x 28 linhas (1536x896). Pes em y=31 e centro em x=16 (exceto respawn0 ajoelhado).
Atualize tambem `art_review/heroes32_review.png` (equipe 0, 48 quadros com nome).

## Regras
- So altere `tools/art/hero_anim.py`, `assets/sprites/heroes32.png` e `art_review/heroes32_review.png`.
- Rode `python tools/art/hero_anim.py`. Nao faca commit, nao grave fora do projeto.
- Escreva `docs/tasks/OC_D_RESULTADO.md`.
