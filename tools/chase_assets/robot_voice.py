"""ロボットの独り言 : 計算だけで日本語をしゃべらせる（録音も読み上げソフトも使わない）

声帯の代わりの倍音に、口の形（母音ごとの 3 つの山）を時間とともに掛け、子音は息の雑音・閉じた間・鼻の響きで作る。
音の高さは 1 拍ごとに段で変え、わずかに金物の響きを足して、機械の声にする。
"""

import numpy as np

RATE = 44100

VOWEL = {"a": (760, 1200, 2550), "i": (290, 2250, 3050), "u": (340, 1230, 2350), "e": (480, 1900, 2600), "o": (480, 830, 2500)}
NASAL = (260, 1250, 2300)

# 子音 : (閉じた間, 息の長さ, 息の高さ, 息の幅, 息の強さ, 閉じている間の声の強さ)。高さ 0 は次の母音に合わせる
CONSONANT = {
    "k": (0.045, 0.028, 0, 900, 0.9, 0.0), "t": (0.045, 0.018, 4200, 2200, 0.9, 0.0),
    "g": (0.035, 0.016, 0, 900, 0.5, 0.22), "d": (0.035, 0.012, 3800, 2000, 0.5, 0.25), "b": (0.040, 0.008, 900, 700, 0.3, 0.25),
    "s": (0.0, 0.085, 6300, 2400, 0.55, 0.0), "sh": (0.0, 0.085, 3400, 1300, 0.60, 0.0), "j": (0.02, 0.05, 3300, 1300, 0.40, 0.25),
    "ts": (0.035, 0.060, 6000, 2400, 0.60, 0.0), "ch": (0.035, 0.060, 3400, 1300, 0.65, 0.0), "z": (0.0, 0.06, 5800, 2400, 0.35, 0.30),
    "h": (0.0, 0.055, 0, 1400, 0.35, 0.0),
}


def split(mora):
    """"tsu" → ("ts", "u")"""
    return (mora[:-1], mora[-1]) if mora[-1] in VOWEL else (mora, "")


def speak(text, pitch, melody, tempo=0.125, last=0.10):
    """
    text   : 拍を空白で区切ったローマ字。N は「ん」、Q は「っ」、_ は間、- は伸ばし
    pitch  : もとの声の高さ (Hz)
    melody : 拍ごとの高さ（半音）。足りない分は最後の値
    last   : 最後の拍を伸ばす長さ (s)
    """
    times, shapes, voices = [], [], []       # 口の形と声の強さの節
    breaths, steps = [], []                  # 息（始まり・長さ・高さ・幅・強さ）と、高さの段
    now = 0.03

    def key(at, shape, voice):
        times.append(at); shapes.append(shape); voices.append(voice)

    key(0.0, VOWEL["a"], 0.0)
    shape = VOWEL["a"]
    morae = text.split()
    for i, mora in enumerate(morae):
        steps.append((now, melody[min(i, len(melody) - 1)]))
        length = tempo + (last if i == len(morae) - 1 else 0)
        if mora == "_":
            key(now, shape, 0.0); now += tempo; key(now, shape, 0.0)
            continue
        if mora == "Q":
            key(now, shape, 0.0); now += tempo * 0.8; key(now, shape, 0.0)
            continue
        if mora == "-":
            now += length; key(now, shape, 0.9)
            continue
        if mora == "N":
            key(now + 0.02, NASAL, 0.5); now += length; key(now, NASAL, 0.45)
            continue

        consonant, vowel = split(mora)
        target = VOWEL[vowel]
        if consonant in ("n", "m"):
            locus = (260, 1000 if consonant == "m" else 1650, 2300)
            key(now + 0.012, locus, 0.42); key(now + 0.055, locus, 0.42); start = now + 0.075
        elif consonant == "r":
            key(now + 0.010, (350, 1500, 2300), 0.25); key(now + 0.028, (350, 1500, 2300), 0.25); start = now + 0.045
        elif consonant in ("w", "y"):
            glide = VOWEL["u"] if consonant == "w" else VOWEL["i"]
            key(now + 0.02, glide, 0.6); start = now + 0.075
        elif consonant in CONSONANT:
            closed, length_of_breath, high, width, power, hum = CONSONANT[consonant]
            key(now + 0.008, (240, target[1], target[2]), hum); key(now + closed, (240, target[1], target[2]), hum)
            high = high or target[1] * 1.15
            breaths.append((now + closed, length_of_breath, high, width, power))
            start = now + closed + length_of_breath + 0.012
            key(start - 0.012, tuple(np.array(target) * (0.8, 1.05, 1.0)), hum)
        else:
            start = now + 0.015
        key(start, target, 1.0)
        now = max(now + length, start + 0.05)
        key(now - 0.012, target, 0.92)
        shape = target
    key(now + 0.05, shape, 0.0)

    n = int(RATE * (now + 0.12))
    t = np.arange(n) / RATE
    formants = [np.interp(t, times, [s[k] for s in shapes]) for k in range(3)]
    voice = np.interp(t, times, voices)

    f0 = np.full(n, float(pitch))
    for at, semitone in steps:
        f0[t >= at - 0.01] = pitch * 2 ** (semitone / 12)
    k = np.ones(int(RATE * 0.008)); f0 = np.convolve(np.pad(f0, len(k), mode="edge"), k / k.sum(), "same")[len(k):-len(k)]
    phase = 2 * np.pi * np.cumsum(f0) / RATE

    out = np.zeros(n)
    for h in range(1, int(5200 / pitch) + 1):
        f = f0 * h
        gain = sum(g / (1 + ((f - fo) / (b / 2)) ** 2) for fo, b, g in zip(formants, (110, 140, 220), (1.0, 0.75, 0.5)))
        out += np.sin(phase * h + h * h * 0.7) * gain * (f < 5000) * (1 + 0.05 * h) ** -0.4
    out *= voice

    rng = np.random.default_rng(len(text) * 7 + int(pitch))
    f = np.fft.rfftfreq(n, 1 / RATE)
    for at, seconds, high, width, power in breaths:
        breath = np.fft.irfft(np.fft.rfft(rng.standard_normal(n)) * np.exp(-((f - high) / width) ** 2), n)
        breath /= np.abs(breath).max()
        out += breath * np.clip((t - at) / 0.004, 0, 1) * np.clip((at + seconds + 0.008 - t) / 0.012, 0, 1) * power * 1.3

    # 機械の響き : 細かい震えと、胴の中の短い反響
    out *= 0.80 + 0.20 * np.sign(np.sin(2 * np.pi * 47 * t))
    for delay, gain in ((0.0061, 0.42), (0.0137, -0.26), (0.031, 0.12)):
        d = int(RATE * delay)
        out[d:] += out[:-d] * gain
    out = np.tanh(out / np.abs(out).max() * 2.2)
    return out


