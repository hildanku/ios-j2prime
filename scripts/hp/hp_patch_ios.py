#!/usr/bin/env python3
"""J2_V=16 (default 20): iOS v16 = v15 + perubahan kecil DI TEMPAT, langsung di volume yang sudah dipakai (tanpa mengirim image 3,9 GB, tanpa boot pertama lagi).
 1. IDS.framework: ambil jalur resmi "isNonUIInstall", jadi 11 layanan + aplikasi tak lagi menunggu/menyambung ulang identityservicesd (biang CPU jenuh #35).
 2. GraphicsServices _GSEventIsHardwareKeyboardAttached -> selalu "tidak"; daftar AppleKeyboards diisi.
 3. Nama perangkat (J2_NAMA), Reduce Motion + Reduce Transparency, ndoagent dimatikan, batas memori wifid/callservicesd/imagent/mediaserverd dinaikkan.
J2_V=17: iOS v17 = v16 + satu instruksi UIKitCore: +[_UIRemoteKeyboards enabled] = NO, jadi keyboard digambar aplikasi sendiri (jalur resmi Apple),
 tanpa pengatur keyboard di SpringBoard. Dugaan: di #36 keyboard dianggap tampil, tetapi cache gambar tombol kosong.
J2_V=18: iOS v18 = v17 +
 1. Keyboard: layar kita 270 poin, tata letak Apple paling sempit 320, jadi keyboardPrefixForWidth: mengembalikan nil (tanpa bentuk, tinggi 0).
    Kini memakai yang tersempit, dan x + lebar semua kotak tombol dikali 270/320 di CGRectForOffset:. Landscape (480) ikut mengecil; belum diurus.
 2. ProofReader: dataBundlesForLanguage: -> larik kosong (folder ProofReader.framework tak ada di image; Safari crash 3x di #37).
 3. BTAudioHALPlugin tak dimuat. KELIRU: mediaserverd malah memakan 1,1 GB (#38); dibatalkan di v19.
J2_V=19: iOS v19 = v18 + plist BTAudioHALPlugin dikembalikan + biner plugin selalu menunggu 1 dtk sebelum menyambung ulang ke bluetoothd
 (jalurnya memang ada, tetapi hanya dipakai pada syarat tertentu; tanpa jeda = satu inti penuh). Hash halaman di CodeDirectory ikut diperbarui.
 KELIRU: jalur tunda kadang mengirim lewat sambungan kosong (SIGSEGV), dan VirtualAudio.plugin lalu memakan 1,1 GB (#39, home screen tak muncul).
J2_V=20: iOS v20 = v19 dgn biner BTAudioHALPlugin asli (kembali seperti #36/#37; satu inti dipakai mediaserverd sampai VirtualAudio dibereskan).
HP di TWRP, volume harus bersih dan jurnal kosong. Blok asli disimpan ke CADANGAN.json.
Pakai: hp_patch_ios.py CADANGAN.json                         -> hanya periksa (baca)
       J2_CONFIRM_USERDATA=ya hp_patch_ios.py CADANGAN.json    -> tulis; WAJIB izin user eksplisit
       J2_CONFIRM_USERDATA=ya hp_patch_ios.py CADANGAN.json --balik   -> kembalikan blok asli
       J2_IMG=berkas.img ...                                    -> image lokal (berkas yang hanya ada di HP dilewati)"""
import base64, hashlib, json, os, plistlib, struct, subprocess, sys, tempfile
BAK, MODE = sys.argv[1], "".join(sys.argv[2:3])
V = os.environ.get("J2_V", "20")
YA = os.environ.get("J2_CONFIRM_USERDATA") == "ya"
NAMA = os.environ.get("J2_NAMA", "J2 Prime by svegalabs")
CACHE = 0x161B3648 - 0x52F8648                      # awal dyld_shared_cache_arm64 di volume
SLOT0 = 0x4B655FDF - 0x52F8 * 32                    # hash halaman 0, relatif terhadap awal cache
ADRP = lambda pc, to, rd: 0x90000000 | ((((to >> 12) - (pc >> 12)) & 3) << 29) | (((((to >> 12) - (pc >> 12)) >> 2) & 0x7FFFF) << 5) | rd
DSC = {"20": [], "19": [], "18": [(0x27B2B3BC, [(0x14000006, 0x14000001)]),            # tak ada yang cocok -> pakai lebar terakhir (terkecil)
       (0x27B2ABEC, [(0xF9400FE8, 0x1E2D7004), (None, 0x1E240800), (None, 0x1E240842), (None, 0xD503201F), (None, 0xD503201F), (None, 0xD503201F)]),  # fmov s4, #0.84375; fmul s0; fmul s2; pemeriksaan stack dilepas
       (0x0916EFFC, [(None, ADRP(0x18916EFFC, 0x1ADC1B000, 8))]), (0x0916F000, [(None, 0x9103E901)])],                 # arrayWithObject: -> array
       "17": [(0x2D584064, [(0x320003E0, 0x52800000)])], "16": [(0xC5EC0D4, [(0x3700067A, 0x14000033)]),     # -[IDSDaemonController _connectToDaemonWithLaunch:...]
       (0xC5F01C4, [(0x37002115, 0x14000108)]),
       (0x3054D2C, [(None, 0x52800000), (None, 0xD65F03C0)])]}[V]

