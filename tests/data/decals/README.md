# Decal images

Small images for the decals of Milestone 5 (the Appearance tab's textures, their hover preview,
Select file, the decal editor, Save decal images, the design file's decal entries): one of each format
every platform's Qt reads (PNG, JPEG and GIF, whose plugins CI's Qt has; no TIFF: CI's Qt has no TIFF
plugin) and a broken file. Each is under 10 KB. The GUI tests read them through
`tests/gui/ImageReadback.h` (`ImageReadbackTests.cpp` pins what Qt reads of each) and
`QtRocket::Test::testDataDir() / "decals"`.

| File | Size | What it holds |
|---|---|---|
| `small.png` | 48 x 32 | An RGBA PNG smaller than every preview: a red block on the left, a blue one on the right, transparent between. |
| `wide.png` | 300 x 200 | An RGB PNG wider and taller than the texture preview (140 x 140) and the export dialog's (200 x 200): grey with a dark frame and a yellow band. |
| `tall.png` | 40 x 160 | An RGB PNG taller than the texture preview but narrower: green above white. |
| `photo.jpg` | 64 x 48 | A baseline JPEG (quality 85, no EXIF): a horizontal blue gradient. |
| `pattern.gif` | 40 x 30 | A GIF of four palette colours in quarters. |
| `broken.png` | 49 bytes | The text "This is not a PNG image, whatever its name says." and a line end: no image of any format, which Qt refuses without a warning (a truncated PNG or JPEG would make libpng or libjpeg print one). |

They were written by this Python script (Pillow 12.3.0; the same bytes each run), run as
`python3 -I make_decals.py tests/data/decals`:

```python
# Writes tests/data/decals/ (Pillow 12.3.0, Python 3): run with the directory as its argument.
import sys
from pathlib import Path
from PIL import Image, ImageDraw

out = Path(sys.argv[1])

# small.png: 48 x 32 RGBA, a red block on the left, a blue block on the right, the middle
# transparent.
small = Image.new("RGBA", (48, 32), (0, 0, 0, 0))
draw = ImageDraw.Draw(small)
draw.rectangle((0, 0, 15, 31), fill=(220, 30, 30, 255))
draw.rectangle((32, 0, 47, 31), fill=(30, 60, 220, 255))
small.save(out / "small.png", optimize=True)

# wide.png: 300 x 200 RGB, wider and taller than the previews' 140 x 140 and 200 x 200: grey
# with a dark frame and a yellow diagonal band.
wide = Image.new("RGB", (300, 200), (200, 200, 200))
draw = ImageDraw.Draw(wide)
draw.rectangle((0, 0, 299, 199), outline=(40, 40, 40), width=4)
draw.polygon([(0, 150), (150, 0), (200, 0), (50, 200), (0, 200)], fill=(240, 200, 40))
wide.save(out / "wide.png", optimize=True)

# tall.png: 40 x 160 RGB, taller than the 140 x 140 preview but narrower: green above white.
tall = Image.new("RGB", (40, 160), (255, 255, 255))
ImageDraw.Draw(tall).rectangle((0, 0, 39, 79), fill=(40, 160, 70))
tall.save(out / "tall.png", optimize=True)

# photo.jpg: 64 x 48 baseline JPEG (quality 85, no EXIF): a horizontal blue gradient.
photo = Image.new("RGB", (64, 48))
photo.putdata([(x * 4, x * 2, 255 - x * 3) for y in range(48) for x in range(64)])
photo.save(out / "photo.jpg", quality=85)

# pattern.gif: 40 x 30 GIF of four palette colours in quarters.
pattern = Image.new("P", (40, 30))
pattern.putpalette([255, 0, 0, 0, 255, 0, 0, 0, 255, 255, 255, 0] + [0] * (252 * 3))
draw = ImageDraw.Draw(pattern)
draw.rectangle((0, 0, 19, 14), fill=0)
draw.rectangle((20, 0, 39, 14), fill=1)
draw.rectangle((0, 15, 19, 29), fill=2)
draw.rectangle((20, 15, 39, 29), fill=3)
pattern.save(out / "pattern.gif")

# broken.png: text, no image of any format.
(out / "broken.png").write_bytes(b"This is not a PNG image, whatever its name says.\n")
```
