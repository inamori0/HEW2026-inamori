# gen_hidden_cracked.py — ひびの入った隠しブロック
#
#   py -3 tools/gen_hidden_cracked.py
#
# 地形のオートタイル（tile_ground_auto.png）の上に、うっすらとひびを描き足したもの。
# よく見れば「ここは壊せそう」と分かる隠しブロックとして使う。
#
# ひびは「隣にブロックが無い面」（外から見える面）にだけ入れる。
# オートタイルのコマは隣の詰まり方ごとに分かれているので、コマごとに空いている辺へひびを描く。
# 地形の中に埋まった面に描いても見えないうえ、並べたときに模様がうるさくなるだけなので描かない。
#
# 絵は地形のシートをそのまま土台にするので、地形を描き直したら（gen_grass.py / build_look2.py）
# こちらも走らせ直すこと。見た目１・見た目２の両方を作る。
#
# 出力：
#   assets/tile_hidden_cracked_auto.png        オートタイル（地形と同じ 8 × 6 の並び）
#   assets/tile_hidden_cracked.png             パレットのアイコン（四方が空いたコマ）
#   assets/look2/ の同じ名前                    見た目２
#   tools/preview_hidden_cracked.png           確認用（地形にはめ込み、主人公と並べたもの）

import os
from PIL import Image

import pixel
from pixel import S, rd, UP, RIGHT, DOWN, LEFT

# ひびの濃さ。元の色にこの割合を掛けて暗くする。
# 最初は 0.62 にしたが、うっすらしすぎて気づけなかったので濃くした
CRACK_DARK = 0.38

# ひびの片側に入れる明るい線の強さ（元の色に掛ける）。
# 見た目２の地形の中身は暗く、暗くするだけでは差が出にくいので、明るい縁を添えて割れ目を立たせる
CRACK_LIGHT = 1.45

# ひびの形。(辺に沿った向き, 辺からの深さ) の点を順に結ぶ。
# 深さ 1 から始めて、いちばん外の白い（見た目２では暗い）ふちは切らない。
# ふちまで切ると輪郭が欠けて、ひと目で分かってしまう
# 最初は深さ 7 までだったが、短くて見落とすので 10 まで伸ばし、枝も長くした
CRACK_MAIN = [(0, 1), (1, 2), (1, 3), (0, 4), (0, 5), (1, 6), (2, 7), (2, 8), (3, 9), (3, 10)]
CRACK_BRANCH = [(1, 3), (2, 3), (3, 4), (4, 4), (5, 5)]
CRACK_BRANCH2 = [(2, 7), (1, 8), (0, 9)]

def crack_points(side, mask):
    """side の辺に入れるひびの点（ドット座標）。位置は辺と隣の詰まり方で決める（走らせるたびに変わらないよう rd）"""
    # 辺の端（角）には描かない。角は丸めてあったり、隣の辺のひびとぶつかったりするため
    start = 9 + int(rd(side, mask, 3) * 12)
    flip = rd(side, mask, 5) > 0.5

    points = []
    for path in (CRACK_MAIN, CRACK_BRANCH, CRACK_BRANCH2):
        for t, depth in path:
            along = start - t if flip else start + t
            if side == UP:
                points.append((along, depth))
            elif side == DOWN:
                points.append((along, S - 1 - depth))
            elif side == LEFT:
                points.append((depth, along))
            else:
                points.append((S - 1 - depth, along))
    return points

def crack(tile, mask):
    """地形の 1 コマ（32 ドット）に、空いている辺だけひびを描く"""
    out = tile.copy()
    px = out.load()
    for side in (UP, RIGHT, DOWN, LEFT):
        if mask & side:
            continue
        points = crack_points(side, mask)
        dark = set(points)

        # 明るい縁は、割れ目の右下側（光が左上から当たったときに割れ目の向こう側の縁が光る向き）
        for x, y in points:
            for lx, ly in ((x + 1, y), (x, y + 1)):
                if (lx, ly) in dark or not (0 <= lx < S and 0 <= ly < S):
                    continue
                r, g, b, a = px[lx, ly]
                if a == 0 or (r, g, b) == (255, 255, 255):
                    continue
                px[lx, ly] = (min(255, int(r * CRACK_LIGHT)), min(255, int(g * CRACK_LIGHT)), min(255, int(b * CRACK_LIGHT)), a)

        for x, y in points:
            r, g, b, a = px[x, y]
            if a == 0:
                continue
            px[x, y] = (int(r * CRACK_DARK), int(g * CRACK_DARK), int(b * CRACK_DARK), a)
    return out