here = os.path.dirname(os.path.abspath(__file__))
argv, sys.argv = sys.argv, ["x", "ls", "/"]
H = {"__name__": "peek", "__file__": "peek"}
exec(compile(open(os.path.join(here, "hp_hfs_peek.py")).read().split("\nsrc = sys.argv[2]")[0], "hp_hfs_peek", "exec"), H)
rd, BS, NS, IMG = H["rd"], H["BS"], H["NS"], H["IMG"]
DEV, G2 = H["DEV"], H["G2"]
assert BS == 4096
if not IMG:
    assert H["adb"]("grep -c mmcblk0p29 /proc/mounts").strip() == b"0", "p29 sedang di-mount"
vh = rd(1024, 512)
assert struct.unpack(">I", vh[4:8])[0] & 0x100, "volume TIDAK bersih"
ji = struct.unpack(">I", vh[12:16])[0]
if struct.unpack(">I", vh[4:8])[0] & 0x2000 and ji and not rd(ji * BS, 4)[3] & 4:     # 4 = jurnal belum pernah dipakai (golden)
    joff, jsz = struct.unpack(">QQ", rd(ji * BS + 36, 16))
    jh = rd(joff, 48)
    en = "<" if jh[:4] == b"xLNJ" else ">"
    st, end = struct.unpack(en + "QQ", jh[8:24])
    assert jh[:4] in (b"xLNJ", b"JNLx") and st == end, "jurnal belum kosong"
    print("jurnal kosong (start = end = %#x)" % st)

if MODE == "--balik":
    new = {o: base64.b64decode(b) for o, b in json.load(open(BAK))}
