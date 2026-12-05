#!/usr/bin/env python3
"""Читает запись кадров панели (AQ_PANEL_RECORD в бэкенде aquamarine).

Формат <префикс>.stripes: u32 frames, rowsPerFrame, rowBytes, step, width, height; u32 tsMs[frames];
затем кадры подряд (каждая step-я строка буфера, RGBA/RGBX в памяти).

  panel-record.py rec.stripes
  panel-record.py rec.stripes --png out.png [--frame N] [--scale 2]
  panel-record.py rec.stripes --png-all logs/device/vsync-frames --tears --scale 2
"""
import os
import statistics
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
    return (s / n / 3 if n else 0.0), (bright / n if n else 0.0)


def line_x_per_row(frame, w, rb):
    """Центр самой длинной белой серии в каждой прореженной строке (скан-линия)."""
    xs = []
    for i in range(len(frame) // rb):
        row = frame[i * rb:(i + 1) * rb]
        best = (0, 0.0)  # length, centroid
        run = []
        for x in range(w):
            p = x * 4
            if p + 2 >= len(row):
                break
            if row[p] > 200 and row[p + 1] > 200 and row[p + 2] > 200:
                run.append(x)
            elif run:
                if len(run) > best[0]:
                    best = (len(run), sum(run) / len(run))
                run = []
        if run and len(run) > best[0]:
            best = (len(run), sum(run) / len(run))
        xs.append(best[1] if best[0] >= 3 else None)
    return xs


def tear_score(xs, step):
    """Скачок dx между соседними строками относительно медианы. Tear ≈ ступенька на диагонали."""
    dx = []
    for a, b in zip(xs, xs[1:]):
        if a is None or b is None:
            continue
        dx.append(b - a)
    if len(dx) < 8:
        return 0.0, 0
    med = statistics.median(dx)
    worst, at = 0.0, 0
    for i, d in enumerate(dx):
        err = abs(d - med)
        if err > worst:
            worst, at = err, i
    return worst, at


def to_png(rec, idx, path, scale=2):
    w, rb, rows, step = rec['width'], rec['row_bytes'], rec['rows'], rec['step']
    scale = max(1, min(scale, step))
    fr = rec['data'][idx]
    out = bytearray()
    for y in range(rows):
        row = fr[y * rb:(y + 1) * rb]
        line = b'\x00' + bytes(b for x in range(0, w * 4, 4 * scale) for b in row[x:x + 3])
        for _ in range(max(1, step // scale)):
            out += line
    W, H = max(1, w // scale), rows * max(1, step // scale)

    def chunk(t, dd):
        return struct.pack('>I', len(dd)) + t + dd + struct.pack('>I', zlib.crc32(t + dd) & 0xffffffff)

    png = b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', W, H, 8, 2, 0, 0, 0))
    png += chunk(b'IDAT', zlib.compress(bytes(out), 6)) + chunk(b'IEND', b'')
    os.makedirs(os.path.dirname(path) or '.', exist_ok=True)
    open(path, 'wb').write(png)


def parse_args(argv):
    path = None
    png = None
    png_all = None
    frame = None
    scale = 2
    tears = False
    i = 0
    while i < len(argv):
        a = argv[i]
        if a == '--png':
            i += 1
            png = argv[i]
        elif a == '--png-all':
            i += 1
            png_all = argv[i]
        elif a == '--frame':
            i += 1
            frame = int(argv[i])
        elif a == '--scale':
            i += 1
            scale = int(argv[i])
        elif a == '--tears':
            tears = True
        elif not a.startswith('-'):
            path = a
        else:
            raise SystemExit(f'unknown flag: {a}')
        i += 1
    if not path:
        print(__doc__)
        raise SystemExit(1)
    return path, png, png_all, frame, scale, tears


def main():
    path, png, png_all, frame, scale, tears = parse_args(sys.argv[1:])
    rec = load(path)
    n = rec['frames']
    ts = rec['ts']
    print(f"запись: {n} кадров, панель {rec['width']}x{rec['height']} (шаг строк {rec['step']}), "
          f"длительность {ts[-1] if ts else 0} мс")

    dts = [ts[f] - ts[f - 1] if f else 0 for f in range(n)]
    suspects = []
    prev = None
    for f in range(n):
        mean, bright = stats(rec['data'][f], rec['width'], rec['row_bytes'])
        chg = 'изм.' if prev is not None and rec['data'][f] != prev else ('первый' if prev is None else 'same')
        prev = rec['data'][f]
        flags = []
        jump, at = 0.0, 0
        if tears:
            xs = line_x_per_row(rec['data'][f], rec['width'], rec['row_bytes'])
            jump, at = tear_score(xs, rec['step'])
            if jump >= max(12.0, rec['step'] * 1.4):
                flags.append(f'tearΔx={jump:.0f}px @row {at}')
        if f and dts[f] >= 14:
            flags.append(f'late +{dts[f]}ms')
        if flags:
            suspects.append((f, flags, jump, dts[f]))
        mark = ('  ** ' + '; '.join(flags)) if flags else ''
        print(f"  f{f:03d} t={ts[f]:5d} мс (+{dts[f]:3d})  яркость={mean:6.1f}  светлые={bright:5.1%}  {chg}{mark}")

    if suspects:
        print(f"\nподозрительные кадры ({len(suspects)}):")
        for f, flags, _, _ in suspects:
            print(f"  f{f:03d}  {'; '.join(flags)}")
    else:
        print("\nподозрительных кадров нет (порог tear 12px / late 14мс)")

    if png:
        idx = rec['frames'] - 1 if frame is None else frame
        to_png(rec, idx, png, scale)
        print(f"PNG кадра {idx}: {png}")
    if png_all:
        os.makedirs(png_all, exist_ok=True)
        for f in range(n):
            to_png(rec, f, os.path.join(png_all, f'f{f:03d}.png'), scale)
        print(f"PNG всех кадров: {png_all}/fXXX.png ({n} шт.)")
        if suspects:
            with open(os.path.join(png_all, 'suspects.txt'), 'w') as out:
                for f, flags, jump, dt in suspects:
                    out.write(f'f{f:03d}.png  {"; ".join(flags)}\n')
            print(f"список: {png_all}/suspects.txt")
    return 0


if __name__ == '__main__':
    sys.exit(main())
