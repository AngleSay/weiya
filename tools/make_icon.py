# -*- coding: utf-8 -*-
"""把定稿熊猫 PNG 裁成正方形并生成多尺寸应用图标 ico + 透明底 png。"""
from PIL import Image
import os

RES_DIR = os.path.join(os.path.dirname(__file__), "..", "src", "ui", "resources")
SRC = os.path.join(RES_DIR, "app_icon_src.png")
ICO = os.path.join(RES_DIR, "app.ico")
PNG = os.path.join(RES_DIR, "icons", "app_icon.png")

img = Image.open(SRC).convert("RGBA")
w, h = img.size
side = min(w, h)
left = (w - side) // 2
top = (h - side) // 2
img = img.crop((left, top, left + side, top + side))

sizes = [16, 24, 32, 48, 64, 128, 256]

# 第一张作为主图（256），其余作为追加帧，逐尺寸缩放后写入
main = img.resize((256, 256), Image.LANCZOS)
others = [img.resize((s, s), Image.LANCZOS) for s in sizes if s != 256]
main.save(ICO, format="ICO", append_images=others)

# 256 png 供 Qt 资源/窗口图标使用
img.resize((256, 256), Image.LANCZOS).save(PNG, format="PNG")

chk = Image.open(ICO)
print("embedded:", sorted(chk.ico.sizes()))
print("ICO:", ICO)
print("PNG:", PNG)
