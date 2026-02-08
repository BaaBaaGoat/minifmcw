#!/usr/bin/env python3
# -*- coding: utf-8 -*-

import math

def bitrev(x: int, bits: int) -> int:
    r = 0
    for _ in range(bits):
        r = (r << 1) | (x & 1)
        x >>= 1
    return r

def gen_tables(N=16384, out_path="fft_tables.c", header_path=None):
    assert (N & (N - 1)) == 0, "N must be power of two"
    logN = int(math.log2(N))
    assert 2 ** logN == N

    # Match your loop: l=1..N/4, then reverse logN bits, then >> 1.
    # We'll generate size (N/4 + 1) so indices up to N/4 are valid.
    bitrev_len = N // 4 + 1
    bitrev_tab = [0] * bitrev_len
    for l in range(1, N // 4 + 1):
        bitrev_tab[l] = bitrev(l, logN) >> 1

    # Twiddle: twiddleCoef[2*i]=cos(2*pi*i/N), twiddleCoef[2*i+1]=sin(...)
    tw_len = 2 * N
    tw = [0.0] * tw_len
    for i in range(N):
        ang = 2.0 * math.pi * i / float(N)
        tw[2 * i] = math.cos(ang)
        tw[2 * i + 1] = -math.sin(ang)

    def fmt_f32(x: float) -> str:
        # C float literal; keep enough digits for float32
        if abs(x) < 1e-20:
            x = 0.0
        return f"{x:.9g}f"

    with open(out_path, "w", encoding="utf-8") as f:
        f.write("/* Auto-generated FFT tables */\n")
        f.write("#include <stdint.h>\n\n")
        f.write(f"#define FFT_N ({N})\n")
        f.write(f"#define FFT_LOGN ({logN})\n\n")

        f.write(f"const uint16_t BitRevTable[{bitrev_len}] = {{\n")
        for i in range(bitrev_len):
            f.write(f"  {bitrev_tab[i]},\n")
        f.write("};\n\n")

        f.write(f"const float twiddleCoef[{tw_len}] = {{\n")
        for i in range(tw_len):
            f.write(f"  {fmt_f32(tw[i])},\n")
        f.write("};\n")

    if header_path:
        with open(header_path, "w", encoding="utf-8") as h:
            h.write("/* Auto-generated FFT tables declarations */\n")
            h.write("#pragma once\n")
            h.write("#include <stdint.h>\n\n")
            h.write(f"#define FFT_N ({N})\n")
            h.write(f"#define FFT_LOGN ({logN})\n")
            h.write(f"extern const uint16_t BitRevTable[{bitrev_len}];\n")
            h.write(f"extern const float twiddleCoef[{tw_len}];\n")

if __name__ == "__main__":
    # Generates fft_tables.c (and optionally fft_tables.h)
    gen_tables(N=8192, out_path="1.c", header_path="2.h")