# gen_tutorial.py — チュートリアルの看板（触れると「このボタンを押してみて」を出す）
#
#   py -3 tools/gen_tutorial.py
#
# 出力（assets/）：
#   tile_tutorial.png / tile_tutorial.json  看板 2 コマ（0：消えている、1：点いている）
#   tile_tutorial_icon.png                   エディタのパレット用（点いている 1 コマ）
#   ui_tutorial_panel_tl.png など 9 枚       触れたときに上に出す板を 9 つに切ったもの
#                                            （角 4 つ・辺 4 つ・真ん中。辺と真ん中を伸ばして好きな大きさにする）
#   ui_keycap_l / _m / _r.png                キーの形の左・真ん中・右（真ん中を伸ばして文字の幅に合わせる）
#   ui_mark_tap.png / ui_mark_hold.png       「押す」の点 /「押し続ける」の棒
#   preview_tutorial.png                     確認用（主人公と並べたもの。ゲームでは使わない）
#
# 見た目は、角の丸い青緑の板に、左上だけ橙のふち（光が当たっている側）。
# キーの形と、その右の点（押す）・棒（押し続ける）で操作を見せる。
# 板とキーは画面に出す UI なので、地形やオブジェクトと違って白いふちは付けない。
# 看板（ステージに置く物）にはほかのオブジェクトと同じ白いふちを付ける。
#
# 板とキーを切ってあるのは、書く文字（「S or ↓」「Shift」など）の長さで幅を変えるため。
# 1 枚の絵を横に伸ばすと、左右のふちまで太くなってしまう。

import json

from PIL import Image

import pixel
from pixel import S

# ------------------------------------------------------------ 色

PANEL      = (0x0e, 0x5a, 0x52)   # 板の中
PANEL_LIT  = (0x16, 0x76, 0x6a)   # 点いている看板の画面
EDGE       = (0x0a, 0x3a, 0x36)   # 板のふち（右下）
EDGE_LIGHT = (0xf2, 0xa6, 0x3c)   # 板のふち（左上。光が当たっている側）
INK        = pixel.BLACK          # キー・点・棒の線
CABLE      = (0x1e, 0x9a, 0x86)   # 看板から地面へ下りる線

def rounded(w, h, fill, edge, light, cut=2):
    """角を cut ドット落とした四角。ふちは 1 ドット。左上のふちだけ light で塗る"""
    im = Image.new('RGBA', (w, h), (0, 0, 0, 0))
    px = im.load()

    def inside(x, y):
        # 角を斜めに落とす
        for cx, cy in ((0, 0), (w - 1, 0), (0, h - 1), (w - 1, h - 1)):
            if abs(x - cx) + abs(y - cy) < cut:
                return False
        return True

    for y in range(h):
        for x in range(w):
            if not inside(x, y):
                continue
            on_edge = not (inside(x - 1, y) and inside(x + 1, y) and inside(x, y - 1) and inside(x, y + 1)) \
                or x in (0, w - 1) or y in (0, h - 1)
            if on_edge:
                # 上の辺と左の辺は光が当たって明るい
                px[x, y] = (light if (y <= 1 or x <= 1) and not (x >= w - 2 or y >= h - 2) else edge) + (255,)
            else:
                px[x, y] = fill + (255,)
    return im

# ------------------------------------------------------------ キー・点・棒

KEY_W, KEY_H = 24, 12

def keycap(w=KEY_W):
    """キーの形。中は空けておき、ゲーム側で文字（Z など）を書く"""
    im = Image.new('RGBA', (w, KEY_H), (0, 0, 0, 0))
    px = im.load()
    for y in range(KEY_H):
        for x in range(w):
            corner = (x in (0, w - 1)) and (y in (0, KEY_H - 1))
            if corner:
                continue
            if x in (0, w - 1) or y in (0, KEY_H - 1):
                px[x, y] = INK + (255,)
            elif y == KEY_H - 2:
                # 下に 1 行だけ影。押し込めるキーの厚みに見せる
                px[x, y] = EDGE + (255,)
            else:
                px[x, y] = PANEL_LIT + (255,)
    return im

def mark_tap():
    im = Image.new('RGBA', (4, 4), (0, 0, 0, 0))
    px = im.load()
    for y in range(4):
        for x in range(4):
            if (x, y) in ((0, 0), (3, 0), (0, 3), (3, 3)):
                continue
            px[x, y] = INK + (255,)
    return im

def mark_hold():
    im = Image.new('RGBA', (16, 4), (0, 0, 0, 0))
    px = im.load()
    for y in range(4):
        for x in range(16):
            if (x in (0, 15)) and (y in (0, 3)):
                continue
            px[x, y] = INK + (255,)
    return im

