"""追いかけっこのステージ（enemy_ai_test_chase）で使うテクスチャーと音を作る。

外の素材は使わず、すべて計算で作る（乱数の種は固定なので、何度作っても同じになる）。

使い方 : python tools/chase_assets/make_chase_assets.py（--sound を付けると音だけ）
要る物 : numpy・Pillow・ffmpeg（libvorbis。PATH に無ければ環境変数 FFMPEG で場所を渡す）
出力   : source/media/texture/chase/*.jpg・smoke.png ・ source/media/model/chase-*.obj ・ source/media/sound/chase-*.ogg ・ source/media/music/chase-wind.ogg
ロボットの声の言葉と話し方は robot_voice.py の LINES で決める
"""
import os
import subprocess
import sys
import tempfile
import wave
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

import robot_voice

ROOT = Path(__file__).resolve().parents[2] / "source" / "media"
TEXTURE = ROOT / "texture" / "chase"
SOUND = ROOT / "sound"
MUSIC = ROOT / "music"
MODEL = ROOT / "model"
N = 1024


# ---------------------------------------------------------------- 画像の部品

def noise(seed, power, w=N, h=N):
    """継ぎ目なく並べられる雲のような模様 (0..1)。power が大きいほど、なだらか"""
    spectrum = np.fft.fft2(np.random.default_rng(seed).standard_normal((h, w)))
    fy, fx = np.meshgrid(np.fft.fftfreq(h) * h, np.fft.fftfreq(w) * w, indexing="ij")
    f = np.hypot(fx, fy)
    f[0, 0] = 1.0
    a = np.real(np.fft.ifft2(spectrum / f ** power))
    a = (a - a.mean()) / a.std()
    return np.clip(a * 0.2 + 0.5, 0, 1)


def step(a, low, high):
    t = np.clip((a - low) / (high - low), 0, 1)
    return t * t * (3 - 2 * t)


def flat(color, w=N, h=N):
    return np.ones((h, w, 3)) * np.array(color)


def mix(image, color, amount):
    return image * (1 - amount[..., None]) + np.array(color) * amount[..., None]


def shade(image, amount):
    return image * np.asarray(amount)[..., None]


def drawn(painter, w=N, h=N, blur=0.0):
    """Pillow で描いた白黒の形を 0..1 の配列にする"""
    image = Image.new("L", (w * 2, h * 2), 0)
    painter(ImageDraw.Draw(image))
    image = image.resize((w, h), Image.LANCZOS)
    if blur:
        image = image.filter(ImageFilter.GaussianBlur(blur))
    return np.asarray(image) / 255.0


def relief(height, strength):
    """高さから、左上の光が当たった凹凸の明暗を作る"""
    dx = np.roll(height, -1, 1) - np.roll(height, 1, 1)
    dy = np.roll(height, -1, 0) - np.roll(height, 1, 0)
    return np.clip(1 + (dx + dy) * strength, 0.45, 1.5)


def streaks(seed, w=N, h=N, stretch=24):
    """上から垂れた汚れ"""
    a = noise(seed, 0.9, w, h)
    k = np.fft.fft(np.exp(-np.arange(h) / (h / stretch)))
    a = np.real(np.fft.ifft(np.fft.fft(a, axis=0) * k[:, None], axis=0))
    a = (a - a.mean()) / a.std()
    return np.clip(a * 0.2 + 0.5, 0, 1)


def cracks(seed, width=0.006):
    a = noise(seed, 1.7)
    return (1 - step(np.abs(a - 0.5), 0, width)) * step(noise(seed + 1, 1.8), 0.55, 0.7)


def save(name, image):
    Image.fromarray((np.clip(image, 0, 1) * 255).astype(np.uint8)).save(TEXTURE / f"{name}.jpg", quality=90, subsampling=0)
    print(f"画像を書いた : {name}.jpg")


# ---------------------------------------------------------------- 建物と地面

def bricks(rows, columns, gap, seed):
    """れんが積みの高さ (目地 0・面 1) と、1 個ごとの明るさ"""
    y, x = np.mgrid[0:N, 0:N]
    x = x + (noise(seed + 9, 1.4) - 0.5) * 8
    y = y + (noise(seed + 8, 1.4) - 0.5) * 8
    h, w = N / rows, N / columns
    row = np.floor(y / h).astype(int) % rows
    sx = x + (row % 2) * w / 2
    column = np.floor(sx / w).astype(int) % columns
    dx, dy = sx % w, y % h
    edge = np.minimum(np.minimum(dx, w - dx), np.minimum(dy, h - dy))
    tone = np.random.default_rng(seed).random((rows, columns))[row, column]
    return step(edge, gap * 0.4, gap * 1.6), tone


def make_ground():
    face, tone = bricks(8, 5, 6, 10)
    image = shade(flat((0.60, 0.57, 0.53)), 0.78 + tone * 0.3)
    image = shade(image, 0.82 + noise(11, 0.5) * 0.36)
    image = mix(image, (0.30, 0.28, 0.25), 1 - face)
    image = mix(image, (0.36, 0.42, 0.24), (1 - face) * step(noise(12, 1.6), 0.5, 0.65) * 0.8)    # 目地の草
    image = mix(image, (0.33, 0.31, 0.30), step(noise(13, 1.9), 0.55, 0.8) * 0.45)                 # 油じみ
    image = mix(image, (0.2, 0.19, 0.18), cracks(14) * 0.8)
    save("ground", shade(image, relief(face + noise(15, 0.8) * 0.4, 0.7)))


def plaster(seed):
    image = shade(flat((0.92, 0.90, 0.85)), 0.86 + noise(seed, 1.2) * 0.24)
    image = shade(image, 0.94 + noise(seed + 1, 0.2) * 0.12)
    return mix(image, (0.55, 0.50, 0.42), step(streaks(seed + 2), 0.55, 0.95) * 0.5)


def make_plaster():
    face, tone = bricks(40, 14, 3.5, 20)    # 1 枚を 3m に貼るので、1 個は約 7.5 × 21cm
    under = mix(shade(flat((0.74, 0.50, 0.40)), 0.75 + tone * 0.4), (0.70, 0.66, 0.60), 1 - face)
    hole = step(noise(21, 1.7), 0.72, 0.735)                                                        # 漆喰がはがれた所
    edge = step(noise(21, 1.7), 0.70, 0.72) - hole
    image = plaster(22) * (1 - hole[..., None]) + under * hole[..., None]
    image = shade(image, 1 - np.clip(edge, 0, 1) * 0.35)
    save("plaster", mix(image, (0.35, 0.32, 0.28), cracks(25) * 0.7))


def make_brick():
    face, tone = bricks(20, 7, 6, 30)
    image = shade(flat((0.90, 0.86, 0.80)), 0.66 + tone * 0.38)
    image = shade(image, 0.85 + noise(31, 0.5) * 0.3)
    image = mix(image, (0.60, 0.57, 0.52), 1 - face)
    image = mix(image, (0.42, 0.39, 0.34), step(streaks(32), 0.5, 0.95) * 0.5)
    save("brick", shade(image, relief(face, 0.9)))


def make_facade():
    """1 枚に窓が 1 つ。箱の面に、ちょうど割り切れる数だけ並べる"""
    image = plaster(40)
    s = N * 2
    box = lambda a, b, c, d: [a * s, b * s, c * s, d * s]
    image = shade(image, 1 - drawn(lambda d: d.rectangle(box(0.28, 0.24, 0.76, 0.80), fill=255), blur=14) * 0.35)
    image = mix(image, (0.80, 0.77, 0.70), drawn(lambda d: d.rectangle(box(0.27, 0.20, 0.73, 0.76), fill=255)))
    glass = drawn(lambda d: d.rectangle(box(0.31, 0.24, 0.69, 0.74), fill=255))
    y, x = np.mgrid[0:N, 0:N] / N
    image = mix(image, (0.13, 0.19, 0.26), glass)
    image = mix(image, (0.62, 0.78, 0.92), glass * step(np.sin((x * 1.1 + y) * 9), 0.7, 0.9) * 0.35)  # 空の映り込み
    # 左右のよろい戸（左は閉じ、右は半分開いて少し暗い）
    slat = 0.72 + 0.28 * ((y * 34) % 1)
    for a, b, bright in ((0.31, 0.485, 1.0), (0.60, 0.69, 0.8)):
        shutter = drawn(lambda d: d.rectangle(box(a, 0.24, b, 0.74), fill=255))
        image = image * (1 - shutter[..., None]) + shade(flat((0.62, 0.66, 0.62)), slat * bright * (0.8 + noise(43, 0.8) * 0.35)) * shutter[..., None]
    lines = lambda d: [d.rectangle(box(*r), fill=255) for r in ((0.485, 0.24, 0.50, 0.74), (0.50, 0.48, 0.60, 0.495), (0.30, 0.235, 0.70, 0.245))]
    image = mix(image, (0.30, 0.30, 0.29), drawn(lines))
    sill = drawn(lambda d: d.rectangle(box(0.24, 0.75, 0.76, 0.79), fill=255))
    image = mix(image, (0.86, 0.83, 0.76), sill)
    image = shade(image, 1 - drawn(lambda d: d.rectangle(box(0.25, 0.79, 0.77, 0.83), fill=255), blur=8) * 0.45)
    # 階の境の帯
    image = shade(image, 1 - drawn(lambda d: d.rectangle(box(0, 0.955, 1, 0.965), fill=255)) * 0.45)
    save("facade", image)


def make_concrete():
    y, x = np.mgrid[0:N, 0:N] / N
    seam = np.minimum(np.minimum(x % 0.5, 0.5 - x % 0.5), np.minimum(y, 1 - y))
    image = shade(flat((0.84, 0.85, 0.86)), 0.80 + noise(50, 1.1) * 0.32)
    image = shade(image, 0.92 + noise(51, 0.1) * 0.16)
    image = mix(image, (0.38, 0.37, 0.35), step(streaks(52, stretch=10), 0.5, 0.95) * 0.6)
    image = mix(image, (0.32, 0.32, 0.33), 1 - step(seam, 0.002, 0.006))
    dots = lambda d: [d.ellipse([(cx - 0.012) * N * 2, (cy - 0.012) * N * 2, (cx + 0.012) * N * 2, (cy + 0.012) * N * 2], fill=255) for cx in (0.1, 0.4, 0.6, 0.9) for cy in (0.2, 0.8)]
    save("concrete", mix(image, (0.35, 0.35, 0.36), drawn(dots) * 0.8))


def make_roof():
    y, x = np.mgrid[0:N, 0:N] / N
    image = shade(flat((0.60, 0.60, 0.60)), 0.7 + noise(60, 0.15) * 0.6)
    image = shade(image, 0.85 + noise(61, 1.7) * 0.3)
    lap = (x * 4 + (noise(62, 1.8) - 0.5) * 0.04) % 1
    image = shade(image, 1 - (1 - step(np.minimum(lap, 1 - lap), 0.005, 0.03)) * 0.45)
    save("roof", image)


def make_tile():
    y, x = np.mgrid[0:N, 0:N] / N * 6
    edge = np.minimum(np.minimum(x % 1, 1 - x % 1), np.minimum(y % 1, 1 - y % 1))
    tone = np.random.default_rng(70).random((6, 6))[np.floor(y).astype(int) % 6, np.floor(x).astype(int) % 6]
    face = step(edge, 0.02, 0.05)
    image = shade(flat((0.86, 0.86, 0.82)), 0.75 + tone * 0.3)
    image = mix(image, (0.45, 0.43, 0.38), step(noise(71, 1.5), 0.5, 0.85) * 0.5)
    save("tile", shade(mix(image, (0.36, 0.35, 0.32), 1 - face), relief(face, 0.7)))


# ---------------------------------------------------------------- 置いてある物

def rust(image, seed, w=N, h=N, bottom=0.5):
    """下の縁ほど多いさび"""
    y = np.mgrid[0:h, 0:w][0] / h
    a = noise(seed, 1.4, w, h) + step(y, 0.7, 1.0) * bottom * 0.35
    image = mix(image, (0.45, 0.24, 0.12), step(a, 0.70, 0.76) * 0.9)
    return mix(image, (0.62, 0.38, 0.22), step(noise(seed + 1, 0.9, w, h) * step(a, 0.66, 0.72), 0.5, 0.7) * 0.7)


def make_shutter():
    y, x = np.mgrid[0:N, 0:N] / N
    p = (y * 12) % 1
    image = shade(flat((0.86, 0.86, 0.88)), (0.62 + 0.45 * np.sin(p * np.pi)) * (0.85 + noise(80, 1.0) * 0.3))
    save("shutter", rust(image, 81, bottom=0))


def make_unit():
    """エアコンの室外機。左 2/3 が正面（ファンの格子・運転の銘板）、右 1/3 が側面（吸い込み口の細い溝・配管のふた）"""
    w, h = 768, 512
    y, x = np.mgrid[0:h, 0:w].astype(float)
    metres_x, metres_y = 0.8 / 512, 0.55 / h    # 正面は 0.8 × 0.55m に貼る

    # 塗装した鉄板。古びて黄ばんでいる
    image = shade(flat((0.86, 0.85, 0.79), w, h), 0.86 + noise(1300, 1.2, w, h) * 0.22)
    image = mix(image, (0.55, 0.50, 0.40), step(streaks(1301, w, h, 14), 0.56, 0.82) * 0.45)

    # 正面 : 丸い開口の奥に、暗い羽根。手前に輪と放射の格子
    dx, dy = (x - 200) * metres_x, (y - 256) * metres_y
    r, angle = np.hypot(dx, dy), np.arctan2(dy, dx)
    is_front = x < 512
    hole = (1 - step(r, 0.216, 0.222)) * is_front
    blade = step(np.cos((angle + r * 5.0) * 3), 0.05, 0.35)
    fan = shade(flat((0.20, 0.22, 0.25), w, h), 0.40 + 0.75 * blade * (0.7 + 0.5 * step(r, 0.05, 0.2)))
    fan = mix(fan, (0.34, 0.36, 0.38), 1 - step(r, 0.050, 0.055))
    image = image * (1 - hole[..., None]) + fan * hole[..., None]
    rings = 1 - step(np.abs((r / 0.0215) % 1.0 - 0.5) * 0.0215, 0.0022, 0.0040)
    spokes = 1 - step(np.abs(np.sin(angle * 8)) * r / 8, 0.0022, 0.0042)
    wire = np.maximum(rings, spokes) * (1 - step(r, 0.219, 0.224)) * is_front
    image = mix(image, (0.80, 0.80, 0.76), wire * 0.92)
    rim = (1 - step(np.abs(r - 0.228), 0.004, 0.008)) * is_front
    image = shade(image, 1 - 0.42 * rim)
    image = mix(image, (0.97, 0.96, 0.91), (1 - step(np.abs(r - 0.240), 0.003, 0.007)) * is_front * 0.8)

    def box(x0, y0, x1, y1, soft=1.5):
        return step(x, x0 - soft, x0 + soft) * (1 - step(x, x1 - soft, x1 + soft)) * step(y, y0 - soft, y0 + soft) * (1 - step(y, y1 - soft, y1 + soft))

    # 右の点検ふた : 継ぎ目・銘板・ねじ
    image = shade(image, 1 - 0.50 * box(377, 14, 381, 498))
    image = mix(image, (0.22, 0.34, 0.52), box(404, 60, 486, 84) * 0.9)
    image = mix(image, (0.92, 0.92, 0.88), box(410, 118, 480, 176) * 0.95)
    for row in range(4):
        image = shade(image, 1 - 0.55 * box(417, 126 + row * 12, 473 - row * 9, 130 + row * 12))
    for row in range(7):
        image = shade(image, 1 - 0.62 * box(404, 330 + row * 18, 488, 337 + row * 18))

    # 側面 : 縦に細い吸い込み口。下に、配管の出るふた
    for column in range(16):
        x0 = 536 + column * 11.5
        image = shade(image, 1 - 0.66 * box(x0, 50, x0 + 5, 330))
    image = shade(image, 1 - 0.45 * box(560, 368, 704, 372))
    image = mix(image, (0.70, 0.69, 0.64), box(560, 374, 704, 462) * 0.8)
    for x0 in (596, 648):
        d = np.hypot(x - x0, y - 420)
        image = mix(image, (0.10, 0.10, 0.10), (1 - step(d, 17, 20)) * 0.95)
        image = mix(image, (0.66, 0.42, 0.22), 1 - step(d, 9, 12))

    # 縁の折り返しと、下の脚の影、さび
    for x0, x1 in ((0, 512), (512, 768)):
        inside = box(x0 + 9, 11, x1 - 9, h - 26)
        region = (x >= x0) & (x < x1)
        image = np.where((region & (inside < 0.5))[..., None], shade(image, 0.80 + 0.22 * (y < 11)), image)
    ground = noise(1303, 1.3, w, h) + step(y / h, 0.62, 1.0) * 0.22
    image = mix(image, (0.47, 0.26, 0.13), step(ground, 0.76, 0.86) * 0.85 * (1 - hole * 0.7))
    save("unit", shade(image, 1 - 0.30 * step(y / h, 0.955, 0.965)))


