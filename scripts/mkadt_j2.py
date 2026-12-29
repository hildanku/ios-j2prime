#!/usr/bin/env python3
"""ADT (Apple Device Tree) minimal untuk xnu-4903 di SM-G532G (MT6737T). M4.
Pakai: python3 -I scripts/mkadt_j2.py OUT.adt [--dump] [--product N51AP.adt]
Memakai tools/adt.py repo induk (serialize/parse/dump). Setiap alamat dari device tree Linux hidup
(phase2/from-twrp/device-tree) dan phase2/FINDINGS.md. Label: [OBS] terukur, [GUESS] belum terbukti.
Yang dibaca XNU 4903 (pexpert/arm/pe_identify_machine.c, osfmk/arm64/machine_routines.c): /cpus/* (state,
reg, cpu-id, *-frequency), /arm-io (device_type, ranges[1] = basis SoC fisik), /arm-io/<node interrupt-
controller="master"> (reg), <device_type="timer"> (reg), /chosen, /defaults, device-tree (target-type, model).
Lihat phase4/M4-DESIGN.md."""
import os, struct, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../tools'))
import adt  # noqa: E402

u32 = lambda *v: struct.pack('<%dI' % len(v), *v)
u64 = lambda *v: struct.pack('<%dQ' % len(v), *v)
cstr = lambda s: s.encode() + b'\0'

# RAM untuk XNU: satu blok kontigu bebas reserved. [OBS] /proc/iomem: 43030000-77ffffff bebas, ramoops di
# 43f10000 (0xe0000), ATF 43000000-4302ffff. Mulai di 0x44000000 (di atas ramoops dan loader di 0x40004000).
PHYS_BASE, MEM_SIZE = 0x44000000, 0x5b000000        # sampai 0x9effffff; lubang 0x78000000-0x7fffffff: patch kernel 4900. Harus = MEM_SIZE di phase4/m3/bootargs.h
SOC_BASE = 0x10000000                                # [OBS] periferal MT6735 mulai 0x10000000
GIC_BASE = 0x10220000                                # [OBS] interrupt-controller@10220000 (GICv2: GICD +0x1000, GICC +0x2000)
CPUXGPT = 0x10200000                                 # [OBS] cpuxgpt@10200000 (timer arch yang butuh dinyalakan)
APXGPT = 0x10004000                                  # [OBS] apxgpt@10004000 (GPT4 berjalan)
UART0 = 0x11002000                                   # [OBS] apuart0
MSDC0 = 0x11230000                                   # [OBS] eMMC
FB, FB_W, FB_H, FB_STRIDE = 0x7fafe000, 540, 960, 2160   # [OBS] M2: OVL0 layer 3
TIMEBASE = 13000000                                  # [OBS] CNTFRQ = 0xc65d40
WDT = 0x10212000
CPU_HZ = 1300000000                                  # [OBS] DT Linux clock-frequency 1.3 GHz


def node(name, props=(), children=()):
    n = adt.Node()
    n.props = [('name', 0, cstr(name))] + [(k, 0, v) for k, v in props]
    n.children = list(children)
    return n


def copy_node(n, ph):
    """Salin node dari ADT asli tanpa properti placeholder (diisi iBoot dari syscfg) dan tanpa phandle lama."""
    props = [(k, v) for k, f, v in n.props if not f and k not in ('name', 'AAPL,phandle')]
    name = dict((k, v) for k, f, v in n.props)['name'].rstrip(b'\0').decode()
    return node(name, [ph()] + props, [copy_node(c, ph) for c in n.children])


def product_node(path, ph):
    if not path or not os.path.exists(path):
        print('peringatan: tidak ada /product (N51AP DeviceTree belum ada)', file=sys.stderr)
        return []
    root, _ = adt.parse(open(path, 'rb').read())
    for c in root.children:
        if dict((k, v) for k, f, v in c.props).get('name') == b'product\0':
            return [copy_node(c, ph)]     # termasuk anak (camera, facetime, ...): dibaca MobileGestalt
    raise SystemExit(f'{path}: tidak ada node product')


