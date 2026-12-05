#!/usr/bin/env python3
"""Читает запись кадров панели (AQ_PANEL_RECORD в бэкенде aquamarine): отчёт по кадрам + PNG.

Формат <префикс>.stripes: u32 frames, rowsPerFrame, rowBytes, step, width, height; u32 tsMs[frames];
затем кадры подряд (каждая step-я строка буфера, RGBA/RGBX в памяти).

  panel-record.py rec.stripes                 # отчёт: время кадра, яркость, отличия от предыдущего
  panel-record.py rec.stripes --png out.png   # + PNG последнего кадра (каждая step-я строка, сверху вниз)
  panel-record.py rec.stripes --png out.png --frame N
"""
import struct
import sys
import zlib


def load(path):
    d = open(path, 'rb').read()
    frames, rows, row_bytes, step, width, height = struct.unpack('<6I', d[:24])
    ts = struct.unpack('<%dI' % frames, d[24:24 + 4 * frames])
    per = rows * row_bytes
    off = 24 + 4 * frames
    data = [d[off + f * per:off + (f + 1) * per] for f in range(frames)]
    return dict(frames=frames, rows=rows, row_bytes=row_bytes, step=step, width=width, height=height, ts=ts, data=data)


def stats(frame, w, rb):
    n = s = bright = 0
    for y in range(0, len(frame) // rb, 4):
        row = frame[y * rb:(y + 1) * rb]
        for x in range(0, w * 4, 4 * 8):
            r, g, b = row[x], row[x + 1], row[x + 2]
            s += r + g + b
            n += 1
            if r + g + b >= 150:
                bright += 1
    return s / n / 3, bright / n


def to_png(rec, idx, path):
    """PNG кадра из записи. Строки в записи прорежены (каждая step-я) — восстанавливаем высоту
    повтором, иначе тонкий текст выглядит «вверх ногами» хотя данные корректны."""
    w, rb, rows, step = rec['width'], rec['row_bytes'], rec['rows'], rec['step']
    scale = 4  # выходной PNG: 1/4 по каждой оси (панель 1344x2992 -> 336x748)
    fr = rec['data'][idx]
    out = bytearray()
    for y in range(rows):
        row = fr[y * rb:(y + 1) * rb]
        line = b'\x00' + bytes(b for x in range(0, w * 4, 4 * scale) for b in row[x:x + 3])
        for _ in range(step // scale):
            out += line
    W, H = w // scale, rows * (step // scale)

    def chunk(t, dd):
        return struct.pack('>I', len(dd)) + t + dd + struct.pack('>I', zlib.crc32(t + dd) & 0xffffffff)

    png = b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', W, H, 8, 2, 0, 0, 0))
    png += chunk(b'IDAT', zlib.compress(bytes(out), 6)) + chunk(b'IEND', b'')
    open(path, 'wb').write(png)


def main():
    args = sys.argv[1:]
    if not args:
        print(__doc__)
        return 1
    rec = load(args[0])
    png = args[args.index('--png') + 1] if '--png' in args else None
    idx = int(args[args.index('--frame') + 1]) if '--frame' in args else rec['frames'] - 1
    print(f"запись: {rec['frames']} кадров, панель {rec['width']}x{rec['height']} (шаг строк {rec['step']}), "
          f"длительность {rec['ts'][-1]} мс")
    prev = None
    for f in range(rec['frames']):
        mean, bright = stats(rec['data'][f], rec['width'], rec['row_bytes'])
        chg = 'изм.' if prev is not None and rec['data'][f] != prev else ('первый' if prev is None else 'same')
        prev = rec['data'][f]
        dt = rec['ts'][f] - rec['ts'][f - 1] if f else 0
        print(f"  f{f:02d} t={rec['ts'][f]:5d} мс (+{dt:3d})  яркость={mean:6.1f}  светлые пиксели={bright:5.1%}  {chg}")
    if png:
        to_png(rec, idx, png)
        print(f"PNG кадра {idx}: {png}")
    return 0


if __name__ == '__main__':
    sys.exit(main())