else:
    W = []
    for off, ins in DSC:
        pg = off & ~0xFFF
        p, slot = bytearray(rd(CACHE + pg, 4096)), CACHE + SLOT0 + (pg >> 12) * 32
        assert hashlib.sha256(p).digest() == rd(slot, 32), "hash halaman %#x tak cocok" % pg
        for i, (old, nw) in enumerate(ins):
            o = off - pg + 4 * i
            cur, = struct.unpack("<I", p[o:o + 4])
            print("cache+%#x: %08x -> %08x" % (off + 4 * i, cur, nw))
            assert cur != nw and old in (None, cur), "instruksi lain dari dugaan"
            p[o:o + 4] = struct.pack("<I", nw)
        W += [(CACHE + pg, bytes(p)), (slot, hashlib.sha256(p).digest())]

    def locate(par, name):
        """offset fisik rekaman katalog (awal data) untuk berkas `name` di folder `par`"""
        def phys(o):
            for s, c in H["CAT"][1]:
                if o < c * BS:
                    return s * BS + o
                o -= c * BS
            raise IOError("katalog terpecah")
        n = H["ROOT"]
        while True:
            nx, kind, rs = H["node"](n)
            if kind == -1:
                break
            pick = None
            for r in rs:
                if pick is None or H["key"](r)[0] < par:
                    pick, = struct.unpack(">I", H["key"](r)[2][:4])
            n = pick
        while n:
            nx, kind, rs = H["node"](n)
            pos = 14
            for r in rs:
                p, nm, v = H["key"](r)
                if p == par and nm == name and struct.unpack(">H", v[:2])[0] == 2:
                    return phys(n * NS + pos + len(r) - len(v)), v
                pos += len(r)
            n = nx
        return None

    def ubah(path, fn):
        d, name = path.rsplit("/", 1)
        try:
            r = locate(H["resolve"](d)[2], name)
        except SystemExit:
            r = None
        if r is None:
            assert IMG, "tak ada: " + path
            print("dilewati (tak ada di image): " + path)
            return
        pos, v = r
        assert rd(pos, len(v)) == v, "letak rekaman katalog salah"
        size, ext, nb = H["fork"](v[88:168])
        raw = H["fread"]((size, ext, nb), 0, size)
        assert size and len(raw) == size and sum(c for _, c in ext) == nb and not v[41] & 0x20, "berkas kosong/terpecah/terkompres"
        o = plistlib.loads(raw)
        fn(o)
        b = plistlib.dumps(o, fmt=plistlib.FMT_XML if raw[:5] == b"<?xml" else plistlib.FMT_BINARY, sort_keys=False)
        assert len(b) <= nb * BS, "tak muat di blok lama"
        rest = b.ljust(max(size, len(b)), b"\0")
        for s, c in ext:
            if rest:
                W.append((s * BS, rest[:c * BS]))
                rest = rest[c * BS:]
        W.append((pos + 88, struct.pack(">Q", len(b))))
        print("%s: %d -> %d byte" % (path, size, len(b)))

    def biner(path, off, old, nw):
        """ubah satu instruksi di biner + hash halaman sha256 di CodeDirectory-nya"""
        d, name = path.rsplit("/", 1)
        pos, v = locate(H["resolve"](d)[2], name)
        size, ext, nb = H["fork"](v[88:168])
        b = H["fread"]((size, ext, nb), 0, size)
        assert len(b) == size and not v[41] & 0x20 and sum(c for _, c in ext) == nb, "berkas terkompres/terpecah"
        assert struct.unpack("<I", b[off:off + 4])[0] == old, "instruksi lain dari dugaan"
        o = 32
        for _ in range(struct.unpack("<I", b[16:20])[0]):
            c, z = struct.unpack("<II", b[o:o + 8])
            if c == 0x1D:
                so, = struct.unpack("<I", b[o + 8:o + 12])
            o += z
        cd = so + struct.unpack(">I", b[so + 16:so + 20])[0]
        assert struct.unpack(">I", b[cd:cd + 4])[0] == 0xFADE0C02 and b[cd + 36:cd + 40] == b"\x20\x02" + b[cd + 38:cd + 39] + b"\x0c", "CodeDirectory lain"
        pg = off >> 12
        slot = cd + struct.unpack(">I", b[cd + 16:cd + 20])[0] + pg * 32
        page = bytearray(b[pg << 12:(pg + 1) << 12])
        assert hashlib.sha256(page).digest() == b[slot:slot + 32], "hash halaman tak cocok"
        page[off & 4095:(off & 4095) + 4] = struct.pack("<I", nw)

        def vol(q):
            for s, c in ext:
                if q < c * BS:
                    return s * BS + q
                q -= c * BS
        dg = hashlib.sha256(page).digest()
        W.append((vol(off), struct.pack("<I", nw)))
        for i in range(32):                         # per byte: slot boleh melintasi batas blok
            W.append((vol(slot + i), dg[i:i + 1]))
        print("%s+%#x: %08x -> %08x" % (path, off, old, nw))

    if V == "16":
        PREF = "/private/var/mobile/Library/Preferences/"
        ubah(PREF + "com.apple.Accessibility.plist", lambda o: o.update(ReduceMotionEnabled=True, EnhancedBackgroundContrastEnabled=True))
        ubah(PREF + ".GlobalPreferences.plist", lambda o: o.update(AppleKeyboards=["en_US@sw=QWERTY;hw=Automatic", "emoji@sw=Emoji"]))
        ubah("/private/var/root/Library/Lockdown/data_ark.plist", lambda o: o.update({"-DeviceName": NAMA}))

        def host(o):
            o["System"]["System"].update(ComputerName=NAMA, HostName="J2-Prime")
            o["System"]["Network"]["HostNames"]["LocalHostName"] = "J2-Prime"
        ubah("/private/var/preferences/SystemConfiguration/preferences.plist", host)
        ubah("/private/var/db/com.apple.xpc.launchd/disabled.plist", lambda o: o.update({"com.apple.ndoagent": True}))

        def mem(o):
            q = o["Version4"]["Daemon"]["Override"]
            for k, a in (("com.apple.wifid", 40), ("com.apple.telephonyutilities.callservicesd", 60), ("com.apple.imagent", 80)):
                q[k].update(ActiveSoftMemoryLimit=a, InactiveHardMemoryLimit=a)
            q["com.apple.mediaserverd"]["InactiveHardMemoryLimit"] = 90
        ubah("/System/Library/LaunchDaemons/com.apple.jetsamproperties.N51.plist", mem)

    if V == "20":
        biner("/Library/Audio/Plug-Ins/HAL/BTAudioHALPlugin.driver/BTAudioHALPlugin", 0x25148, 0x14000003, 0x34000380)
    if V == "19":
        P, U = "/Library/Audio/Plug-Ins/HAL/BTAudioHALPlugin.driver/", "53B219F2-4191-4DD7-97CD-DE65E85B2780"
        ubah(P + "Info.plist", lambda o: o.update(CFPlugInFactories={U: "AudioServerPlugIn_Create"}, CFPlugInTypes={"443ABAB8-E7B3-491A-B985-BEB9187030DB": [U]}))
        biner(P + "BTAudioHALPlugin", 0x25148, 0x34000380, 0x14000003)       # cbz -> b: selalu lewat dispatch_after 1 dtk
    if V == "18":
        ubah("/Library/Audio/Plug-Ins/HAL/BTAudioHALPlugin.driver/Info.plist", lambda o: o.update(CFPlugInTypes={}, CFPlugInFactories={}))

    new = {}
    for o, b in W:                                  # gabungkan ke blok 4 KiB
        while b:
            k = o & ~4095
            n = min(len(b), k + 4096 - o)
            cur = bytearray(new.get(k) or rd(k, 4096))
            cur[o - k:o - k + n] = b[:n]
            new[k] = bytes(cur)
            o, b = o + n, b[n:]