TIMEBASE_ADT = TIMEBASE      # nilai 'timebase-frequency' di ADT (xnu rtclock memakainya utk konversi tick->ns)
if '--timebase' in sys.argv:  # HP: counter nyata ~26 MHz walau CNTFRQ=13 MHz (uji HP #4: t kernel 902 dtk vs ~450-500 dtk nyata)
    TIMEBASE_ADT = int(sys.argv[sys.argv.index('--timebase') + 1], 0)
if '--qemu' in sys.argv:      # hanya untuk scripts/qemu-j2.py: GIC virt; boot-arg gicd_off=0 gicc_off=0x10000
    SOC_BASE = GIC_BASE = CPUXGPT = APXGPT = UART0 = MSDC0 = WDT = 0x08000000
    GIC_SIZE = 0x20000
else:
    GIC_SIZE = 0x4000


def build(product=None, seed=None, ramdisk=None):
    seed = seed if seed is not None else os.urandom(64)
    ph = iter(range(1, 1000))
    P = lambda: ('AAPL,phandle', u32(next(ph)))
    chosen = node('chosen', [
        P(),
        ('dram-base', u64(PHYS_BASE)), ('dram-size', u64(MEM_SIZE)),
        ('random-seed', seed),
        ('debug-enabled', u32(1)),
        ('firmware-version', cstr('j2prime-loader')),
        ('unique-chip-id', u64(0x4a32505249010001)),     # sintetis ('J2PRI' + 1), bukan ECID HP
        ('chip-id', u32(0x8960)),                        # arm-io N51AP asli = s5l8960x-io (nilai chip-id diisi iBoot; 0x8960 = S5L8960X)
        ('display-scale', u32(2)),                       # [OBS] /product artwork-scale-factor = 2 pada N51AP asli
        ('crypto-hash-method', cstr('sha1')),            # [OBS] N51AP asli: sha1
        # libMobileGestalt membaca MAC dari sini; bila tak ada ia menunggu IONetworkController di IOKit SELAMANYA (lockdownd, wifid -> mediaserverd -> SpringBoard).
        ('mac-address-wifi0', bytes.fromhex('024a32000001')),        # sintetis (bit locally-administered), bukan MAC HP
        ('mac-address-bluetooth0', bytes.fromhex('024a32000002')),
    ], [node('memory-map', [P()] + ([('RAMDisk', u64(*ramdisk))] if ramdisk else []))])
    cpus = node('cpus', [P(), ('#address-cells', u32(1)), ('#size-cells', u32(0))], [
        node(f'cpu{c}', [
            P(), ('device_type', cstr('cpu')),
            ('compatible', cstr('arm,cortex-a53') + cstr('ARM,v8')),
            ('reg', u32(c)),                              # [OBS] reg DT Linux 0..3 = MPIDR Aff0 (MPIDR boot = 0x80000000)
            ('cpu-id', u32(c)),
            ('state', cstr('running' if c == 0 else 'stopped')),
            # WAJIB u64: pe_identify_machine membaca `*(unsigned long *)value` (8 byte di arm64) walau size == 4 -> nama properti
            # berikutnya ikut terbaca, mach_timebase_info ngawur (15625000/2349013365), semua timer userland molor puluhan jam.
            ('timebase-frequency', u64(TIMEBASE_ADT)),
            ('clock-frequency', u64(CPU_HZ)),
            ('bus-frequency', u64(CPU_HZ // 4)),         # [GUESS]
            ('memory-frequency', u64(CPU_HZ // 2)),      # [GUESS]
            ('peripheral-frequency', u64(TIMEBASE)),
            ('fixed-frequency', u64(TIMEBASE)),
        ]) for c in range(4)])
    arm_io = node('arm-io', [
        P(), ('device_type', cstr('mt6737t-io')),
        ('compatible', cstr('mt6737t-io') + cstr('arm-io')),
        ('soc-generation', cstr('H6')),                    # nilai asli n51ap (A7); dibaca libMobileGestalt (mediaserverd) via IODeviceTree:/arm-io
        ('#address-cells', u32(2)), ('#size-cells', u32(2)),
        ('ranges', u64(0, SOC_BASE, 0x10000000)),          # [anak, induk, ukuran]; XNU memakai ranges[1] = SOC_BASE
    ], [
        node('gic', [P(), ('compatible', cstr('mediatek,mt6735-gic') + cstr('arm,cortex-a15-gic')),
                     ('interrupt-controller', cstr('master')),     # DTFindEntry("interrupt-controller","master")
                     ('reg', u64(GIC_BASE - SOC_BASE, GIC_SIZE))]),    # GICD 0x1000 + GICC 0x2000; dipetakan sekaligus
        node('timer', [P(), ('device_type', cstr('timer')), ('compatible', cstr('mediatek,mt6735-apxgpt')),
                       ('reg', u64(APXGPT - SOC_BASE, 0x1000)),
                       ('cpuxgpt', u64(CPUXGPT - SOC_BASE, 0x1000))]),
        node('uart0', [P(), ('compatible', cstr('mediatek,mt6735-uart')), ('reg', u64(UART0 - SOC_BASE, 0x1000)),
                       ('baud', u32(115200))]),
        node('msdc0', [P(), ('compatible', cstr('mediatek,mt6735-mmc')), ('reg', u64(MSDC0 - SOC_BASE, 0x1000))]),
        node('wdt', [P(), ('no-pmu', u32(1)), ('reg', u64(WDT - SOC_BASE, 0x1000))]),
    ])
    fbcon = node('j2-fbcon', [P(), ('reg', u64(FB, FB_STRIDE * FB_H)), ('width', u32(FB_W)), ('height', u32(FB_H)),
                              ('stride', u32(FB_STRIDE))])
    # kern.maxvnodes: bawaan config xsmall = 1024; uji HP #21: tabel vnode penuh -> 17 proses idle di-jetsam (vnode-limit)
    defaults = node('defaults', [P(), ('no-effaceable-storage', u32(1)), ('kern.maxvnodes', u32(6144)),
        ('kern.secluded_mem_mb', u32(0)),             # bawaan 90 MB bila RAM > 1 GB (untuk kamera)
        # bit 27: logd mematikan log (OS_TRACE_MODE_OFF 0x400) kecuali ada Enable-Logging; uji #31: log memenuhi volume iOS
        ('kern.atm_diagnostic_config', u32(0x8000000)),
    ])
    # N51AP asli: device_type 'buttons', nama tombol; iPhone 5s punya Home (home-button-type tidak ada = 0).
    buttons = node('buttons', [P(), ('compatible', cstr('buttons')), ('device_type', cstr('buttons')),
                               ('button-names', cstr('hold') + cstr('menu') + cstr('voldown') + cstr('volup') + cstr('ringerab'))])
    return node('device-tree', [
        P(),
        ('compatible', cstr('N51AP') + cstr('iPhone6,1') + cstr('samsung,grandpplte') + cstr('mediatek,mt6737t') + cstr('AppleARM')),
        ('model', cstr('iPhone6,1')), ('target-type', cstr('N51')), ('target-sub-type', cstr('N51AP')),
        ('manufacturer', cstr('Apple Inc.')), ('device_type', cstr('bootrom')),   # [OBS] N51AP asli
        ('#address-cells', u32(2)), ('#size-cells', u32(2)),
    ], [chosen, defaults, cpus, arm_io, fbcon, buttons] + product_node(product, P))


if __name__ == '__main__':
    prod = sys.argv[sys.argv.index('--product') + 1] if '--product' in sys.argv else None
    rd = tuple(int(x, 0) for x in sys.argv[sys.argv.index('--ramdisk') + 1].split(',')) if '--ramdisk' in sys.argv else None   # PA,UKURAN -> /chosen/memory-map/RAMDisk
    root = build(product=prod, seed=bytes(64) if '--det' in sys.argv else None, ramdisk=rd)
    blob = adt.serialize(root)
    open(sys.argv[1], 'wb').write(blob)
    if '--dump' in sys.argv:
        adt.dump(adt.parse(blob)[0])
    print(f'{sys.argv[1]}: {len(blob)} byte', file=sys.stderr)
