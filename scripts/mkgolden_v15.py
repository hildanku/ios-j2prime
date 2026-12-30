#!/usr/bin/env python3
"""Golden v15 = v13 + tambalan kecil DI TEMPAT (tanpa menyalin 3,9 GB); blok asli disimpan supaya bisa dibalik. TIDAK menulis ke HP.
 1. IMFoundation `_IMLogGenerateStackshotWithReason` -> ret : ~90 laporan "X timed out connecting to ..." per sesi (uji #33: ±separuh waktu).
 2. CoreFoundation `CFDictionaryApplyFunction(NULL)` -> kembali : SpringBoard crash 2x di #33 (CVPixelBufferCreateWithIOSurface menerima
    IOSurfaceCopyAllValues = NULL karena kernel kita belum menyimpan atribut surface). Cek NULL disisipkan di 0xe25c60 dgn
    merapatkan `add`+`ldr`. RALAT v14: menimpa 0xe25c54 merusak dict Objective-C (blok itu juga tujuan 0xe25c90/0xe25ca8) -> crash beruntun di #34.
 3. disabled.plist: layanan yang tak berguna di HP ini.
Pakai: mkgolden_v15.py IMG CADANGAN.json [--tulis | --balik]   (tanpa opsi: hanya periksa)"""
import base64, hashlib, json, os, plistlib, struct, sys
IMG, BAK = sys.argv[1], sys.argv[2]
MODE = sys.argv[3] if len(sys.argv) > 3 else ""
CACHE = 0x161B3648 - 0x52F8648                      # awal dyld_shared_cache_arm64 di image (lihat patch_dsc_nogpu.py)
SLOT0 = 0x4B655FDF - 0x52F8 * 32                    # hash halaman 0, relatif terhadap awal cache
RET = 0xD65F03C0
PATCH = [(0xBC6B460, [(None, RET)]),
         (0xE25C60, [(0xF9400008, 0xB4FFFF20), (0x901CB7E9, 0xF9400008), (0x91034129, 0x901CB7E9), (0xF9400129, 0xF9406929)])]
OFF = """com.apple.assistantd com.apple.sharingd com.apple.rapportd com.apple.passd com.apple.akd com.apple.healthd com.apple.apsd
com.apple.carkitd com.apple.cloudd com.apple.CallHistorySyncHelper com.apple.SafariBookmarksSyncAgent com.apple.parsecd com.apple.analyticsd
com.apple.aggregated com.apple.atc com.apple.awdd com.apple.rtcreportingd com.apple.adid com.apple.OTATaskingAgent
com.apple.softwareupdateservicesd""".split()

if MODE == "--balik":
    f = open(IMG, "r+b")
    for o, b in json.load(open(BAK)):
        f.seek(o)
        f.write(base64.b64decode(b))
    f.flush()
    os.fsync(f.fileno())
    sys.exit("blok asli dikembalikan")

# pembaca HFS dari hp_hfs_peek.py (mode image lokal)
os.environ["J2_IMG"] = IMG
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "hp/hp_hfs_peek.py")).read().split("\nsrc = sys.argv[2]")[0]
H = {"__name__": "peek", "__file__": "peek"}
exec(compile(src, "hp_hfs_peek", "exec"), H)
fd = os.open(IMG, os.O_RDWR if MODE == "--tulis" else os.O_RDONLY)
W = []                                              # (offset, isi baru)

for off, ins in PATCH:
    pg = off & ~0xFFF
    p = bytearray(os.pread(fd, 4096, CACHE + pg))
    slot = CACHE + SLOT0 + (pg >> 12) * 32
    assert hashlib.sha256(p).digest() == os.pread(fd, 32, slot), "hash halaman %#x tak cocok" % pg
    for i, (old, new) in enumerate(ins):
        o = off - pg + 4 * i
        cur = struct.unpack("<I", p[o:o + 4])[0]
        print("cache+%#x: %08x -> %08x" % (off + 4 * i, cur, new))
        assert cur != new and (old is None or cur == old), "instruksi lain dari dugaan"
        p[o:o + 4] = struct.pack("<I", new)
        W.append((CACHE + off + 4 * i, struct.pack("<I", new)))
    W.append((slot, hashlib.sha256(p).digest()))

e = H["resolve"]("/private/var/db/com.apple.xpc.launchd/disabled.plist")
v, BS = e[4], H["BS"]
size, ext, nb = H["fork"](v[88:168])
raw = H["fread"]((size, ext, nb), 0, size)
d = plistlib.loads(raw)
known = set()
for c in H["children"](H["resolve"]("/System/Library/LaunchDaemons")[2]):
    if c[0].endswith(".plist"):
        k = H["fork"](c[4][88:168])
        if k[0]:
            try:
                known.add(plistlib.loads(H["fread"](k, 0, k[0])).get("Label"))
            except Exception:
                pass
miss = [x for x in OFF if x not in known]
assert not miss, "label tak dikenal: %s" % miss
d.update({x: True for x in OFF})
new = plistlib.dumps(d, fmt=plistlib.FMT_XML if raw[:5] == b"<?xml" else plistlib.FMT_BINARY)
assert len(new) <= nb * BS and len(ext) == 1, "tak muat di blok lama"
W.append((ext[0][0] * BS, new.ljust(max(size, len(new)), b"\0")))
# ukuran logis di rekaman katalog: cari rekaman ini di fork katalog
cs, cext, _ = H["CAT"]
pos = []
for s, c in cext:
    b = os.pread(fd, c * BS, s * BS)
    i = b.find(v[:168])
    while i >= 0:
        pos.append(s * BS + i)
        i = b.find(v[:168], i + 1)
assert len(pos) == 1, "rekaman katalog ditemukan %d kali" % len(pos)
W.append((pos[0] + 88, struct.pack(">Q", len(new))))
print("disabled.plist: %d -> %d byte, %d layanan" % (size, len(new), len(d)))

if MODE == "--tulis":
    assert not os.path.exists(BAK), "cadangan sudah ada"
    json.dump([(o, base64.b64encode(os.pread(fd, len(b), o)).decode()) for o, b in W], open(BAK, "w"))
    for o, b in W:
        assert os.pwrite(fd, b, o) == len(b)
    os.fsync(fd)
    for o, b in W:
        assert os.pread(fd, len(b), o) == b
    print("DITULIS %d tempat; cadangan %s" % (len(W), BAK))
else:
    print("hanya periksa: %d tempat akan diubah" % len(W))
