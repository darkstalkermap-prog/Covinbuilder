"""Arcane Realms: textures for the wizards' own pieces (hair cards, ragged hems, patches), made here from noise.

    python Tools/Character/wizard_textures.py SourceAssets/Character/Wizards/Textures

Any Python with numpy, scipy and Pillow (the asset pipeline uses the Hunyuan3D venv). Nothing is downloaded.

T_HairCards       RGBA 1024 x 2048: four card kinds side by side, each 256 px wide, root at the top (V 0), tip at the
                  bottom (V 1): 0 dense straight lock, 1 dense wavy lock, 2 thin wisps, 3 a few stray hairs.
                  RGB = strand brightness (grey, coloured by the material), A = coverage.
T_HairBraid       RGBA 256 x 512: hair laid along a tube (U round, V along), A = 1.
T_Rag             RGBA 1024 x 256: a torn hem. R = how far up from the edge the cloth is gone (0 none, 1 Ragged metres)
                  along U (one tile = RagTile metres of hem); G = loose fibres; B = small holes.
T_Patch           RGBA 1024: patches sewn on cloth. R = patch, G = stitches round it, B = the patch's own random value
                  (the material shows the patches below PatchAmount), A = a darker darned area round each patch.
"""
import math
import os
import sys

import numpy as np
from PIL import Image
from scipy import ndimage

OUT = sys.argv[1] if len(sys.argv) > 1 else "SourceAssets/Character/Wizards/Textures"
os.makedirs(OUT, exist_ok=True)
rng = np.random.default_rng(1234)


def save(name, rgba):
    a = np.clip(rgba * 255 + 0.5, 0, 255).astype(np.uint8)
    Image.fromarray(a, "RGBA").save(os.path.join(OUT, name + ".png"))
    print("wrote", name, a.shape)


def blur(a, s, wrap=True):
    return ndimage.gaussian_filter(a, s, mode="wrap" if wrap else "nearest")


# ------------------------------------------------------------------ hair cards
def _replay_first_hair_stream():
    """The first hair cards drew 150/140/55/14 strands from the shared generator; draw the same numbers again so the
    braid, rag and patch textures after them keep their layout (patch placement is part of Ashroad's look)."""
    for n in (150, 140, 55, 14):
        rng.uniform(0, 1)
        for s in range(n):
            rng.normal(0, 1); rng.normal(0, 0.5); rng.normal(0, 2.0); rng.uniform(5, 11); rng.uniform(0, 6)
            rng.uniform(0.55, 1.0); rng.uniform(0.0, 0.08); rng.uniform(0.7, 1.3); rng.uniform(0.62, 1.0)
            if rng.random() < 0.12:
                rng.uniform(0.22, 0.42)
            rng.uniform(0.6, 1.0)


def hair_cards():
    rng = np.random.default_rng(4321)             # its own stream: changing the cards must not move the patches
    _replay_first_hair_stream()
    W, H, CW = 1024, 2048, 256
    rgb = np.zeros((H, W), np.float32)
    alpha = np.zeros((H, W), np.float32)
    v = np.arange(H) / (H - 1)                    # 0 root .. 1 tip
    kinds = [  # strands, width px (core), wave amplitude px, wave count, sparse share, tip taper start
        # sparse enough that the alpha cut leaves gaps between hairs (dense cards read as paper strips)
        dict(n=88, w=1.1, amp=4.0, waves=1.5, spread=0.46, taper=0.62, dens=0.9),
        dict(n=80, w=1.1, amp=22.0, waves=3.2, spread=0.44, taper=0.60, dens=0.9),
        dict(n=40, w=0.95, amp=12.0, waves=2.3, spread=0.40, taper=0.50, dens=0.75),
        dict(n=14, w=0.9, amp=18.0, waves=2.0, spread=0.40, taper=0.45, dens=0.7),
    ]
    xs = np.arange(CW, dtype=np.float32)
    for k, kd in enumerate(kinds):
        x0 = k * CW
        ca = np.zeros((H, CW), np.float32)
        cc = np.zeros((H, CW), np.float32)
        lock_phase = rng.uniform(0, 2 * math.pi)
        for s in range(kd["n"]):
            # strands gather to the lock's middle at the tip and spread a little at the root
            off = rng.normal(0, kd["spread"] * CW * 0.33)
            off = float(np.clip(off, -CW * 0.46, CW * 0.46))
            gather = 1.0 - 0.45 * v ** 1.5
            ph = lock_phase + rng.normal(0, 0.5)
            wav = kd["amp"] * np.sin(v * kd["waves"] * 2 * math.pi + ph) * (0.3 + 0.7 * v)
            wav += rng.normal(0, 2.0) * np.sin(v * rng.uniform(5, 11) + rng.uniform(0, 6))
            cx = CW / 2 + off * gather + wav
            length = rng.uniform(0.55, 1.0) if k < 2 else rng.uniform(0.4, 1.0)
            start = rng.uniform(0.0, 0.08)
            width = kd["w"] * rng.uniform(0.7, 1.3)
            bright = rng.uniform(0.62, 1.0)
            if rng.random() < 0.12:
                bright = rng.uniform(0.22, 0.42)          # a few dark hairs left among the grey
            depth = rng.uniform(0.6, 1.0)
            for row in range(0, H):
                t = v[row]
                if t < start or t > length:
                    continue
                tt = (t - start) / max(length - start, 1e-3)
                fade = min(1.0, (t - start) / 0.02) * (1.0 - max(0.0, (tt - kd["taper"]) / (1 - kd["taper"])) ** 1.4)
                if fade <= 0:
                    continue
                d = np.abs(xs - cx[row])
                prof = np.clip(width - d + 0.5, 0, 1) * fade * kd["dens"]
                hit = prof > 0
                if not hit.any():
                    continue
                ca[row, hit] = 1 - (1 - ca[row, hit]) * (1 - prof[hit])
                cc[row, hit] = np.maximum(cc[row, hit], bright * depth * (0.82 + 0.18 * t) * (prof[hit] > 0.2))
        alpha[:, x0:x0 + CW] = ca
        rgb[:, x0:x0 + CW] = cc
    # fill colour under the strands' soft edges so filtering does not darken them
    fill = blur(rgb, 2.5, wrap=False) / np.maximum(blur((alpha > 0.05).astype(np.float32), 2.5, wrap=False), 1e-3)
    rgb = np.where(alpha > 0.05, rgb, np.clip(fill, 0, 1))
    rgb = np.where(rgb <= 0, 0.7, rgb)
    out = np.stack([rgb, rgb, rgb, alpha], -1)
    save("T_HairCards", out)


