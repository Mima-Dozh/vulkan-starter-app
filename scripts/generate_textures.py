"""Generate original, reproducible PNG assets; the application loads the saved files.
Only Python standard library is needed. No runtime procedural texture generation.
"""
import math
from pathlib import Path
import struct
import zlib

ROOT = Path(__file__).resolve().parents[1] / 'assets' / 'textures'
SIZE = 256

def png(name, pixel):
    def chunk(kind, data):
        return struct.pack('>I', len(data)) + kind + data + struct.pack('>I', zlib.crc32(kind + data))
    raw = bytearray()
    for y in range(SIZE):
        raw.append(0)
        for x in range(SIZE):
            raw.extend(max(0, min(255, int(c))) for c in pixel(x, y))
    data = b'\x89PNG\r\n\x1a\n'
    data += chunk(b'IHDR', struct.pack('>IIBBBBB', SIZE, SIZE, 8, 2, 0, 0, 0))
    data += chunk(b'IDAT', zlib.compress(raw, 9)) + chunk(b'IEND', b'')
    (ROOT / name).write_bytes(data)

def brick(x, y):
    row = y // 32
    mortar = y % 32 < 3 or (x + (row % 2) * 32) % 64 < 3
    noise = ((x * 13 + y * 37) % 17) - 8
    return (65, 72, 78) if mortar else (155 + noise, 71 + noise, 43 + noise)

def metal(x, y):
    edge = x % 64 < 3 or y % 64 < 3
    rivet = (x % 64 - 9)**2 + (y % 64 - 9)**2 < 10
    return (18, 27, 35) if edge else ((210, 220, 228) if rivet else (80 + x % 3 * 3, 115 + x % 3 * 3, 140 + x % 3 * 3))

# Periodic gradient noise (Perlin) for a seamless emissive plasma pattern.
def perlin(x, y):
    ix, iy = math.floor(x), math.floor(y)
    tx, ty = x - ix, y - iy
    def gradient(a, b, dx, dy):
        angle = ((a % 4) * 127 + (b % 4) * 311) * 0.123
        return math.cos(angle) * dx + math.sin(angle) * dy
    def fade(t): return t*t*t*(t*(t*6-15)+10)
    def mix(a, b, t): return a+(b-a)*t
    return mix(mix(gradient(ix, iy, tx, ty), gradient(ix+1, iy, tx-1, ty), fade(tx)),
               mix(gradient(ix, iy+1, tx, ty-1), gradient(ix+1, iy+1, tx-1, ty-1), fade(tx)), fade(ty))

def glow(x, y):
    noise = perlin(x / SIZE * 4, y / SIZE * 4)
    strength = max(0, 1 - abs(noise) * 18)**3
    return (20 * strength, 180 * strength, 255 * strength)

ROOT.mkdir(parents=True, exist_ok=True)
png('brick_albedo.png', brick)  # No specular/emissive maps: exercises black fallback.
png('metal_albedo.png', metal)
png('metal_specular.png', lambda x,y: (200,)*3 if x % 64 > 3 and y % 64 > 3 else (5,)*3)
png('plasma_albedo.png', lambda x,y: (16 + (x//16+y//16)%2*8, 30, 44))
png('plasma_specular.png', lambda x,y: (110,)*3)
png('plasma_emissive.png', glow)
png('tiles_albedo.png', lambda x,y: (40,48,58) if x%64<3 or y%64<3 else ((170,180,190) if (x//64+y//64)%2 else (80,100,118)))
