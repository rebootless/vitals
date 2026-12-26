
#!/usr/bin/env python3

# Requirements: sudo apt install python3-pil
# Usage: python3 crop.py demo.gif demo-crop.gif

from PIL import Image
from pathlib import Path
import sys

CROP_X = 15  # Left and right
CROP_Y = 12  # Top and bottom

if len(sys.argv) != 3:
    sys.exit("Usage: python3 crop.py input.gif output.gif")

src = Path.cwd() / sys.argv[1]
dst = Path.cwd() / sys.argv[2]

gif = Image.open(src)

loop = gif.info.get("loop", 0)
frames = []
durations = []

width, height = gif.size
bbox = (CROP_X, CROP_Y, width - CROP_X, height - CROP_Y)

for i in range(gif.n_frames):
    gif.seek(i)
    frames.append(gif.convert("RGB").copy().crop(bbox))
    durations.append(gif.info.get("duration", 100))

frames[0].save(
    dst,
    save_all=True,
    append_images=frames[1:],
    duration=durations,
    loop=loop,
    optimize=False,
)

print(f"Original: {width}x{height}")
print(f"Cropped:  {width - CROP_X * 2}x{height - CROP_Y * 2}")
print(f"Removed:  {CROP_X}px horizontal, {CROP_Y}px vertical")
print(f"Saved:    {dst}")
