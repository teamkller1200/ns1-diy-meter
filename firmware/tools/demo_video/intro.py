# 点滅の注意書きの画像: python3 intro.py 出力.png 文
import sys
from PIL import Image, ImageDraw, ImageFont
im = Image.new('RGB', (1920, 1080), (3, 3, 4)); d = ImageDraw.Draw(im); f = ImageFont.truetype('/usr/share/fonts/opentype/ipafont-gothic/ipagp.ttf', 50)
d.text((960 - d.textlength(sys.argv[2], f) / 2, 505), sys.argv[2], font=f, fill=(255, 255, 255)); im.save(sys.argv[1])
