# Hasil verifikasi dan rilis Alir v3.7.1

Tanggal: 2026-12-25. Baseline: commit `20ad8b2` (lihat
`v3/bench/BASELINE-v3.7.1.md`). Mesin lokal: Termux Android aarch64, Clang
21.1.8 (`gcc` di Termux adalah symlink ke clang; bukti GCC GNU diambil dari
matriks CI Ubuntu 24.04). Semua angka **[B]** dari perintah yang disebut.

## Ringkasan baseline vs akhir

| Metrik | Baseline `20ad8b2` | Akhir v3.7.1 |
|---|---:|---:|
| LOC efektif compiler | 13238 | **13249** |
| `v3/compiler.c` kanonik | 1765479 B | **1766815 B** |
| Binary stage-1 `-O2` stripped (Termux) | 844856 B | **844968 B** |
| Bootstrap seed → `compiler.alir` | ~318 ms | ~338 ms |
| Self-host kanonik `--emit-c` | ~710 ms | ~725 ms |
| Cek harness (`expected-count`) | 216 | **220** |
| Berkas lexer-native | 123 | 123 |
| Fuzz mutasi CI | 1 seed × 120 | **5 seed × 60 (300)** |
| Differential stage-1 vs kanonik | belum ada | **114 kasus statis + mutasi** |
| Sanitizer korpus robust | belum ada | **stage-1 + kanonik** |
| Job `dist-smoke-alpine` | gagal (`-lubsan`) | hijau dengan 3 skip (peringatan opsional) |

Tidak ada revisi batas keras ADR 0015: LOC ≤15.000, `compiler.c` ≤3 MiB,
stage-1 ≤1 MiB, bootstrap ≤500 ms, self-host ≤2.000 ms. Angka deterministik
(LOC 13249, `compiler.c` 1766815 B, harness 220) dikunci `metrics_check.py`.
ADR 0016 berubah menjadi **diterima** dengan data v3.7.1.

## Bug ditemukan Fase 2 (dengan bukti)

1. **`cli_mod_diag` global-buffer-overflow untuk baris diagnostik >256 byte**
   **[B]** Input uji: dua modul publik `helper` diimpor tanpa alias pada baris
   berisi 300 spasi (`module_diag_long.in`). Stage-1 dengan
   `-fsanitize=address,undefined` melaporkan:
   `ERROR: AddressSanitizer: global-buffer-overflow ... WRITE of size 8 ...
   0 bytes after global variable 'u_cli_tmp' ... size 2048 in
   u_cli_mod_diag`. Tanpa sanitizer: stage-1 mencetak
   `alir: teks_dari_arr di luar batas`; kanonik panic
   `alir panic [indeks] ... (baris 13375, kolom 33)` (keluar 70).
   **Perbaikan:** snippet dipotong langsung dari `rawsrc` (tanpa `cli_tmp`),
   batas 300 byte dipertahankan. Regresi: `v3/tests/robust/module_diag_long.in`
   (E4002, keluar 1, stderr sama stage-1 vs kanonik). `compiler.c`
   diregenerasi fixpoint.
2. **Diagnostik byte NUL berbeda stage-1 vs kanonik** **[B]** Untuk
   `cetak(1);\x00\n`, stage-1 (seed memakai `fputs` pada `tulis_galat`)
   mencetak snippet tanpa NUL (210 B), kanonik (panjang byte) mencetak NUL
   (211 B) sehingga differential gagal. **Perbaikan:** byte NUL pada snippet
   sumber (`baris_sumber`, `baris_sumber_file`, `cli_mod_diag`) diganti `?`.
   Regresi: `v3/tests/robust/nul_byte.in`; stderr kedua biner kini identik.
3. **Jalur impor >8192 byte di mode `--kompat-v02`** **[B]** `cli_expand`
   memanggil `cli_imp_at(..., mode=1)` yang mengembalikan panjang penuh tanpa
   menulis byte setelah 8192; `teks_dari_arr(cli_pbuf, 0, plen)` membaca
   `cli_pbuf` di luar bagian yang diisi dan mencetak jalur dengan byte NUL
   (stage-1 vs kanonik juga berbeda). **Perbaikan:** periksa
   `plen < 0 || plen > 8192` lalu `path impor terlalu panjang` (keluar 1)
   sebelum membaca buffer. Regresi: `v3/tests/robust/long_import_path.in`.
