# OC-C - Fundos v2 (Valley / Forest / Ruins)

## Entrega
- `tools/art/bg_v2.py`: gerador determinístico das 4 camadas de parallax por tema; sobrescreve `assets/backgrounds/{valley,forest,ruins}_{0..3}.png`.
- `assets/backgrounds/{valley,forest,ruins}_{0..3}.png`: regenerados (320x240 RGBA). Camada 0 opaca; camadas 1-3 com transparência.
- `art_review/bg_v2_review.png`: 3 temas lado a lado, cada um como composição das 4 camadas em 640x480 (2x).
- `art_review/bg_v2_layers.png`: folha extra de revisão com composite + L0-L3 por tema.

## Direção de arte aplicada
- Paleta-mestra de `docs/ART_DIRECTION_V2.md` (frios base, magenta/rosa no horizonte, luz quente pontual, sombras indigo).
- **Valley**: crepúsculo violeta->rosa->âmbar, sol baixo grande com halo, montanhas azuladas com borda iluminada rosa/laranja, castelos/moinhos distantes com janelas quentes, colinas com bruma rosada, pássaros.
- **Forest**: noite azul-esverdeada profunda, lua fria com halo, copas em camadas, god rays diagonais suaves, troncos gigantes, cogumelos luminosos ciano, vaga-lumes.
- **Ruins**: noite índigo, aurora magenta/ciano, ruínas colossais/colunas/estátuas quebradas em silhueta, brasas subindo, bruma.

## Técnica / restrições
- Degradê por dither Bayer 4x4; FBM com costura horizontal (`pfbm`) + pós-processo `make_seamless` para tile horizontal sem emenda (verificação: seam=0, max diff borda 0 em todas as camadas).
- L0 opaca (76800 px), L1-L3 transparentes; L3 mais escura/próxima.
- Contraste controlado: fundos escuros/médios, saturação moderada, luz quente pontual.
- Sem alterações em `src/`, `data/` ou outros PNGs fora de `assets/backgrounds/{valley,forest,ruins}_*.png`.

## Verificação
- `python tools/art/bg_v2.py` executado com sucesso.
- Checagens: tamanho 320x240 RGBA, opacidade por camada, seam horizontal 0.