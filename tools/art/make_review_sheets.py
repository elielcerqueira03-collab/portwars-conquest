from pathlib import Path

from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parents[2]
REVIEW = ROOT / "art_review"
AFTER = REVIEW / "after"


def load(path):
    image = Image.open(path).convert("RGB")
    if image.size != (640, 480):
        image = image.resize((640, 480), Image.Resampling.NEAREST)
    return image


def sheet(items, cols, cell, path, title):
    rows = (len(items) + cols - 1) // cols
    width = cols * cell[0]
    height = 34 + rows * (cell[1] + 24)
    out = Image.new("RGB", (width, height), (18, 16, 30))
    draw = ImageDraw.Draw(out)
    draw.text((8, 9), title, fill=(250, 220, 140))
    for index, (label, source) in enumerate(items):
        image = load(source)
        x = (index % cols) * cell[0]
        y = 34 + (index // cols) * (cell[1] + 24)
        out.paste(image, (x, y))
        draw.text((x + 6, y + cell[1] + 5), label, fill=(220, 220, 235))
    out.save(path)


before_after = [
    ("ANTES - castelo", REVIEW / "before" / "demo_castle_baseline.png"),
    ("DEPOIS - castelo", AFTER / "gameplay_elyel.png"),
    ("ANTES - 4 reinos", REVIEW / "before" / "demo_ffa_baseline.png"),
    ("DEPOIS - 4 reinos", AFTER / "four_kingdoms.png"),
]
sheet(before_after, 2, (640, 480), REVIEW / "before_after.png", "PortWars Conquest - antes e depois")

heroes = ["elyel", "yohann", "pedragon", "leonhart", "brunor", "vithur", "danyel", "carolyna"]
selection = [("selecao - " + name, AFTER / ("selection_" + name + ".png")) for name in heroes]
sheet(selection, 4, (640, 480), AFTER / "selection_sheet.png", "Selecao dos 8 heroes")

gameplay = [("jogo - " + name, AFTER / ("gameplay_" + name + ".png")) for name in heroes]
gameplay += [
    ("mapa floresta", AFTER / "map_floresta.png"),
    ("mapa ruinas", AFTER / "map_ruinas.png"),
]
gameplay.insert(0, ("menu", AFTER / "menu.png"))
sheet(gameplay, 3, (640, 480), AFTER / "gameplay_sheet.png", "Capturas finais do jogo")