4. **CI `clang -O0`: `trap_check` meninggalkan `alir-*.o`** **[B]**
   `v3/tests/trap_check.py` mewarisi `CC=clang` dari matriks sehingga wrapper
   mengompilasi sungguhan alih-alih `cc` palsu yang `sleep 30`; SIGINT
   meninggalkan objek sementara. **Perbaikan:** `env["CC"] = fake_cc`
   eksplisit (commit fase 0 `4dbce82`).

Tidak ada crash lain ditemukan oleh korpus robust (20 kasus × 3 mode + 1
regresi kompat) atau differential statis (114 kasus). Sanitizer stage-1 dan kanonik bersih pada
seluruh korpus robust.

## Perintah verifikasi lokal

```bash
make -C v3 clean
CC=clang make -C v3 all check test test-sanitize test-fuzz docs-check
```

Hasil akhir yang diverifikasi:

- `make -C v3 check`: `canonical compiler.c fixpoint OK` (stage-1 dari seed ==
  kanonik == stage-3, byte-identik).
- Harness: `v3 harness: 220 lulus, 0 dilewati, 0 gagal` di Ubuntu
  (`ALIR_REQUIRE_SANITIZERS=1`); Alpine/musl: `v3 harness: 217 lulus,
  3 dilewati, 0 gagal` (SKIP eksplisit dari `lib/sanitizer.sh`, bukan lulus
  diam-diam).
- `v3/tests/robust/run.sh`: `robust: 61 lulus, 0 gagal` (20 kasus × 3 mode
  + 1 regresi `--kompat-v02`, ~10,5 dtk Termux normal; stage-1 + kanonik di
  bawah ASan/UBSan bersih).
- `v3/tests/diff_compiler.py`: `diff compiler: 114 kasus, 0 beda`
  (39 program + 14 diagnostik negatif + 20 kasus robust × 3 mode + 1
  regresi kompat).
- `make -C v3 test-fuzz FUZZ_DIFF_N=60 FUZZ_MUT_N=60 FUZZ_SEEDS="1 2 3 4 5"`:
  `fuzz differential: 60 kasus, 0 gagal`; lima seed × 60 mutasi semuanya
  `0 gagal` (dibandingkan stage-1 vs kanonik); `diff compiler: 114 kasus,
  0 beda`; total **1 menit 26,8 dtk** (Termux, wajar untuk CI PR).
- `CC=clang make -C v3 test-sanitize`: `v3 sanitize: OK` (±2 menit 49 detik
  CPU Termux; kompilasi stage-1 + kanonik ber-ASan/UBSan -O1/-O0 dan korpus
  robust stage-1 + kanonik, `ulimit -s 65536` untuk frame ASan -O0).
- `v3/tests/rt-sync.py`: `rt-sync: OK` (RF_TXT 42284 B, CL_HDR 17578 B,
  CL_WRP 3903 B identik dengan header/wrapper).
- `v3/tests/toolchain-symbols.sh`: GCC dan Clang `-O2` mendefinisikan 9
  simbol `ffi_*`/`env_*`.
- Korpus emas `v3/tests/compat/` (v3.5.0/v3.6.0/v3.7.0) identik interp == C;
  16 fixture `examples/alir-desain/` identik; `lib/json/test.sh` lulus.
- `make -C v3 docs-check`: `metrics-check: OK (LOC 13249, compiler.c 1766815 B,
  stage1 844968 B <= 1048576 B)`; `docs-check: OK`.

## CI

PR fase: #20 (fase 0 + perbaikan `trap_check`), #21 (fase 1), fase 2–4
menyusul di `main` v3.7.1. `.github/required-jobs.txt` mengunci job wajib
`test`, `rust-oracle`, `v3`, `dist-smoke`, dan empat varian
`v3-compilers (gcc/clang, -O0/-O2)`; `dist-smoke-alpine` opsional (peringatan)
dan hijau dengan 3 skip. `scripts/release-gate.sh 3.7.1` harus mencetak
`SIAP TAG` sebelum tag dibuat.

## Paket

Tarball dibangun dari commit rilis dengan `./dist.sh` (atau `dist-check`):
`dist/alir-3.7.1.tar.gz`. SHA-256 dicatat di catatan rilis GitHub dan
`dist/alir-3.7.1.tar.gz.sha256` (tidak ditanam di dalam tarball karena
self-reference). Tag `v3.7.1` dibuat hanya setelah gerbang rilis lulus.