def hair_braid():
    """Hair laid along a tube (a braid's strand): fine lines along V, no gaps."""
    W, H = 256, 512
    lines = rng.random(W)
    lines = np.interp(np.arange(W * 4) / 4.0, np.arange(W), lines)[::4]
    shade = np.repeat(lines[None, :], H, 0)
    wob = blur(rng.normal(0, 1, (H, W)), (12, 0.8))
    shade = np.clip(0.55 + 0.45 * shade + 0.15 * wob, 0, 1)
    shade = blur(shade, (1.5, 0.5))
    out = np.stack([shade, shade, shade, np.ones_like(shade)], -1)
    save("T_HairBraid", out)


# ------------------------------------------------------------------ ragged hem
def rag():
    W, H = 1024, 256
    x = np.arange(W) / W
    prof = np.zeros(W)
    # pointed tongues of cloth of mixed widths; between them the cloth is torn away upward
    pos = 0.0
    while pos < 1.0:
        w = rng.uniform(0.03, 0.11)
        depth = rng.uniform(0.35, 1.0)
        c = pos + w / 2
        for dx in (-1, 0, 1):
            t = np.clip(1 - np.abs(x - c - dx) / (w / 2), 0, 1)
            prof = np.maximum(prof, t ** rng.uniform(0.7, 1.4) * depth)
        pos += w * rng.uniform(0.75, 1.0)
    torn = 1.0 - prof                                  # 0 at a tongue's tip, 1 where torn deepest
    torn = 0.15 + 0.85 * torn
    torn += 0.06 * np.interp(x, np.linspace(0, 1, 97), rng.normal(0, 1, 97))
    torn = np.clip(torn, 0, 1)
    R = np.repeat(torn[None, :], H, 0)
    fib = rng.random((H, W)) ** 6
    fib = blur(np.repeat(blur(fib, (0, 0.6)), 1, 0), (6, 0.4))
    G = np.clip(fib / fib.max() * 1.4, 0, 1)
    holes = blur(rng.random((H, W)), 3.0)
    holes = (holes - holes.min()) / (holes.max() - holes.min())
    B = np.clip((holes - 0.78) * 6, 0, 1)
    save("T_Rag", np.stack([R, G, B, np.ones_like(R)], -1))


# ------------------------------------------------------------------ patches
def patches():
    N = 1024
    R = np.zeros((N, N), np.float32)
    G = np.zeros((N, N), np.float32)
    B = np.zeros((N, N), np.float32)
    A = np.zeros((N, N), np.float32)
    yy, xx = np.mgrid[0:N, 0:N].astype(np.float32)
    tile_m = 1.5                                   # one tile is 1.5 m of cloth: px per metre
    ppm = N / tile_m
    cells = 5
    for i in range(cells):
        for j in range(cells):
            if rng.random() < 0.15:
                continue
            cx = (i + rng.uniform(0.2, 0.8)) / cells * N
            cy = (j + rng.uniform(0.2, 0.8)) / cells * N
            w = rng.uniform(0.07, 0.20) * ppm / 2
            h = rng.uniform(0.07, 0.22) * ppm / 2
            a = rng.uniform(-0.25, 0.25)
            val = rng.random()
            ca, sa = math.cos(a), math.sin(a)
            for ox in (-N, 0, N):
                for oy in (-N, 0, N):
                    dx, dy = xx - cx - ox, yy - cy - oy
                    lx, ly = dx * ca + dy * sa, -dx * sa + dy * ca
                    # wobbly cut edges
                    wob = 2.5 * np.sin(ly * 0.11 + i) + 2.0 * np.sin(lx * 0.13 + j)
                    ex = np.abs(lx) - (w + wob)
                    ey = np.abs(ly) - (h + wob)
                    d = np.maximum(ex, ey)                  # < 0 inside
                    inside = d < 0
                    if not inside.any() and not (d < 25).any():
                        continue
                    m = np.clip(-d / 1.5, 0, 1)
                    R = np.maximum(R, m)
                    B = np.where(inside, val, B)
                    # stitches: short dashes across the border, every ~1.6 cm, 1.2 cm long
                    along = np.where(np.abs(ex) < np.abs(ey), ly, lx)
                    dash = (np.abs(((along / (0.016 * ppm)) % 1.0) - 0.5) < 0.18)
                    band = np.abs(d + 0.004 * ppm) < 0.006 * ppm
                    G = np.maximum(G, (band & dash).astype(np.float32))
                    A = np.maximum(A, np.clip(1 - np.abs(d) / (0.03 * ppm), 0, 1) * (d > 0))
    G = blur(G, 0.7)
    G = np.clip(G * 2.0, 0, 1)
    save("T_Patch", np.stack([R, G, B, A], -1))


hair_cards()
hair_braid()
rag()
patches()
