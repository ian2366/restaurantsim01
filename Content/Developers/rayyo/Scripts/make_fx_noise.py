"""產生 T_FX_DissolveNoise（256 可平鋪 fbm 噪聲）＋血漬清除預覽圖。
用法：python make_fx_noise.py <fx-blood-v1 資料夾> <輸出資料夾>"""
import sys, numpy as np
from PIL import Image
blood, out = sys.argv[1], sys.argv[2]
N = 256; rng = np.random.default_rng(1209)
def tile_noise(cells):
    g = rng.random((cells, cells))
    x = np.arange(N) * cells / N; i0 = np.floor(x).astype(int); f = x - i0
    f = f * f * (3 - 2 * f); i1 = (i0 + 1) % cells
    a = g[i0][:, i0]; b = g[i0][:, i1]; c = g[i1][:, i0]; d = g[i1][:, i1]
    fx = f[None, :]; fy = f[:, None]
    return (a * (1 - fx) + b * fx) * (1 - fy) + (c * (1 - fx) + d * fx) * fy
n = sum(tile_noise(c) * w for c, w in [(4, .5), (8, .25), (16, .15), (32, .1)])
r = n.ravel().argsort().argsort().reshape(n.shape)
n = r / (n.size - 1)  # 等化成均勻分布：Cleanliness 0.5 ≈ 剩一半
Image.fromarray((n * 255).astype(np.uint8), "L").save(f"{out}/textures/T_FX_DissolveNoise.png")
# 預覽：跟 M_BloodStain 同一套公式（NoiseScale 2）
st = np.asarray(Image.open(f"{blood}/T_BloodStain_1.png").convert("RGBA").resize((256, 256))) / 255.0
nz = np.tile(n, (2, 2))[::2, ::2]
bg = np.array([0.80, 0.78, 0.74])
row = []
for C in [1.0, 0.75, 0.5, 0.25, 0.05]:
    k = C * 1.1 - 0.05 - nz
    vis = np.clip(k * 8, 0, 1)
    edge = np.clip(1 - np.abs(k) * 6, 0, 1) * (C < 0.999)
    col = st[..., :3] * (1 - edge[..., None] * 0.8) + np.array([1, .95, .95]) * edge[..., None] * 0.8
    m = (st[..., 3] * vis) > 0.333
    img = np.where(m[..., None], col, bg)
    row.append(img)
prev = (np.concatenate(row, 1) * 255).astype(np.uint8)
Image.fromarray(prev).save(f"{out}/preview_clean_dissolve.png")
print("ok")
