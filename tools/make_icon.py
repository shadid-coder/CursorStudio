#!/usr/bin/env python3
"""Generates resources/app.ico (16-256 px) with Pillow (classic BMP frames + PNG 256). Run: python3 tools/make_icon.py"""
import io, struct
from PIL import Image, ImageDraw, ImageFilter

def frame(size):
    S = size * 8                                    # supersample for clean edges
    img = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    pad = S * 0.04
    d.rounded_rectangle([pad, pad, S - pad, S - pad], radius=S * 0.22, fill=(20, 22, 31, 255))
    # soft glow
    glow = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    ImageDraw.Draw(glow).ellipse([S*.2, S*.2, S*.8, S*.8], outline=(255, 196, 0, 150), width=int(S * 0.12))
    img.alpha_composite(glow.filter(ImageFilter.GaussianBlur(S * 0.03)))
    d = ImageDraw.Draw(img)
    d.ellipse([S*.2, S*.2, S*.8, S*.8], outline=(255, 196, 0, 255), width=int(S * 0.075))   # highlight ring
    d.ellipse([S*.455, S*.455, S*.545, S*.545], fill=(255, 255, 255, 255))                  # cursor dot
    d.arc([S*.08, S*.08, S*.92, S*.92], start=200, end=250, fill=(48, 209, 88, 255), width=int(S * 0.035))  # ripple accent
    return img.resize((size, size), Image.LANCZOS)

sizes = [16, 24, 32, 48, 64, 128, 256]

def dib_frame(img):
    """Classic ICO frame: BITMAPINFOHEADER + bottom-up BGRA pixels + 1-bpp AND mask (max compatibility: Inno Setup, rc.exe, old tools)."""
    w, h = img.size
    raw = img.convert("RGBA").tobytes("raw", "BGRA")
    rows = [raw[y * w * 4:(y + 1) * w * 4] for y in range(h)]
    pixels = b"".join(reversed(rows))
    mask_row = ((w + 31) // 32) * 4
    mask = bytes(mask_row * h)               # all zero = fully visible; transparency comes from the alpha channel
    header = struct.pack("<IiiHHIIiiII", 40, w, h * 2, 1, 32, 0, len(pixels) + len(mask), 0, 0, 0, 0)
    return header + pixels + mask

frames = []
for sz in sizes:
    img = frame(sz)
    if sz >= 256:                            # Windows Vista+ standard: 256x256 stored as PNG
        b = io.BytesIO(); img.save(b, "PNG"); frames.append(b.getvalue())
    else:
        frames.append(dib_frame(img))
out = bytearray(struct.pack("<HHH", 0, 1, len(sizes)))
offset = 6 + 16 * len(sizes)
for sz, data in zip(sizes, frames):
    out += struct.pack("<BBBBHHII", sz % 256, sz % 256, 0, 0, 1, 32, len(data), offset)
    offset += len(data)
for data in frames: out += data
open("resources/app.ico", "wb").write(out)
frame(256).save("docs/icon_preview.png")
print("wrote resources/app.ico", len(out), "bytes;", sizes)
