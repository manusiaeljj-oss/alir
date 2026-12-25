# ADR 0016 — Anggaran compiler v3.7.0 (koleksi, perakit, JSON, lingkungan)

- Status: **diterima** (2026-12-25; data final v3.7.0 + verifikasi rilis
  tambalan v3.7.1; tanpa revisi angka keras)
- Tanggal: 2026-12-24
- Terkait: ADR 0004 (budget), ADR 0015 (budget v3.6.0), ADR 0009/0017/0018

## Konteks

Basis v3.6.0 + PR #16/#17 terukur (`make -C v3 metrics`):

| Metrik | v3.6.0 | Batas keras ADR 0015 | Target ADR 0015 |
|---|---:|---:|---:|
| LOC efektif compiler | 13.020 | ≤15.000 | ≤14.000 |
| `v3/compiler.c` kanonik | 1.690.177 B | ≤3 MiB | ≤2 MiB |
| Binary stage-1 `-O2` stripped | 816.264 B | ≤1 MiB (1.048.576 B) | ≤900 KiB |
| Bootstrap seed → `compiler.alir` | ~238 ms | ≤500 ms | ≤300 ms |
| Self-host kanonik `--emit-c` | ~642 ms | ≤2.000 ms | ≤1.000 ms |

v3.7.0 menambah: tipe/koleksi native `daftar_int`/`daftar_float`, perakit
byte/teks (`perakit`), builtin lingkungan (`ambil_env`, `ada_file`), dukungan
tipe di lexer/parser/sema/IR/verifier/optimizer/interpreter/codegen, runtime
C koleksi/perakit (header bersama + wrapper), serta helper runtime lingkungan.
Estimasi awal **[I, belum diukur]**: +600–1.200 LOC efektif compiler dan
+60–150 KiB binary stage-1 (sebagian besar runtime C koleksi yang ikut
tertaut ke compiler karena interpreter memakai FFI yang sama).
`lib/json/`, `examples/alir-desain/`, dan `skills/` tidak dihitung ke LOC
compiler sesuai ADR 0004.

## Keputusan (sementara sampai data final)

- Ukur ulang `make -C v3 metrics` setelah setiap fase; jangan melonggarkan
  batas diam-diam. Bila batas keras ADR 0015 dapat dipertahankan, tidak ada
  perubahan angka keras.
- Bila terukur melewati batas keras, usulkan batas baru **dengan data**
  sebelum/di akhir rilis; ADR ini menjadi lampiran resmi laporan LOC, ukuran
  `compiler.c`, dan stage-1 untuk v3.7.0.
- `v3/tests/metrics_check.py` harus memakai angka keras yang disepakati dan
  README v3.7.0 melaporkan angka aktual.

## Data pengukuran (diisi pada Fase 1–6)

| Tahap | LOC | `compiler.c` | Stage-1 | Bootstrap | Self-host |
|---|---:|---:|---:|---:|---:|
| v3.6.0 + PR #17 | 13.020 | 1.690.177 B | 816.264 B | ~238 ms | ~642 ms |
| setelah Fase 1–3 (gabungan) | 13.240 | 1.765.582 B | 844.008 B | 300 ms | 673 ms |
| v3.7.0 final | 13.240 | 1.765.582 B | 844.008 B | 300 ms | 673 ms |
| v3.7.1 final (tambalan) | 13.249 | 1.766.815 B | 844.968 B | 338 ms | 725 ms |

Catatan pengukuran: Fase 1–3 menambah koleksi/perakit/lingkungan ke compiler
dan diukur gabungan pada mesin referensi (Termux Android, `cc` Clang,
`-O2 -s`); Fase 4 (`lib/json/`) dan Fase 5 (`examples/alir-desain/`) tidak
mengubah LOC compiler. Kenaikan dari baseline: +220 LOC efektif, +75.405 B
`compiler.c`, +27.744 B stage-1; semua tetap di bawah batas keras ADR 0015
(LOC ≤15.000, `compiler.c` ≤3 MiB, stage-1 ≤1 MiB, bootstrap ≤500 ms,
self-host ≤2.000 ms) sehingga **tidak diperlukan revisi angka keras**. Angka
deterministik final (LOC 13.240, `compiler.c` 1.765.582 B, harness 215 cek)
dikunci oleh `v3/tests/metrics_check.py` dan README v3.7.x.

Verifikasi v3.7.1 **[B]**: `make -C v3 metrics` pada Termux aarch64 Clang
21.1.8 menghasilkan LOC 13.249, `compiler.c` 1.766.815 B, stage-1 844.968 B,
bootstrap 337,5 ms, self-host 725,4 ms; `make -C v3 check` fixpoint
byte-identik; seed v0.2 tetap berhasil mengompilasi `compiler.alir` sampai
menghasilkan `compiler.c` (batas `pre_len` seed 1 MiB tetap terpenuhi).
Seluruh angka di bawah batas keras ADR 0015; **tidak ada revisi angka keras**.
ADR 0016 diterima untuk v3.7.0/v3.7.1; ADR 0009/0017/0018 tetap diusulkan.

## Alternatif yang ditolak
- Meminifikasi/menghapus komentar compiler untuk memenuhi angka: menurunkan
  keterbacaan dan tidak menyelesaikan pertumbuhan binary. **[I]**
- Menghilangkan dukungan koleksi di interpreter (hanya C): melanggar peran
  interpreter sebagai oracle diferensial dan semantik satu-runtime. **[S+I]**
- Mengandalkan `libm`/pustaka eksternal untuk perakit/JSON: menambah
  ketergantungan tautan dan tidak perlu. **[I]**

## Konsekuensi
- Setiap fase melaporkan LOC/ukuran stage-1; `docs-check` memeriksa angka
  deterministik (LOC, `compiler.c`, jumlah cek harness) setelah final.
