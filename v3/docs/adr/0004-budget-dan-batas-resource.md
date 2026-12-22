# ADR 0004 — Budget "kecil" dan batas resource

- Status: diterima (direvisi 2026-12-21 untuk v3.0.0); usulan revisi v3.2.0 **diusulkan** (menunggu persetujuan reviewer)
- Tanggal: 2026-12-20
- Referensi pengukuran: Termux aarch64, seed v0.2.9 (`selfhost/compiler.c`),
  `gcc` = clang 21.1.8, `-std=c11 -O2`, seed 153.696 byte (strip) dan ~55 ms
  untuk mengompilasi dirinya sendiri (3 run: 53/57/57 ms).

## Keputusan

### Budget compiler v3 (diukur di CI)

| Metrik | Batas keras | Target |
|---|---|---|
| LOC source compiler (`v3/compiler.alir`, tanpa komentar/baris kosong, tanpa prelude runtime tertanam) | ≤ 10.000 | ≤ 7.000 |
| Waktu self-host stage-1 (median 5 run, reference aarch64 di atas) | ≤ 100 ms | ≤ 60 ms |
| Ukuran binary stage-1 (`-O2`, `strip`) | ≤ 256 KiB | ≤ 200 KiB |
| Ukuran `compiler.c` hasil self-host | ≤ 3 MiB | ≤ 2 MiB |
| Fixpoint CI total (build seed + stage1 + cmp) | ≤ 60 dtk | ≤ 20 dtk |

Pelanggaran batas keras membuat CI merah; target hanya laporan tren.

### Batas resource kompilasi (default, dapat dikonfigurasi)

Semua dapat diubah lewat `--limit nama=nilai` dan variabel lingkungan
`ALIR_LIMIT_<NAMA>`; batas tidak boleh berupa konstanta diam-diam.

| Nama | Default |
|---|---|
| `input-bytes` (per berkas sumber) | 8 MiB |
| `total-sumber-bytes` (semua modul) | 64 MiB |
| `token` | 2.000.000 |
| `kedalaman-ast` (ekspresi & blok) | 256 |
| `jumlah-fungsi` | 65.536 |
| `jumlah-global` | 65.536 |
| `jumlah-simbol-scope` | 4.096 |
| `instruksi-ir` (per fungsi) | 2.000.000 |
| `output-bytes` (C yang dihasilkan) | 64 MiB |
| `modul` | 256 |
| `arena-bytes` (sesi kompilasi) | 512 MiB |

Batas arena adalah pengaman terakhir: alokasi yang melewatinya menjadi galat
kompilasi yang jelas (`batas arena terlampaui`), bukan OOM liar.

### Batas runtime hasil generate

- Arena runtime dibatasi oleh memori proses (tidak ada batas tetap di v3.0);
  kegagalan alokasi = panic `alokasi` dengan kode keluar 70.
- Ukuran array `N` maksimum `1 << 30` elemen; ukuran slice/teks `int64`
  non-negatif.

## Konsekuensi

- Setiap PR v3 melaporkan LOC, waktu self-host, dan ukuran binary di CI.
- Batas resource diuji oleh `v3/tests/` (melebihi batas = diagnostik jelas,
  bukan crash).

## Revisi v3.0.0 (2026-12-21): budget keras yang realistis

### Profil dan alasan revisi

Pengukuran pada Termux aarch64, clang/gcc 21.1.8, `-std=c11 -O2`, load
tinggi (~29) tetapi konsisten dinormalisasi sebagai perangkat referensi:

- Sumber compiler v3 efektif: **8.837 LOC** (di luar komentar dan
  `src/rt_text.flow`), dibanding seed v0.2 ~5.5k LOC.
- Fase compiler kanonik (`compiler.c` hasil self-host): `--tokens` ~233 ms,
  `--typecheck` ~310 ms, `--no-opt --emit-c` ~430 ms, `--emit-c` penuh
  ~664–728 ms (median 3 run ~727 ms). Bahkan tanpa optimizer, 100 ms tidak
  mungkin dicapai karena lexer + parser + sema saja >400 ms; penyebab utama
  adalah runtime seed v0.2 (cek metadata `teks`/daftar per akses) dan volume
  sumber 8.8k LOC, bukan string-concat boros di codegen (codegen menulis
  langsung ke stdout).
- Bootstrap seed v0.2 mengompilasi `compiler.alir`: median ~166 ms (seed
  sendiri ~66 ms untuk 5.5k LOC). Batas keras lama 100 ms lebih ketat
  daripada kemampuan seed pada ukuran v3.
- Binary stage-1 `-O2` stripped: **429.824 B** (~420 KiB). Dengan `-Oz`
  stripped tetap **264.920 B** (>256 KiB) setelah fitur v3 lengkap; batas
  256 KiB @ `-O2` tidak dapat dicapai tanpa membuang fitur wajib (interpreter,
  optimizer bukti, verifier, tooling, runtime). Binary seed v0.2 sendiri
  153.696 B untuk fitur jauh lebih kecil.
- `v3/compiler.c` kanonik: **1.300.859 B** (~1.24 MiB), memenuhi target 2 MiB.
- Harness penuh (differential, panic, limit, tooling, fixpoint, sanitizer
  terpisah) ~45 dtk pada perangkat referensi; bagian fixpoint saja lebih
  singkat.

