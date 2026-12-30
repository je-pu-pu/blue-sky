"""決まった場面の絵を撮り、前に撮った絵と比べる（描画を直したときに、絵が変わっていないかを確かめる）

使い方（Python は Pillow と numpy の入った tools/npr_offline/.venv を使う）:
  python render_check.py save    今の絵を「前の絵」として残す
  python render_check.py check   撮り直して、前の絵と比べる（違う場面があれば終了コード 1）
  --only 名前,名前               場面を選ぶ
  --root フォルダー              exe と media のあるフォルダー（既定は source。前の版の写しを撮るときに使う）
  --exe ファイル                 exe（既定は Release 版）

絵は source/.build/render_check/（git の管理外）に置く。before・after と、違う所を赤くした diff。
ゲームは裏で動かし（BLUE_SKY_BACKGROUND）、1 フレームの時間を固定するので、同じ版なら同じ絵になる。
"""
import argparse, os, subprocess, sys, time
from pathlib import Path

import numpy as np
from PIL import Image

SOURCE = Path(__file__).resolve().parents[2] / "source"
OUT = SOURCE / ".build" / "render_check"
FRAME = 120                 # 撮るフレーム
TIME_LIMIT = 60             # 1 つの場面で待つ秒数の上限
ALLOWED_PIXELS = 0.0005     # 違ってよい画素の割合
ALLOWED_DIFFERENCE = 12     # 同じと見なす色の差（0..255）


def chase(view, **more):
    return {"BLUE_SKY_START_SCENE": "enemy_ai_test_chase_large", "BLUE_SKY_DEBUG_START_VIEW": view, **more}


def play(stage, **more):
    return {"BLUE_SKY_START_SCENE": "game_play", "BLUE_SKY_START_STAGE": stage, **more}


SCENES = {
    "chase-start": {"BLUE_SKY_START_SCENE": "enemy_ai_test_chase_large"},
    "chase-street": chase("-21,0.1,-7,0,6"),
    "chase-roof": chase("-28,3.4,-42,34,11"),
    "chase-stroke": chase("-28,3.4,-42,34,11", BLUE_SKY_STYLE="stroke"),
    "chase-small": {"BLUE_SKY_START_SCENE": "enemy_ai_test_chase"},
    "play-1-1": play("1-1"),
    "play-1-2": play("1-2"),
    "play-2-1": play("2-1"),
    "play-1-2-pencil": play("1-2", BLUE_SKY_STYLE="pencil"),
    "canvas-3d": {"BLUE_SKY_START_SCENE": "canvas_3d", "BLUE_SKY_START_STAGE": "blue-sky-building-12"},
    "title": {"BLUE_SKY_START_SCENE": "title"},
}


def capture(name, folder, root, exe):
    """場面を 1 つ撮る。撮れたらすぐに閉じる"""
    folder.mkdir(parents=True, exist_ok=True)
    shot = folder / f"capture_{FRAME:04}.png"
    shot.unlink(missing_ok=True)

    env = {k: v for k, v in os.environ.items() if not k.startswith("BLUE_SKY_")}
    env.update(SCENES[name], BLUE_SKY_BACKGROUND="1", BLUE_SKY_DEBUG_FIXED_STEP_MSEC="16",
               BLUE_SKY_CAPTURE_FRAMES=str(FRAME), BLUE_SKY_CAPTURE_DIR=folder.as_posix())
    game = subprocess.Popen([str(exe)], cwd=root, env=env)
    try:
        limit = time.time() + TIME_LIMIT
        while time.time() < limit and game.poll() is None and not is_complete(shot):
            time.sleep(0.2)
    finally:
        if game.poll() is None:
            # 窓を閉じる（taskkill の /F なし）。閉じなければ、自分が起動したものだけを止める
            subprocess.run(["taskkill", "/PID", str(game.pid)], capture_output=True)
            try:
                game.wait(20)
            except subprocess.TimeoutExpired:
                game.kill()
                game.wait()

    if not shot.exists():
        return None
    result = folder / f"{name}.png"
    shot.replace(result)
    return result


def is_playing():
    """人が遊んでいるか（tools/play/play.ps1 の窓）。遊んでいる間に GPU を取り合うと、遊びを邪魔する"""
    command = "@( Get-Process blue-sky-exe -ErrorAction SilentlyContinue | Where-Object { $_.Path -like '*\\.build\\play\\*' } ).Count"
    return subprocess.run(["pwsh", "-NoProfile", "-Command", command], capture_output=True, text=True).stdout.strip() != "0"


def is_complete(path):
    """書き終わった PNG か"""
    try:
        with open(path, "rb") as f:
            f.seek(-8, os.SEEK_END)
            return f.read() == b"IEND\xaeB`\x82"
    except OSError:
        return False


def compare(before, after, diff):
    """違う画素の割合を返し、違う所を赤くした絵を残す"""
    a, b = (np.asarray(Image.open(p).convert("RGB"), np.int16) for p in (before, after))
    if a.shape != b.shape:
        return 1.0
    changed = np.abs(a - b).max(axis=2) > ALLOWED_DIFFERENCE
    picture = (b // 2 + 60).astype(np.uint8)
    picture[changed] = (255, 0, 0)
    diff.parent.mkdir(parents=True, exist_ok=True)
    Image.fromarray(picture).save(diff)
    return float(changed.mean())


def main():
    sys.stdout.reconfigure(encoding="utf-8")
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("command", choices=("save", "check"))
    parser.add_argument("--only", default="")
    parser.add_argument("--root", type=Path, default=SOURCE)
    parser.add_argument("--exe", type=Path, default=SOURCE / ".build/x64/Release/blue-sky-exe.exe")
    args = parser.parse_args()

    names = args.only.split(",") if args.only else list(SCENES)
    folder = OUT / ("before" if args.command == "save" else "after")
    failed = 0

    if is_playing():
        print("遊んでいる窓があるので、撮りません。閉じてから、もう一度動かしてください")
        return 2

    for name in names:
        shot = capture(name, folder, args.root, args.exe)
        before = OUT / "before" / f"{name}.png"
        if shot is None:
            failed += 1
            print(f"失敗   {name} : 絵を撮れませんでした（log/blue-sky.log を見てください）", flush=True)
        elif args.command == "save":
            print(f"保存   {name}", flush=True)
        elif not before.exists():
            failed += 1
            print(f"なし   {name} : 前の絵がありません（先に save）", flush=True)
        else:
            ratio = compare(before, shot, OUT / "diff" / f"{name}.png")
            is_same = ratio <= ALLOWED_PIXELS
            failed += not is_same
            print(f"{'同じ  ' if is_same else '違う  '} {name} : 違う画素 {ratio:.3%}", flush=True)

    print(f"絵の場所 : {OUT}")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
