# ADR 0017 — Perakit byte/teks (`perakit`)

- Status: **diusulkan** (menunggu penerimaan reviewer)
- Tanggal: 2026-12-24
- Terkait: ADR 0001 (arena), ADR 0008 (frame watermark), ADR 0009 (koleksi),
  ADR 0013 (format float), ADR 0016 (anggaran)

## Konteks dan pengukuran

v3.6.0 hanya punya `teks_gabung` untuk merakit teks. Runtime menambahkan byte
di ujung arena bila operand kiri berada di puncak arena (v3.0.1); bila alokasi
lain (mis. `float_cetak_tetap`) terjadi di antara penggabungan, jalur append
tidak berlaku dan setiap `teks_gabung` menyalin seluruh string. **[S]**

Pengukuran `examples/alir-desain/ukur.alir` pada fixture sintetis N baris
`kotak 10 20 30` (tanpa `bahan`), backend C `-O2`, `--mem-stats`:

| Baris | Output byte | `sbyte` akhir | `reclaimed_bytes` | Delta atas input kosong |
|---:|---:|---:|---:|---:|
| 0 (kosong) | 0 | 1558 | 524.611 | 0 |
| 1 | 197 | 1558 | 525.179 | 568 |
| 4 | 565 | 1558 | 528.013 | 3.402 |
| 16 | 2.029 | 1558 | 550.321 | 25.710 |
| 50 | 6.179 | 1558 | 709.172 | 184.561 |
| 200 | 24.481 | 1558 | 3.092.524 | 2.567.913 |
| 800 | 97.681 | 1558 | 40.075.924 | 39.551.313 |

Baseline ~524 KiB adalah array lokal `buf: int[65536]` di `mulai` (bukan
`teks_gabung`). Setelah dikurangi baseline, byte yang dialokasikan tumbuh
~N²: output 50→800 naik 15,8× sedangkan alokasi naik ~214×. Ini mengonfirmasi
pola `hasil = teks_gabung(hasil, float_cetak_tetap(...))` berbiaya O(n²) dan
tidak layak untuk JSON/mesh besar. **[S]**

Stdlib v3 (`v3/stdlib/json.alir`, `teks.alir`) sudah dapat dikompilasi oleh
bahasa aman v3 (tidak ada `impor` v0.2/pointer/bebas; hanya impor modul dan
`teks_gabung`), tetapi tidak punya tokenizer datar umum/daftar token dan
mengandalkan `teks_gabung` berulang. Karena itu v3.7.0 mempertahankan stdlib
lama untuk kompatibilitas dan menambah `lib/json/` yang dibangun di atas
perakit (ADR 0018/JSON). **[S]**

## Keputusan

### Tipe `perakit`
- Tipe bahasa baru `perakit` (nilai skalar `int64` handle) dengan satu
  implementasi slot/buffer yang sama dengan ADR 0009 (slot `kind=3`, buffer
  `unsigned char`, kapasitas dalam byte). Tidak ada runtime kedua; rewind,
  generasi, `handle-basi`, poison, dan batas memori memakai mekanisme Fase 1.
  **[I]**
- Alasan tipe terpisah (bukan `daftar_int` polos): mencegah `daftar_ubah`
  menulis nilai >255 ke buffer dan memberi pemeriksaan tipe statis untuk
  `pb_*`. `perakit` diperlakukan berbahaya untuk frame-aman seperti daftar/
  teks (tidak boleh lolos global/parameter/return tanpa mematikan rewind).