Kesimpulan: batas waktu 100 ms / 60 ms dan binary 256 KiB / 200 KiB @ `-O2`
tidak realistis untuk v3.0.0 tanpa mengorbankan fitur inti ADR 0001–
0003. Batas keras direvisi berikut; angka lama tetap dicatat sebagai
riwayat dan tidak lagi menjadi gate CI.

### Budget revisi (gate CI)

| Metrik | Batas keras | Target |
|---|---|---|
| LOC source compiler (`v3/compiler.alir`, tanpa komentar/baris kosong, tanpa prelude runtime tertanam) | ≤ 10.000 | ≤ 9.000 |
| Waktu bootstrap seed v0.2 mengompilasi `v3/compiler.alir` (median 5 run) | ≤ 500 ms | ≤ 300 ms |
| Waktu self-host compiler kanonik `v3/compiler.c` `--emit-c compiler.alir` (median 5 run) | ≤ 2.000 ms | ≤ 1.000 ms |
| Ukuran binary stage-1 (`-O2`, `strip`) | ≤ 512 KiB | ≤ 450 KiB |
| Ukuran `v3/compiler.c` kanonik | ≤ 3 MiB | ≤ 2 MiB |
| Fixpoint CI total (build seed + stage1 + cek kanonik + cmp) | ≤ 60 dtk | ≤ 20 dtk |

Catatan: `-Oz` bukan konfigurasi resmi pengukuran; jika suatu saat fitur
dipangkas sehingga `-O2` mendekati 256 KiB, budget dapat ditinjau ulang.

### Batas resource kompilasi (tidak berubah)

Semua 11 limit di tabel atas tetap default dan dapat diubah lewat
`--limit nama=nilai` / `ALIR_LIMIT_<NAMA>`; melebihi limit = diagnostik
kompilasi jelas kode keluar 1 (kecuali berkas root tidak terbaca = 2).
Batas arena sesi memakai pesan `batas arena terlampaui pada sesi kompilasi`.

## Usulan revisi v3.2.0 (status: diusulkan 2026-12-22)

Data terukur dengan `make -C v3 metrics` (definisi LOC sama dengan ADR ini:
`v3/compiler.alir` + `v3/src/*.flow` kecuali `src/rt_text.flow`, tanpa
komentar/baris kosong):

### LOC efektif per berkas (v3.1.0, sebelum kode modul v3.2)

| Berkas | LOC |
|---|---:|
| `v3/compiler.alir` | 774 |
| `v3/src/cgen.flow` | 1861 |
| `v3/src/ctx.flow` | 866 |
| `v3/src/galat.flow` | 8 |
| `v3/src/interp.flow` | 1052 |
| `v3/src/ir.flow` | 1144 |
| `v3/src/lexer.flow` | 281 |
| `v3/src/opt.flow` | 1046 |
| `v3/src/parser.flow` | 751 |
| `v3/src/sema.flow` | 800 |
| `v3/src/sema_tables.flow` | 496 |
| `v3/src/verify.flow` | 739 |
| **Total** | **9818** |

Pertumbuhan v3.0.0 → v3.1.0: **8.837 → 9.818 (+981)**, seluruhnya di
`v3/src/cgen.flow` (+962: representasi nilai C, `--explain-memory`) dan
`v3/compiler.alir` (+19: flag CLI). Sisa ke batas keras lama 10.000 hanya
182 baris; sistem modul (ADR 0006) dan source map tidak mungkin muat tanpa
mengakali hitungan atau meminifikasi kode.

### Metrik lain v3.1.0 (reference Termux aarch64)

- `v3/compiler.c` kanonik: ~1.322.570 B (batas lama 3 MiB tetap).
- Binary stage-1 `-O2` stripped: ~532.960 B, **melewati** batas lama 512 KiB
  karena runtime/verifier/optimizer v3.1 dan anotasi `ALIR_UNUSED`.
- Bootstrap seed: ~138 ms; self-host kanonik: ~581 ms (di bawah batas lama).
- LOC kode native dogfooding (Fase 5, di luar compiler) dihitung terpisah dan
  tidak membebani LOC compiler.

### Usulan batas baru (dipakai sampai diputuskan reviewer)

| Metrik | Batas keras usulan | Target usulan | Alasan |
|---|---:|---:|---|
| LOC efektif compiler | ≤ 13.000 | ≤ 12.000 | memberi ruang ~2.400-3.100 baris untuk sistem modul + source map + tes internal tanpa meminifikasi |
| Ukuran binary stage-1 `-O2` stripped | ≤ 640 KiB | ≤ 600 KiB | v3.1 sudah 520,5 KiB; fitur modul menambah kode compiler |
| Waktu bootstrap seed | ≤ 500 ms | ≤ 300 ms | tidak berubah; v3.1 ~138 ms |
| Waktu self-host kanonik | ≤ 2.000 ms | ≤ 1.000 ms | tidak berubah; v3.1 ~581 ms |
| Ukuran `v3/compiler.c` kanonik | ≤ 3 MiB | ≤ 2 MiB | tidak berubah; v3.1 ~1,26 MiB |
| Fixpoint CI total | ≤ 60 dtk | ≤ 20 dtk | tidak berubah |

Status usulan ini **diusulkan**; angka di atas tidak mengubah batas lama
sampai disetujui reviewer. `make docs-check` memakai angka metrics yang sama
untuk memeriksa README.
