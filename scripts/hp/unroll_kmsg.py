#!/usr/bin/env python3
"""Urutkan log kernel yang bagian akhirnya melingkar (patch 5200). Pakai: python3 -I unroll_kmsg.py MASUK KELUAR"""
import sys
HEAD = 40960
CAP = 65536 - 12


def unroll(b: bytes) -> bytes:
    cur = b.rfind(b"\x01", HEAD)
    if cur < 0:
        return b
    # /proc/last_kmsg menambah kepala/ekor sendiri: cari awal data dari penanda, bukan dari offset tetap
    off = b.find(b"\n", 0, 200) + 1 if b.startswith(b"ram console header") else 0
    lo, hi = off + HEAD, off + CAP
    return b[:lo] + b"\n~~~~ log terpotong; lanjut dari ring ~~~~\n" + b[cur + 1:hi] + b[lo:cur] + b[hi:]


if __name__ == "__main__":
    open(sys.argv[2], "wb").write(unroll(open(sys.argv[1], "rb").read()))