def cracked_sheet(ground_sheet):
    """地形のシート（2 倍で書き出したもの）から、ひび入りのシートを作る"""
    small = ground_sheet.resize((ground_sheet.width // pixel.SCALE, ground_sheet.height // pixel.SCALE), Image.NEAREST)
    out = small.copy()
    cols = small.width // S
    for i, mask in enumerate(pixel.autotile_order()):
        box = ((i % cols) * S, (i // cols) * S, (i % cols + 1) * S, (i // cols + 1) * S)
        out.paste(crack(small.crop(box), mask), box[:2])
    return out

def frame(sheet, mask):
    i = pixel.autotile_order().index(pixel.canon(mask))
    cols = sheet.width // S
    return sheet.crop(((i % cols) * S, (i // cols) * S, (i % cols + 1) * S, (i // cols + 1) * S))

def make(where):
    """where は assets/ の下のフォルダ（見た目１は ''、見た目２は 'look2'）"""
    folder = pixel.asset(where) if where else pixel.ASSETS
    ground = Image.open(os.path.join(folder, 'tile_ground_auto.png')).convert('RGBA')
    sheet = cracked_sheet(ground)

    for name, im in (('tile_hidden_cracked_auto.png', sheet), ('tile_hidden_cracked.png', frame(sheet, 0))):
        path = os.path.join(folder, name)
        im.resize((im.width * pixel.SCALE, im.height * pixel.SCALE), Image.NEAREST).save(path)
        print('  →', os.path.relpath(path, pixel.ROOT))

    small_ground = ground.resize((ground.width // pixel.SCALE, ground.height // pixel.SCALE), Image.NEAREST)
    return small_ground, sheet

def scene(ground, cracked):
    """確認用：地形の中にひび入りブロックをはめ込んだ場面。'#' 地形、'c' ひび入り"""
    grid = [
        "...........",
        "......ccc..",
        "...........",
        "##c....####",
        "##c....#c##",
        "###cc###c##",
    ]
    w, h = len(grid[0]), len(grid)
    im = Image.new('RGBA', (w * S, h * S), pixel.BACKDROP)

    def solid(cx, cy):
        return 0 <= cy < h and 0 <= cx < w and grid[cy][cx] != '.'

    for cy in range(h):
        for cx in range(w):
            if not solid(cx, cy):
                continue
            m = 0
            for b, (dx, dy) in ((UP, (0, -1)), (RIGHT, (1, 0)), (DOWN, (0, 1)), (LEFT, (-1, 0)),
                                (pixel.UL, (-1, -1)), (pixel.UR, (1, -1)), (pixel.DR, (1, 1)), (pixel.DL, (-1, 1))):
                if solid(cx + dx, cy + dy):
                    m |= b
            src = cracked if grid[cy][cx] == 'c' else ground
            im.alpha_composite(frame(src, m), (cx * S, cy * S))
    return im

if __name__ == '__main__':
    g1, c1 = make('')
    g2, c2 = make('look2')

    # 見た目１と見た目２の場面を縦に並べ、主人公も置いて情報量を見比べる
    a, b = scene(g1, c1), scene(g2, c2)
    both = Image.new('RGBA', (a.width, a.height * 2 + 8), pixel.BACKDROP)
    both.alpha_composite(a, (0, 0))
    both.alpha_composite(b, (0, a.height + 8))
    pixel.preview([both], 'preview_hidden_cracked.png', cols=1)