def make_cloth():
    """布（白。色は使う側で掛ける）: 縦のひだ・織り目・縁の縫い目"""
    w, h = 512, 512
    y, x = np.mgrid[0:h, 0:w].astype(float)
    bend = (noise(1400, 2.4, w, h) - 0.5) * 60    # ひだの、ゆるい曲がり
    fold = 0.5 + 0.5 * np.sin((x + bend) * 2 * np.pi * 6 / w)
    crease = 0.5 + 0.5 * np.sin((x + bend * 1.7) * 2 * np.pi * 15 / w + 1.3)
    weave = 0.5 + 0.25 * np.sin(x * np.pi / 2) + 0.25 * np.sin(y * np.pi / 2)
    image = shade(flat((0.95, 0.94, 0.90), w, h), 0.66 + 0.28 * fold + 0.08 * crease)
    image = shade(image, 0.93 + 0.10 * weave)
    image = mix(image, (0.72, 0.68, 0.58), step(noise(1401, 1.8, w, h), 0.62, 0.85) * 0.25)
    for d in (x, w - 1 - x):    # 両脇の縁を折り返して縫う
        image = shade(image, 1 - 0.22 * (1 - step(np.abs(d - 22), 1.5, 3.5)))
        image = mix(image, (0.35, 0.33, 0.30), (1 - step(np.abs(d - 14), 1, 2.2)) * (np.sin(y * np.pi / 8) > 0) * 0.5)
    save("cloth", image)


def make_replay_sounds():
    """巻き戻し : 音が逆さに吸い込まれて、止まる"""
    t = t_(1.15)
    x = t / 1.15
    warble = np.sin(2 * np.pi * np.cumsum(420 + 900 * np.sin(np.pi * x) ** 2 + 140 * np.sin(2 * np.pi * 19 * t)) / RATE)
    out = hiss(1.15, 1410, 700, 6000) * (0.25 + 0.55 * (0.5 + 0.5 * np.sin(2 * np.pi * 23 * t))) * np.sin(np.pi * np.minimum(1, x * 1.05)) + warble * 0.28 * np.sin(np.pi * np.minimum(1, x * 1.05))
    end = int(RATE * 1.02)
    put(out, 1.02, thud(0.12, 150, 60, 30, 30) * 0.9)
    write_sound("chase-rewind", out, 0.6)


def make_cloth_sounds():
    """布が体に触れて、はためく"""
    out = np.zeros(int(RATE * 0.75))
    for i, (at, power) in enumerate(((0.0, 1.0), (0.16, 0.6), (0.34, 0.35), (0.52, 0.18))):
        put(out, at, rustle(0.22, 1420 + i, 350, 3600, 120) * power + hiss(0.22, 1430 + i, 250, 1800) * np.sin(np.pi * t_(0.22) / 0.22) ** 2 * power * 0.6)
    write_sound("chase-cloth", out, 0.45)


def make_steel():
    """縞鋼板 : 向きが交互に変わる、細長い滑り止めの盛り上がり。踏まれて光った所と、すき間のさび"""
    y, x = np.mgrid[0:N, 0:N] / N * 8
    cx, cy = np.floor(x), np.floor(y)
    u, v = x - cx - 0.5, y - cy - 0.5
    turn = np.where((cx + cy) % 2 == 0, 1.0, -1.0)
    along, across = (u + v * turn) / np.sqrt(2), (u - v * turn) / np.sqrt(2)
    bump = 1 - step((along / 0.42) ** 2 + (across / 0.11) ** 2, 0.55, 1.0)
    image = shade(flat((0.50, 0.52, 0.54)), (0.80 + noise(150, 1.0) * 0.35) * (0.82 + bump * 0.42))
    image = mix(image, (0.46, 0.25, 0.13), step(noise(151, 1.5), 0.50, 0.75) * (1 - bump * 0.75) * 0.75)
    save("steel", shade(image, relief(bump, 1.6)))


def make_iron():
    """塗装した鉄骨 : 塗りのむら・はがれ・垂れたさび"""
    image = shade(flat((0.36, 0.44, 0.45)), 0.82 + noise(160, 1.1) * 0.32)
    chip = step(noise(161, 1.3), 0.66, 0.70)
    image = mix(image, (0.45, 0.24, 0.12), np.clip(chip + step(streaks(162), 0.6, 0.95) * 0.5, 0, 1) * 0.9)
    save("iron", shade(image, relief(1 - chip, 0.8)))


