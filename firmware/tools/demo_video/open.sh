#!/bin/sh
# オープニングと空ぶかしの動画: NODE_PATH=... sh open.sh demoの場所 出力フォルダ ブラウザの場所
set -e
here=$(dirname "$0"); t=$(mktemp -d)
V="-f rawvideo -pix_fmt yuv420p -s 1600x960 -r 60 -color_range tv -colorspace bt709"
X="-c:v libx264 -profile:v high -level 4.2 -preset slow -crf 14 -pix_fmt yuv420p -color_primaries bt709 -color_trc bt709 -colorspace bt709 -color_range tv -c:a aac -b:a 160k -ar 48000 -ac 2 -movflags +faststart"
P="setparams=range=tv:colorspace=bt709,pad=1920:1080:160:60:color=0x030304,setsar=1"
make() {  # 出力の名前、速さ...
  out=$1; shift
  "$demo" open "$t/log.csv" "$@" > "$t/s.yuv"
  node "$here/sound.cjs" "$t/log.csv" "$t/e.wav" "$exe"
  sec=$(awk -F, 'NR>1 && $8==2 {n++} END {printf "%.0f", n/60}' "$t/log.csv")
  python3 "$here/intro.py" "$t/i.png" "光の点滅に注意：最後の空ぶかしで、タコメーターが速く点滅します（合計 約${sec}秒）"
  ffmpeg -y -v error $V -i "$t/s.yuv" -i "$t/e.wav" -loop 1 -r 60 -t 2 -i "$t/i.png" -filter_complex "[0:v]$P[a];[2:v]scale=out_color_matrix=bt709:out_range=tv,format=yuv420p,setsar=1,setparams=range=tv:colorspace=bt709[i];[i][a]concat=n=2:v=1:a=0,fps=60[v];[1:a]volume=2,adelay=2000:all=1[s]" -map "[v]" -map "[s]" $X "$out"
}
demo=$1; dir=$2; exe=$3
make "$dir/ns1-meter-opening.mp4" 1
make "$dir/ns1-meter-opening-slow.mp4" 1 0.5
rm -f "$t/i.png" "$t/s.yuv" "$t/log.csv" "$t/e.wav"; rmdir "$t"