new = {k: b for k, b in new.items() if b != rd(k, 4096)}
print("%d blok 4 KiB berubah, %d KiB; sha256 gabungan %s" % (len(new), len(new) * 4, hashlib.sha256(b"".join(struct.pack(">Q", k) + new[k] for k in sorted(new))).hexdigest()))
if not YA:
    IMG or H["adb"]("losetup -d %s" % H["LOOP"])
    sys.exit("hanya periksa; tidak menulis")
if MODE != "--balik":
    assert not os.path.exists(BAK), "cadangan sudah ada"
    json.dump([(k, base64.b64encode(rd(k, 4096)).decode()) for k in sorted(new)], open(BAK, "w"))
if IMG:
    fd = os.open(IMG, os.O_RDWR)
    for k in new:
        assert os.pwrite(fd, new[k], k) == 4096
    os.fsync(fd)
    get = lambda k: os.pread(fd, 4096, k)
else:
    adb = H["adb"]
    adb("losetup -d %s; losetup -o %d %s %s" % (H["LOOP"], G2, H["LOOP"], DEV))
    ks = sorted(new)
    with tempfile.NamedTemporaryFile() as t:
        t.write(b"".join(new[k] for k in ks))
        t.flush()
        subprocess.run(["adb", "push", t.name, "/tmp/j2_v16"], check=True, stdout=subprocess.DEVNULL)
    where = lambda k: (DEV, k // 4096) if k < G2 else (H["LOOP"], (k - G2) // 4096)
    want = hashlib.md5(b"".join(new[k] for k in ks)).hexdigest().encode()
    assert adb("md5sum /tmp/j2_v16")[:32] == want, "kiriman ke HP rusak; belum ada yang ditulis"
    r = adb("; ".join("dd if=/tmp/j2_v16 of=%s bs=4096 skip=%d seek=%d count=1 conv=notrunc,fsync 2>/dev/null || echo GAGAL" % (where(k)[0], i, where(k)[1]) for i, k in enumerate(ks)))
    adb("sync; echo 3 > /proc/sys/vm/drop_caches")
    assert not r.strip(), r
    get = lambda k: adb("dd if=%s bs=4096 skip=%d count=1 2>/dev/null" % where(k))
bad = [k for k in new if get(k) != new[k]]
IMG or H["adb"]("losetup -d %s; rm -f /tmp/j2_v16" % H["LOOP"])
sys.exit("BACA-BALIK TIDAK COCOK: %s" % bad if bad else "SELESAI: baca-balik %d blok COCOK" % len(new))
