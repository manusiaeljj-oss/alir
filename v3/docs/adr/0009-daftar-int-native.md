# ADR 0009 — `daftar_int` native (usulan persiapan v3.5.0)

- Status: **diusulkan** (belum diimplementasikan; persiapan v3.4.0)
- Tanggal: 2026-12-23
- Prasyarat: ADR 0005 (nilai C), ADR 0007 (dogfooding), ADR 0008
  (frame watermark arena)

## Konteks

Compiler v3 masih memakai `daftar_int` sebagai koleksi dinamis di dialek
v0.x/`--kompat-v02`. Di sumber compiler v3.4.0 terdapat 82 `daftar_baru`,
296 `daftar_ambil`, 154 `daftar_ubah`, 67 `daftar_dorong`, 68
`daftar_panjang`, dan 179 anotasi tipe `daftar_int`. Porting
`parser.flow`/`ctx.flow`/`sema_tables.flow` ke native membutuhkan koleksi
dinamis yang aman terhadap frame watermark. ADR 0007 opsi 1 (array tetap)
tidak cukup (lihat bagian pemicu di bawah), sehingga ADR ini mengusulkan
opsi 2: `daftar_int` native yang dibangun di runtime, bukan pustaka pihak
ketiga dan bukan FFI.

## Keputusan yang diusulkan

`daftar_int` tetap merupakan tipe bahasa (`TYK_DAFTAR`) dengan operasi
`daftar_baru`, `daftar_panjang`, `daftar_ambil`, `daftar_dorong`,
`daftar_ubah`, `daftar_bebas`. Elemen disimpan di arena `alir_cells`;
metadata daftar (start, panjang, kapasitas, generation) disimpan di tabel
runtime yang ikut di-rewind oleh watermark frame. Tidak ada pointer yang
terekspos ke program pengguna.

### (a) ABA: generation counter dan jaminan statis

Handle daftar adalah nilai `int64` yang memuat indeks slot (bit rendah)
dan generation counter (bit tinggi), atau padanan terstruktur yang
diperiksa runtime. Setiap kali slot daftar dibuat/dipakai ulang setelah
rewind, generation dinaikkan dari penghitung global yang tidak pernah
di-rewind; handle lama dengan generation berbeda langsung ditolak dengan
panic `handle-basi` (kode 9), bukan diam-diam menunjuk daftar baru. Batas
indeks/generation diperiksa saat pembuatan/akses.

Generation counter bukan pengganti analisis statis: ADR 0008 tetap
memperlakukan handle `daftar_int` sebagai nilai berbahaya (`cg_fdanger`).
Fungsi frame-aman tidak boleh mengembalikan/menyimpan handle daftar ke
global, parameter, field, atau elemen agregat; pelanggaran men-taint
pemanggil dan mematikan rewind. Dengan dua lapis ini (statis + generation),
ABA menjadi panic deterministik bila ada bug, dan program yang lolos
analisis tidak pernah memakai handle setelah frame-nya di-rewind.

### (b) Kepemilikan buffer saat growth 2x

Daftar yang dibuat di frame pemilik memiliki buffer di frame itu; jika
daftar tidak lolos dari frame, growth 2x terjadi di frame yang sama dan
seluruh buffer serta metadata dibebaskan saat `alir_arena_rewind` kembali
ke mark (ADR 0008).

Bila daftar diteruskan ke callee yang melakukan `daftar_dorong` (atau
operasi lain yang dapat memicu growth), callee menulis melalui parameter
daftar. Sesuai aturan ADR 0008, fungsi yang menulis agregat/handle melalui
parameter bukan frame-aman; taint merambat ke pemanggil. Callee tidak
memasang watermark sehingga buffer hasil growth tidak ikut di-rewind saat
callee kembali; pemilik juga tidak di-rewind selama rantai pemanggil
tercemar. Alternatif "buffer selalu dialokasikan di frame pemilik" tidak
dipilih karena runtime tidak melacak frame pemilik secara umum dan akan
menambah kompleksitas tanpa mengubah jaminan ini. `daftar_ubah` tanpa growth
tetap dianggap menulis melalui parameter dan memakai aturan yang sama.

### (c) Kapasitas, growth, dan panic indeks

`alir_cells` menyimpan elemen daftar sebagai blok arena. Kapasitas awal
kecil (mis. 4) dan tumbuh 2x (atau ke kebutuhan minimum) hingga batas
`arena-bytes`/`SIZE_MAX`; kegagalan alokasi menjadi panic `alokasi` (kode
7, keluar 70) lewat `alir_oom`. Panjang daftar disimpan terpisah dari
kapasitas. Setiap `daftar_ambil`/`daftar_ubah` memeriksa `0 <= i < panjang`
melalui `alir_chk_bounds` (dengan `bound=panjang`, `is_teks=0`); indeks di
luar batas menjadi panic `indeks` dengan kode keluar 70, bukan memory
corruption. Blok lama hasil growth tidak dibebaskan per operasi; blok itu
tetap di arena dan dibebaskan oleh rewind frame, sehingga tidak ada free
manual dan tidak ada kebocoran lintas frame.

### (d) Kompatibilitas dengan ADR 0008

- `cg_fdanger`/`cg_has_teks` diperluas: tipe `TYK_DAFTAR` dan agregat yang
  memuatnya dianggap berbahaya bagi frame-aman.