def make_crate():
    y, x = np.mgrid[0:N, 0:N] / N
    grain = lambda along, across, seed: 0.75 + 0.25 * np.sin((across * 60 + noise(seed, 1.8) * 9) * 2) * 0.35 + noise(seed + 1, 0.7) * 0.25
    wood = (0.80, 0.62, 0.40)
    p = y * 5
    image = shade(flat(wood), grain(x, y, 90) * (0.72 + 0.2 * np.random.default_rng(92).random(5)[np.minimum(p.astype(int), 4)]))
    image = shade(image, step(np.minimum(p % 1, 1 - p % 1), 0.01, 0.05) * 0.65 + 0.35)
    s, t = N * 2, 0.11
    brace = drawn(lambda d: d.polygon([(0, (1 - t) * s), ((1 - t) * s, 0), (s, 0), (s, t * s), (t * s, s), (0, s)], fill=255))
    frame = 1 - step(np.minimum(np.minimum(x, 1 - x), np.minimum(y, 1 - y)), t - 0.004, t + 0.004)
    for part, seed in ((brace, 93), (frame, 95)):
        shadow = np.asarray(Image.fromarray((part * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(9))) / 255.0
        image = shade(image, 1 - shadow * 0.45)
        image = image * (1 - part[..., None]) + shade(flat(wood), grain(y, x, seed) * 0.98) * part[..., None]
    nails = lambda d: [d.ellipse([(a - 0.009) * s, (b - 0.009) * s, (a + 0.009) * s, (b + 0.009) * s], fill=255) for a in (0.04, 0.08, 0.92, 0.96) for b in (0.05, 0.95)]
    save("crate", mix(image, (0.2, 0.17, 0.15), drawn(nails)))


def make_cardboard():
    y, x = np.mgrid[0:N, 0:N] / N
    image = shade(flat((0.79, 0.61, 0.41)), 0.88 + noise(100, 1.2) * 0.2 + np.sin(x * 2 * np.pi * 128) * 0.012)
    image = mix(image, (0.55, 0.40, 0.25), step(noise(101, 1.8), 0.62, 0.85) * 0.35)
    edge = np.minimum(np.minimum(x, 1 - x), np.minimum(y, 1 - y))
    image = shade(image, 0.70 + 0.30 * step(edge, 0.0, 0.035))                       # 折り目の暗がり
    image = mix(image, (0.90, 0.75, 0.56), (1 - step(edge, 0.002, 0.007)) * 0.7)     # すれた角
    # 青い梱包テープ（隠れ場所の目印の色）
    tape = step(0.075 - np.abs(x - 0.5) + (noise(102, 0.8) - 0.5) * 0.006, 0, 0.003)
    image = image * (1 - tape[..., None]) + shade(flat((0.10, 0.28, 0.80)), 0.8 + noise(103, 1.0) * 0.4 + step(np.abs(noise(104, 1.6) - 0.5), 0.02, 0) * 0.2) * tape[..., None]
    s = N * 2

    def marks(d):
        for cx in (0.72, 0.86):                                                      # 天地の矢印
            d.polygon([(cx * s, 0.60 * s), ((cx + 0.05) * s, 0.68 * s), ((cx - 0.05) * s, 0.68 * s)], fill=255)
            d.rectangle([(cx - 0.018) * s, 0.67 * s, (cx + 0.018) * s, 0.80 * s], fill=255)
        d.rectangle([0.66 * s, 0.83 * s, 0.92 * s, 0.845 * s], fill=255)
        d.rectangle([0.09 * s, 0.14 * s, 0.33 * s, 0.30 * s], outline=255, width=10)
        for i, w in enumerate((1, 2, 1, 3, 1, 1, 2, 3, 1, 2, 1, 1)):                 # 荷札の線
            d.rectangle([(0.11 + i * 0.017) * s, 0.17 * s, (0.11 + i * 0.017 + w * 0.0035) * s, 0.27 * s], fill=255)
    image = mix(image, (0.22, 0.15, 0.12), drawn(marks) * (0.6 + noise(105, 0.6) * 0.4) * 0.85)
    save("cardboard", image)


def make_bin():
    """青く塗った鉄のゴミ箱の胴。縦の畝・上下の帯・取っ手"""
    y, x = np.mgrid[0:N, 0:N] / N
    rib = np.abs(np.sin(x * np.pi * 9)) ** 0.6
    band = np.maximum(step(0.045 - np.abs(y - 0.07), 0, 0.006), step(0.045 - np.abs(y - 0.93), 0, 0.006))
    image = shade(flat((0.16, 0.36, 0.86)), (0.55 + 0.45 * rib) * (1 - band) + 0.95 * band)
    image = shade(image, 0.82 + noise(110, 1.3) * 0.3)
    s = N * 2
    ring = drawn(lambda d: d.rounded_rectangle([0.36 * s, 0.24 * s, 0.64 * s, 0.35 * s], radius=80, outline=255, width=52))
    image = shade(image, 1 - np.roll(np.roll(ring, 14, 0), 10, 1) * 0.5)
    image = mix(image, (0.72, 0.75, 0.80), ring)
    scratch = step(np.abs(noise(112, 1.5) - 0.5), 0.004, 0) * step(noise(113, 1.8), 0.5, 0.6)
    save("bin", rust(mix(image, (0.75, 0.78, 0.82), scratch * 0.6), 114))


def make_tin():
    y, x = np.mgrid[0:N, 0:N] / N
    wave_ = 0.5 + 0.5 * np.sin(x * 2 * np.pi * 9)
    image = shade(flat((0.20, 0.42, 0.88)), (0.45 + 0.65 * wave_) * (0.82 + noise(120, 1.2) * 0.32))
    image = mix(image, (0.62, 0.63, 0.64), step(noise(121, 1.6), 0.62, 0.66) * 0.8 * (0.5 + wave_ * 0.5))    # 塗りのはげ
    save("tin", rust(image, 122, bottom=0.9))


def make_car():
    """壊れた車の胴の横。扉の線・取っ手・前後の車輪の弧・さび"""
    w, h = N * 2, N // 2
    y, x = np.mgrid[0:h, 0:w]
    image = shade(flat((0.14, 0.33, 0.80), w, h), 1.12 - 0.42 * y / h)
    image = shade(image, 0.85 + noise(130, 1.4, w, h) * 0.28)
    sw, sh = w * 2, h * 2

    def lines(d):
        for a in (0.30, 0.50, 0.70):
            d.line([(a * sw, 0), (a * sw, 0.86 * sh)], fill=255, width=12)
        d.line([(0.30 * sw, 0.86 * sh), (0.70 * sw, 0.86 * sh)], fill=255, width=12)
        d.line([(0, 0.30 * sh), (sw, 0.30 * sh)], fill=130, width=8)
    image = mix(image, (0.03, 0.05, 0.12), drawn(lines, w, h) * 0.85)
    handles = lambda d: [d.rounded_rectangle([(a - 0.022) * sw, 0.17 * sh, (a + 0.022) * sw, 0.23 * sh], radius=14, fill=255) for a in (0.465, 0.665)]
    image = mix(image, (0.78, 0.80, 0.82), drawn(handles, w, h))
    dent = drawn(lambda d: d.ellipse([0.33 * sw, 0.42 * sh, 0.46 * sw, 0.82 * sh], fill=255), w, h, 18)
    image = shade(image, relief(dent, 9.0))
    image = rust(image, 132, w, h)
    arches = lambda d: [d.ellipse([a * sw - 0.60 * sh, 0.42 * sh, a * sw + 0.60 * sh, 1.62 * sh], fill=255) for a in (0.15, 0.85)]
    save("car", mix(image, (0.03, 0.03, 0.04), drawn(arches, w, h)))


def make_glass():
    y, x = np.mgrid[0:N, 0:N] / N
    image = mix(flat((0.10, 0.13, 0.17)), (0.45, 0.58, 0.68), step(np.sin((x + y * 0.8) * 8), 0.6, 0.95) * 0.35)
    rng = np.random.default_rng(140)
    s = N * 2

    def web(d):
        c = np.array((0.30, 0.55)) * s
        for a in np.sort(rng.random(13)) * 2 * np.pi:
            p, r = c, 0
            while r < 0.55 * s:
                r += 0.07 * s
                q = c + np.array((np.cos(a), np.sin(a))) * r + rng.normal(0, 0.008 * s, 2)
                d.line([tuple(p), tuple(q)], fill=255, width=5)
                p = q
    image = mix(image, (0.80, 0.86, 0.90), drawn(web) * 0.7)
    edge = np.minimum(np.minimum(x, 1 - x), np.minimum(y, 1 - y))
    pillar = np.maximum(1 - step(edge, 0.05, 0.06), step(0.025 - np.abs(x - 0.52), 0, 0.005))
    save("glass", image * (1 - pillar[..., None]) + shade(flat((0.13, 0.31, 0.76)), 0.85 + noise(141, 1.2) * 0.25) * pillar[..., None])


def make_smoke():
    """煙玉の煙のかたまり 4 種類（2 x 2 に並べる）。立体の濃さを作り、中を光が通る様子を計算して焼き込む

    赤・緑・青 : 右・上・左から光を当てたときの明るさ（向きが変わっても、シェーダーで混ぜて使える）　不透明度 : 濃さ
    """
    size, tile = 256, 512
    z, y, x = np.meshgrid(*[np.linspace(-1, 1, size, dtype=np.float32)] * 3, indexing="ij")
    fz, fy, fx = np.meshgrid(np.fft.fftfreq(size) * size, np.fft.fftfreq(size) * size, np.fft.rfftfreq(size) * size, indexing="ij")
    f = np.sqrt(fx * fx + fy * fy + fz * fz).astype(np.float32)
    f[0, 0, 0] = 1

    def cloud(seed, power, low):
        """立体の雲の模様 (平均 0・ばらつき 1)"""
        a = np.fft.rfftn(np.random.default_rng(seed).standard_normal((size, size, size)).astype(np.float32))
        a = np.fft.irfftn(a * (f > low) / f ** power, s=(size, size, size)).astype(np.float32)
        return (a - a.mean()) / a.std()

    sheet = np.zeros((tile * 2, tile * 2, 4))
    for i in range(4):
        rng = np.random.default_rng(900 + i)
        # 大小の玉を寄せ集めて、もこもこした輪郭にする
        field = np.full((size, size, size), -1.0, np.float32)
        for k in range(26):
            direction = rng.normal(size=3)
            direction /= np.linalg.norm(direction)
            p = direction * (0.0 if k == 0 else rng.uniform(0.15, 0.46))
            r = 0.44 if k == 0 else rng.uniform(0.17, 0.34)
            field = np.maximum(field, 1 - np.sqrt((x - p[0]) ** 2 + (y - p[1]) ** 2 + (z - p[2]) ** 2) / r)
        billow = 0.9 - np.abs(cloud(910 + i, 2.1, 2.5))    # 折り返した模様は、ふくらんだ煙の筋に見える
        field = field + billow * 0.20 + cloud(920 + i, 1.7, 7) * 0.09
        edge = step(0.97 - np.sqrt(x * x + y * y + z * z), 0.0, 0.25)
        density = (step(field, 0.02, 0.55) * edge).astype(np.float32)

        # 光の来る側から、通り抜けてきた濃さを足していく。奥ほど暗い
        thick = 9.0 / size
        def lit(axis, flips):
            d = np.flip(density, axis) if flips else density
            depth = np.cumsum(d, axis=axis) - d
            depth = np.flip(depth, axis) if flips else depth
            return 0.72 * np.exp(-depth * thick * 1.1) + 0.28 * np.exp(-depth * thick * 0.25)    # 後の項は、中で散った光

        opacity = 1 - np.exp(-density * thick * 1.7)
        passed = np.exp(-(np.cumsum(density, axis=0) - density) * thick * 1.7)    # 手前（z の小さい方）から見る
        weight = passed * opacity
        alpha = weight.sum(axis=0)
        light = np.stack([(weight * lit(*a)).sum(axis=0) / np.maximum(alpha, 1e-3) for a in ((2, True), (1, False), (2, False))], axis=-1)
        light = light * step(alpha, 0, 0.05)[..., None] + 0.5 * (1 - step(alpha, 0, 0.05)[..., None])

        def enlarge(a):
            return np.asarray(Image.fromarray(a.astype(np.float32), "F").resize((tile, tile), Image.BICUBIC))
        part = np.stack([enlarge(light[..., 0]), enlarge(light[..., 1]), enlarge(light[..., 2]), enlarge(alpha)], axis=-1)
        sheet[(i // 2) * tile:(i // 2 + 1) * tile, (i % 2) * tile:(i % 2 + 1) * tile] = part
    Image.fromarray((np.clip(sheet, 0, 1) * 255 + 0.5).astype(np.uint8), "RGBA").save(TEXTURE / "smoke.png", optimize=True)
    print("画像を書いた : smoke.png")


# ---------------------------------------------------------------- 音

RATE = 44100


def t_(seconds):
    return np.arange(int(RATE * seconds)) / RATE


def band(a, low, high):
    f = np.fft.rfftfreq(len(a), 1 / RATE)
    gain = step(f, low * 0.7, low) * (1 - step(f, high, high * 1.4))
    return np.fft.irfft(np.fft.rfft(a) * gain, len(a))


def hiss(seconds, seed, low, high):
    a = band(np.random.default_rng(seed).standard_normal(int(RATE * seconds)), low, high)
    return a / np.abs(a).max()


def sweep(frequency):
    return np.sin(2 * np.pi * np.cumsum(frequency) / RATE)


def put(out, at, a):
    i = int(at * RATE)
    n = min(len(a), len(out) - i)
    a = a[:n].copy()
    k = min(n, int(RATE * 0.02))
    a[n - k:] *= np.linspace(1, 0, k)    # 終わりを急に切ると「プツッ」と鳴る
    out[i:i + n] += a


def click(seed, pitch, length=0.05):
    """金具が当たる短い音"""
    t = t_(length)
    ring = sum(np.sin(2 * np.pi * pitch * r * t) * g for r, g in ((1, 0.6), (1.51, 0.4), (2.76, 0.3)))
    return (ring + hiss(length, seed, 1500, 9000) * 0.9) * np.exp(-t * 90)


def write_sound(name, a, peak, loops=False, folder=None):
    a = a / np.abs(a).max() * peak
    n = int(RATE * 0.01)
    if not loops:
        a[-n:] *= np.linspace(1, 0, n)
    with tempfile.TemporaryDirectory() as d:
        path = os.path.join(d, "a.wav")
        with wave.open(path, "wb") as f:
            f.setnchannels(1)
            f.setsampwidth(2)
            f.setframerate(RATE)
            f.writeframes((a * 32767).astype("<i2").tobytes())
        subprocess.run([os.environ.get("FFMPEG", "ffmpeg"), "-loglevel", "error", "-y", "-i", path, "-c:a", "libvorbis", "-q:a", "5", "-map_metadata", "-1", str((folder or SOUND) / f"{name}.ogg")], check=True)
    print(f"音を書いた : {name}.ogg（{len(a) / RATE:.2f} 秒）")


def make_aim():
    """構える : 銃を抜く擦れ → 腕が上がるにつれて高くなるうなり → 狙いが定まった「カチッ」。長さは敵の動き（chase_arm_time・aim_time）に合わせる"""
    raise_time, aim_time = 1.30, 1.8
    out = np.zeros(int(RATE * aim_time))
    put(out, 0.00, hiss(0.16, 200, 900, 6000) * np.hanning(int(RATE * 0.16)) * 0.5)
    put(out, 0.10, click(201, 1300) * 0.7)
    t = t_(raise_time)
    rise = 150 + 330 * (t / raise_time) ** 1.6
    motor = sweep(rise) * 0.5 + sweep(rise * 2.01) * 0.25 + sweep(rise * 3.02) * 0.12
    put(out, 0.0, motor * step(t, 0.05, 0.4) * (1 - step(t, raise_time - 0.04, raise_time)) * (0.35 + 0.4 * t / raise_time))
    put(out, raise_time, click(202, 2300, 0.08) * 1.1)
    put(out, raise_time + 0.07, click(203, 1700, 0.08) * 0.9)
    write_sound("chase-gun-aim", out, 0.75)


def make_lost():
    """狙いを外す : 構える音の逆。留め金が外れ、うなりが下がって、力が抜ける"""
    seconds = 0.5
    out = np.zeros(int(RATE * seconds))
    put(out, 0.0, click(240, 1100, 0.07) * 0.8)
    t = t_(seconds)
    fall = 95 + 330 * np.exp(-t * 6)
    motor = sweep(fall) * 0.5 + sweep(fall * 2.01) * 0.25 + sweep(fall * 3.02) * 0.12
    put(out, 0.0, motor * step(t, 0, 0.03) * (1 - step(t, 0.12, seconds)) * 0.8)
    put(out, 0.28, hiss(0.2, 241, 500, 3000) * np.hanning(int(RATE * 0.2)) * 0.22)
    write_sound("chase-gun-lost", out, 0.7)


def make_creak():
    """板の上を歩く : 木がきしむ「ギッ」。小刻みに引っかかりながら音程が上がる"""
    seconds = 0.38
    t = t_(seconds)
    grain = np.clip(np.sin(2 * np.pi * np.cumsum(38 + 60 * t / seconds) / RATE), 0, 1) ** 6
    out = band(grain * (sweep(420 + 500 * t) + 0.5 * sweep(930 + 900 * t)) + 0.15 * hiss(seconds, 251, 300, 2500) * grain, 200, 3500)
    write_sound("chase-creak", out * step(t, 0, 0.04) * (1 - step(t, 0.25, 0.38)), 0.6)


def make_shot():
    """撃つ : 鋭い破裂 → 腹に来る低い音 → 路地の壁に返るこだま"""
    out = np.zeros(int(RATE * 1.3))
    t = t_(0.5)
    dry = hiss(0.5, 210, 700, 14000) * np.exp(-t * 55) * 1.2
    dry += hiss(0.5, 211, 120, 1600) * np.exp(-t * 20) * 0.9
    dry += sweep(45 + 130 * np.exp(-t * 28)) * np.exp(-t * 11) * 1.0
    dry = np.tanh(dry * 2.2)
    put(out, 0, dry)
    for at, gain, high in ((0.085, 0.30, 3500), (0.15, 0.22, 2600), (0.24, 0.15, 1900), (0.37, 0.09, 1300)):
        put(out, at, band(dry, 90, high) * gain)
    put(out, 0.03, hiss(1.2, 212, 150, 1400) * np.exp(-t_(1.2) * 5) * 0.16)
    write_sound("chase-gun-shot", out, 0.98)


def make_rapid():
    """連射の 1 発 : 鋭い破裂と、短い低い音。間隔（0.08 秒）で重なっても濁らないよう、響きを短くする"""
    out = np.zeros(int(RATE * 0.32))
    t = t_(0.3)
    dry = hiss(0.3, 214, 900, 14000) * np.exp(-t * 85) * 1.2
    dry += hiss(0.3, 215, 160, 1900) * np.exp(-t * 34) * 0.9
    dry += sweep(58 + 150 * np.exp(-t * 40)) * np.exp(-t * 26) * 1.0
    dry = np.tanh(dry * 2.4)
    put(out, 0, dry)
    put(out, 0.0, click(216, 2600, 0.04) * 0.35)    # 遊底が動く金物の音
    put(out, 0.085, band(dry, 90, 3000) * 0.2)
    write_sound("chase-gun-rapid", out, 0.92)


def make_hit():
    """自分に当たる : 重く鈍い衝撃と、耳鳴り"""
    t = t_(0.9)
    out = sweep(50 + 120 * np.exp(-t * 35)) * np.exp(-t * 14) * 1.1
    out += hiss(0.9, 220, 200, 1500) * np.exp(-t * 45) * 0.8
    out = np.tanh(out * 1.8)
    out += np.sin(2 * np.pi * 3100 * t) * step(t, 0.03, 0.15) * np.exp(-t * 4.5) * 0.10
    write_sound("chase-gun-hit", out, 0.95)


def make_miss():
    """外れる : 耳もとをかすめる風切り → 後ろの壁で跳ねる音"""
    out = np.zeros(int(RATE * 0.8))
    t = t_(0.14)
    put(out, 0, hiss(0.14, 230, 1800, 7000) * np.exp(-((t - 0.05) / 0.025) ** 2) * 0.9)
    t = t_(0.6)
    glide = 1300 + 2600 * np.exp(-t * 5) + 90 * np.sin(2 * np.pi * 34 * t)
    put(out, 0.09, (sweep(glide) * 0.5 + sweep(glide * 1.48) * 0.2) * np.exp(-t * 7) * step(t, 0, 0.004))
    put(out, 0.09, click(231, 900) * 1.2)
    write_sound("chase-gun-miss", out, 0.8)


def ringing(t, parts):
    """叩いた金物・木の響き。parts : (高さ, 消える速さ, 強さ)"""
    return sum(np.sin(2 * np.pi * f * t + i) * np.exp(-t * d) * g for i, (f, d, g) in enumerate(parts))


def thud(seconds, high, low, drop, decay):
    """重い物が当たる低い音 : 高さが high から low へ落ちる"""
    t = t_(seconds)
    return sweep(low + (high - low) * np.exp(-t * drop)) * np.exp(-t * decay)


def rustle(seconds, seed, low, high, grain=60):
    """布・紙がこすれる音 : 細かく途切れる雑音"""
    n = int(RATE * seconds)
    rng = np.random.default_rng(seed)
    points = rng.random(max(4, int(seconds * grain))) ** 2.5
    return hiss(seconds, seed + 1, low, high) * np.interp(np.arange(n), np.linspace(0, n, len(points)), points)


def loop_noise(seconds, seed, low, high):
    """終わりと始まりがつながる雑音（周波数の側で作るので、継ぎ目が無い）"""
    n = int(RATE * seconds)
    f = np.fft.rfftfreq(n, 1 / RATE)
    phase = np.exp(2j * np.pi * np.random.default_rng(seed).random(len(f)))
    a = np.fft.irfft(phase * step(f, low * 0.6, low) * (1 - step(f, high, high * 1.8)) / np.sqrt(np.maximum(f, 20)), n)
    return a / np.abs(a).max()


# ---------------------------------------------------------------- 自分の音

FLOORS = ("stone", "concrete", "wood", "iron", "tin")


def floor_hit(floor, seconds, g, seed):
    """床の素材ごとの、踏まれたときの響き（強さ 1）。自分とロボットの足音で共通"""
    t = t_(seconds)
    if floor == "stone":       # 敷石 : 硬く短い
        return thud(seconds, 190 * g, 75 * g, 60, 45) * 0.9 + hiss(seconds, seed, 900, 5200) * np.exp(-t * 95) * 0.8
    if floor == "concrete":    # 屋上 : 下が空いていて、こもって響く
        return thud(seconds, 150 * g, 88 * g, 40, 19) + ringing(t, ((212 * g, 24, 0.5), (347 * g, 33, 0.3))) + hiss(seconds, seed, 700, 3500) * np.exp(-t * 70) * 0.5
    if floor == "wood":        # 板 : 「コン」と鳴り、釘の所がきしむ
        creak = sweep((430 + 160 * np.sin(2 * np.pi * 9 * t)) * g) * rustle(seconds, seed + 1, 300, 1800, 120) * np.exp(-t * 14)
        return ringing(t, ((178 * g, 21, 0.9), (402 * g, 34, 0.6), (735 * g, 48, 0.3))) + hiss(seconds, seed, 500, 2600) * np.exp(-t * 85) * 0.5 + creak * 0.45
    if floor == "iron":        # 鉄の階段・橋 : 踏み板が鳴り、手すりが長く震える
        return ringing(t, ((233 * g, 8, 0.7), (518 * g, 10, 0.55), (911 * g, 13, 0.4), (1467 * g, 17, 0.3), (2690 * g, 26, 0.18))) + hiss(seconds, seed, 1200, 7000) * np.exp(-t * 90) * 0.8
    # トタン : 薄い板がたわんで「ベコッ」と鳴り、びりびり震える
    buckle = sweep((310 - 130 * np.minimum(1, t / 0.07)) * g) * np.exp(-t * 16)
    rattle = hiss(seconds, seed, 1300, 6500) * (0.5 + 0.5 * np.sign(np.sin(2 * np.pi * 47 * g * t))) * np.exp(-t * 13)
    return buckle * 0.9 + ringing(t, ((276 * g, 11, 0.5), (613 * g, 14, 0.5), (1190 * g, 18, 0.35))) + rattle * 0.55


def make_steps():
    """自分の足音 : 床の素材（5）× 動き（しゃがみ・歩き・走り）× 左右。動きは大きさだけでなく、足の着き方も違う

    しゃがみ : かかとからそっと転がして、すれる音だけ　歩き : かかと → つま先　走り : つま先から強く当たり、蹴り出す
    """
    for f, floor in enumerate(FLOORS):
        for k in range(2):
            g, seed = 1 + (k - 0.5) * 0.09, 3000 + f * 20 + k
            out = np.zeros(int(RATE * 0.42))
            soft = band(floor_hit(floor, 0.34, g, seed), 60, 900)
            put(out, 0.03, soft / np.abs(soft).max() * step(t_(0.34), 0, 0.03) * 0.55)
            put(out, 0.0, rustle(0.24, seed + 5, 900, 4200, 70) * np.hanning(int(RATE * 0.24)) * 0.5)
            write_sound(f"chase-step-{floor}-soft-{k + 1}", out, 0.45)

            out = np.zeros(int(RATE * 0.55))
            put(out, 0.0, floor_hit(floor, 0.45, g, seed))
            put(out, 0.075, floor_hit(floor, 0.30, g * 1.13, seed + 7) * 0.35 + hiss(0.30, seed + 8, 1800, 7500) * np.exp(-t_(0.30) * 45) * 0.15)
            write_sound(f"chase-step-{floor}-walk-{k + 1}", out, 0.6)

            out = np.zeros(int(RATE * 0.62))
            put(out, 0.0, np.tanh((floor_hit(floor, 0.55, g * 0.92, seed + 9) + thud(0.55, 170 * g, 55 * g, 45, 24) * 0.9) * 1.7))
            put(out, 0.055, hiss(0.10, seed + 10, 1500, 8000) * np.exp(-t_(0.10) * 40) * 0.45)
            write_sound(f"chase-step-{floor}-run-{k + 1}", out, 0.8)


def make_moves():
    """跳ぶ・着地する・けがをする・しゃがむ・投げる・道具を持ち替える"""
    out = np.zeros(int(RATE * 0.30))
    put(out, 0.0, hiss(0.07, 350, 700, 4500) * np.exp(-t_(0.07) * 55) * 0.8)
    put(out, 0.03, hiss(0.26, 351, 350, 1700) * np.hanning(int(RATE * 0.26)) * 0.5 + rustle(0.26, 352, 1500, 6000) * 0.4)
    write_sound("chase-jump", out, 0.5)

    out = np.zeros(int(RATE * 0.40))
    put(out, 0.0, thud(0.30, 170, 52, 38, 17) * 1.2 + hiss(0.30, 353, 500, 4000) * np.exp(-t_(0.30) * 50) * 0.7)
    put(out, 0.05, thud(0.2, 140, 60, 45, 26) * 0.6)
    put(out, 0.07, rustle(0.25, 354, 1200, 5000) * 0.35)
    write_sound("chase-land", out, 0.75)

    # 足をくじく : 重い着地と、骨に響く鈍い音、吸った息
    out = np.zeros(int(RATE * 0.75))
    put(out, 0.0, np.tanh(thud(0.4, 210, 43, 30, 11) * 2.4))
    put(out, 0.02, ringing(t_(0.12), ((620, 55, 0.6), (980, 70, 0.4))))
    put(out, 0.20, hiss(0.42, 355, 900, 3800) * np.hanning(int(RATE * 0.42)) ** 1.5 * 0.35)
    write_sound("chase-hurt", out, 0.9)

    out = np.zeros(int(RATE * 0.24))
    put(out, 0.0, rustle(0.24, 356, 600, 4200, 90) * np.hanning(int(RATE * 0.24)))
    write_sound("chase-crouch", out, 0.28)

    t = t_(0.26)
    a = np.zeros(len(t))
    for i, high in enumerate((700, 1100, 1700)):
        a += band(np.random.default_rng(357 + i).standard_normal(len(t)), high * 0.7, high * 1.4) * np.exp(-((t - 0.07 - i * 0.035) / 0.04) ** 2)
    write_sound("chase-throw", a, 0.5)

    # 持ち替え : 袋の中で物が触れ合う
    out = np.zeros(int(RATE * 0.16))
    put(out, 0.0, rustle(0.10, 360, 1200, 5000, 120) * 0.6)
    put(out, 0.05, click(361, 780, 0.06) * 0.5)
    write_sound("chase-select", out, 0.35)


def make_breaths():
    """息が上がる : 吸う（高く細い）→ 吐く（低く太い）。喉の形は、母音と同じ山で作る。hard は息が切れたとき"""
    def air(seconds, seed, peaks):
        return sum(band(np.random.default_rng(seed + i).standard_normal(int(RATE * seconds)), f * 0.75, f * 1.3) * g for i, (f, g) in enumerate(peaks))
    for name, gain, voice in (("breath", 0.7, 0.0), ("breath-hard", 1.0, 0.10)):
        for k in range(2):
            out = np.zeros(int(RATE * 0.70))
            g = 1 + k * 0.06
            t = t_(0.26)
            put(out, 0.0, air(0.26, 600 + k * 10, ((1500 * g, 0.5), (2900 * g, 0.35), (5200, 0.12))) * np.sin(np.pi * t / 0.26) ** 1.5 * 0.7)
            t = t_(0.36)
            shape = step(t, 0, 0.05) * np.exp(-t * 7)
            put(out, 0.31, (air(0.36, 605 + k * 10, ((620 * g, 1.0), (1150 * g, 0.7), (2500 * g, 0.25))) + sweep(118 - 40 * t / 0.36) * voice * 2) * shape * 1.3)
            write_sound(f"chase-{name}-{k + 1}", out, 0.6 * gain)


def make_down():
    """倒れる・捕まる : 心臓の音が遅くなり、まわりの音が遠のく"""
    out = np.zeros(int(RATE * 1.9))
    put(out, 0.0, np.tanh(thud(0.5, 130, 38, 22, 7) * 2))
    for at, gain in ((0.42, 0.9), (0.60, 0.6), (1.12, 0.6), (1.34, 0.35)):
        put(out, at, thud(0.25, 85, 46, 30, 16) * gain)
    t = t_(1.7)
    put(out, 0.05, (sweep(392 * 2 ** (-t * 0.9)) * 0.25 + sweep(294 * 2 ** (-t * 0.9)) * 0.3) * np.exp(-t * 1.6))
    write_sound("chase-down", out, 0.85)


def make_goals():
    """盗む・逃げ切る"""
    # 品物 : 台から持ち上げる小さな擦れと、宝石のきらめき（ガラスの響き）
    out = np.zeros(int(RATE * 0.95))
    put(out, 0.0, hiss(0.09, 370, 1500, 6000) * np.hanning(int(RATE * 0.09)) * 0.35)
    for i, f in enumerate((1318.5, 1975.5, 2637.0, 3951.1)):
        t = t_(0.8 - i * 0.05)
        put(out, 0.05 + i * 0.055, ringing(t, ((f, 6, 0.5), (f * 2.76, 11, 0.16), (f * 5.4, 20, 0.06))))
    write_sound("chase-steal", out, 0.6)

    # 逃げ切り : 外の空気に抜ける。軽い弦を順にはじき、最後に開いた和音
    out = np.zeros(int(RATE * 2.3))
    def pluck(f, seconds=1.4):
        t = t_(seconds)
        return sum(np.sin(2 * np.pi * f * k * np.sqrt(1 + 0.0004 * k * k) * t) * np.exp(-t * (2.2 + k * 1.3)) / k ** 1.2 for k in range(1, 9)) * step(t, 0, 0.003)
    for at, f in ((0.0, 392.0), (0.11, 493.9), (0.22, 587.3), (0.33, 784.0), (0.55, 987.8)):
        put(out, at, pluck(f) * 0.6)
    for f in (196.0, 392.0, 587.3, 784.0):
        put(out, 0.78, pluck(f, 1.5) * 0.5)
    put(out, 0.6, hiss(1.5, 371, 300, 2400) * np.hanning(int(RATE * 1.5)) * 0.12)
    write_sound("chase-escape", out, 0.75)


# ---------------------------------------------------------------- 道具

def make_tools():
    """花火・煙玉・傘"""
    # 花火 : 筒から出る「シュッ」→ 破裂 → ぱちぱち。壁で跳ね返る
    out = np.zeros(int(RATE * 2.0))
    t = t_(0.10)
    put(out, 0.0, hiss(0.10, 380, 1500, 8000) * step(t, 0, 0.09) * 0.5)
    burst = np.tanh((thud(0.5, 220, 48, 25, 10) * 1.2 + hiss(0.5, 381, 150, 6000) * np.exp(-t_(0.5) * 20)) * 2.2)
    put(out, 0.10, burst)
    for at, gain in ((0.21, 0.28), (0.33, 0.18), (0.50, 0.10)):
        put(out, at, band(burst, 90, 1800) * gain)
    rng = np.random.default_rng(382)
    for i in range(46):
        at = 0.25 + rng.random() ** 1.6 * 1.4
        put(out, at, hiss(0.018, 400 + i, 2500, 9000) * np.exp(-t_(0.018) * 260) * (0.15 + rng.random() * 0.4) * (1.8 - at) / 1.6)
    write_sound("chase-firework", out, 0.95)

    # 煙玉 : 殻が割れ、煙が噴き出して広がる
    out = np.zeros(int(RATE * 1.7))
    put(out, 0.0, thud(0.14, 240, 90, 50, 32) + ringing(t_(0.14), ((870, 60, 0.4), (1330, 75, 0.3))))
    t = t_(1.6)
    put(out, 0.03, (hiss(1.6, 385, 2200, 9000) * np.exp(-t * 4.2) + hiss(1.6, 386, 250, 1500) * np.exp(-t * 2.2) * 0.7) * step(t, 0, 0.05))
    write_sound("chase-smoke", out, 0.75)

    # 傘 : 骨が滑って「カチッ」と止まり、布が張って風をはらむ
    out = np.zeros(int(RATE * 0.75))
    put(out, 0.0, hiss(0.08, 390, 1800, 7000) * step(t_(0.08), 0, 0.07) * 0.5)
    put(out, 0.08, click(391, 1500) * 0.8)
    put(out, 0.085, thud(0.20, 210, 95, 35, 20) * 1.1 + hiss(0.20, 392, 250, 2200) * np.exp(-t_(0.20) * 24))
    t = t_(0.55)
    put(out, 0.16, hiss(0.55, 393, 180, 900) * (1 + 0.6 * np.sin(2 * np.pi * 21 * t)) * np.exp(-t * 5) * 0.4)
    write_sound("chase-umbrella", out, 0.7)


def make_binoculars():
    """双眼鏡 : 革ひもがこすれて目に当たる・下ろす・倍率の輪が 1 段回る"""
    for name, seed, at in (("up", 700, 0.13), ("down", 710, 0.03)):
        out = np.zeros(int(RATE * 0.28))
        put(out, 0.0, rustle(0.22, seed, 500, 3600, 80) * np.hanning(int(RATE * 0.22)) * 0.7)
        put(out, at, thud(0.10, 260, 130, 50, 42) * 0.8 + ringing(t_(0.10), ((640, 60, 0.3), (1080, 80, 0.2))))
        write_sound(f"chase-binoculars-{name}", out, 0.4)
    out = np.zeros(int(RATE * 0.16))
    for i in range(4):
        put(out, i * 0.026, click(720 + i, 1500 + i * 120, 0.03) * (0.4 + 0.2 * i))
    write_sound("chase-binoculars-zoom", out, 0.35)


# ---------------------------------------------------------------- 町の仕掛け

def make_places():
    """警報・門・隠れ場所"""
    # 警報 : 手回しのサイレンが立ち上がり、2 回うなる
    t = t_(3.0)
    pitch = 330 + 330 * step(t, 0, 0.45) - 150 * step(t, 1.0, 1.35) + 150 * step(t, 1.5, 1.85) - 420 * step(t, 2.3, 3.0)
    out = (sweep(pitch) + sweep(pitch * 2) * 0.55 + sweep(pitch * 3) * 0.35 + sweep(pitch * 1.006) * 0.6) * step(t, 0, 0.05) * (1 - step(t, 2.4, 3.0))
    out = np.tanh(out * 1.3) * (0.85 + 0.15 * np.sin(2 * np.pi * 27 * t))
    write_sound("chase-alarm", out, 0.7)

    # 門が閉まる : 鎖が走り、鉄の扉が落ちて、壁に響く
    out = np.zeros(int(RATE * 1.7))
    for i in range(9):
        put(out, 0.02 + i * 0.034, click(410 + i, 1900 + (i % 3) * 260, 0.03) * 0.35)
    put(out, 0.0, hiss(0.34, 420, 300, 2600) * step(t_(0.34), 0, 0.3) * 0.5)
    slam = np.tanh(thud(1.3, 130, 41, 25, 5) * 1.8) + ringing(t_(1.3), ((118, 4, 0.6), (197, 5, 0.5), (311, 6, 0.4), (523, 9, 0.3), (890, 14, 0.2)))
    slam[:len(t_(0.06))] += hiss(0.06, 421, 400, 5000) * np.exp(-t_(0.06) * 60)
    put(out, 0.34, slam)
    write_sound("chase-gate-close", out, 0.9)

    # 門が開く : 留め金が外れ、鎖が巻き上がり、上で止まる
    out = np.zeros(int(RATE * 1.25))
    put(out, 0.0, click(430, 900, 0.10) * 0.9 + thud(0.10, 180, 90, 40, 30))
    for i in range(12):
        put(out, 0.14 + i * 0.055, click(431 + i, 1500 + i * 45, 0.035) * 0.4)
    t = t_(0.70)
    put(out, 0.12, (hiss(0.70, 445, 250, 1600) * 0.35 + sweep(70 + 50 * t / 0.7) * 0.3) * np.hanning(len(t)) ** 0.5)
    put(out, 0.84, thud(0.35, 150, 70, 30, 14) + ringing(t_(0.35), ((262, 12, 0.4), (431, 15, 0.3))))
    write_sound("chase-gate-open", out, 0.75)

    # ゴミ箱・車・トタン板 : 薄い鉄がきしんで、ふたが合わさる
    out = np.zeros(int(RATE * 0.62))
    t = t_(0.28)
    put(out, 0.0, (sweep(520 + 260 * np.sin(np.pi * t / 0.28) + 40 * np.sin(2 * np.pi * 38 * t)) * 0.35 + hiss(0.28, 450, 900, 4500) * 0.3) * np.hanning(len(t)))
    put(out, 0.27, ringing(t_(0.34), ((174, 13, 0.7), (389, 16, 0.5), (702, 20, 0.35), (1180, 28, 0.2))) + thud(0.34, 160, 80, 40, 22) * 0.7)
    write_sound("chase-hide-metal", out, 0.6)

    # 段ボールの束 : 箱がずれて、へこむ
    out = np.zeros(int(RATE * 0.62))
    for at, seconds, gain in ((0.0, 0.26, 0.8), (0.16, 0.30, 1.0), (0.36, 0.24, 0.5)):
        put(out, at, rustle(seconds, 460 + int(at * 100), 300, 2800, 110) * gain)
    for at, f in ((0.05, 128), (0.21, 104), (0.40, 142)):
        put(out, at, thud(0.14, f * 1.7, f, 45, 28) * 0.8)
    write_sound("chase-hide-boxes", out, 0.6)


def make_gust():
    """高い渡り道の横風 : 0.9 秒かけて近づき（ここで構える）、1.1 秒の間、強く吹きつけて抜ける"""
    seconds = 2.3
    t = t_(seconds)
    near = np.clip(t / 0.9, 0, 1) ** 2 * 0.45
    blow = np.where(t > 0.9, np.sin(np.pi * np.clip((t - 0.9) / 1.15, 0, 1)) ** 0.6, 0)
    fade = 1 - step(t, 1.9, 2.3)
    out = hiss(seconds, 481, 120, 700) * (near + blow) + hiss(seconds, 482, 700, 2600) * (near * 0.35 + blow * 0.5)
    out += band(hiss(seconds, 483, 500, 1100) * (0.4 + 0.6 * blow), 520, 900) * (near * 0.8 + blow * 0.6)
    write_sound("chase-gust", out * fade * step(t, 0, 0.06), 0.8)


def make_fall_wind():
    """落ちている間の、耳もとの風 : 低いうなりと、細かくばたつく高い音。2 秒で継ぎ目なく繰り返す（大きさは、速さに合わせてゲームが変える）"""
    seconds = 2.0
    t = t_(seconds)
    w = 2 * np.pi / seconds
    flutter = 0.7 + 0.2 * np.sin(w * 11 * t + 1) + 0.1 * np.sin(w * 27 * t)
    out = loop_noise(seconds, 491, 70, 420) * (0.85 + 0.15 * np.sin(w * 3 * t)) + loop_noise(seconds, 492, 500, 2400) * flutter * 0.7
    out += loop_noise(seconds, 493, 820, 1050) * 0.25
    write_sound("chase-fall-wind", out, 0.75, True)


def make_wind():
    """背景 : 青空の下の、静かな裏通り。壁の間を抜ける風と、遠い町のうなり。24 秒で継ぎ目なく繰り返す"""
    seconds = 24.0
    t = t_(seconds)
    w = 2 * np.pi / seconds
    swell = 0.55 + 0.25 * np.sin(w * 2 * t + 1) + 0.20 * np.sin(w * 5 * t + 4)
    whistle = 0.5 + 0.5 * np.sin(w * 3 * t + 2.4)
    out = loop_noise(seconds, 470, 90, 520) * swell + loop_noise(seconds, 471, 500, 1500) * swell ** 2 * 0.45
    out += loop_noise(seconds, 472, 760, 900) * whistle ** 4 * 0.22
    for f, gain in ((round(55 * seconds) / seconds, 0.05), (round(82.5 * seconds) / seconds, 0.03)):
        out += np.sin(2 * np.pi * f * t) * gain
    write_sound("chase-wind", out, 0.32, True, MUSIC)


# ---------------------------------------------------------------- ロボット

def make_robot_sounds():
    """足音・追いかけている間のうなり・倒れる音"""
    for f, floor in enumerate(FLOORS):
        for k in range(2):
            g = 1 + k * 0.09
            out = np.zeros(int(RATE * 0.55))
            t = t_(0.12)
            put(out, 0.0, sweep((260 + 240 * t / 0.12) * g) * np.hanning(len(t)) * 0.22)      # 膝の動力
            put(out, 0.09, thud(0.40, 150 * g, 58 * g, 45, 20) * 1.2 + floor_hit(floor, 0.40, g * 0.8, 480 + f * 4 + k) * 0.9)    # 重い体が、床を鳴らす
            write_sound(f"chase-robot-step-{floor}-{k + 1}", out, 0.75)

    # 追う : 動力が唸り、回る警告灯と同じ速さで脈を打つ。ちょうど 1 秒で繰り返す
    t = t_(1.0)
    pulse = (0.5 + 0.5 * np.cos(2 * np.pi * 5 * t)) ** 2
    motor = sum(np.sin(2 * np.pi * 88 * k * t + k * k) / k ** 0.8 for k in range(1, 12))
    out = motor * (0.45 + 0.35 * pulse) + (np.sin(2 * np.pi * 660 * t) + 0.5 * np.sin(2 * np.pi * 1320 * t)) * pulse * 0.9 + loop_noise(1.0, 482, 400, 2500) * 0.5
    write_sound("chase-robot-run", out, 0.5, True)

    # 倒す : 首の後ろを打つ金物の音 → 火花 → 動力が落ちて、体が沈む
    out = np.zeros(int(RATE * 1.5))
    put(out, 0.0, ringing(t_(0.4), ((410, 14, 0.8), (977, 18, 0.5), (1833, 25, 0.3))) + thud(0.4, 230, 80, 40, 20))
    rng = np.random.default_rng(483)
    for i in range(14):
        put(out, 0.08 + rng.random() * 0.4, hiss(0.02, 490 + i, 3000, 10000) * np.exp(-t_(0.02) * 200) * 0.5)
    t = t_(1.0)
    put(out, 0.12, sum(sweep(k * (40 + 260 * np.exp(-t * 3.2))) / k for k in range(1, 6)) * np.exp(-t * 2.2) * 0.5)
    put(out, 0.95, thud(0.4, 120, 48, 35, 13) + ringing(t_(0.4), ((203, 14, 0.4), (366, 18, 0.25))))
    write_sound("chase-robot-down", out, 0.8)


def make_presence_sounds():
    """体の動力のうなり（近くにいる間、鳴り続ける）と、つかもうとして腕を伸ばす音"""
    t = t_(2.0)    # ちょうど 2 秒で繰り返す
    beat = 0.72 + 0.28 * np.sin(2 * np.pi * 1.5 * t)
    out = sum(np.sin(2 * np.pi * 55 * k * t + k * k) / k ** 1.1 for k in range(1, 9)) * beat
    out += np.sin(2 * np.pi * 311 * t) * (0.5 + 0.5 * np.sin(2 * np.pi * 3 * t)) * 0.16 + loop_noise(2.0, 1420, 300, 1600) * 0.22
    for at in (0.0, 0.5, 1.0, 1.5):    # 歯車のかみ合う、小さな音
        put(out, at + 0.12, click(1421, 520, 0.05) * 0.5)
    write_sound("chase-robot-hum", out, 0.6, True)

    t = t_(0.55)
    rise = t / 0.55
    out = sum(sweep(k * (180 + 620 * rise ** 1.6)) / k for k in range(1, 6)) * step(rise, 0, 0.08) * (0.5 + 0.5 * rise)
    out += hiss(0.55, 1422, 1200, 6000) * rise * 0.35
    long = np.zeros(int(RATE * 0.75))
    put(long, 0.0, ringing(t_(0.3), ((520, 18, 0.6), (1310, 24, 0.35))))    # 肩の留め金が外れる
    put(long, 0.02, out * 0.8)
    write_sound("chase-robot-reach", long, 0.9)

    out = np.zeros(int(RATE * 0.45))    # 道具を拾って、かばんに入れる
    put(out, 0.0, rustle(0.20, 1425, 700, 5200, 60) * np.hanning(int(RATE * 0.20)) * 0.9)
    put(out, 0.14, click(1426, 660, 0.08) + thud(0.08, 260, 140, 40, 40) * 0.6)
    put(out, 0.23, ringing(t_(0.2), ((880, 22, 0.35), (1320, 26, 0.25))))
    write_sound("chase-item-pick", out, 0.6)

    t = t_(0.28)    # 傘を閉じる : 布がすぼまり、骨が畳まれて、留め具がはまる
    out = np.zeros(int(RATE * 0.5))
    put(out, 0.0, hiss(0.28, 1427, 300, 3200) * np.sin(np.pi * np.sqrt(t / 0.28)) * 0.8 + rustle(0.28, 1428, 500, 4200, 90) * 0.5)
    for i in range(5):
        put(out, 0.06 + i * 0.035, click(1430 + i, 900 + i * 90, 0.03) * 0.35)
    put(out, 0.26, click(1436, 430, 0.10) + thud(0.10, 210, 110, 40, 35) * 0.8)
    write_sound("chase-umbrella-close", out, 0.7)

    # よじ登る : 縁に手をかけ、服と靴が壁をこすり、体を引き上げる
    out = np.zeros(int(RATE * 0.95))
    put(out, 0.0, thud(0.12, 190, 90, 40, 35) * 0.7 + hiss(0.12, 1441, 900, 3000) * np.exp(-t_(0.12) * 40) * 0.4)
    t = t_(0.5)
    put(out, 0.14, hiss(0.5, 1442, 250, 2200) * np.sin(np.pi * t / 0.5) ** 1.5 * 0.55 + rustle(0.5, 1443, 400, 3600, 60) * 0.5)
    put(out, 0.42, thud(0.10, 150, 80, 40, 38) * 0.45)
    put(out, 0.70, thud(0.12, 130, 70, 40, 34) * 0.35)
    write_sound("chase-climb", out, 0.75)

    t = t_(0.4)    # 構えが解ける : 伸びたゴムが、力なく戻る
    out = np.sin(2 * np.pi * np.cumsum(260 - 170 * t / 0.4) / RATE) * np.exp(-t * 11) * 0.5
    out += rustle(0.4, 1450, 500, 3000, 50) * np.exp(-t * 9) * 0.6
    put(out, 0.12, thud(0.10, 170, 90, 40, 40) * 0.35)
    write_sound("chase-sling-slack", out, 0.6)


def make_voices():
    """ロボットの独り言。頭に短い合図の音を付けて、しゃべりはじめに気づけるようにする"""
    for voice, pitch in robot_voice.VOICES.items():
        for name, (text, melody, tempo, last) in robot_voice.LINES.items():
            said = robot_voice.speak(text, pitch, melody, tempo, last)
            is_loud = name in ("found", "wait", "escape", "stolen", "fallen", "caught")
            out = np.zeros(len(said) + int(RATE * 0.10))
            t = t_(0.05)
            put(out, 0.0, sweep((1400 if is_loud else 900) * pitch / 104 + 0 * t) * np.hanning(len(t)) * (0.5 if is_loud else 0.25))
            put(out, 0.07, said)
            write_sound(f"chase-voice-{voice}-{name}", out, 0.95 if is_loud else 0.75)


# ---------------------------------------------------------------- ロボットの見た目

def plates(h, w, lines, width=2.0):
    """鉄板の継ぎ目 (1 : 面 / 0 : 溝)。lines : (縦か, 位置 0..1, 始まり, 終わり)"""
    def painter(d):
        for is_vertical, at, start, end in lines:
            p = (at * w * 2, start * h * 2, at * w * 2, end * h * 2) if is_vertical else (start * w * 2, at * h * 2, end * w * 2, at * h * 2)
            d.line(p, fill=255, width=int(width * 4))
    return 1 - drawn(painter, w, h, 0.6)


def dots(h, w, points, radius):
    return drawn(lambda d: [d.ellipse(((x * w - radius) * 2, (y * h - radius) * 2, (x * w + radius) * 2, (y * h + radius) * 2), fill=255) for x, y in points], w, h, 0.8)


def worn(image, seed, w, h, amount=1.0):
    """使い込んだ塗装 : 縁や面のはがれから、下の鉄とさびが見える"""
    a = noise(seed, 1.25, w, h)
    chip = step(a, 0.77, 0.79) * amount
    image = mix(image, (0.33, 0.34, 0.37), chip)
    image = mix(image, (0.50, 0.28, 0.15), step(streaks(seed + 1, w, h), 0.70, 0.98) * 0.45 * amount)
    return shade(image, relief(1 - chip * 0.6, 0.8) * (0.90 + noise(seed + 2, 1.0, w, h) * 0.2))


def make_robot():
    """警備ロボット : 白い琺瑯の胴に紺の帯と橙の差し色。町の古びた物と並んでも浮かないよう、同じ汚れ方にする"""
    # 胴（縦長）
    w, h = N, N * 2
    y, x = np.mgrid[0:h, 0:w]
    u, v = x / w, y / h
    image = flat((0.90, 0.88, 0.82), w, h)
    image = mix(image, (0.16, 0.24, 0.42), step(v, 0.700, 0.704))
    image = mix(image, (0.95, 0.52, 0.14), step(v, 0.672, 0.676) * (1 - step(v, 0.700, 0.704)))
    stripe = ((u * w + v * h) / 46 % 1 < 0.5) * 1.0
    band_ = step(v, 0.925, 0.928)
    image = mix(image, (0.93, 0.72, 0.16), band_)
    image = mix(image, (0.12, 0.12, 0.14), band_ * stripe)
    vent = drawn(lambda d: [d.rounded_rectangle((w * 2 * 0.22, h * 2 * (0.40 + i * 0.035), w * 2 * 0.78, h * 2 * (0.416 + i * 0.035)), 14, fill=255) for i in range(6)], w, h, 0.8)
    image = mix(image, (0.10, 0.11, 0.14), vent)
    hatch = plates(h, w, ((False, 0.345, 0.0, 1.0), (False, 0.625, 0.0, 1.0), (True, 0.12, 0.345, 0.625), (True, 0.88, 0.345, 0.625), (True, 0.5, 0.71, 0.92), (False, 0.05, 0.0, 1.0)))
    bolts = dots(h, w, [(a, b) for a in (0.06, 0.94) for b in (0.09, 0.20, 0.31, 0.39, 0.58, 0.75, 0.88)], 9)
    image = mix(image, (0.55, 0.56, 0.58), bolts)
    image = shade(image, (0.45 + 0.55 * hatch) * relief(hatch * 0.6 - vent * 0.6 + bolts * 0.6, 1.0))
    edge = np.minimum(np.minimum(u, 1 - u) * w, np.minimum(v, 1 - v) * h)
    save("robot-body", shade(worn(image, 500, w, h), 0.62 + 0.38 * step(edge, 0, 16)))

    # 頭 : 暗い面。目の下に話す口の格子、角にボルト
    y, x = np.mgrid[0:N, 0:N] / N
    image = flat((0.27, 0.31, 0.38))
    grille = drawn(lambda d: [d.rounded_rectangle((N * 2 * (0.28 + i * 0.075), N * 2 * 0.70, N * 2 * (0.315 + i * 0.075), N * 2 * 0.88), 10, fill=255) for i in range(6)], N, N, 0.8)
    image = mix(image, (0.05, 0.06, 0.08), grille)
    image = mix(image, (0.90, 0.88, 0.82), 1 - step(y, 0.150, 0.156))
    lines = plates(N, N, ((False, 0.16, 0.0, 1.0), (False, 0.62, 0.08, 0.92)))
    bolts = dots(N, N, [(a, b) for a in (0.08, 0.92) for b in (0.24, 0.92)], 14)
    image = mix(image, (0.58, 0.59, 0.62), bolts)
    edge = np.minimum(np.minimum(x, 1 - x), np.minimum(y, 1 - y)) * N
    image = shade(image, (0.45 + 0.55 * lines) * relief(lines * 0.6 - grille * 0.6 + bolts * 0.6, 1.0))
    save("robot-head", shade(worn(image, 510, N, N, 0.7), 0.60 + 0.40 * step(edge, 0, 20)))

    # 腕と銃（横長）: 横の面は、長さが横に並ぶ。左右どちらの端から見てもよいよう、肘を真ん中に置く
    w, h = N * 2, N
    y, x = np.mgrid[0:h, 0:w]
    u, v = x / w, y / h
    image = flat((0.90, 0.88, 0.82), w, h)
    joint = step(np.abs(u - 0.5), 0.10, 0.104)
    image = mix(image, (0.24, 0.26, 0.31), 1 - joint)
    ribs = (np.sin(u * w / 9) > 0.2) * (1 - joint)
    image = shade(image, 1 - ribs * 0.35)
    for at in (0.13, 0.87):
        image = mix(image, (0.95, 0.52, 0.14), 1 - step(np.abs(u - at), 0.035, 0.038))
    rod = 1 - step(np.abs(v - 0.5), 0.10, 0.12)
    image = mix(image, (0.62, 0.64, 0.68), rod * (1 - joint) * 0.9)
    bolts = dots(h, w, [(a, b) for a in (0.04, 0.22, 0.34, 0.66, 0.78, 0.96) for b in (0.16, 0.84)], 12)
    image = mix(image, (0.55, 0.56, 0.58), bolts)
    edge = np.minimum(v, 1 - v) * h
    save("robot-arm", shade(worn(shade(image, relief(bolts * 0.6 + joint * 0.5, 1.0)), 520, w, h), 0.62 + 0.38 * step(edge, 0, 26)))

    image = shade(flat((0.20, 0.21, 0.24), w, h), 0.85 + noise(530, 1.2, w, h) * 0.3)
    slots = drawn(lambda d: [d.rounded_rectangle((w * 2 * (0.30 + i * 0.07), h * 2 * 0.36, w * 2 * (0.335 + i * 0.07), h * 2 * 0.64), 16, fill=255) for i in range(7)], w, h, 1.0)
    image = mix(image, (0.03, 0.03, 0.04), slots)
    for at in (0.10, 0.90):
        image = mix(image, (0.95, 0.52, 0.14), (1 - step(np.abs(u - at), 0.014, 0.016)) * 0.9)
    lines = plates(h, w, ((False, 0.22, 0.0, 1.0), (False, 0.80, 0.0, 1.0), (True, 0.22, 0.0, 1.0), (True, 0.84, 0.0, 1.0)))
    rubbed = step(noise(531, 1.1, w, h), 0.62, 0.75) * 0.35
    save("robot-gun", shade(mix(image, (0.55, 0.57, 0.60), rubbed), (0.5 + 0.5 * lines) * relief(lines * 0.6 - slots * 0.6, 1.0)))

    # 上と下の面・肩 : 無地の塗装
    save("robot-plain", worn(flat((0.86, 0.84, 0.79)), 540, N, N))


def make_robot_gate():
    """門番の胴 : 警備ロボットの胴に、太い黒の山形を重ねる。色はシーンで黄に塗る（先に make_robot が要る）"""
    image = np.asarray(Image.open(TEXTURE / "robot-body.jpg")).astype(float) / 255
    h, w = image.shape[:2]
    y, x = np.mgrid[0:h, 0:w]
    u, v = x / w, y / h
    stripe = ((v * h - np.abs(u - 0.5) * w * 0.9) / (w * 0.42) % 1 < 0.5) * 1.0
    where = (1 - step(v, 0.355, 0.36)) + step(v, 0.66, 0.665)
    save("robot-body-gate", mix(image, (0.07, 0.07, 0.08), stripe * where * (0.80 + 0.20 * step(noise(550, 1.3, w, h), 0.35, 0.5))))


# ---------------------------------------------------------------- 触れると音が鳴る物（空き缶・植木鉢）

def write_model(name, faces):
    """faces : 外から見て左回りの面。頂点は（位置・法線・UV）。Y が上。読み込むと Z の符号が反対になる（ゲームは左手系）"""
    v, vn, vt, f = [], [], [], []
    for face in faces:
        row = []
        for p, n, uv in face:
            v.append("v %.5f %.5f %.5f" % tuple(p))
            vn.append("vn %.5f %.5f %.5f" % tuple(n))
            vt.append("vt %.5f %.5f" % tuple(uv))
            row.append(f"{len(v)}/{len(v)}/{len(v)}")
        f.append("f " + " ".join(row))
    (MODEL / f"{name}.obj").write_text("\n".join([f"o {name}"] + v + vt + vn + f) + "\n", encoding="ascii", newline="\n")
    print(f"モデルを書いた : {name}.obj（面 {len(f)}）")


def lathe(profile, sides=20):
    """縦の軸のまわりに回した形。profile : 下（外側）から順に（半径・高さ・UV の v）。面の向きは、輪郭の進む向きの右が外"""
    faces = []
    for (r0, y0, v0), (r1, y1, v1) in zip(profile, profile[1:]):
        length = np.hypot(r1 - r0, y1 - y0)
        nr, ny = (y1 - y0) / length, -(r1 - r0) / length
        for i in range(sides):
            a, b = 2 * np.pi * i / sides, 2 * np.pi * (i + 1) / sides
            def at(r, y, t, vv, u):
                return (r * np.sin(t), y, r * np.cos(t)), (nr * np.sin(t), ny, nr * np.cos(t)), (u, vv)
            u0, u1 = i / sides, (i + 1) / sides
            quad = [at(r0, y0, a, v0, u0), at(r0, y0, b, v0, u1), at(r1, y1, b, v1, u1), at(r1, y1, a, v1, u0)]
            faces.append([q for k, q in enumerate(quad) if not (r0 == 0 and k == 1) and not (r1 == 0 and k == 2)])
    return faces


def make_props():
    """空き缶・植木鉢・草・かけら（1 辺 1 の大きさで作り、使う側が伸ばす）"""
    # 空き缶 : 横倒し（軸は X）、原点は真ん中。v の下半分が胴の絵、上半分がふた
    can = lathe([(0, -0.5, 0.52), (0.40, -0.47, 0.70), (0.44, -0.5, 0.74), (0.5, -0.42, 0.02), (0.5, 0.42, 0.48), (0.44, 0.5, 0.74), (0.40, 0.47, 0.70), (0, 0.47, 0.52)])
    write_model("chase-can", [[((p[1], -p[0], p[2]), (n[1], -n[0], n[2]), uv) for p, n, uv in face] for face in can])
    # 植木鉢 : 底が原点。口の縁が太く、中に土が見える
    write_model("chase-pot", lathe([(0, 0, 0.03), (0.33, 0, 0.05), (0.42, 0.74, 0.50), (0.5, 0.74, 0.52), (0.5, 1.0, 0.66), (0.43, 1.0, 0.70), (0.41, 0.88, 0.74), (0, 0.90, 0.99)]))
    # 草 : 根元から広がる細長い葉。どちらからも見えるよう、裏の面も作る
    leaves = []
    rng = np.random.default_rng(900)
    for i in range(17):
        t = 2 * np.pi * i / 17 + rng.uniform(-0.2, 0.2)
        spread, height, width = rng.uniform(0.18, 0.5), rng.uniform(0.6, 1.0), rng.uniform(0.045, 0.07)
        out, side = np.array([np.sin(t), 0, np.cos(t)]), np.array([np.cos(t), 0, -np.sin(t)])
        steps = 4
        row = []
        for k in range(steps + 1):
            s = k / steps
            center = out * (0.05 + spread * s ** 1.6) + np.array([0, height * (s - 0.35 * s ** 3), 0])
            half = width * np.sin(np.pi * (0.15 + 0.85 * s)) + 0.002
            row.append((center - side * half, center + side * half, s))
        n = out * 0.5 + np.array([0, 0.86, 0])
        for (a0, b0, s0), (a1, b1, s1) in zip(row, row[1:]):
            quad = [(a0, n, (0, s0)), (b0, n, (1, s0)), (b1, n, (1, s1)), (a1, n, (0, s1))]
            leaves += [quad, [(p, m * 0.8, uv) for p, m, uv in reversed(quad)]]
    write_model("chase-plant", leaves)
    # かけら : 鉢の胴の一部。厚みのある、欠けた三角
    top = [np.array(p) for p in ((-0.5, 0.12, -0.35), (0.10, 0.20, 0.5), (0.5, 0.10, -0.2), (0.0, 0.16, -0.5))]
    low = [p - np.array([0, 0.12, 0]) for p in top]
    uvs = [(0.1, 0.15), (0.2, 0.4), (0.3, 0.15), (0.2, 0.1)]
    faces = [[(p, (0, 1, 0), uv) for p, uv in zip(top, uvs)], [(p, (0, -1, 0), uv) for p, uv in reversed(list(zip(low, uvs)))]]
    for i in range(4):
        j = (i + 1) % 4
        e = top[j] - top[i]
        n = np.cross(np.array([0, 1.0, 0]), e)
        n = -n / np.linalg.norm(n)
        faces.append([(low[i], n, uvs[i]), (low[j], n, uvs[j]), (top[j], n, uvs[j]), (top[i], n, uvs[i])])
    write_model("chase-shard", faces)

    # 絵。画像の上が v = 1。小さい物なので 512
    n = 512
    y, x = np.mgrid[0:n, 0:n] / n
    v = 1 - y
    # 空き缶 : 朱色の胴に、白い帯と丸。ふたは磨いた鉄
    image = shade(flat((0.88, 0.16, 0.08), n, n), 0.88 + noise(901, 1.2, n, n) * 0.24)
    image = mix(image, (0.96, 0.92, 0.80), step(0.030 - np.abs(v - 0.13), 0, 0.004) + step(0.030 - np.abs(v - 0.37), 0, 0.004))
    for cx in (0.25, 0.75):
        image = mix(image, (0.98, 0.78, 0.16), 1 - step(np.hypot((x - cx) * 1.9, (v - 0.25) * 1.7), 0.10, 0.108))
    scratch = step(np.abs(noise(902, 1.4, n, n) - 0.5), 0.006, 0) * step(noise(903, 1.7, n, n), 0.45, 0.6)
    image = mix(image, (0.80, 0.82, 0.85), scratch * 0.8)
    lid = flat((0.74, 0.76, 0.80), n, n) * (0.75 + 0.35 * np.abs(np.sin(x * np.pi * 6)))[..., None]
    lid = shade(lid, 0.55 + 0.45 * step(np.abs(v - 0.70), 0.004, 0.02))
    save("can", image * (v < 0.5)[..., None] + lid * (v >= 0.5)[..., None])
    # 植木鉢 : 素焼き。白く粉をふき、口の縁の下が暗い。v が 0.74 より上は土
    image = shade(flat((0.83, 0.38, 0.20), n, n), 0.80 + noise(910, 1.3, n, n) * 0.40)
    image = mix(image, (0.90, 0.72, 0.60), step(noise(911, 1.6, n, n), 0.52, 0.75) * 0.55)
    image = shade(image, (1 - 0.45 * (1 - step(np.abs(v - 0.51), 0, 0.05))) * (0.75 + 0.25 * step(v, 0.02, 0.15)))
    soil = shade(flat((0.20, 0.13, 0.08), n, n), 0.6 + noise(912, 0.5, n, n) * 0.9)
    save("pot", image * (v < 0.74)[..., None] + soil * (v >= 0.74)[..., None])
    image = shade(flat((0.22, 0.52, 0.16), n, n), (0.55 + 0.6 * v) * (0.85 + noise(913, 1.0, n, n) * 0.3))
    save("leaf", mix(image, (0.62, 0.80, 0.38), (1 - step(np.abs(x - 0.5), 0.01, 0.05)) * 0.7))


def make_bottle():
    """瓶（棚の上に立ち、石を当てると割れる）。底が原点。かけらは chase-shard を同じ絵で使う"""
    write_model("chase-bottle", lathe([(0, 0, 0.0), (0.44, 0, 0.02), (0.5, 0.05, 0.06), (0.5, 0.52, 0.50), (0.40, 0.64, 0.60), (0.19, 0.76, 0.70), (0.17, 0.92, 0.86), (0.23, 0.93, 0.88), (0.23, 1.0, 0.96), (0.12, 1.0, 0.99), (0, 0.97, 1.0)]))
    n = 512
    y, x = np.mgrid[0:n, 0:n] / n
    v = 1 - y
    # 日が透けたような明るい緑のガラス。縦の細い光と、胴の色あせた紙
    image = shade(flat((0.20, 0.74, 0.42), n, n), 0.80 + 0.35 * np.sin(x * np.pi * 4) ** 2)
    for cx, w in ((0.12, 0.020), (0.37, 0.012), (0.62, 0.020), (0.87, 0.012)):
        image = mix(image, (0.90, 1.0, 0.92), (1 - step(np.abs(x - cx), w * 0.5, w)) * step(v, 0.05, 0.10) * (1 - step(v, 0.82, 0.88)))
    label = step(v, 0.17, 0.175) * (1 - step(v, 0.40, 0.405))
    paper = shade(flat((0.95, 0.88, 0.66), n, n), 0.88 + noise(1601, 1.2, n, n) * 0.2)
    paper = mix(paper, (0.82, 0.20, 0.14), step(0.018 - np.abs(v - 0.205), 0, 0.004) + step(0.018 - np.abs(v - 0.37), 0, 0.004))
    image = image * (1 - label[..., None]) + paper * label[..., None]
    save("bottle", image)


def make_gem():
    """盗む品物の宝石（空の色のブリリアントカット）。下のとがった先が y = 0.08、上の平らな面が y = 0.86。
    面ごとに明るさの違うますを貼り、回ると、きらきらと明るさが入れ替わる"""
    def ring(radius, y, shift):
        return [np.array((radius * np.sin(t), y, radius * np.cos(t))) for t in (np.arange(8) + shift) * np.pi / 4]

    table, waist, middle, tip = ring(0.29, 0.86, 0.5), ring(0.50, 0.62, 0.0), ring(0.27, 0.34, 0.5), np.array((0.0, 0.08, 0.0))
    cells, faces = 8, []

    def add(cell, *points):
        n = np.cross(points[1] - points[0], points[2] - points[0])
        n = n / np.linalg.norm(n)
        if np.dot(n, sum(points) / len(points) - np.array((0.0, 0.5, 0.0))) < 0:    # 外から見て左回りにそろえる
            points, n = points[::-1], -n
        corners = ((0.1, 0.1), (0.9, 0.1), (0.9, 0.9), (0.1, 0.9))
        faces.append([(q, n, ((cell % cells + corners[i % 4][0]) / cells, (cell // cells + corners[i % 4][1]) / cells)) for i, q in enumerate(points)])

    for i in range(8):
        j = (i + 1) % 8
        add(0, np.array((0.0, 0.86, 0.0)), table[i], table[j])
        add(8 + i, waist[i], waist[j], table[i])                # 上の、下向きの三角
        add(16 + i, table[i], waist[j], table[j])               # 上の、上向きの三角
        add(24 + i, waist[j], waist[i], middle[i])              # 下の、上の段
        add(32 + i, middle[i], middle[j], waist[j])
        add(40 + i, middle[j], middle[i], tip)                  # 先へ集まる面
    write_model("chase-gem", faces)

    n = 512
    y, x = np.mgrid[0:n, 0:n] / n
    v = 1 - y
    u_in, v_in = (x * cells) % 1, (v * cells) % 1
    cell = np.floor(v * cells).astype(int) * cells + np.floor(x * cells).astype(int)
    level = np.random.default_rng(1701).permutation(np.linspace(0, 1, cells * cells))[np.clip(cell, 0, cells * cells - 1)]
    level = np.where(cell == 0, 0.86, level) + (u_in + v_in - 1) * 0.22    # 面の中でも、わずかに明るさが流れる
    image = flat((0.03, 0.30, 0.78), n, n)
    image = mix(image, (0.10, 0.62, 1.0), step(level, 0.15, 0.55))
    image = mix(image, (0.45, 0.88, 1.0), step(level, 0.55, 0.85))
    image = mix(image, (1.0, 1.0, 1.0), step(level, 0.86, 1.0))
    save("gem", image)


def make_bottle_sounds():
    """瓶が割れる : 硬く鋭い「パリン」→ 高く澄んだかけらが、はねて散る。素焼きの鉢より高く、余韻が長い"""
    out = np.zeros(int(RATE * 1.5))
    t = t_(0.30)
    put(out, 0.0, np.tanh((hiss(0.30, 1610, 2500, 15000) * np.exp(-t * 42) * 1.6 + ringing(t, ((1850, 26, 0.7), (3120, 32, 0.6), (4870, 38, 0.5), (7300, 48, 0.3)))) * 1.6))
    rng = np.random.default_rng(1611)
    for i in range(38):
        at = 0.01 + rng.random() ** 1.9 * 1.0
        f = rng.uniform(2800, 7600)
        put(out, at, ringing(t_(0.22), ((f, 26, 0.7), (f * 1.52, 36, 0.4), (f * 2.17, 50, 0.2))) * rng.uniform(0.06, 0.34) * (1.15 - at))
    write_sound("chase-bottle-break", out, 0.95)


def tinny(seconds, seed, pitch, decay, body=1.0):
    """薄い空き缶の響き : 高くて短い、わずかに濁った金属音"""
    t = t_(seconds)
    ring = ringing(t, ((pitch, decay, 0.7), (pitch * 1.47, decay * 1.2, 0.55), (pitch * 2.09, decay * 1.5, 0.45), (pitch * 2.91, decay * 1.9, 0.35), (pitch * 4.3, decay * 2.6, 0.2)))
    return ring + ringing(t, ((pitch * 0.36, decay * 1.6, 0.6 * body),)) + hiss(seconds, seed, 2500, 11000) * np.exp(-t * 170) * 0.9


def make_noise_props():
    """空き缶（蹴る・当たる・転がる・拾う・投げる）と、植木鉢（傾く・割れる）"""
    out = np.zeros(int(RATE * 0.55))
    put(out, 0.0, tinny(0.26, 920, 1240, 24, 1.4))
    put(out, 0.12, tinny(0.18, 921, 1390, 34) * 0.45)
    put(out, 0.21, tinny(0.18, 922, 1180, 36) * 0.3)
    write_sound("chase-can-kick", out, 0.8)

    out = np.zeros(int(RATE * 0.75))
    for at, gain, pitch in ((0.0, 1.0, 1120), (0.13, 0.55, 1290), (0.22, 0.35, 1210), (0.29, 0.2, 1340)):
        put(out, at, tinny(0.34, 925 + int(at * 100), pitch, 17 + at * 40, 1.6) * gain)
    write_sound("chase-can-hit", out, 0.9)

    out = np.zeros(int(RATE * 0.62))
    rng = np.random.default_rng(930)
    t = t_(0.6)
    put(out, 0.0, (hiss(0.6, 931, 900, 5200) * (0.35 + 0.65 * np.abs(np.sin(2 * np.pi * 7.5 * t))) * 0.35) * np.hanning(len(t)) ** 0.4)
    for i in range(9):
        put(out, 0.02 + i * 0.062 + rng.uniform(0, 0.02), tinny(0.07, 932 + i, 980 + rng.uniform(-90, 120), 60, 0.8) * rng.uniform(0.12, 0.35))
    write_sound("chase-can-roll", out, 0.5)

    out = np.zeros(int(RATE * 0.22))
    put(out, 0.0, hiss(0.05, 945, 700, 3500) * np.hanning(int(RATE * 0.05)) * 0.5)
    put(out, 0.04, tinny(0.16, 946, 1500, 60, 0.6) * 0.5)
    write_sound("chase-can-pick", out, 0.4)

    t = t_(0.30)
    write_sound("chase-can-throw", hiss(0.30, 950, 500, 3800) * np.sin(np.pi * np.minimum(1, t / 0.22)) ** 2 * (t < 0.22), 0.5)

    # 植木鉢 : 底がこすれて傾く
    out = np.zeros(int(RATE * 0.34))
    put(out, 0.0, rustle(0.24, 955, 500, 3200, 90) * np.hanning(int(RATE * 0.24)))
    put(out, 0.18, ringing(t_(0.14), ((520, 45, 0.6), (930, 60, 0.4))))
    write_sound("chase-pot-tip", out, 0.6)

    # 割れる : 鈍い衝撃 → 素焼きが砕ける → かけらと土が散る
    out = np.zeros(int(RATE * 1.25))
    put(out, 0.0, np.tanh((thud(0.22, 210, 85, 45, 22) * 1.2 + hiss(0.22, 960, 600, 8000) * np.exp(-t_(0.22) * 32) * 1.3) * 2.0))
    rng = np.random.default_rng(961)
    for i in range(30):
        at = 0.005 + rng.random() ** 2.2 * 0.75
        f = rng.uniform(1500, 4200)
        put(out, at, (ringing(t_(0.10), ((f, 55, 0.7), (f * 1.63, 75, 0.45), (f * 2.4, 95, 0.25))) + hiss(0.10, 970 + i, 2500, 9000) * np.exp(-t_(0.10) * 130) * 0.5) * rng.uniform(0.12, 0.55) * (1 - at))
    put(out, 0.08, rustle(0.75, 962, 400, 4200, 120) * np.exp(-t_(0.75) * 4.5) * 0.45)
    write_sound("chase-pot-break", out, 0.95)


# ---------------------------------------------------------------- 投げる物・パチンコ・背中のスイッチ・鐘・滑車

def sphere(rows=8, sides=12, radius=0.5, bump=None):
    """球（中心が原点）。bump( 向き ) で、向きごとの半径の割合を変えられる"""
    faces = []
    def at(i, j):
        a, b = np.pi * i / rows, 2 * np.pi * j / sides
        n = np.array([np.sin(a) * np.sin(b), np.cos(a), np.sin(a) * np.cos(b)])
        r = radius * (bump(np.array([np.sin(a) * np.sin(b % (2 * np.pi)), np.cos(a), np.sin(a) * np.cos(b)])) if bump else 1.0)
        return n * r, n, (j / sides, 1 - i / rows)
    for i in range(rows):
        for j in range(sides):
            quad = [at(i + 1, j), at(i + 1, j + 1), at(i, j + 1), at(i, j)]
            faces.append([q for k, q in enumerate(quad) if not (i == rows - 1 and k == 1) and not (i == 0 and k == 2)])
    return faces


def tube(points, radii, sides=10, v0=0.0, v1=1.0):
    """点の列を通る管（両端は閉じる）"""
    points = [np.array(p, float) for p in points]
    rings = []
    for i, p in enumerate(points):
        d = points[min(i + 1, len(points) - 1)] - points[max(i - 1, 0)]
        d /= np.linalg.norm(d)
        x = np.cross(d, (0.0, 0.0, 1.0) if abs(d[2]) < 0.9 else (0.0, 1.0, 0.0))
        x /= np.linalg.norm(x)
        y = np.cross(d, x)
        v = v0 + (v1 - v0) * i / (len(points) - 1)
        rings.append(([(p + (x * np.cos(t) + y * np.sin(t)) * radii[i], x * np.cos(t) + y * np.sin(t), (k / sides, v)) for k, t in enumerate(np.linspace(0, 2 * np.pi, sides + 1))], p, d, v))
    faces = []
    for (a, *_), (b, *_) in zip(rings, rings[1:]):
        for k in range(sides):
            faces.append([a[k], a[k + 1], b[k + 1], b[k]])
    for (ring, p, d, v), sign in ((rings[0], -1), (rings[-1], 1)):
        for k in range(sides):
            tri = [(p, d * sign, (0.5, v)), (ring[k][0], d * sign, ring[k][2]), (ring[k + 1][0], d * sign, ring[k + 1][2])]
            faces.append(tri if sign > 0 else tri[::-1])
    return faces


def torus(ring, thick, sides=28, around=8, flat_y=1.0):
    """横に寝た輪（中心が原点、輪の軸が Y）"""
    faces = []
    def at(i, j):
        a, b = 2 * np.pi * i / sides, 2 * np.pi * j / around
        out = np.array([np.sin(a), 0, np.cos(a)])
        n = out * np.cos(b) + np.array([0, np.sin(b), 0])
        return out * (ring + thick * np.cos(b)) + np.array([0, thick * flat_y * np.sin(b), 0]), n, (i / sides * 4, j / around)
    for i in range(sides):
        for j in range(around):
            faces.append([at(i, j), at(i + 1, j), at(i + 1, j + 1), at(i, j + 1)])
    return faces


def make_gear():
    """石・煙玉・ネズミ花火・パチンコ・背中のスイッチ・鐘・滑車と、飛ぶ道の印（粒・輪）の形と絵"""
    rng = np.random.default_rng(1200)
    lumps = [(v / np.linalg.norm(v), rng.uniform(-0.22, 0.12)) for v in rng.normal(size=(14, 3))]
    write_model("chase-stone", [[((p[0], p[1] * 0.72, p[2]), n, uv) for p, n, uv in f] for f in sphere(9, 14, 0.5, lambda d: 1 + sum(g * max(0.0, float(d @ c)) ** 6 for c, g in lumps))])
    fuse = tube([(0, 0.46, 0), (0.05, 0.62, 0.02), (0.16, 0.74, 0.03)], (0.045, 0.045, 0.03), 8, 0.96, 1.0)
    write_model("chase-smoke-ball", sphere(10, 16) + fuse)
    # ネズミ花火 : 紙の管を 1 周巻いて、端を外へ突き出させた「6」の形。先に導火線が付く
    ring = [(0.27 * np.sin(a), 0.17 * (a / (2 * np.pi)) ** 3, 0.27 * np.cos(a)) for a in np.linspace(0, 2 * np.pi, 29)]
    tail = [(0.12, 0.17, 0.275), (0.26, 0.17, 0.30), (0.40, 0.16, 0.345), (0.54, 0.14, 0.41)]
    fuse = [(0.54, 0.14, 0.41), (0.62, 0.17, 0.46), (0.70, 0.24, 0.49), (0.74, 0.33, 0.49)]
    write_model("chase-rat-firework", tube(ring + tail, [0.092] * (len(ring) + len(tail)), 12, 0.0, 3.0) + tube(fuse, (0.028, 0.026, 0.024, 0.015), 8, 0.30, 0.34))
    write_model("chase-slingshot", tube([(0, -0.5, 0.0), (0, -0.25, 0.01), (0, 0.0, 0)], (0.075, 0.062, 0.07), 12) + tube([(0, -0.03, 0), (-0.13, 0.12, 0), (-0.24, 0.30, 0), (-0.25, 0.48, 0)], (0.065, 0.055, 0.05, 0.052), 12) + tube([(0, -0.03, 0), (0.13, 0.12, 0), (0.24, 0.30, 0), (0.25, 0.48, 0)], (0.065, 0.055, 0.05, 0.052), 12))
    # 背中のスイッチ : 丸い押しボタン。ゲームの中では、奥（z = 0）から手前（-z）へ出っ張る（ファイルの中では +z）
    button = lathe([(0.5, 0, 0.1), (0.5, 0.62, 0.4), (0.44, 0.82, 0.5), (0.28, 0.95, 0.7), (0, 1.0, 1.0)], 24)
    write_model("chase-button", [[((p[0], -p[2], p[1]), (n[0], -n[2], n[1]), uv) for p, n, uv in f] for f in button])
    # 鐘 : つり下げる所が原点
    write_model("chase-bell", lathe([(0, -0.92, 0.0), (0.42, -0.92, 0.1), (0.50, -1.0, 0.16), (0.47, -0.82, 0.3), (0.34, -0.50, 0.55), (0.29, -0.22, 0.75), (0.17, -0.08, 0.9), (0, -0.04, 1.0)], 24) + sphere(6, 10, 0.10) + [[((p[0], p[1] - 1.0, p[2]), n, uv) for p, n, uv in f] for f in sphere(6, 10, 0.11)])

    n = 256
    y, x = np.mgrid[0:n, 0:n] / n
    v = 1 - y
    image = shade(flat((0.56, 0.55, 0.53), n, n), 0.6 + noise(1210, 1.1, n, n) * 0.85)
    save("stone", mix(image, (0.80, 0.78, 0.72), step(noise(1211, 1.5, n, n), 0.62, 0.78) * 0.6))
    image = shade(flat((0.30, 0.38, 0.34), n, n), 0.8 + noise(1212, 1.2, n, n) * 0.4)    # 煙玉 : 灰緑の紙玉に、白い帯
    image = mix(image, (0.92, 0.90, 0.80), step(0.07 - np.abs(v - 0.5), 0, 0.01))
    save("smoke-ball", mix(image, (0.85, 0.72, 0.45), step(v, 0.955, 0.965)))
    stripe = step(np.abs((x * 3 + v) % 1.0 - 0.5), 0.27, 0.29)                              # ネズミ花火 : 赤い紙に、金の斜め帯
    image = mix(shade(flat((0.90, 0.14, 0.10), n, n), 0.85 + noise(1213, 1.2, n, n) * 0.3), (1.0, 0.80, 0.22), stripe)
    save("rat-firework", image)
    grain = np.abs(np.sin((v * 5 + noise(1214, 1.5, n, n) * 2.2) * np.pi * 3))
    save("sling-wood", shade(flat((0.66, 0.40, 0.20), n, n), 0.72 + grain * 0.35 + noise(1215, 0.9, n, n) * 0.15))
    save("brass", shade(flat((0.86, 0.62, 0.22), n, n), 0.70 + noise(1216, 1.4, n, n) * 0.55) * (1 - 0.35 * step(noise(1217, 1.6, n, n), 0.60, 0.80))[..., None])
    n = 512
    y, x = np.mgrid[0:n, 0:n] / n
    hazard = step(np.abs(((x + y) * 5) % 1.0 - 0.5), 0.24, 0.26)                            # スイッチの台 : 黄と黒の縞。遠くからでも背中と分かる
    r = np.hypot(x - 0.5, y - 0.5)
    image = mix(flat((0.10, 0.10, 0.11), n, n), (1.0, 0.80, 0.06), hazard)
    image = mix(image, (0.90, 0.92, 0.95), 1 - step(r, 0.455, 0.465))
    image = mix(image, (0.20, 0.20, 0.23), 1 - step(r, 0.405, 0.415))
    save("switch-plate", shade(image, 0.85 + noise(1218, 1.3, n, n) * 0.3))

    # 火花 : 細い筋・星・丸い粒。どれも白く光り、縁だけ透ける
    tile = 128
    yy, xx = np.mgrid[0:tile, 0:tile] / (tile / 2) - 1 + 1 / tile
    r = np.hypot(xx, yy)
    dots_ = [np.exp(-(xx * 9) ** 2 - (yy * 1.6) ** 2 * 2), np.exp(-r * 7) + np.exp(-(np.abs(xx) * 26 + np.abs(yy) * 3)) + np.exp(-(np.abs(yy) * 26 + np.abs(xx) * 3)), np.exp(-(r * 3.2) ** 2), np.exp(-(xx * 6) ** 2 - ((yy + 0.2) * 1.5) ** 2 * 2)]
    sheet = np.ones((tile * 2, tile * 2, 4))
    for i, d in enumerate(dots_):
        sheet[(i // 2) * tile:(i // 2 + 1) * tile, (i % 2) * tile:(i % 2 + 1) * tile, 3] = np.clip(d * 1.4, 0, 1) * (1 - step(r, 0.8, 0.98))
    Image.fromarray((np.clip(sheet, 0, 1) * 255 + 0.5).astype(np.uint8), "RGBA").save(TEXTURE / "spark.png", optimize=True)
    print("画像を書いた : spark.png")


def make_umbrella():
    """傘（実寸 m、持ち手が原点）。布は内と外の 2 枚、骨と受け骨・ろくろ、棒と曲がった持ち手。
    絵の v の帯 : 0〜0.42 布の内側、0.44〜0.86 布の外側、0.88〜0.93 鋼、0.95〜1 木"""
    ribs, rows, columns, radius, top, drop = 8, 8, 6, 0.80, 0.90, 0.32

    def cloth(s, a):    # s : 頂点 0 〜 縁 1、a : 骨の番号で数えた角度
        k = a % 1.0
        bow = np.sin(np.pi * k) ** 2                  # 骨と骨の間は、内へ張って、縁が上がる
        r, t = radius * s * (1 - 0.09 * bow * s), 2 * np.pi * a / ribs
        return np.array([r * np.sin(t), top - drop * s ** 1.9 + 0.035 * bow * s * s, r * np.cos(t)])

    canopy = []
    for sector in range(ribs):
        for i in range(rows):
            for j in range(columns):
                def at(ii, jj, is_inner):
                    s, a = ii / rows, sector + jj / columns
                    d = 1e-3
                    n = np.cross(cloth(s + d, a) - cloth(max(s - d, 0), a), cloth(max(s, 0.02), a + d) - cloth(max(s, 0.02), a - d))
                    n = n / np.linalg.norm(n)
                    n = n if n[1] > 0 else -n
                    v = (0.02 if is_inner else 0.46) + 0.38 * (1 - s)
                    return (cloth(s, a) - n * (0.004 if is_inner else 0), -n if is_inner else n, ((sector % 2 + jj / columns) / 2, v))
                for is_inner in (False, True):
                    quad = [at(i + 1, j, is_inner), at(i + 1, j + 1, is_inner), at(i, j + 1, is_inner), at(i, j, is_inner)]
                    face = [q for k, q in enumerate(quad) if not (i == 0 and k == 2)]
                    canopy.append(face[::-1] if is_inner else face)
    steel = (0.895, 0.915)
    for a in range(ribs):
        canopy += tube([cloth(s, a) - np.array([0, 0.012, 0]) for s in (0.03, 0.25, 0.5, 0.75, 1.02)], (0.007, 0.007, 0.006, 0.006, 0.005), 6, *steel)
        t = 2 * np.pi * a / ribs
        canopy += tube([(0.02 * np.sin(t), top - 0.27, 0.02 * np.cos(t)), cloth(0.5, a) - np.array([0, 0.018, 0])], (0.0055, 0.0055), 6, *steel)    # 受け骨
    write_model("chase-umbrella-canopy", canopy)
    hook = [(0.075 - 0.075 * np.cos(t), -0.06 - 0.075 * np.sin(t), 0) for t in np.linspace(0, np.pi * 0.95, 9)]
    shaft = tube([(0, 0.05, 0), (0, top + 0.07, 0)], (0.0085, 0.0085), 10, *steel) + tube([(0, top - 0.31, 0), (0, top - 0.25, 0)], (0.02, 0.02), 12, *steel)
    write_model("chase-umbrella-shaft", shaft + tube([(0, 0.08, 0)] + hook, [0.016] * 10, 12, 0.965, 0.985))

    n = 1024
    y, x = np.mgrid[0:n, 0:n] / n
    v = 1 - y
    u = (x * 2) % 1.0
    weave = 0.94 + 0.06 * np.sin(x * n * np.pi / 2) * np.sin(y * n * np.pi / 2)
    fold = 1 - 0.20 * np.exp(-np.minimum(u, 1 - u) * 14)                       # 骨に寄るひだ
    wrinkle = 0.90 + 0.20 * noise(1500, 1.6, n, n)
    inner = np.where((x < 0.5)[..., None], np.array((1.0, 0.42, 0.28)), np.array((1.0, 0.80, 0.58)))    # 内側 : 光が透けて明るい。朱と生成りの交互
    outer = np.where((x < 0.5)[..., None], np.array((0.86, 0.13, 0.10)), np.array((0.93, 0.86, 0.72)))
    s_in, s_out = 1 - (v - 0.02) / 0.38, 1 - (v - 0.46) / 0.38
    image = np.where((v < 0.43)[..., None], inner, outer)
    image = shade(image, weave * fold * wrinkle)
    for s in (s_in, s_out):
        image = shade(image, 1 - 0.45 * ((s > 0.955) & (s < 0.965)))              # 縁の縫い目
        image = shade(image, 1 - 0.30 * (step(s, 0.97, 0.975) * (s < 1.02)))      # 折り返した縁
    seam = (np.minimum(u, 1 - u) < 0.012) & (v < 0.86)
    image = mix(image, (0.45, 0.10, 0.08), seam * 0.7)
    image = np.where((v > 0.87)[..., None], np.array((0.62, 0.66, 0.72)), image)
    image = np.where((v > 0.94)[..., None], shade(flat((0.42, 0.22, 0.10), n, n), 0.7 + noise(1501, 1.2, n, n) * 0.6), image)
    save("umbrella", image)


def make_gear_sounds():
    """パチンコ（引く・放つ・石が当たる・ロボットの体に当たる）、ネズミ花火、鐘、滑車"""
    # 引く : ゴムが伸びてきしむ。高さが上がっていく
    t = t_(0.95)
    out = sweep(150 + 260 * (t / 0.95) ** 1.3 + 18 * np.sin(2 * np.pi * 27 * t)) * rustle(0.95, 1300, 200, 2200, 90) * 1.4 + hiss(0.95, 1302, 600, 3000) * 0.10
    write_sound("chase-sling-pull", out * step(t, 0, 0.08), 0.42)
    # 放つ : ゴムが戻って「パチン」、石が風を切る
    out = np.zeros(int(RATE * 0.42))
    put(out, 0.0, ringing(t_(0.2), ((310, 30, 0.9), (742, 42, 0.5))) * (1 + 0.6 * np.sin(2 * np.pi * 70 * t_(0.2))) + hiss(0.2, 1305, 1200, 8000) * np.exp(-t_(0.2) * 95))
    put(out, 0.02, hiss(0.34, 1306, 900, 5200) * np.exp(-t_(0.34) * 11) * 0.4)
    write_sound("chase-sling-shot", out, 0.75)
    out = np.zeros(int(RATE * 0.30))
    put(out, 0.0, ringing(t_(0.16), ((1650, 60, 0.6), (2480, 80, 0.4), (610, 45, 0.5))) + hiss(0.16, 1308, 1500, 9000) * np.exp(-t_(0.16) * 150))
    put(out, 0.10, ringing(t_(0.12), ((1830, 75, 0.25),)))
    write_sound("chase-stone-hit", out, 0.7)
    out = np.zeros(int(RATE * 0.16))
    put(out, 0.0, rustle(0.08, 1310, 700, 3200, 90) * 0.6)
    put(out, 0.05, ringing(t_(0.10), ((1450, 85, 0.6),)) * 0.7)
    write_sound("chase-stone-pick", out, 0.35)
    # 体に当たって、はじかれた
    write_sound("chase-robot-clang", ringing(t_(0.6), ((386, 9, 0.8), (871, 12, 0.6), (1624, 16, 0.45), (2950, 25, 0.25))) + hiss(0.6, 1312, 1200, 8000) * np.exp(-t_(0.6) * 110), 0.85)
    # 背中のスイッチが押された
    out = np.zeros(int(RATE * 0.5))
    put(out, 0.0, click(1314, 900, 0.08) * 1.2 + thud(0.08, 260, 110, 50, 40))
    put(out, 0.09, click(1315, 1350, 0.06))
    t = t_(0.34)
    put(out, 0.12, (np.sin(2 * np.pi * 880 * t) * (t < 0.12) + np.sin(2 * np.pi * 587 * t) * (t >= 0.12)) * 0.4 * np.exp(-t * 4))
    write_sound("chase-switch", out, 0.85)

    # ネズミ花火 : 「シュルシュルシュル」と回りながら鳴き、最後に「パン！」（3 秒）
    out = np.zeros(int(RATE * 3.7))
    t = t_(3.0)
    turn = 9 + 7 * np.minimum(1, t / 1.2)
    phase = np.cumsum(turn) / RATE
    whirl = 0.5 + 0.5 * np.sin(2 * np.pi * phase)
    squeal = sweep(1500 + 900 * whirl + 500 * np.sin(2 * np.pi * 1.3 * t) + 300 * t)
    put(out, 0.0, (hiss(3.0, 1320, 1800, 11000) * (0.35 + 0.65 * whirl) + squeal * 0.35 * whirl) * step(t, 0, 0.12) * (0.75 + 0.25 * step(t, 2.2, 2.9)))
    rng = np.random.default_rng(1321)
    for i in range(70):
        put(out, rng.uniform(0.05, 2.95), hiss(0.012, 1330 + i, 3000, 11000) * np.exp(-t_(0.012) * 320) * rng.uniform(0.3, 0.9))
    bang = np.tanh((thud(0.5, 260, 55, 28, 12) * 1.3 + hiss(0.5, 1322, 200, 8000) * np.exp(-t_(0.5) * 26)) * 2.8)
    put(out, 3.0, bang * 1.9)
    for at, gain in ((3.10, 0.45), (3.21, 0.28), (3.36, 0.15)):
        put(out, at, band(bang, 90, 1900) * gain)
    write_sound("chase-rat-firework", out, 0.95)

    make_bells()

    # 滑車 : 綱の上を車が走る。ちょうど 1 秒で繰り返す
    t = t_(1.0)
    out = loop_noise(1.0, 1350, 500, 4200) * (0.65 + 0.35 * np.sin(2 * np.pi * 24 * t)) + sum(np.sin(2 * np.pi * 92 * k * t + k) / k for k in range(1, 9)) * 0.22 + np.sin(2 * np.pi * 1180 * t) * (0.5 + 0.5 * np.sin(2 * np.pi * 24 * t)) * 0.12
    write_sound("chase-zipline", out, 0.6, True)
    out = np.zeros(int(RATE * 0.5))
    put(out, 0.0, click(1352, 720, 0.12) + ringing(t_(0.4), ((330, 11, 0.5), (805, 15, 0.35)))[:int(RATE * 0.12)])
    put(out, 0.06, ringing(t_(0.4), ((330, 11, 0.5), (805, 15, 0.35))))
    write_sound("chase-zipline-grab", out, 0.7)


def make_bells():
    """鐘 : 路地の鐘と、赤い塔の大きな鐘。振れるたびに舌が当たって、3 回鳴る（間隔は、ゲームの中の揺れと同じ BellComponent::period）。
    響きは本物の鐘の並び（唸り 0.5・基音 1・短 3 度 1.2・5 度 1.5・8 度 2 …）。わずかに高さの違う 2 つで、ゆっくりうならせる。
    低い響き（-low）は別の音にして、どこにいても、壁の向こうでも聞こえるようにする"""
    partials = ((0.5, 0.45, 0.55), (1.0, 0.6, 0.9), (1.2, 0.8, 0.75), (1.5, 1.1, 0.4), (2.0, 1.0, 0.8), (2.52, 1.8, 0.35), (3.01, 2.0, 0.4), (4.1, 2.7, 0.3), (5.4, 4.0, 0.2), (6.8, 6.0, 0.14), (8.3, 8.0, 0.09))
    for name, base, period, tail, slow, seed in (("chase-bell", 196.0, 1.2, 4.0, 1.0, 1340), ("chase-bell-great", 98.0, 1.65, 7.0, 0.55, 1350)):
        t = t_(tail)
        bright = ringing(t, [(base * r * d, k * slow, g * w) for r, k, g in partials for d, w in ((1.0, 0.6), (1.0 + 0.9 / (base * r), 0.4))])
        bright = np.tanh(bright * 0.8) + hiss(tail, seed, 1500, 8000) * np.exp(-t * 90) * 0.5 + hiss(tail, seed + 1, 250, 1200) * np.exp(-t * 28) * 0.5
        # 上の響き : 低い響きだけでは小さいスピーカーで鳴らないので、400Hz より上の響きを長めに残す
        shine = ringing(t, [(196.0 * r * d, k, g * w) for r, k, g in (((3.01, 0.9, 0.5), (4.1, 1.2, 0.5), (5.4, 1.8, 0.35), (6.8, 2.6, 0.22), (8.3, 3.6, 0.14)) if base > 150 else
                            ((2.0, 0.6, 0.6), (2.41, 0.8, 0.45), (3.01, 0.9, 0.4), (4.05, 1.2, 0.4), (5.4, 1.8, 0.28), (6.8, 2.6, 0.2), (8.3, 3.6, 0.14))) for d, w in ((1.0, 0.6), (1.0 + 0.9 / (196.0 * r), 0.4))])
        bright = np.tanh((bright * 0.4 + shine * np.minimum(1, t / 0.002) * 0.9) * 1.2)
        deep = ringing(t, ((base * 0.5, 0.42 * slow, 1.0), (base * 0.5 + 0.8, 0.45 * slow, 0.7), (base, 0.6 * slow, 0.8), (base * 1.2, 0.9 * slow, 0.35))) + thud(tail, base * 1.1, base * 0.35, 16, 5) * 1.3
        deep = band(np.tanh(deep * 1.1), 30, 420)
        fade = 1 - step(t, tail - 0.8, tail)
        for suffix, one, peak in (("", bright, 0.9), ("-low", deep, 0.8)):
            out = np.zeros(int(RATE * (period * 2 + tail)))
            for i, gain in enumerate((1.0, 0.62, 0.36)):
                put(out, period * i, one * fade * gain)
                put(out, period * i + 0.17, band(one * fade, 60, 900) * gain * 0.22)    # 外壁からの返り
            write_sound(name + suffix, out, peak)


if __name__ == "__main__":
    TEXTURE.mkdir(parents=True, exist_ok=True)
    if "--only" in sys.argv:    # 名前を挙げた物だけ作り直す（例 : --only steel iron）
        for name in sys.argv[sys.argv.index("--only") + 1:]:
            globals()["make_" + name]()
        sys.exit()
    only_sound = "--sound" in sys.argv    # 音だけ作り直す
    for make in () if only_sound else (make_ground, make_plaster, make_brick, make_facade, make_concrete, make_roof, make_tile, make_shutter,
                 make_steel, make_unit, make_cloth, make_iron, make_crate, make_cardboard, make_bin, make_tin, make_car, make_glass, make_smoke, make_robot, make_robot_gate, make_props, make_bottle, make_gem, make_gear, make_umbrella):
        make()
    for make in (make_aim, make_lost, make_creak, make_shot, make_rapid, make_hit, make_miss,
                 make_steps, make_moves, make_breaths, make_down, make_goals, make_tools, make_binoculars, make_places, make_wind, make_gust, make_fall_wind, make_robot_sounds, make_voices, make_noise_props, make_bottle_sounds, make_gear_sounds, make_replay_sounds, make_cloth_sounds, make_presence_sounds):
        make()