# 名前 : (拍, 高さの動き, 1 拍の長さ, 最後の伸ばし)。気分は、高さの動きと速さで分ける
LINES = {
    "calm-1":  ("i jo u _ na shi",            (0, 0, 0, 0, -2, -5),            0.150, 0.12),   # 異常なし : 低く平ら
    "calm-2":  ("ka N shi _ chu u",           (0, 0, -2, 0, 0, -5),            0.155, 0.12),   # 監視中
    "what":    ("na N da",                    (0, 2, 9),                       0.135, 0.20),   # なんだ？ : 語尾が上がる
    "where":   ("do ko da",                   (3, 5, 10),                      0.140, 0.24),   # どこだ？
    "comeout": ("de te ko i",                 (7, 5, 3, 0),                    0.150, 0.26),   # 出てこい : 上から押さえつける
    "found":   ("mi tsu ke ta",               (7, 12, 12, 12),                 0.095, 0.22),   # 見つけた！ : 速く高い
    "wait":    ("ma te",                      (12, 9),                         0.105, 0.28),   # 待て！
    "escape":  ("ni ga sa na i",              (7, 9, 10, 12, 7),               0.100, 0.14),   # 逃がさない
    "lost":    ("mi u shi na Q ta",           (7, 5, 3, 2, 0, -4),             0.130, 0.24),   # 見失った : だんだん下がる
    "giveup":  ("i na i _ mo do ro u",        (0, -1, -3, 0, -3, -4, -5, -8),  0.160, 0.24),   # いない…戻ろう : 遅く、力が抜ける
    "mistake": ("ki no se i ka",              (0, 0, 2, -2, -6),               0.155, 0.26),   # 気のせいか
    "stolen":  ("na i _ nu su ma re ta",      (12, 9, 0, 7, 9, 12, 10, 7),     0.105, 0.20),   # ない！ 盗まれた！
    "fallen":  ("o i _ na ka ma ga _ ya ra re ta", (12, 7, 0, 5, 7, 9, 9, 0, 9, 12, 10, 5), 0.110, 0.24),   # おい！ 仲間がやられた！
    "caught":  ("tsu ka ma e ta",             (5, 7, 9, 7, 2),                 0.120, 0.26),   # 捕まえた
    "reboot":  ("sa i ki do u",               (-8, -5, -2, 0, 3),              0.150, 0.20),   # 再起動 : 低い所から戻る
}

VOICES = {"a": 104.0, "b": 147.0}    # 路地の敵は低く、屋根の見張りは高い（声だけで、どちらか分かる）
