# Rancangan jalur layar iOS 12.5.8 di J2 Prime

Status 2026-12-29: **SUDAH JALAN DI HP** (patch 4000, `J2Display.cpp`; layar "Hello" iOS tampil, uji #21). Isi di bawah = riset awal sebelum ada kode. Semua tabel di bawah dibaca dari dyld shared cache iOS 12.5.8 (iPhone6,1) dengan
`scripts/dsc_ioconnect_j2.py` (urai export trie IOKit, bongkar `__TEXT` image target, cari `bl` ke `IOConnectCall*`/`IOServiceOpen`,
ambil konstanta terakhir yg ditulis ke register argumen). Nilai = OBSERVASI dari kode; arti nama selektor = dari nama fungsi `_kern_*`.
Yang BELUM diketahui ditandai [?].

## 1. Kenapa
`backboardd` abort "No window server display found" dan `SpringBoard` NSException tanpa tampilan. `CA::WindowServer` (QuartzCore) mencari
layanan IOKit kelas `IOMobileFramebuffer` (nama kelas, jadi SUBKELAS apa pun cocok - sama seperti catatan proyek `sweet`), membuka user client,
memakai IOSurface (kelas root IOSurfaceRoot/`IOCoreSurfaceRoot`) utk buffer, dan memanggil Swap*. Kernel kita harus menyediakan keduanya.
Sumber piksel: framebuffer loader (PA `0x7fafe000`, 540x960 ARGB8888, pitch 2160) - uji warna `j2_fbtest=1` (patch 3500) akan membuktikan scanout hidup.

## 2. IOMobileFramebuffer (image 0x1840c4000), pencarian layanan
- `IOServiceMatching("IOMobileFramebuffer")` + `IOServiceGetMatchingServices` (daftar layar), lalu `AppleWirelessDisplay`, `AppleADBE1` (opsional; tak perlu ada).
- `IOServiceOpen(service, task, type=?, &conn)`: tipe 3 muncul di `_kern_GetLayerDefaultSurface` (koneksi kedua utk surface default) [?: arti tipe lain].
- `IOConnectSetNotificationPort(conn, type, port, 0)` dipakai utk notifikasi (vsync, hotplug, power, CRC, HDCP) [?: nilai `type`].
- `IORegistryEntrySetCFProperty` (arg1 = 0x1?) dipanggil di `_kern_SwapEnd` [?: kunci].

## 3. Selektor user client IOMobileFramebuffer (x3 = jumlah scalar masuk / ukuran struct masuk, bila terbaca)
| sel | fungsi (`_kern_*`) | bentuk panggilan | catatan |
|---|---|---|---|
| 0x03 | GetLayerDefaultSurface | scalar, in=2 | (layer, ?) -> surface id; membuka koneksi tipe 3 |
| 0x04 | SwapBegin | scalar, in=0 | out: id swap [?] |
| 0x05 | SwapEnd | struct, in=0x278 B (632) | struct `IOMFBSwapRec` berisi layer+surface+rect [?: tata letak] |
| 0x06 | SwapWait / SwapWaitWithTimeout | scalar, in=3 | |
| 0x07 | GetID | scalar, in=0 | |
| 0x08 | GetDisplaySize | scalar, in=0 | out: lebar,tinggi [?: jumlah out] |
| 0x0a-0x0f,0x10 | SetTVOutMode, SetWSSInfo, RequestPowerChange(0x0c, in=1), EnableStatistics, SetFlags(0x0e, in=2), SetDebugFlags(0x0f), SetTVOutSignalType(0x10) | scalar | |
| 0x13 | SetWhiteOnBlackMode | scalar | |
| 0x14 | SwapSignal | scalar, in=2 | |
| 0x16-0x19 | SetDisplayDevice, SetDigitalOutMode, GetHDCPDownstreamState(0x18, struct), GetDigitalOutState(0x19) | | HDMI/TV: boleh ditolak |
| 0x1b | GetGammaTable | struct | |
| 0x1c | GetDotPitch | scalar, in=0 | |
| 0x1d | GetDisplayArea | struct, in=0 | |
| 0x1e,0x1f | EnableDisableDithering, SetUnderrunColor | scalar | |
| 0x21-0x23 | VideoPowerSavings, SetVideoDACGain, SetLine21Data | | tak perlu |
| 0x2f,0x30 | HDCPSendRequest, HDCPGetReply | | tak perlu |
| 0x31 | SurfaceIsReplaceable | scalar | |
| 0x32,0x33,0x39 | SetBrightnessCorrection, SetColorRemapMode, GetColorRemapMode | scalar | |
| 0x34 | SwapCancel | scalar, in=1 | |
| 0x35,0x36,0x37 | (dalam `kAppleConnectHost`) | scalar / method | [?] |
| 0x3b,0x3c,0x3f,0x40,0x41,0x42,0x43 | ALSS*/SPLC* (sensor cahaya, kecerahan) | | boleh tak ada |
| 0x44 | SetParameter | method, in=1 | |
| 0x45 | SwapSetColorMatrix | struct | |
| 0x48 | EnableNotifications / DisableNotifications | scalar, in=4 | |
| 0x49,0x4a | ChangeFrameInfo(in=2), SupportedFrameInfo | | |
| 0x4c | GetDriverInstance | scalar, in=0 | |
| 0x4d | GetCurrentAbsoluteTime | scalar, in=0 | |
| 0x4e,0x4f | SetBlock, GetBlock | method | |

Data mentah (urut alamat): `/tmp/iomfb_calls.txt` dibuat ulang dgn `python3 -I scripts/dsc_ioconnect_j2.py IOMobileFramebuffer.framework/IOMobileFramebuffer`.

## 4. IOSurface (image 0x1821d9000)
- `IOServiceNameMatching(<nama>)` [string belum terbaca benar oleh pemindai; kemungkinan `IOCoreSurfaceRoot`] + `IOServiceOpen(type=0)`.
- Selektor yg terlihat (semuanya `IOConnectCallMethod`; satu `IOConnectCallAsyncMethod` 0x11 & 0x27): 0x00 (create?), 0x01 (release), 0x02, 0x03, 0x04, 0x05-0x0f, 0x11(async), 0x12-0x1f, 0x20-0x29.
  Pemetaan nama->selektor perlu pembacaan per fungsi (`__ioSurfaceClientRelease`, `_unserializeReplacementIOKitTypeRef`, `IOSurfaceSharedEvent*`).
  Proyek `sweet` mendokumentasikan ABI iOS 16 (selektor 13/0/4/34/35, trap 0-5); ABI iOS 12 DI SINI LEBIH SEDERHANA tetapi bukan identik - jangan salin.

## 5. Rencana implementasi kernel (belum dikerjakan)
1. `IOCoreSurfaceRoot` (IOResources) + `IOSurfaceRootUserClient`: create/lookup/release/lock/unlock + pemetaan memori ke proses, properti (CFData/dict) minimal.
2. `AppleCLCD : IOMobileFramebuffer` pada node ADT `display-subsystem` (butuh 1 node `/arm-io/disp0` utk `device_type` = display-subsystem; ADT kita via `mkadt_j2.py`).
   User client: selektor 3,4,5,6,7,8,0x14,0x34,0x48,0x4c,0x4d minimum; selebihnya `kIOReturnUnsupported`.
   Swap = salin layer yg aktif (CPU) ke FB loader; vsync 60 Hz palsu lewat `sendAsyncResult64`.
3. Uji bertahap: (a) `j2_fbtest` warna dari kernel; (b) teks konsol kernel terlihat; (c) `backboardd` berhenti abort; (d) SpringBoard.
Patch 3600 (`j2_iotrace=1`) akan menunjukkan kelas IOKit lain yg diminta tetapi tak ada.

## 6. Jejak pencarian layanan IOKit di QEMU (patch 3600, `j2_iotrace=1`, root-full31ro + kernel CI 52124024511) [observasi]
`n=0` = layanan tak ada di kernel kita. pid berubah antar boot. Ring konsol 64 KB: baris awal bisa terpotong.
```
j2io[9] svcs n=0 IONameMatch=AppleFirmwareUpdateKext

j2io[30] svc n=0 IOProviderClass=AppleKeyStore

j2io[14] svc n=0 IOProviderClass=AppleHDQGasGaugeControl

j2io[17] svcs n=0 IOPropertyMatch={IOReportLegendPublic=

j2io[46] svc n=0 IONameMatch=mesa

j2io[46] svc n=0 IOProviderClass=ApplePearlSEPDriver

j2io[46] svcs n=0 IOProviderClass=IOMobileFramebuffer

j2io[65] svc n=0 IONameMatch=marconi-bt

j2io[65] svc n=0 IONameMatch=bluetooth

j2io[56] svc n=0 IONameMatch=baseband

j2io[63] svc n=0 IOProviderClass=AppleDiagnosticDataAccess

j2io[63] svc n=0 IOProviderClass=AppleDiagnosticDataAccessReadOnly

j2io[55] svc n=0 IOProviderClass=IOWatchDogTimer

j2io[55] svc n=0 IOProviderClass=IOAcceleratorES

j2io[55] svc n=0 IOProviderClass=AppleCLPC

j2io[55] svc n=0 IOProviderClass=ApplePMGR

j2io[55] svc n=0 IOProviderClass=AppleARMBacklightIOPropertyMatch={backlight-control=

j2io[46] svc n=0 IOProviderClass=AppleM2ScalerCSCDriver

j2io[46] svc n=0 IOPropertyMatch={backlight-control=

j2io[55] svc n=0 IOProviderClass=IOPMPowerSourceIOPropertyMatch={BatteryInstalled=

j2io[27] svc n=1 IOProviderClass=IOPlatformExpertDevice

j2io[14] svc n=0 IOProviderClass=IOPMPowerSource

j2io[14] svc n=0 IOProviderClass=IOAccessoryManagerIOPropertyMatch={IOAccessoryPrimaryDevicePort= 0x101

j2io[83] svc n=0 IOProviderClass=IOAESAccelerator

j2io[68] svc n=0 IOProviderClass=AppleBaseband

j2io[68] svc n=0 IOProviderClass=AppleIPAppender

j2io[29] svc n=0 IOProviderClass=IOServiceIOPropertyMatch={IOPMUBootErrorClear= 0x0

j2io[92] svc n=0 BSD Name=disk0

j2io[73] svcs n=0 IOProviderClass=AppleMultitouchSPI

j2io[73] svcs n=0 IOProviderClass=AppleMultitouchDevice
```
Terkait layar: `IOMobileFramebuffer`, `AppleM2ScalerCSCDriver`, `AppleARMBacklight` (properti `backlight-control`), `IOAcceleratorES` (GPU; tak ada -> CoreAnimation perlu jalur render CPU), `AppleCLPC`, `ApplePMGR`. Input: `AppleMultitouchSPI`/`AppleMultitouchDevice`. Lain-lain: `AppleKeyStore`, `IOPMPowerSource`, `AppleHDQGasGaugeControl`, `IOAESAccelerator`, `AppleBaseband`, `BSD Name=disk0` (butuh IOMedia).

## 7. ABI iOS 12 hasil bongkar (2026-12-28, `scripts/dsc_lib_j2.py`; semua [observasi] dari disassembly dyld cache)
**IOSurface (IOCoreSurfaceRoot, IOServiceOpen tipe 0), semua lewat `IOConnectCallMethod`** (BUKAN trap seperti iOS 16):
| sel | arti | masuk | keluar |
|---|---|---|---|
| 0xd | batas | - | struct 0x18; u16 di +0x16 harus 1 (versi ABI); +0/+4 = mask alignment offset/bpr |
| 0x13 | (init) kirim string serialisasi | struct | - |
| 0 | create | scalar 0, struct = dict properti biner (`IOCFSerialize(.., 1)`) | struct hasil |
| 1 | release | scalar [id] | - |
| 2 | lock | struct 12 B {id, opsi, ?} | struct hasil (0xdd0 maks) |
| 3 | unlock | struct 12 B | - |
| 4 | lookup | scalar [id] | struct hasil |
| 0x21 | lookup dari mach port | scalar [nama port] | struct hasil |
| 0x22 | buat mach port | scalar [id] | scalar [nama port] |
Struct hasil: header 0x50 B + n plane x 108 B (n>=1 utk panjang; klien menyalin `0x50+108*max(n,1)`), maks 32 plane (0xdd0). Header: +0 alamat data di task klien (u64),
+8 alamat halaman state (seed di state+0xc, use count +0x14), +0x18 id, +0x1c allocSize, +0x20 lebar, +0x24 tinggi, +0x28 bytes/baris, +0x2c offset data,
+0x30 pixelformat, +0x38 jumlah plane, +0x40 bytesPerElement (u16), +0x42 elementWidth, +0x43 elementHeight, +0x44 cacheMode, +0x4c subsampling.
Plane (di +0x50 + 108*i): +0 lebar, +4 tinggi, +0xc offset, +0x10 bytes/baris, +0x14 ukuran, +0x18 bpe (u16), +0x1a ew, +0x1b eh, +0x54 flag kompresi.
**IOMobileFramebuffer swap record (0x278 B = `IOConnectCallStructMethod(conn, 5, rec, 0x278)`; rec = handle+0x18):**
+0x40 id swap (diisi SwapBegin), +0x44+4l id IOSurface layer l (3 layer), +0x50+16l rect A (4 int; diduga src x,y,w,h), +0x80+4l valid(=1),
+0x8c+4l (=0), +0x98+16l rect B (4 int; diduga dst x,y,w,h), +0xc8 mask layer aktif, +0xd8+4l kode format/orientasi layer. SwapBegin = sel 4,
scalar out [id]. [?] arti pasti rect A/B dan 3 layer cukup: dicatat di log `j2fb: swap ...` (24 swap pertama) utk koreksi.
Implementasi: `ci/xnu4903/files/J2Display.cpp` + patch 4000 (boot-arg `j2_display=1`, `j2_fb_console=1` mempertahankan konsol teks di atas GUI).
