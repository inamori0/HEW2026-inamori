# build_dango.py — 見た目２のプレイヤー（ダンゴムシ）を作る
#
#   py -3 tools/build_dango.py
#
# 元データは tools/src/dango.png（38×17 ドット、右向き、白いふち付き）。
# これは手で描いてもらった絵なので、ここでは描き直さず、
# キツネと同じ 64px のコマに置いて、左右の向きと残像を作るだけにする。
#
# 出力：assets/look2/player/
#   dango_r.png / dango_l.png と JSON（1 コマ）
#   dango_ghost*.png（ダッシュの残像。build_fox.py と同じ色の段階）
#   preview_dango.png（確認用。キツネと並べたもの。ゲームでは使わない）

from PIL import Image
import json
import os

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
SRC = os.path.join(HERE, 'src', 'dango.png')
OUTDIR = os.path.join(ROOT, 'assets', 'look2', 'player')
os.makedirs(OUTDIR, exist_ok=True)

FRAME = 64   # キツネのコマと同じ大きさ。表示の大きさ（83.2px）と当たり判定をそのまま使える
FOOT = 57    # 足元の行（build_fox.py と同じ）。絵の最終行を FOOT - 1 に置く

# キツネの絵は「1 ドット = テクスチャの 1px」で、白いふちも 1px。
# ダンゴムシも同じ密度のドット絵なので、拡大も縮小もしないで置く。
# 拡大すると、キツネとドットの大きさがそろわなくなる
src = Image.open(SRC).convert('RGBA')
bb = src.getbbox()
body = src.crop(bb)
bw, bh = body.size

if bw > FRAME or bh > FOOT:
    raise SystemExit('絵がコマに入りません：%dx%d' % (bw, bh))

frame = Image.new('RGBA', (FRAME, FRAME), (0, 0, 0, 0))

# 横は真ん中、縦は下を足元の線にそろえる
frame.alpha_composite(body, ((FRAME - bw) // 2, FOOT - bh))

right = frame
left = frame.transpose(Image.FLIP_LEFT_RIGHT)
right.save(os.path.join(OUTDIR, 'dango_r.png'))
left.save(os.path.join(OUTDIR, 'dango_l.png'))

def write_json(side):
    doc = {
        "frames": {
            "f00": {
                "frame": {"x": 0, "y": 0, "w": FRAME, "h": FRAME},
                "rotated": False, "trimmed": False,
                "spriteSourceSize": {"x": 0, "y": 0, "w": FRAME, "h": FRAME},
                "sourceSize": {"w": FRAME, "h": FRAME}}},
        "meta": {"app": "g", "version": "1.0",
                 "image": "dango_%s.png" % side,
                 "format": "RGBA8888",
                 "size": {"w": FRAME, "h": FRAME}, "scale": "1"}}
    with open(os.path.join(OUTDIR, 'dango_%s.json' % side), 'w', encoding='utf-8') as f:
        json.dump(doc, f, ensure_ascii=False, indent=1)

write_json('r')
write_json('l')

# --- 残像。build_fox.py と同じ色の段階で塗り替える ---
RAMPS = {
    '':  [(205,205,255),(236,236,255),(243,243,255),(249,249,255)],
    '_b':[(28,106,140),(39,122,158),(83,174,213),(114,204,243)],
    '_g':[(32,120,72),(44,140,86),(96,194,126),(132,222,158)],
    '_o':[(150,78,24),(176,98,34),(226,146,62),(248,182,96)],
    '_p':[(96,52,132),(118,66,156),(166,110,206),(198,150,236)],
    '_r':[(140,38,44),(166,50,54),(214,86,88),(240,124,122)],
    '_y':[(152,124,26),(180,150,36),(226,200,70),(246,228,112)],
}
for key, ramp in RAMPS.items():
    out = Image.new('RGBA', (FRAME, FRAME), (0, 0, 0, 0))
    sp, op = right.load(), out.load()
    alpha = 216 if key == '' else 255
    for y in range(FRAME):
        for x in range(FRAME):
            r, g, b, a = sp[x, y]
            if a == 0:
                continue
            lum = (0.299 * r + 0.587 * g + 0.114 * b) / 255.0
            op[x, y] = ramp[min(3, int(lum * 4))] + (alpha,)
    out.save(os.path.join(OUTDIR, 'dango_ghost%s.png' % key))

# --- 確認用：キツネの待機 1 コマと並べ、ゲームと同じ 1.3 倍の 3 倍で見る ---
fox = Image.open(os.path.join(ROOT, 'assets', 'player', 'player_idle_r.png')).convert('RGBA')
fox = fox.crop((0, 0, FRAME, FRAME))
pad = 8
sheet = Image.new('RGBA', (FRAME * 2 + pad * 3, FRAME + pad * 2), (110, 170, 120, 255))
sheet.alpha_composite(fox, (pad, pad))
sheet.alpha_composite(right, (FRAME + pad * 2, pad))

# 足元の線（当たり判定の下端）
for x in range(sheet.size[0]):
    sheet.putpixel((x, pad + FOOT), (255, 80, 80, 255))

view = 4   # ゲームでは 1.3 倍。細部が見えるように大きめに
sheet = sheet.resize((sheet.size[0] * view, sheet.size[1] * view), Image.NEAREST)
sheet.save(os.path.join(OUTDIR, 'preview_dango.png'))

print('dango %dx%d -> %s' % (bw, bh, OUTDIR))
