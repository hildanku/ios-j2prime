#!/usr/bin/env python3
"""Buat image HFSX (HFS+ case-sensitive, tanpa jurnal) dari sebuah direktori, tanpa mount/root/hfsprogs.
Ditulis dari Apple TN1150 (HFS Plus Volume Format). Dipakai agar berkas Apple (launchd, dyld, shared cache) tak perlu diunggah ke CI:
image dibuat lokal. Semua berkas disimpan kontigu (satu extent), pemilik root:wheel, mode dari stat sumber.

Pakai: mkhfsx_j2.py OUT.img SRC_DIR [--label NAMA] [--slack-mb N] [--mkdir DIR ...]
  --mkdir DIR   buat direktori kosong tambahan (mis. dev, private/var) bila belum ada di SRC_DIR
Ukuran image = isi + metadata + slack (default 64 MB), dibulatkan ke blok 4096."""
import argparse, os, stat, struct, sys, time

BS = 4096
NODE = 4096
HFS_EPOCH = 2082844800


def be(fmt, *a):
    return struct.pack('>' + fmt, *a)


def uname(s):
    if ':' in s:
        raise SystemExit('nama berisi ":" tak didukung: %r' % s)
    b = s.encode('utf-16-be')
    return be('H', len(b) // 2) + b


def ckey(parent, name):
    n = uname(name)
    return be('HI', 4 + len(n), parent) + n          # keyLength (tanpa dirinya) + parentID + nodeName


def sortkey(parent, name):
    return (parent, tuple(struct.unpack('>%dH' % (len(name.encode('utf-16-be')) // 2), name.encode('utf-16-be'))))


def forkdata(size, start, nblocks):
    ext = be('II', start, nblocks) if nblocks else be('II', 0, 0)
    ext += b'\0' * (64 - len(ext))
    return be('QII', size, 0, nblocks) + ext


def pad2(b):
    return b + (b'\0' if len(b) & 1 else b'')


def build_btree(records, max_key, attrs, cmp_type, nodes_for_empty=1, fill=1.0, spare=(0, 0.0)):
    """records: daftar (key_bytes, data_bytes) terurut. Kembalikan (bytes, totalNodes).
    fill  = batas isi tiap node (0..1); <1 menyisakan ruang agar penyisipan tak langsung memecah node.
    spare = (min_node, pecahan): node KOSONG tambahan (ditandai bebas di bitmap, freeNodes di header). Tanpa ini B-tree penuh dan kernel
            harus memperpanjang berkas B-tree saat membuat berkas/folder baru -> gagal ENOSPC (mis. analyticsd: create_directory)."""
    LIMIT = int(NODE * fill)
    def rec_size(k, d):
        return len(pad2(k)) + len(d)
    leaves, cur, used = [], [], 14 + 2
    for k, d in records:
        s = rec_size(k, d) + 2
        if cur and used + s > LIMIT:
            leaves.append(cur); cur, used = [], 14 + 2
        cur.append((k, d)); used += s
    if cur:
        leaves.append(cur)
    nodes = [None]                                    # indeks 0 = header, diisi nanti
    def mknode(kind, height, recs, flink, blink):
        n = bytearray(NODE)
        n[0:14] = be('IIbBHH', flink, blink, kind, height, len(recs), 0)
        off, offs = 14, []
        for k, d in recs:
            offs.append(off)
            b = pad2(k) + d
            n[off:off + len(b)] = b; off += len(b)
        offs.append(off)
        for i, o in enumerate(offs):
            n[NODE - 2 * (i + 1):NODE - 2 * i] = be('H', o)
        return bytes(n)
    level = []                                        # (firstkey, nodeno)
    for i, recs in enumerate(leaves):
        no = len(nodes)
        nodes.append(mknode(-1, 1, recs, no + 1 if i + 1 < len(leaves) else 0, no - 1 if i else 0))
        level.append((recs[0][0], no))
    first_leaf, last_leaf = (1, len(leaves)) if leaves else (0, 0)
    height = 1
    while len(level) > 1:
        height += 1
        ups, cur, used, first = [], [], 14 + 2, None
        grouped = []
        for k, no in level:
            r = (k, be('I', no))
            s = rec_size(*r) + 2
            if cur and used + s > LIMIT:
                grouped.append(cur); cur, used = [], 14 + 2
            cur.append(r); used += s
        if cur:
            grouped.append(cur)
        level = []
        for i, recs in enumerate(grouped):
            no = len(nodes)
            nodes.append(mknode(0, height, recs, no + 1 if i + 1 < len(grouped) else 0, no - 1 if i else 0))
            level.append((recs[0][0], no))
    root = level[0][1] if level else 0
    used_nodes = max(len(nodes), nodes_for_empty)
    nspare = max(spare[0], int(used_nodes * spare[1]))
    total = used_nodes + nspare
    hdr = bytearray(NODE)
    hdr[0:14] = be('IIbBHH', 0, 0, 1, 0, 3, 0)
    hdr[14:14 + 106] = be('HIIIIHHIIHIBBI', height if leaves else 0, root, len(records), first_leaf, last_leaf, NODE, max_key,
                         total, nspare, 0, NODE, 0, cmp_type, attrs) + b'\0' * 64
    mapoff = 14 + 106 + 128
    for i in range(used_nodes):
        hdr[mapoff + i // 8] |= 0x80 >> (i % 8)
    offs = [14, 14 + 106, 14 + 106 + 128, NODE - 8]
    for i, o in enumerate(offs):
        hdr[NODE - 2 * (i + 1):NODE - 2 * i] = be('H', o)
    nodes[0] = bytes(hdr)
    while len(nodes) < total:
        nodes.append(b'\0' * NODE)
    return b''.join(nodes), total


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('out'); ap.add_argument('src')
    ap.add_argument('--label', default='j2root'); ap.add_argument('--slack-mb', type=float, default=64)
    ap.add_argument('--mkdir', action='append', default=[])
    ap.add_argument('--journal-mb', type=int, default=0, help='N>0: volume BERJURNAL (HFSJ): berkas .journal_info_block + .journal (N MiB) di root; kernel membuat header jurnal saat mount pertama (flag NeedInit) -> reset mendadak tak membuat volume kotor')
    ap.add_argument('--own', action='append', default=None, help='PREFIX=UID:GID (awalan terpanjang menang; default private/var/mobile=501:501). Pemilik asli APFS hilang saat ekstrak -> semua 0:0')
    ap.add_argument('--open-dir', action='append', default=None, help='PREFIX: folder di bawah awalan ini diberi mode |0777 (default private/var, private/tmp); pelonggaran sengaja utk bring-up (daemon non-root bisa menulis)')
    a = ap.parse_args()
    owners = []
    for r in (a.own if a.own is not None else ['private/var/mobile=501:501']):
        pre, ug = r.split('='); u, g = ug.split(':'); owners.append((pre.strip('/'), int(u), int(g)))
    owners.sort(key=lambda t: -len(t[0]))
    opens = [x.strip('/') for x in (a.open_dir if a.open_dir is not None else ['private/var', 'private/tmp'])]
    src = os.path.abspath(a.src)
    for d in a.mkdir:
        os.makedirs(os.path.join(src, d), exist_ok=True)

    now = int(time.time()) + HFS_EPOCH
    cnid = [16]
    entries = []                                      # (parent, name, kind, id, path, st)
    folders = {2: 0}
    nfiles = nfolders = 0
    def walk(path, fid):
        nonlocal nfiles, nfolders
        kids = sorted(os.listdir(path))
        folders[fid] = len(kids)
        for nm in kids:
            p = os.path.join(path, nm)
            st = os.lstat(p)
            cid = cnid[0]; cnid[0] += 1
            if stat.S_ISDIR(st.st_mode):
                entries.append((fid, nm, 'd', cid, p, st)); nfolders += 1
                walk(p, cid)
            elif stat.S_ISLNK(st.st_mode) or stat.S_ISREG(st.st_mode):
                entries.append((fid, nm, 'l' if stat.S_ISLNK(st.st_mode) else 'f', cid, p, st)); nfiles += 1
            else:
                print('lewati (jenis tak didukung): %s' % p, file=sys.stderr)
    jnl_bytes = a.journal_mb * 1024 * 1024
    if a.journal_mb:   # berkas jurnal sungguhan di root sumber (isi nol); JIB ditulis ulang setelah alokasi extent diketahui
        for nm_, sz_ in (('.journal_info_block', BS), ('.journal', jnl_bytes)):
            pth = os.path.join(src, nm_)
            if os.path.lexists(pth) and not os.path.isfile(pth):
                sys.exit('%s bukan berkas biasa' % pth)
            with open(pth, 'ab') as fz:
                fz.truncate(sz_)
    walk(src, 2)

    # --- tata letak: blok 0 = boot+VH; lalu alokasi, extents, catalog, data; blok terakhir = VH cadangan ---
    data_blocks = 0
    for _, _, k, _, p, st in entries:
        if k == 'f':
            data_blocks += (st.st_size + BS - 1) // BS
        elif k == 'l':
            data_blocks += 1
    # catalog dibangun dulu dengan blok data sementara 0 untuk menaksir ukuran -> bangun dua kali
    def catalog(extmap):
        recs = []
        def under(rel, pre):
            return rel == pre or rel.startswith(pre + '/')
        def perms(st, mode, p=None):
            rel = os.path.relpath(p, src) if p else '.'
            uid = gid = 0
            for pre, u, g in owners:
                if under(rel, pre):
                    uid, gid = u, g; break
            if stat.S_ISDIR(mode) and any(under(rel, o) for o in opens):
                mode |= 0o777
            return be('IIBBHI', uid, gid, 0, 0, mode, 0)
        rootst = os.stat(src)
        vol = a.label
        def folder(fid, valence, st, p=None):
            mode = stat.S_IFDIR | (stat.S_IMODE(st.st_mode) | 0o755)
            return (be('hHII', 1, 2, valence, fid) + be('IIIII', now, now, now, now, 0) + perms(st, mode, p) +
                    b'\0' * 32 + be('II', 0, 0))
        def thread(kind, parent, name):
            return be('hHI', kind, 0, parent) + uname(name)
        recs.append((ckey(1, vol), folder(2, folders[2], rootst)))
        recs.append((ckey(2, ''), thread(3, 1, vol)))
        for parent, nm, k, cid, p, st in entries:
            if k == 'd':
                recs.append((ckey(parent, nm), folder(cid, folders[cid], st, p)))
                recs.append((ckey(cid, ''), thread(3, parent, nm)))
            else:
                start, nb, size = extmap.get(cid, (0, 0, 0))
                mode = (stat.S_IFLNK | 0o755) if k == 'l' else (stat.S_IFREG | stat.S_IMODE(st.st_mode))
                finder = (b'slnk' + b'rhap' + b'\0' * 8) if k == 'l' else b'\0' * 16
                body = (be('hHII', 2, 2, 0, cid) + be('IIIII', now, now, now, now, 0) + perms(st, mode, p) +
                        finder + b'\0' * 16 + be('II', 0, 0) + forkdata(size, start, nb) + forkdata(0, 0, 0))
                recs.append((ckey(parent, nm), body))
                recs.append((ckey(cid, ''), thread(4, parent, nm)))
        recs.sort(key=lambda r: (struct.unpack('>I', r[0][2:6])[0],
                                 struct.unpack('>%dH' % struct.unpack('>H', r[0][6:8])[0], r[0][8:])))
        return build_btree(recs, 516, 0x6, 0xBC, fill=0.7, spare=(128, 0.5))
    cat0, cat_nodes = catalog({})
    cat_blocks = len(cat0) // BS
    ext_blocks = 16                                   # extents overflow: header + 15 node kosong (siap dipakai tanpa memperpanjang berkas)
    est_total = 1 + 1 + ext_blocks + cat_blocks + data_blocks + int(a.slack_mb * 1024 * 1024) // BS + 2
    alloc_blocks = ((est_total + 7) // 8 + BS - 1) // BS
    total_blocks = est_total + alloc_blocks
    alloc_blocks = ((total_blocks + 7) // 8 + BS - 1) // BS
    cur = 1
    alloc_start = cur; cur += alloc_blocks
    ext_start = cur; cur += ext_blocks
    cat_start = cur; cur += cat_blocks
    extmap = {}
    for _, _, k, cid, p, st in entries:
        if k == 'f':
            nb = (st.st_size + BS - 1) // BS
            extmap[cid] = (cur if nb else 0, nb, st.st_size); cur += nb
        elif k == 'l':
            tgt = os.readlink(p).encode()
            extmap[cid] = (cur, 1, len(tgt)); cur += 1
    jib_blk = jnl_blk = None
    if a.journal_mb:
        for parent_, nm_, k_, cid_, p_, st_ in entries:
            if parent_ == 2 and k_ == 'f' and nm_ == '.journal_info_block': jib_blk = extmap[cid_][0]
            if parent_ == 2 and k_ == 'f' and nm_ == '.journal': jnl_blk = extmap[cid_][0]
        assert jib_blk and jnl_blk, 'berkas jurnal tak ditemukan di root'
    cat, cat_nodes2 = catalog(extmap)
    assert len(cat) == len(cat0), 'ukuran catalog berubah'
    used_end = cur
    free_blocks = total_blocks - used_end - 1

    img = open(a.out, 'wb')
    img.truncate(total_blocks * BS)
    # bitmap alokasi
    bm = bytearray(alloc_blocks * BS)
    def setbit(i): bm[i // 8] |= 0x80 >> (i % 8)
    for i in range(used_end): setbit(i)
    setbit(total_blocks - 1)
    img.seek(alloc_start * BS); img.write(bm)
    ext_tree, _ = build_btree([], 10, 0x2, 0, nodes_for_empty=1, spare=(15, 0.0))
    img.seek(ext_start * BS); img.write(ext_tree)
    img.seek(cat_start * BS); img.write(cat)
    for parent, nm, k, cid, p, st in entries:
        if a.journal_mb and parent == 2 and nm in ('.journal_info_block', '.journal'):
            continue
        if k == 'f' and st.st_size:
            img.seek(extmap[cid][0] * BS)
            with open(p, 'rb') as f:
                while True:
                    chunk = f.read(1 << 20)
                    if not chunk: break
                    img.write(chunk)
        elif k == 'l':
            img.seek(extmap[cid][0] * BS); img.write(os.readlink(p).encode())
    if a.journal_mb:
        # JournalInfoBlock (big-endian): flags=InFS(1)|NeedInit(4), device_signature[8]=0, offset, size; sisa nol (hfs_format.h)
        jib = be('I', 0x5) + b'\0' * 32 + be('QQ', jnl_blk * BS, jnl_bytes)
        img.seek(jib_blk * BS); img.write(jib + b'\0' * (BS - len(jib)))
    # Volume Header (offset 1024) + cadangan (1024 B sebelum akhir)
    vh = bytearray(512)
    vh[0:4] = b'HX' + be('H', 5)
    vh[4:8] = be('I', 0x100 | (0x2000 if a.journal_mb else 0))   # kHFSVolumeUnmounted (+ kHFSVolumeJournaled)
    vh[8:12] = b'HFSJ' if a.journal_mb else b'10.0'
    vh[12:16] = be('I', jib_blk if a.journal_mb else 0)
    vh[16:32] = be('IIII', now, now, 0, now)
    vh[32:36] = be('I', nfiles); vh[36:40] = be('I', nfolders)
    vh[40:44] = be('I', BS); vh[44:48] = be('I', total_blocks); vh[48:52] = be('I', free_blocks)
    vh[52:56] = be('I', used_end); vh[56:60] = be('I', BS); vh[60:64] = be('I', BS)
    vh[64:68] = be('I', cnid[0]); vh[68:72] = be('I', 1)
    vh[112:192] = forkdata(alloc_blocks * BS, alloc_start, alloc_blocks)
    vh[192:272] = forkdata(ext_blocks * BS, ext_start, ext_blocks)
    vh[272:352] = forkdata(cat_nodes * NODE, cat_start, cat_blocks)
    vh[352:432] = forkdata(0, 0, 0); vh[432:512] = forkdata(0, 0, 0)
    img.seek(1024); img.write(vh)
    img.seek(total_blocks * BS - 1024); img.write(vh)
    img.close()
    print('%s: %d blok x %d (= %.1f MiB), %d berkas, %d folder, bebas %d blok' %
          (a.out, total_blocks, BS, total_blocks * BS / 1048576, nfiles, nfolders, free_blocks), file=sys.stderr)


if __name__ == '__main__':
    main()
