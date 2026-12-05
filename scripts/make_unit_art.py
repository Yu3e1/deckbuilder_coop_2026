#!/usr/bin/env python3
"""把人物原图处理成游戏里用的图片。

原图是带背景的竖幅画（宽高比 3:4）。游戏里的战场是深色的，方方正正
贴上去会看出一个个方框，所以这里给每张图加一圈不规则的、像墨晕开一样
的透明边，另外裁一张圆形的小头像给房间、地图提示这些地方用。

用法：
    python3 scripts/make_unit_art.py <原图文件夹> Resources/images/units

原图文件夹里放 yanwei.jpg、shishi.jpg、zhimei.jpg ... 这些文件，文件名
（不含扩展名）就是输出的名字。需要 Pillow 和 numpy。
"""

import math
import os
import sys
import zlib

import numpy as np
from PIL import Image, ImageFilter

# 大图里人物占的尺寸、整张图片的边长，和小头像的边长。图片的边长取 2 的
# 整数次幂（512、128），游戏里缩小显示时才能用多级纹理，不会发虚闪烁；
# 人物放在大图的正中间，左右两条是透明的。
ART_SIZE = (384, 512)
CANVAS_SIDE = 512
ICON_SIDE = 128

# 小头像从原图里裁哪一块：中心的横、纵位置（0 到 1，纵向从上往下）和
# 边长占图宽的比例。没写的用默认值。
ICON_CROP = {
    "yanwei": (0.52, 0.30, 0.62),
    "shishi": (0.50, 0.30, 0.62),
    "zhimei": (0.50, 0.36, 0.80),
    "modu": (0.48, 0.52, 0.92),
    "shudu": (0.50, 0.50, 0.95),
    "fengtiao": (0.50, 0.42, 0.90),
    "tuoying": (0.42, 0.34, 0.80),
    "yankui": (0.50, 0.36, 0.78),
    "canjuanling": (0.50, 0.48, 0.95),
    "modi": (0.50, 0.44, 0.80),
    "motan": (0.50, 0.52, 0.95),
    "jinshu": (0.50, 0.52, 0.95),
    "jingyingdumu": (0.50, 0.36, 0.86),
    "wuzibei": (0.50, 0.46, 0.95),
    "yuanying": (0.50, 0.34, 0.80),
}
DEFAULT_CROP = (0.50, 0.40, 0.90)


def smoothstep(edge0, edge1, x):
    t = np.clip((x - edge0) / (edge1 - edge0), 0.0, 1.0)
    return t * t * (3.0 - 2.0 * t)


def value_noise(shape, cell, rng):
    """一张平滑的随机图，值在 0 到 1 之间；cell 越大起伏越缓。"""
    h, w = shape
    small = rng.random((h // cell + 2, w // cell + 2)).astype(np.float32)
    image = Image.fromarray((small * 255).astype(np.uint8))
    image = image.resize((w, h), Image.BICUBIC)
    return np.asarray(image, dtype=np.float32) / 255.0


def ink_mask(size, rng):
    """不规则的墨晕形状：中间不透明，往外渐渐变淡，边上有干笔的颗粒。"""
    w, h = size
    ys, xs = np.mgrid[0:h, 0:w].astype(np.float32)
    x = (xs - (w - 1) / 2) / (w / 2)
    y = (ys - (h - 1) / 2) / (h / 2)
    # 介于椭圆和圆角方形之间的形状，少裁掉一些画面。
    power = 2.8
    dist = (np.abs(x) ** power + np.abs(y) ** power) ** (1.0 / power)
    theta = np.arctan2(y, x)
    wobble = np.zeros_like(theta)
    for k in range(2, 9):
        amplitude = rng.uniform(0.010, 0.032) * (3.0 / k + 0.4)
        wobble += amplitude * np.sin(k * theta + rng.uniform(0, 2 * math.pi))
    edge = 0.955 + wobble
    feather = 0.20
    alpha = 1.0 - smoothstep(edge - feather, edge, dist)
    # 渐变的那一圈里掺进颗粒，像墨在纸上洇开的边。
    grain = 0.55 * value_noise((h, w), 22, rng) + 0.45 * value_noise(
        (h, w), 7, rng)
    band = np.clip(1.0 - alpha, 0.0, 1.0)
    alpha = np.clip(alpha - band * (grain - 0.42) * 0.9 * (alpha > 0), 0.0, 1.0)
    alpha = smoothstep(0.04, 0.96, alpha)
    # 贴着图片边的两个像素一定全透明，缩放时不会露出硬边。
    alpha[:2, :] = 0
    alpha[-2:, :] = 0
    alpha[:, :2] = 0
    alpha[:, -2:] = 0
    return alpha


def round_mask(side):
    ys, xs = np.mgrid[0:side, 0:side].astype(np.float32)
    r = np.hypot(xs - (side - 1) / 2, ys - (side - 1) / 2) / (side / 2)
    return 1.0 - smoothstep(0.93, 0.99, r)


def process(path, out_dir):
    key = os.path.splitext(os.path.basename(path))[0]
    rng = np.random.default_rng(zlib.crc32(key.encode("utf-8")))
    source = Image.open(path).convert("RGB")

    art = source.resize(ART_SIZE, Image.LANCZOS)
    if source.width < ART_SIZE[0] * 0.75:
        # 原图太小，放大后稍微锐化一下。
        art = art.filter(ImageFilter.UnsharpMask(radius=2, percent=60))
    rgba = np.dstack([
        np.asarray(art, dtype=np.uint8),
        (ink_mask(ART_SIZE, rng) * 255).astype(np.uint8),
    ])
    canvas = Image.new("RGBA", (CANVAS_SIDE, CANVAS_SIDE), (0, 0, 0, 0))
    canvas.paste(Image.fromarray(rgba, "RGBA"),
                 ((CANVAS_SIDE - ART_SIZE[0]) // 2, 0))
    canvas.save(os.path.join(out_dir, key + ".png"), optimize=True)

    cx, cy, span = ICON_CROP.get(key, DEFAULT_CROP)
    side = span * source.width
    left = min(max(cx * source.width - side / 2, 0), source.width - side)
    top = min(max(cy * source.height - side / 2, 0), source.height - side)
    icon = source.crop((round(left), round(top), round(left + side),
                        round(top + side)))
    icon = icon.resize((ICON_SIDE, ICON_SIDE), Image.LANCZOS)
    icon_rgba = np.dstack([
        np.asarray(icon, dtype=np.uint8),
        (round_mask(ICON_SIDE) * 255).astype(np.uint8),
    ])
    Image.fromarray(icon_rgba, "RGBA").save(
        os.path.join(out_dir, key + "_icon.png"), optimize=True)
    return key


def main():
    if len(sys.argv) != 3:
        print(__doc__)
        return 1
    source_dir, out_dir = sys.argv[1], sys.argv[2]
    os.makedirs(out_dir, exist_ok=True)
    names = sorted(
        name for name in os.listdir(source_dir)
        if name.lower().endswith((".jpg", ".jpeg", ".png"))
        and not name.startswith("_"))
    for name in names:
        print(process(os.path.join(source_dir, name), out_dir))
    return 0


if __name__ == "__main__":
    sys.exit(main())