### API
| Builtin | Tipe | Perilaku |
|---|---|---|
| `pb_baru()` | `() -> perakit` | buat perakit kosong (kapasitas awal 64 byte) |
| `pb_tambah_teks(pb, s)` | `(perakit, teks) -> int` | tambah seluruh byte `s`; kembalikan panjang baru |
| `pb_tambah_int(pb, n)` | `(perakit, int) -> int` | format desimal `n`; kembalikan panjang baru |
| `pb_tambah_float(pb, f, digit)` | `(perakit, float, int) -> int` | format `float_cetak_tetap(f, digit)` (digit 0..17); di luar itu panic `argumen`; kembalikan panjang baru |
| `pb_tambah_byte(pb, b)` | `(perakit, int) -> int` | tambah satu byte 0..255; di luar itu panic `rentang`; kembalikan panjang baru |
| `pb_panjang(pb)` | `perakit -> int` | panjang byte |
| `pb_ke_teks(pb)` | `perakit -> teks` | salin isi ke teks arena baru (di-rewind mengikuti aturan salvage `teks`) |
| `pb_tulis_file(path, pb)` | `(teks, perakit) -> int` | tulis isi ke berkas seperti `tulis_file`; jumlah byte atau -1 (jalur tidak sah/IO gagal) |
| `pb_bebas(pb)` | `perakit -> int` | opsional, membebaskan buffer seketika |

`pb_tambah_teks/int/float/byte` memeriksa handle basi (`handle-basi`) dan
tidak pernah jatuh ke `teks_gabung`. `pb_ke_teks` mengalokasikan satu teks
arena untuk keseluruhan isi (bukan per penggalian). `pb_tulis_file`
memvalidasi jalur (≤8192 byte, tanpa NUL) dan memotong berkas sebelum menulis;
kegagalan I/O mengembalikan -1 tanpa panic. **[I]**

Struktur data dinamis (daftar token JSON, buffer JSON) berada di `daftar_int`/
`daftar_float` dan `perakit`; `teks_gabung` tetap ada dan didokumentasikan
sebagai "untuk teks pendek" (bukan dihapus agar kompatibel).

## Alternatif yang ditolak
- **String builder sebagai teks arena dengan `teks_gabung`:** tetap O(n²) saat
  ada alokasi lain di antara penggabungan; tidak menyelesaikan masalah
  terukur. **[S]**
- **Builder = `daftar_int` polos:** rawan penyalahgunaan dan memaksa
  normalisasi/panic di `pb_ke_teks`; tipe terpisah lebih aman dan tetap satu
  runtime. **[I]**
- **Menulis file per `pb_tambah_*`:** I/O berulang lambat dan tidak atomik;
  `pb_tulis_file` sekali tulis jauh lebih baik. **[I]**
- **Menghapus/mengganti `teks_gabung`:** akan memecah program v3.6.0; tetap
  dipertahankan dengan catatan performa. **[S]**

## Rencana tes
- Ekuivalensi `pb_*` dengan `teks_gabung` untuk 10^4 potongan acak
  (deterministik seed tetap) di interpreter dan C; byte-identik.
- Ukuran besar 1 MiB dan 16 MiB ditulis/diukur dengan `--mem-stats` (C),
  waktu dan memori dilaporkan di `v3/bench/RESULTS-v3.7.0.md`; pertumbuhan
  kapasitas sesuai kurva ADR 0009 dan tidak O(n²).
- `ALIR_MEM_LIMIT_BYTES` memicu panic `alokasi` (kode 70) sebelum buffer
  tumbuh melewati batas, bukan kerusakan/ASan.
- `pb_tambah_byte` di luar 0..255 → panic `rentang`; `pb_tambah_float` digit
  di luar 0..17 → panic `argumen`; handle basi → `handle-basi`.
- `pb_ke_teks` di fungsi frame-aman yang mengembalikan teks diselamatkan
  (interp == C == poison); `pb_tulis_file` menghasilkan berkas identik dengan
  `tulis_file`; `pb_panjang` konsisten.
- `--no-opt`, `--no-unboxed`, `--no-frame-rewind`, `--poison-rewind` identik;
  program v3.6.0 tetap identik.

## Konsekuensi
- `pb_*` adalah nama builtin baru yang tercadang (`MIGRATION.md`).
- JSON emit dapat linear; benchmark 1/16 MiB menjadi bukti sebelum v3.8.
