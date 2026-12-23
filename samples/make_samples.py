"""비전 검사 모드를 확인하기 위한 표본 그림을 만들고, 정답을 answers.csv로 저장한다.

정답은 MyPaint의 코드를 쓰지 않고 여기서 칠한 픽셀을 직접 세어 구한다.
파이썬 표준 라이브러리만 사용한다. 사용법: python make_samples.py
"""
import csv
import random
import struct
import zlib
from pathlib import Path

WIDTH, HEIGHT = 640, 480
HERE = Path(__file__).resolve().parent


def rectangle(x, y, width, height):
    return {(px, py) for py in range(y, y + height) for px in range(x, x + width)}


def disc(cx, cy, radius):
    return {
        (x, y)
        for y in range(cy - radius, cy + radius + 1)
        for x in range(cx - radius, cx + radius + 1)
        if (x - cx) ** 2 + (y - cy) ** 2 <= radius ** 2
    }


def scratch(x, y, length):
    """오른쪽 아래로 내려가는 두께 3픽셀의 긁힌 자국."""
    return {(x + i + dx, y + i) for i in range(length) for dx in range(3)}


# 위에서 아래 순서로 둔 결함 5개. 앱은 위에서부터 번호를 매기므로 번호까지 비교할 수 있다.
DEFECTS = [
    ("얼룩(사각형)", rectangle(60, 50, 40, 12)),
    ("점(원)", disc(250, 110, 15)),
    ("긁힘(대각선)", scratch(400, 140, 80)),
    ("고리(가운데가 뚫림)", disc(140, 280, 22) - disc(140, 280, 12)),
    ("깨짐(L자)", rectangle(480, 360, 30, 10) | rectangle(480, 370, 10, 20)),
]
# 최소 면적(20픽셀)보다 작아서 면적 필터가 걸러 내야 하는 잡음 3개
NOISE = [rectangle(320, 40, 2, 2), rectangle(560, 250, 3, 3), rectangle(300, 420, 5, 1)]


def write_png(path, rows):
    def chunk(kind, data):
        body = kind + data
        return struct.pack(">I", len(data)) + body + struct.pack(">I", zlib.crc32(body))

    header = struct.pack(">IIBBBBB", WIDTH, HEIGHT, 8, 2, 0, 0, 0)
    raw = b"".join(b"\0" + bytes(row) for row in rows)
    path.write_bytes(
        b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header) + chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b"")
    )


def render(background, foreground, shapes, jitter):
    """background 밝기의 판에 shapes를 foreground 밝기로 칠한다. 밝기는 jitter만큼 흔들린다."""
    random.seed(1223)
    marked = set().union(*shapes) if shapes else set()
    rows = []
    for y in range(HEIGHT):
        row = bytearray()
        for x in range(WIDTH):
            level = foreground if (x, y) in marked else background
            row += bytes([level + random.randint(-jitter, jitter)] * 3)
        rows.append(row)
    return rows


def main():
    shapes = [pixels for _, pixels in DEFECTS]
    write_png(HERE / "dark_defects_ng.png", render(200, 50, shapes + NOISE, 8))
    write_png(HERE / "bright_defects_ng.png", render(60, 220, shapes + NOISE, 8))
    write_png(HERE / "clean_ok.png", render(200, 50, NOISE, 8))

    with open(HERE / "answers.csv", "w", newline="", encoding="utf-8-sig") as file:
        writer = csv.writer(file)
        writer.writerow(["번호", "모양", "중심 X", "중심 Y", "왼쪽", "위", "너비", "높이", "면적(px)"])
        for number, (name, pixels) in enumerate(DEFECTS, 1):
            xs = [x for x, _ in pixels]
            ys = [y for _, y in pixels]
            area = len(pixels)
            writer.writerow([
                number, name, f"{sum(xs) / area:.2f}", f"{sum(ys) / area:.2f}",
                min(xs), min(ys), max(xs) - min(xs) + 1, max(ys) - min(ys) + 1, area,
            ])


if __name__ == "__main__":
    main()
