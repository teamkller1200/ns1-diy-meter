# 音を付けてMP4にする: python3 make.py 作業フォルダ(log.csv, s.yuv, engine.wav) 出力.mp4
import csv, subprocess, sys
from PIL import Image, ImageDraw, ImageFont
W, out = sys.argv[1], sys.argv[2]
F = '/usr/share/fonts/opentype/ipafont-gothic/ipagp.ttf'
rows = list(csv.DictReader(open(W + '/log.csv')))
n, INTRO = len(rows), 150                                   # 冒頭2.5秒は注意書き
def text(lines, name, size=(1920, 1080), pos=None):
    im = Image.new('RGB', size, (0, 0, 0)); d = ImageDraw.Draw(im)
    y = pos if pos is not None else size[1] // 2 - 60 * len(lines) // 2
    for t, s, c in lines:
        f = ImageFont.truetype(F, s); d.text((size[0] // 2 - d.textlength(t, f) / 2, y), t, font=f, fill=c); y += int(s * 1.7)
    im.save(f'{W}/{name}.png')
text([('光の点滅に注意：後半に、画面全体の赤い点滅が約1秒半あります', 50, (255, 255, 255)),
      ('NS-1 自作メーターの画面デモ（走りは計算で作ったもの）', 34, (150, 150, 150))], 'intro', pos=460)
lab = {'std': '標準モード', 'sport': 'スポーツモード', 'org': 'スポーツモード　11500回転からオレンジ', 'red': 'スポーツモード　12000回転から赤の点滅'}
for k, t in lab.items(): text([(t, 40, (200, 200, 200))], k, (1920, 84), 18)
key = [({'1': 'org', '2': 'red'}.get(r['zone'], 'sport') if r['caption'] == 'sport' else 'std') for r in rows]
seg = []
for i, k in enumerate(key):
    if not seg or seg[-1][0] != k: seg.append([k, i, i])
    seg[-1][2] = i
for i in range(len(seg) - 1, 0, -1):                       # 一瞬だけの説明は出さない
    if seg[i][2] - seg[i][1] < 20: seg[i - 1][2] = seg[i][2]; del seg[i]
print(seg)
ks = list(lab); a = ['ffmpeg', '-y', '-v', 'error', '-f', 'rawvideo', '-pix_fmt', 'yuv420p', '-s', '1600x960', '-r', '60', '-color_range', 'tv', '-colorspace', 'bt709', '-i', W + '/s.yuv',
     '-loop', '1', '-r', '60', '-t', '2.5', '-i', W + '/intro.png', '-i', W + '/engine.wav']
for k in ks: a += ['-loop', '1', '-r', '60', '-t', str(n / 60), '-i', f'{W}/{k}.png']
y = 'scale=out_color_matrix=bt709:out_range=tv,format=yuv420p,setsar=1,setparams=range=tv:colorspace=bt709'
g = f'[1:v]{y}[i];[0:v]setparams=range=tv:colorspace=bt709,pad=1920:1080:160:24:black,setsar=1[v0];'
for j, k in enumerate(ks):
    en = '+'.join(f'between(n,{s},{e})' for kk, s, e in seg if kk == k) or '0'
    g += f"[{j+3}:v]{y}[c{j}];[v{j}][c{j}]overlay=0:992:format=yuv420:enable='{en}'[v{j+1}];"
g += f'[i][v{len(ks)}]concat=n=2:v=1:a=0,fps=60[v];[2:a]volume=2,adelay=2500:all=1[a]'
a += ['-filter_complex', g, '-map', '[v]', '-map', '[a]', '-frames:v', str(n + INTRO), '-c:v', 'libx264', '-profile:v', 'high', '-level', '4.2', '-preset', 'slow', '-crf', '15', '-g', '60', '-pix_fmt', 'yuv420p',
      '-color_primaries', 'bt709', '-color_trc', 'bt709', '-colorspace', 'bt709', '-color_range', 'tv', '-c:a', 'aac', '-b:a', '160k', '-ar', '48000', '-ac', '2', '-movflags', '+faststart', out]
subprocess.run(a, check=True)
