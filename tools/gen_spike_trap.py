# gen_spike_trap.py — 針の罠ブロック（1 マス）。上を通り過ぎると、上から針が出てくる
#
#   py -3 tools/gen_spike_trap.py
#
# 出力（assets/）：
#   tile_spike_trap.png   ブロック本体（パレットのアイコンも兼ねる）
#   preview_spike_trap.png 確認用（主人公と並べたもの。ゲームでは使わない）
#
# 出てくる針は、ふつうの針（tile_spike.png）をそのまま使う（SpikeTrapComponent）。
# 見た目２の色は build_look2.py が、この絵の形のまま色だけ置き換えて作る。
#
# 「乗れる地面」に見えつつ、普通の地面ではないと分かるように、
# 上面に針の出てくる穴を 2 つ開け、穴のふちだけ針と同じ赤を差す

import pixel
from pixel import S

# ------------------------------------------------------------ 色
#
# 本体は針の台座（gen_objects.py の BASE_BODY）と同じ灰青。針とひと組に見せる

LIGHT = (0x6d, 0x8c, 0x93)   # 上面
BODY  = (0x33, 0x4a, 0x50)   # 中身
SHADE = (0x24, 0x34, 0x3a)   # 下の段・角の影
HOLE  = (0x0c, 0x14, 0x18)   # 穴の中
WARN  = (0xe0, 0x5a, 0x4a)   # 穴のふち（針の赤）

# 穴の左端の列。針の絵（tile_spike.png、2 本の山）の山の真下に来るようにする。
# 山は 32 ドットのうち 2〜15 列目と 16〜29 列目で、てっぺんは 6〜9 列目と 22〜25 列目
HOLE_COLUMNS = [6, 22]
HOLE_WIDTH = 4

# ------------------------------------------------------------ 形

def make():
    im = pixel.new()
    px = im.load()

    def put(x, y, c):
        px[x, y] = c + (255,)

    # 本体：周り 1 ドットはふちの場所として空ける
    for y in range(1, S - 1):
        for x in range(1, S - 1):
            if y <= 4:
                c = LIGHT
            elif y >= S - 5 or x >= S - 4:
                c = SHADE
            else:
                c = BODY
            put(x, y, c)

    # 上面の穴。2 行の深さで、両わきに赤を 1 ドットずつ
    for cx in HOLE_COLUMNS:
        for x in range(cx, cx + HOLE_WIDTH):
            for y in (2, 3):
                put(x, y, HOLE)
        put(cx - 1, 3, WARN)
        put(cx + HOLE_WIDTH, 3, WARN)

    # 中ほどに横の継ぎ目を 1 本入れて、石を組んだブロックに見せる
    for x in range(2, S - 4):
        put(x, 17, SHADE)

    return pixel.add_outline(im)

if __name__ == '__main__':
    tile = make()
    pixel.save(tile, 'tile_spike_trap.png')

    # 主人公と並べて、情報量が多すぎないか確かめる
    pixel.preview([tile], 'preview_spike_trap.png')