# ------------------------------------------------------------ 板（触れたときに出すもの）
#
# ゲームでは 9 枚に切った板を文字に合わせて伸ばす。ここの panel() は確認用の見本

PANEL_W = 112
ROW_H = 20
PAD_TOP = 8
PAD_BOTTOM = 4

def panel(rows):
    return rounded(PANEL_W, PAD_TOP + ROW_H * rows + PAD_BOTTOM, PANEL, EDGE, EDGE_LIGHT, cut=3)

# ------------------------------------------------------------ 看板（ステージに置く物）
#
# 小さな画面と、そこから地面へ下りる線。画面の中は、出す板を小さくしたもの（キーと点・キーと棒）

def sign(lit):
    im = pixel.new()
    screen = rounded(20, 16, PANEL_LIT if lit else PANEL, EDGE, EDGE_LIGHT if lit else EDGE, cut=2)
    im.paste(screen, (3, 3), screen)
    px = im.load()

    def put(x, y, c):
        px[x, y] = c + (255,)

    # 画面の中：上の行「キー・点」、下の行「キー・棒」
    for row, y in enumerate((7, 12)):
        for x in range(6, 12):
            put(x, y, INK)
            put(x, y + 2, INK)
        put(6, y + 1, INK)
        put(11, y + 1, INK)
        if row == 0:
            put(14, y + 1, INK)
        else:
            for x in range(14, 19):
                put(x, y + 1, INK)

    # 画面の右から線が出て、斜めに下り、点線で地面まで
    put(24, 10, CABLE)
    put(25, 10, CABLE)
    put(24, 11, CABLE)
    put(25, 11, CABLE)
    for i in range(3):
        put(26 + i, 12 + i, CABLE)
    for y in range(15, 31):
        if (y - 15) % 4 != 3:
            put(28, y, CABLE)

    return pixel.add_outline(im)

def write_json(name, count):
    """AnimatorComponent が読むコマの並び（gen_spring.py と同じ形）"""
    size = S * pixel.SCALE
    frames = {}
    for i in range(count):
        frames['f%02d' % i] = {
            "frame": {"x": i * size, "y": 0, "w": size, "h": size},
            "rotated": False, "trimmed": False,
            "spriteSourceSize": {"x": 0, "y": 0, "w": size, "h": size},
            "sourceSize": {"w": size, "h": size}}
    doc = {"frames": frames,
           "meta": {"app": "g", "version": "1.0", "image": name + ".png",
                    "format": "RGBA8888", "size": {"w": size * count, "h": size}, "scale": "1"}}
    with open(pixel.asset(name + '.json'), 'w', encoding='utf-8') as f:
        json.dump(doc, f, ensure_ascii=False, indent=1)

if __name__ == '__main__':
    frames = [sign(False), sign(True)]
    sheet = pixel.new(S * 2, S)
    for i, f in enumerate(frames):
        sheet.paste(f, (i * S, 0))
    pixel.save(sheet, 'tile_tutorial.png')
    write_json('tile_tutorial', 2)
    pixel.save(frames[1], 'tile_tutorial_icon.png')

    # 板：角を 3 ドット落とした 9 × 9 を作り、角 4 × 4・辺・真ん中 1 ドットに切る
    whole = rounded(9, 9, PANEL, EDGE, EDGE_LIGHT, cut=3)
    boxes = {
        'tl': (0, 0, 4, 4), 't': (4, 0, 5, 4), 'tr': (5, 0, 9, 4),
        'l':  (0, 4, 4, 5), 'c': (4, 4, 5, 5), 'r':  (5, 4, 9, 5),
        'bl': (0, 5, 4, 9), 'b': (4, 5, 5, 9), 'br': (5, 5, 9, 9),
    }
    for name, box in boxes.items():
        pixel.save(whole.crop(box), 'ui_tutorial_panel_%s.png' % name)

    # キー：幅 5 の形を作り、左 2・真ん中 1・右 2 に切る
    key = keycap(5)
    pixel.save(key.crop((0, 0, 2, KEY_H)), 'ui_keycap_l.png')
    pixel.save(key.crop((2, 0, 3, KEY_H)), 'ui_keycap_m.png')
    pixel.save(key.crop((3, 0, 5, KEY_H)), 'ui_keycap_r.png')

    pixel.save(mark_tap(), 'ui_mark_tap.png')
    pixel.save(mark_hold(), 'ui_mark_hold.png')

    # 確認用：2 行の板に、キーと点・棒を置いたもの
    demo = panel(2).copy()
    for row in range(2):
        y = PAD_TOP + ROW_H * row
        k = keycap()
        demo.paste(k, (8, y), k)
        m = mark_tap() if row == 0 else mark_hold()
        demo.paste(m, (36, y + 4), m)
    pixel.preview(frames + [demo], 'preview_tutorial.png')
