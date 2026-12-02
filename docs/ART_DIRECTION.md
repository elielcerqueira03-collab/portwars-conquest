# Direção de arte pixel (2026-11-28)

## Referência e autoria

A arte foi redesenhada do zero com Python, Pillow e NumPy. A referência visual é *TowerFall Ascension*, usada apenas como inspiração de linguagem: silhuetas curtas e legíveis, paletas saturadas, contorno escuro, animação com antecipação/impacto/recuperação e cenários em camadas com parallax. Nenhum sprite, fonte, textura ou arquivo dos sites abaixo foi copiado.

URLs de referência visual fornecidas no pedido: `https://towerfallwiki.com/towerfall-ascension/gameplay/characters`, `https://en.wikipedia.org/wiki/TowerFall`, `https://store.steampowered.com/app/403640/TowerFall_Ascension/`, `https://opengameart.org/content/16x16-rpg-character-sprites`, `https://opengameart.org/content/16x16-tileset`, `https://opengameart.org/content/platformer-art-deluxe`, `https://kenney.nl/assets/platformer-pack-redux` e `https://opengameart.org/content/ui-pack-0`.

## Resolução e apresentação

- Mundo: `320x240`, pixel-perfect, sem filtro.
- Interface: `640x480`, ícones desenhados em `16x16` e ampliados por inteiro.
- Todos os sprites usam contorno de 1 px e paletas fechadas por tema/reino.
- As quatro equipes são azul `#3E6EDC`, vermelho `#D84444`, verde `#4EAE60` e ouro `#E8B832`; o neutro é cinza `#C8C8C8`.

## Heróis

| ID | Nome | Identidade fixa | Assinatura visual |
|---|---|---|---|
| 0 | Elyel | Cavaleiro do Eclipse | armadura escura violeta, espada de duas mãos, crescente |
| 1 | Yohann | Portador do Gelo | homem de pele clara `#F0C8A4`, black power preto, coroa de gelo, manto estrelado, rosto visível, cajado de cristal |
| 2 | Pedragon | Paladino de Runas | antebraços expostos com runas medievais, martelo e escudo |
| 3 | Leonhart | Espadachim Real | leão dourado, espada ornamentada, capa curta vermelha |
| 4 | Brunor | Senhor dos Dois Machados | homem negro `#4D3025`, robusto, rosto e braços visíveis, dois machados |
| 5 | Vithur | Lâmina Esmeralda | capuz verde, duas adagas curvas, passo furtivo |
| 6 | Danyel | Inventor de Campo | besta estilizada, óculos, engrenagem e martelo |

A cor da equipe aparece apenas em faixas, detalhes de roupa/armadura, capa, estandarte e indicadores. Pele, cabelo e tatuagens nunca mudam entre equipes ou frames. O curandeiro usa luminária/runa dourada/verde, sem cruz vermelha.

## Animação

Desde a 0.13.0 ("heróis reanimados") cada herói tem **41 quadros em `assets/sprites/heroes32.png`, célula 32x32**, gerados por `tools/art/hero_anim.py` (`HeroFrame32` em `src/rendering/gfx.h`): respiração, corrida de 6, salto/ápice/queda/pouso, dois ataques básicos em 4 fases, golpe pesado, conjuração em 4, guarda, dano, morte em 3, rolamento, parede e investida, com rastro de arma e brilho de conjuração. O sheet abaixo (`heroes.png`, 24x24, 18 quadros: `idle0`, `idle1`, `run0` a `run3`, `jump`, `fall`, `atk0` a `atk2`, `cast0`, `cast1`, `block`, `hurt`, `dead0`, `dead1`, `roll`) fica como **fallback** quando `heroes32.png` não existe. A corrida tem passos com deslocamento de pernas; o ataque tem preparação, golpe e recuperação; capa e cabelo têm movimento secundário.

## Layout dos arquivos

| Arquivo | Dimensão | Organização |
|---|---:|---|
| `assets/sprites/heroes32.png` | `1312x896` | 41 colunas x 28 linhas, célula `32x32`; linha `equipe*7+herói`; opcional (fallback abaixo) |
| `assets/sprites/heroes.png` | `432x672` | 18 colunas x 28 linhas, célula `24x24`; linha `equipe*7+herói`; fallback |
| `assets/sprites/units.png` | `352x576` | 11 colunas x 24 linhas, célula `32x24`; linha `equipe*6+tipo` |
| `assets/sprites/structures.png` | `576x768` | 12 colunas x 12 linhas, célula `48x64`; coluna por tipo, linha `equipe*3+estado` |
| `assets/tilesets/tiles.png` | `160x48` | 10 colunas x 3 linhas, célula `16x16` |
| `assets/sprites/decor.png` | `960x48` | 20 células `48x48` |
| `assets/sprites/flags.png` | `64x160` | 4 colunas x 5 linhas, célula `16x32` |
| `assets/sprites/projectiles.png` | `192x16` | 12 células `16x16` |
| `assets/sprites/fx.png` | `72x8` | 9 células `8x8`, cores claras para tingimento |
| `assets/sprites/icons.png` | `256x128` | 16 colunas x 8 linhas, célula `16x16`; 128 slots |
| `assets/port/icon.png` | `64x64` | brasão PortMaster original |

`icons.png` precisa de 16 colunas porque o runtime calcula `idx % 16`. Com 128 slots de `16x16`, a altura é 8 células (`128 px`) e a largura é 16 células (`256 px`). Os slots `0-63` mantêm os índices legados de `src/rendering/gfx.h`; `64-70` são retratos; `72-106` são as 5 habilidades de cada herói em ordem de ID; `71` e `107-127` são decorativos e não colidem com ícones usados.

## Fundos

Vale, floresta e ruínas têm quatro camadas de `320x240`. A camada `0` é opaca e as camadas `1-3` são transparentes. O desenho usa repetição horizontal contínua: montanhas, castelos distantes, árvores, colunas e névoa são recortados dentro de uma tela que se repete sem costura visível.

## Verificação humana

O gerador e o validador conferem dimensões, células não vazias, alpha das camadas, slots de ícones, metadados e pranchas. Capturas reais em `art_review/after/` mostram menu, seleção dos 7 heróis, jogo nos 3 mapas e Quatro Reinos, todas em `640x480`. A avaliação estética final — legibilidade a 1x, suavidade das animações, ausência de costura e fidelidade das identidades — ainda depende de revisão humana nas pranchas de `art_review/`.
