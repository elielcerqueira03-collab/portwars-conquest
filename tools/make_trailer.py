"""Monta docs/site/trailer.mp4 a partir das gravacoes PW_REC (pastas de quadros a 30 fps).
    python tools/make_trailer.py <pasta das gravacoes>"""
import os, subprocess, sys
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont
ROOT = Path(__file__).resolve().parents[1]
REC = Path(sys.argv[1])
CLIPS = ["title", "#Lute", "arena", "#8 heróis. 8 supremas.", "ult1", "ult2", "ult5", "ult6", "ult7", "hs", "#Conquiste", "castle", "vale", "flor", "#Reúna a equipe. Conquiste."]
enc = subprocess.Popen(["ffmpeg", "-v", "error", "-y", "-f", "rawvideo", "-pix_fmt", "rgb24", "-s", "1280x720", "-r", "30", "-i", "-",
                        "-i", str(ROOT / "assets/music/arena.ogg"), "-map", "0:v", "-map", "1:a", "-c:v", "libx264", "-crf", "24", "-pix_fmt", "yuv420p",
                        "-preset", "slow", "-c:a", "aac", "-b:a", "128k", "-shortest", "-movflags", "+faststart", str(ROOT / "docs/site/trailer.mp4")], stdin=subprocess.PIPE)
font = ImageFont.truetype("C:/Windows/Fonts/seguisb.ttf", 64)
n = 0
for c in CLIPS:
    if c[0] == "#":
        for k in range(36):
            im = Image.new("RGB", (1280, 720), (15, 11, 36))
            a = min(1, k / 8, (35 - k) / 8)
            ImageDraw.Draw(im).text((640, 360), c[1:], font=font, anchor="mm", fill=tuple(int(x * a + y * (1 - a)) for x, y in zip((255, 217, 119), (15, 11, 36))))
            enc.stdin.write(im.tobytes()); n += 1
    else:
        for f in sorted(os.listdir(REC / c)):
            im = Image.open(REC / c / f).convert("RGB")
            im = im.resize((im.width * 3, im.height * 3), Image.NEAREST).resize((1280, 720), Image.LANCZOS)
            enc.stdin.write(im.tobytes()); n += 1
enc.stdin.close(); enc.wait()
print("quadros", n, "segundos", n / 30)
