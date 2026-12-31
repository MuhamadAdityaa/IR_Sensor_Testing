"""Simulasi perkiraan pada foto asli 3024 x 4032. Tidak mengakses port robot."""

import argparse
import ctypes as ct
import itertools
import math
import subprocess
import tempfile
from pathlib import Path

from PIL import Image


ROOT = Path(__file__).resolve().parents[2]
# Urutan pusat persilangan dalam piksel foto, dimulai searah panah pada START.
CHECKPOINTS = [
    (788, 1880), (920, 1275), (1200, 1285), (1105, 1890),
    (1427, 1915), (1465, 1305), (1465, 1305), (1200, 1285),
    (920, 1275), (788, 1880), (1105, 1890), (1427, 1915), (1565, 2790),
]


class Track:
    """Proyeksi bidang lintasan ke foto. Dimensi bidang dalam mm adalah asumsi."""

    def __init__(self):
        width, height = 2300, 2600
        x1, y1, x2, y2 = 647, 744, 2481, 915
        x3, y3, x4, y4 = 2980, 3016, 10, 2945
        dx1, dy1, dx2, dy2 = x2 - x3, y2 - y3, x4 - x3, y4 - y3
        dx3, dy3 = x1 - x2 + x3 - x4, y1 - y2 + y3 - y4
        det = dx1 * dy2 - dx2 * dy1
        self.g = (dx3 * dy2 - dx2 * dy3) / det / width
        self.h = (dx1 * dy3 - dx3 * dy1) / det / height
        self.a, self.b = (x2 - x1) / width + self.g * x2, (x4 - x1) / height + self.h * x4
        self.d, self.e = (y2 - y1) / width + self.g * y2, (y4 - y1) / height + self.h * y4
        self.x0, self.y0 = x1, y1

    def pixel(self, x, y):
        scale = 1 + self.g * x + self.h * y
        return (round((self.a * x + self.b * y + self.x0) / scale),
                round((self.d * x + self.e * y + self.y0) / scale))

    def position(self, u, v):
        a, b, c = self.a - u * self.g, self.b - u * self.h, u - self.x0
        d, e, f = self.d - v * self.g, self.e - v * self.h, v - self.y0
        det = a * e - b * d
        return (c * e - f * b) / det, (a * f - c * d) / det


def load_controller(directory):
    """Kompilasi logika yang juga digunakan firmware, tanpa pustaka Arduino."""
    library = Path(directory) / "controller.so"
    subprocess.run([
        "g++", "-std=c++14", "-O2", "-shared", "-fPIC", "-Iinclude",
        "src/line_follower.cpp", "test/host/simulation.cpp", "-o", str(library),
    ], cwd=ROOT, check=True)
    controller = ct.CDLL(str(library))
    controller.periodMs.restype = ct.c_uint32
    controller.advance.restype = ct.c_uint
    controller.advance.argtypes = [
        ct.c_uint32, ct.c_uint8, ct.POINTER(ct.c_uint8), ct.POINTER(ct.c_uint8),
        ct.POINTER(ct.c_bool), ct.POINTER(ct.c_bool),
    ]
    return controller


def simulate(controller, pixels, pitch, offset, threshold, ratio):
    track = Track()
    x, y = track.position(1450, 2784)
    target_x, target_y = track.position(1100, 2768)
    angle = math.atan2(target_y - y, target_x - x)
    step = controller.periodMs()
    dt = step / 1000
    wheelbase, max_speed, response = 125, 450, 0.05  # mm, mm/s, detik
    left_speed = right_speed = 0.0
    left, right = ct.c_uint8(), ct.c_uint8()
    finished, active = ct.c_bool(), ct.c_bool()
    passed = 0

    for now in range(0, 140000, step):
        cosine, sine = math.cos(angle), math.sin(angle)
        sx, sy = x + cosine * offset, y + sine * offset
        black = 0
        for index in range(-2, 3):
            u, v = track.pixel(sx - sine * pitch * index, sy + cosine * pitch * index)
            if not (0 <= u < 3024 and 0 <= v < 4032):
                return "keluar foto"
            black = (black << 1) | (sum(pixels[u, v]) < threshold * 3)

        # Posisi simpang hanya untuk evaluasi. Kontroler hanya menerima lima bit.
        count = controller.advance(now, black, left, right, finished, active)
        if count != passed:
            if passed >= len(CHECKPOINTS) or math.dist(track.pixel(sx, sy), CHECKPOINTS[passed]) > 60:
                return f"simpang {count} di posisi yang keliru"
            passed = count
        if not active.value:
            if finished.value and passed == len(CHECKPOINTS) and left.value == right.value == 0:
                return "OK"
            return f"berhenti setelah {passed} simpang"

        # Gerak diferensial dengan respons motor orde satu, tanpa selip.
        left_speed += (max_speed * left.value / 255 - left_speed) * dt / response
        right_speed += (max_speed * right.value * ratio / 255 - right_speed) * dt / response
        angle += (left_speed - right_speed) * dt / wheelbase
        x += cosine * (left_speed + right_speed) * dt / 2
        y += sine * (left_speed + right_speed) * dt / 2
    return "melewati batas waktu"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("photo", type=Path, help="foto asli lintasan UNIKOM dari percakapan")
    parser.add_argument("--grid", action="store_true", help="jalankan 64 kombinasi parameter")
    args = parser.parse_args()
    cases = [(14, 75, 130, 1.0)]
    if args.grid:
        cases = list(itertools.product((12, 14, 16, 18), (60, 80), (95, 115, 130, 145), (1, 0.94)))

    with Image.open(args.photo) as image, tempfile.TemporaryDirectory() as directory:
        if image.size != (3024, 4032) or image.mode != "RGB":
            parser.error("gunakan foto RGB asli 3024 x 4032 tanpa rotasi atau pemotongan")
        controller = load_controller(directory)
        pixels = image.load()
        failures = 0
        for case in cases:
            result = simulate(controller, pixels, *case)
            if result != "OK":
                failures += 1
                print(case, result)
        print(f"{len(cases) - failures}/{len(cases)} simulasi melewati 12 simpang dan finis")
        return int(failures > 0)


if __name__ == "__main__":
    raise SystemExit(main())
