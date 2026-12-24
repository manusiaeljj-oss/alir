# ADR 0015 — Revisi budget compiler untuk v3.6.0 (`float`)

- Status: **diterima** untuk v3.6.0 (2026-12-24; data final; menggantikan
  angka keras ADR 0004 revisi v3.2.0 untuk rilis ini)
- Tanggal: 2026-12-24
- Terkait: ADR 0004 (budget), ADR 0012/0013 (`float`, matematika/format)

## Konteks

ADR 0004 revisi v3.2.0 menetapkan batas keras LOC efektif ≤ 13.000 dan
binary stage-1 `-O2` stripped ≤ 640 KiB (655.360 B). Pada v3.5.0 keduanya
sudah sangat mepet: LOC 12.324 dan stage-1 654.608 B (sisa 752 B). v3.6.0
menambahkan tipe `float` di lexer/parser/sema/IR/verifier/optimizer/
interpreter/codegen, builtin matematika/format/parse/konversi bit, serta
runtime helper C (ADR 0012/0013) yang ikut tertaut ke compiler karena
interpreter memakai helper yang sama. Angka terukur pada Termux aarch64
(`cc` = clang 21.1.8, `-std=c11 -O2`, `make -C v3 metrics`, 2026-12-24):

| Metrik | Batas lama | v3.5.0 | v3.6.0 (setelah Fase 2 + `--versi`) |
|---|---:|---:|---:|
| LOC efektif compiler | ≤ 13.000 | 12.324 | **13.020** |
| `v3/compiler.c` kanonik | ≤ 3 MiB | 1.470.467 B | **1.690.177 B** |
| Binary stage-1 `-O2` stripped | ≤ 640 KiB | 654.608 B | **816.264 B** |
| Bootstrap seed → `compiler.alir` | ≤ 500 ms | ~180 ms | ~270 ms |
| Self-host kanonik `--emit-c` | ≤ 2.000 ms | ~502 ms | ~661 ms |

Penyebab kenaikan:
- Kode compiler untuk float/parse/format/bit + builtin menambah ~700 baris
  efektif setelah sema/verify/IR/interp/cgen/lexer/parser (masih di bawah
  pertumbuhan awal yang diperkirakan beberapa ratus sampai seribuan baris).
- Helper runtime C (`alir_float_rt.h` + wrapper) ~55 KB sumber C, ditanam
  di prelude runtime dan ikut dikompilasi ke binary stage-1 karena
  interpreter harus memanggil operasi float yang sama; ini menggeser
  stage-1 ~160 KiB. Sebagian besar ukuran berasal dari fungsi matematika
  deterministik (tanpa libm) yang seluruhnya dirujuk `ffi_fcall`.
- String runtime C dipindahkan ke global state (`Q*`/`RT_TXT_*`) agar
  keluar dari `pre` seed v0.2 (batas keras seed `pre_len` 1 MiB); tanpa
  itu seed menolak `generated program too large`. Ini tidak mengubah
  ukuran binary compiler.

## Keputusan (revisi budget)

| Metrik | Batas keras baru | Target baru | Alasan |
|---|---:|---:|---|
| LOC efektif compiler | ≤ 15.000 | ≤ 14.000 | ruang untuk float + builtin + pengunci versi; masih kecil |
| Binary stage-1 `-O2` stripped | ≤ 1 MiB (1.048.576 B) | ≤ 900 KiB | v3.6.0 terukur ~797 KiB (816.264 B); ~232 KiB ruang |
| `v3/compiler.c` kanonik | ≤ 3 MiB (tetap) | ≤ 2 MiB | v3.6.0 ~1,69 MB, masih di bawah target |
| Waktu bootstrap seed | ≤ 500 ms (tetap) | ≤ 300 ms | v3.6.0 ~238 ms |
| Waktu self-host kanonik | ≤ 2.000 ms (tetap) | ≤ 1.000 ms | v3.6.0 ~642 ms |
| Fixpoint CI total | ≤ 60 dtk (tetap) | ≤ 20 dtk | tidak berubah |

Batas resource kompilasi (`--limit ...`) dan batas runtime tidak berubah.
Angka lama tetap dicatat sebagai riwayat ADR 0004; batas baru ini dipakai
`metrics_check.py` dan dokumen rilis v3.6.0.

## Alternatif yang ditolak
- Memaksa LOC ≤ 13.000 dengan meminifikasi/menghapus komentar kode
  compiler: menurunkan keterbacaan dan tidak menyelesaikan ukuran binary;
  hanya memindahkan masalah.
- Memakai libm untuk matematika: membutuhkan `-lm` pada perintah tautan
  stage-1 yang ditetapkan gate (`cc ... v3/compiler.c`) dan membuat hasil
  bergantung versi libm; ditolak (ADR 0013).
- Menonaktifkan interpreter float di stage-1: melanggar persyaratan
  differential interpreter vs C dan semantik oracle.

## Konsekuensi
- `v3/tests/metrics_check.py` memakai batas keras stage-1 1 MiB; README
  v3.6.0 melaporkan angka aktual setiap rilis.
- Setiap penambahan fitur berikutnya wajib mengukur ulang; bila batas
  baru terlampaui, ADR revisi baru diperlukan dengan data.
