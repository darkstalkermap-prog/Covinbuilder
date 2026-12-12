"""Arcane Realms: a detail normal map from a painted colour picture (a piece fitted from a reference sheet).

    python Tools/Character/detail_normal.py <albedo.png> <out_normal.png> [--strength 6] [--used-min 6]

The sheet's paint already carries the cloth's light and dark: folds, seams, the edges of patches, stitches, frayed
weave. Read as height (dark sinks, light rises; two band-pass scales), it gives the lit surface back some of that
relief. Only texels the picture paints are used (the empty atlas between islands stays flat), and each island is
padded outward so mip levels do not bleed the flat border in. OpenGL-style green, like MakeHuman's maps.
"""
import argparse

import numpy as np
from PIL import Image
from scipy import ndimage

ap = argparse.ArgumentParser()
ap.add_argument("albedo")
ap.add_argument("out")
ap.add_argument("--strength", type=float, default=0.0, help="fixed scale (old maps used 6: far too strong); 0 = set by --tilt")
ap.add_argument("--tilt", type=float, default=0.30, help="how far the steepest tenth of the texels lean (normal x/y length)")
ap.add_argument("--used-min", type=float, default=6.0, help="texels darker than this (0..255, all channels) are empty atlas")
a = ap.parse_args()

im = np.asarray(Image.open(a.albedo).convert("RGB")).astype(np.float32) / 255.0
used = im.max(axis=2) > a.used_min / 255.0
used = ndimage.binary_erosion(used, iterations=1)
lum = (0.2126 * im[..., 0] + 0.7152 * im[..., 1] + 0.0722 * im[..., 2])


def masked_blur(x, sigma):
    w = ndimage.gaussian_filter(used.astype(np.float32), sigma)
    v = ndimage.gaussian_filter(np.where(used, x, 0.0), sigma)
    return v / np.maximum(w, 1e-4)


# band-pass: fine (stitches, weave, frayed edges) and medium (folds, patch edges); the broad shading is left out
h = (masked_blur(lum, 0.7) - masked_blur(lum, 3.0)) * 1.0 + (masked_blur(lum, 2.0) - masked_blur(lum, 10.0)) * 0.6
h = np.where(used, h, 0.0)
gy, gx = np.gradient(h)
if a.strength > 0:
    k = a.strength * (im.shape[0] / 2048.0) * 100.0
else:
    g = np.sqrt(gx * gx + gy * gy)[used]
    k = a.tilt / max(float(np.percentile(g, 90)), 1e-6)
print("detail normal scale %.1f" % k)
nx, ny = -gx * k, gy * k   # OpenGL green: +v is up in the picture
nz = np.ones_like(nx)
ln = np.sqrt(nx * nx + ny * ny + nz * nz)
n = np.stack([nx / ln, ny / ln, nz / ln], axis=2)
n[~used] = (0.0, 0.0, 1.0)
# pad islands outward: nearest used texel's normal
idx = ndimage.distance_transform_edt(~used, return_distances=False, return_indices=True)
pad = n[idx[0], idx[1]]
near = ndimage.distance_transform_edt(~used) < 8
n = np.where((~used & near)[..., None], pad, n)
out = ((n * 0.5 + 0.5) * 255.0 + 0.5).clip(0, 255).astype(np.uint8)
Image.fromarray(out).save(a.out)
print("detail normal", a.out, "used %.1f%% of texels" % (100.0 * used.mean()))