- Tipe kembalian daftar tidak di-rewind (sama seperti batas agregat/teks
  v3.3.0); fungsi yang mengembalikannya tidak dianggap frame-aman sampai
  ada aturan salvage khusus di ADR berikutnya.
- `AlirMark` ditambah jumlah slot daftar (`ndaftar`); `alir_arena_rewind`
  memotong tabel metadata daftar dan blok `alir_cells` yang dibuat setelah
  mark. Penghitung generation tidak di-rewind.
- Mode `--kompat-v02` tetap berperilaku v0.x (daftar tanpa watermark);
  `--poison-rewind`/`ALIR_POISON_REWIND=1` meracuni slot daftar yang
  dibebaskan agar handle basi panic.
- Bukti kompatibilitas: untuk fungsi frame-aman tanpa daftar yang lolos,
  perilaku sama persis dengan ADR 0008 (tidak ada daftar sehingga mark/rewind
  tidak berubah). Untuk fungsi yang memakai daftar lokal, induksi pada call
  graph ADR 0008 tetap berlaku: setiap alokasi/growth terjadi setelah mark
  fungsi frame-aman, semua callee frame-aman, tidak ada handle yang lolos,
  sehingga rewind hanya membuang objek yang tidak dapat diakses pemanggil.
  Generation menjaga invariant handle-basi bila ada pelanggaran analisis.
  Differential interpreter vs C + poison dan `test-sanitize` wajib lulus
  untuk setiap fixture daftar baru.

### (e) Pemicu ADR 0007 opsi 2 ("array tetap terbukti tidak cukup")

Data batas ADR 0004 dan tabel compiler:

| Tabel | Batas | Sel per baris | Kapasitas array tetap minimum |
|---|---:|---:|---:|
| token | 2.000.000 | 5 | 10.000.000 sel = 76,3 MiB |
| instruksi IR | 2.000.000 | 10 | 20.000.000 sel = 152,6 MiB |

Dua tabel batas keras saja sudah membutuhkan ≥228,9 MiB (≈240 MB) memori
sel `int64`, sebelum AST, tipe, simbol per scope (≤4.096 simbol × banyak
scope/fungsi), daftar argumen, dan tabel sementara optimizer. Itu melampaui
anggaran memori praktis perangkat target dan membuat setiap kompilasi
program kecil membayar alokasi raksasa; bahkan satu array `int[8.388.608]`
di `v3/src/ctx.flow` sempat menambah startup puluhan milidetik sebelum
dioptimasi. Di sisi lain, compiler membutuhkan tabel yang tumbuh bertahap,
dibebaskan per frame (rewind), dan dibatasi oleh `--limit` pengguna.
Karena itu array tetap terbukti tidak cukup; opsi 2 (koleksi dinamis aman
baru) dipicu, tetapi implementasinya ditunda ke v3.5.0.

## Data pengukuran persiapan (v3.4.0)

Diukur pada Termux aarch64, `cc` = clang 21.1.8, `-std=c11 -O2`, median 3
run, mesin yang sama; angka absolut hanya untuk perbandingan relatif.

| Modul native | Mode native | Mode `--kompat-v02` | Catatan |
|---|---:|---:|---|
| `v3/native/lexer.alir` runtime (`compiler.alir`) | 27,43 ms | 26,18 ms | native ~1,05x lebih lambat (2 pass checked) |
| compile `v3/native/lexer.alir` (`--emit-c`) | 67,80 ms | 61,81 ms | native ~1,10x lebih lambat |
| compile `v3/native/galat.alir` (`--emit-c`) | 43,66 ms | 43,96 ms | setara |
| driver 50.000 `galat_byte` (stderr `/dev/null`) | 19,91 ms | 27,42 ms | native ~0,73x (watermark menahan alokasi) |

`v3/native/galat.alir` sudah mem-port `galat_byte` (FFI `write` diganti
`tulis_galat`); `smap_*` yang memakai `daftar_int` masih menunggu ADR ini
diterima dan diimplementasikan.

## Alternatif yang ditolak

- Array tetap berkapasitas global: memori ≥228,9 MiB pada batas keras dan
  tidak dapat mengikuti `--limit` pengguna secara efisien.
- `daftar_int` stdlib berbasis `array`/`slice` dengan salin setiap growth:
  growth 2x menyalin O(n) tetapi tanpa metadata kapasitas/rewind khusus;
  tetap memerlukan ADR ini untuk ABA dan kepemilikan frame.
- FFI/pustaka C eksternal: melanggar batas ADR 0007 dan portabilitas.

## Konsekuensi

- Implementasi v3.5.0 harus menambah metadata daftar ke runtime, `AlirMark`,
  `cg_fdanger`, analyzer frame, dan differential/poison test.
- Port `parser.flow`, `ctx.flow`, `sema_tables.flow` dimulai setelah ADR ini
  diterima; `smap_*` di `v3/src/galat.flow` dapat diport bersama ctx.

## Status pada v3.5.0

Fase 4 (opsional) tidak dikerjakan pada v3.5.0; ADR ini tetap
**diusulkan** untuk rilis berikutnya. `examples/alir-token` memakai array
tetap dan tidak bergantung pada `daftar_int` native. `alir-token` juga
menunjukkan bahwa array tetap cukup untuk korpus uji dan benchmark 1 MB/10 MB
dengan batas yang didokumentasikan.
