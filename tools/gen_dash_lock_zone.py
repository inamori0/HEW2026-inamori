# gen_dash_lock_zone.py — ダッシュが解除できなくなるゾーン（DashLockZoneComponent）
#
#   py -3 tools/gen_dash_lock_zone.py
#
# 出力（assets/）：
#   tile_dash_lock_zone.png        ゾーンの中身。1 マスの絵を、置いた大きさまで繰り返して敷き詰める
#   tile_dash_lock_zone_icon.png   エディタのパレット用
#   preview_dash_lock_zone.png     確認用（主人公と並べたもの。ゲームでは使わない）
#
# ゾーンはほかのオブジェクトの後ろに重ねて置く「範囲」なので、物ではなく色の付いた空気のように見せる。
# - 半透明にして、後ろの背景も、上に重ねた足場や針もそのまま見えるようにする
# - 色はダッシュの水色（gen_ghost_cyan.py の CYAN_RAMP、ダッシュのオーブと同じ）。
#   「ここではダッシュの力が続く」と色で分かるようにする
# - 白いふちは付けない。1 マスずつ繰り返して敷き詰めるので、ふちを付けるとマス目の格子になる
# - 斜めの縞は 8 ドットおきで、32 ドットで割り切れるので、繰り返したときの継ぎ目が出ない

import pixel
from pixel import S

# ダッシュの水色（gen_ghost_cyan.py の CYAN_RAMP の 2 番目と 3 番目）
FILL   = (56, 166, 214)
STRIPE = (120, 212, 240)

# 透け具合（0〜255）。中を薄くして、上に重ねたものの邪魔をしない。
# 縞だけ少し濃くして、背景の色が近くてもゾーンだと分かるようにする
FILL_ALPHA = 40
STRIPE_ALPHA = 80

# 縞の間かくと太さ（ドット）。32 を割り切る数にすること（継ぎ目が出ないように）
STRIPE_PERIOD = 8
STRIPE_WIDTH = 2

def zone_tile():
    im = pixel.new()
    px = im.load()

    for y in range(S):
        for x in range(S):
            # 右上がりの斜めの縞。ダッシュの勢い（前へ流れる感じ）に見せる
            if (x + y) % STRIPE_PERIOD < STRIPE_WIDTH:
                px[x, y] = STRIPE + (STRIPE_ALPHA,)
            else:
                px[x, y] = FILL + (FILL_ALPHA,)

    return im

def icon():
    # パレットでは 1 マスの絵だけだと何もない四角に見えるので、
    # 中身を濃くして白いふちで囲み、真ん中に「>>」（ダッシュの向き）を入れる
    im = pixel.new()
    px = im.load()

    for y in range(2, S - 2):
        for x in range(2, S - 2):
            if (x + y) % STRIPE_PERIOD < STRIPE_WIDTH:
                px[x, y] = STRIPE + (230,)
            else:
                px[x, y] = FILL + (200,)

    chevron = [
        '#...#...',
        '.#...#..',
        '..#...#.',
        '...#...#',
        '..#...#.',
        '.#...#..',
        '#...#...',
    ]
    ox = (S - len(chevron[0]) * 2) // 2
    oy = (S - len(chevron) * 2) // 2

    for gy, line in enumerate(chevron):
        for gx, ch in enumerate(line):
            if ch != '#':
                continue
            for dy in range(2):
                for dx in range(2):
                    px[ox + gx * 2 + dx, oy + gy * 2 + dy] = pixel.WHITE + (255,)

    return pixel.add_outline(im)

if __name__ == '__main__':
    tile = zone_tile()
    pixel.save(tile, 'tile_dash_lock_zone.png')
    pixel.save(icon(), 'tile_dash_lock_zone_icon.png')

    # 主人公と並べて、濃すぎないか（上に重ねたものや主人公の邪魔をしないか）確かめる
    pixel.preview([tile, icon()], 'preview_dash_lock_zone.png')
