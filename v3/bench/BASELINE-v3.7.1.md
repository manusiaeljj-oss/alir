# Baseline v3.7.1

Dokumen ini mengunci keadaan `main` sebelum pekerjaan rilis tambalan v3.7.1.
Tanda bukti: **[S]** sumber, **[I]** inferensi, **[B]** keluaran perintah/CI.

## Identitas

- Commit basis: `20ad8b2bcd7bc17b53c42a36d560fe671cd073ae` (`main`, setelah
  PR #16, #17, #18, #19). **[B]** `git log -1 --format=%H` = commit tersebut.
- Tanggal baseline: 2026-12-25.
- Mesin lokal: Termux Android aarch64, `cc`/`clang` **21.1.8**. Di mesin ini
  `gcc` adalah symlink ke `clang-21`, jadi bukti GCC diambil dari CI.
- Mesin bersih Ubuntu 24.04: GitHub Actions `ubuntu-latest`, run CI
  `51769007983` untuk commit `20ad8b2`. Runner image Ubuntu 24.04 mencatat
  paket `gcc 4:13.2.0-7ubuntu1` dan Clang 18.1.3. **[B]**
- Alpine/musl: job `dist-smoke-alpine` (`alpine:3.20`, GCC musl 13.2.1).

## Status job CI pada `main` (`20ad8b2`, run 51769007983)

Diambil dari `gh run view 51769007983 --json jobs` **[B]**:

| Job | Hasil | Catatan |
|---|---|---|
| `test` | success | suite v0.1/v0.2 root |
| `rust-oracle` | success | oracle Rust |
| `v3` | success | harness, canonical check, docs-check, lexer-native, sanitizer, fuzz |
| `dist-smoke` | success | tarball Ubuntu/glibc |
| `v3-compilers (gcc, -O0)` | success | `all check test docs-check` + sanitizer |
| `v3-compilers (gcc, -O2)` | success | idem |
| `v3-compilers (clang, -O0)` | success | idem |
| `v3-compilers (clang, -O2)` | success | idem |
| `dist-smoke-alpine` | **failure** | job opsional (`continue-on-error: true`) |
| `v3-fuzz-nightly` | skipped | hanya jadwal `schedule` |

### Akar masalah job merah (`dist-smoke-alpine`)

**[B]** Log `gh run view 51769007983 --log-failed`:

```text
FAIL: bitops.sh gagal
.../ld: cannot find -lubsan: No such file or directory
FAIL: float_core.sh gagal
float_core FAIL panic div0 rc interp=70 C=1
FAIL: float_math.sh gagal
float_math FAIL panic sqrtneg rc=70/1
v3 harness: 213 lulus, 3 gagal
FAIL: jumlah cek harness 213 != expected-count 216
```

Alpine 3.20 tidak membawa runtime UBSan (`libubsan`) pada paket GCC yang
terpasang. Tes `bitops.sh`, `float_core.sh`, dan `float_math.sh` mengompilasi
C hasil generate dengan `-fsanitize=undefined,...` sehingga gagal tautan, lalu
dihitung sebagai gagal. Perbaikan direncanakan di Fase 1 (skip sadar
lingkungan + `ALIR_REQUIRE_SANITIZERS`).

## Baseline gate lokal (Termux, Clang 21.1.8)

Perintah **[B]**:

```bash
rm -rf v3/build
CC=clang make -C v3 all check test test-sanitize test-fuzz docs-check
```

Keluaran ringkas **[B]**:

```text
canonical compiler.c fixpoint OK
v3 harness: 216 lulus, 0 gagal
lexer-native: 123 berkas identik, 0 mismatch
v3 sanitize: OK
fuzz seed=1 diff=10 mut=20
fuzz differential: 10 kasus, 0 gagal (seed 1)
fuzz compiler: 20 mutasi, 0 gagal (seed 1)
version-check: v3.7.0 konsisten
metrics-check: OK (LOC 13238, compiler.c 1765479 B, stage1 844856 B <= 1048576 B)
docs-check: OK
```

Kode keluar 0. Untuk GCC GNU, bukti baseline adalah job CI
`v3-compilers (gcc, -O0)` dan `(gcc, -O2)` serta `v3` yang hijau pada commit
`20ad8b2` **[B]**.

## Metrics baseline (`make -C v3 metrics`, Termux Clang 21.1.8)

**[B]**

| Metrik | Nilai baseline |
|---|---:|
| LOC efektif compiler | 13238 |
| `v3/compiler.c` kanonik | 1765479 B |
| Binary stage-1 `-O2` stripped | 844856 B |
| Bootstrap seed → `compiler.alir` (median) | 318,3 ms |
| Self-host kanonik `--emit-c` (median) | 709,8 ms |
| Cek harness | 216 |
| Berkas lexer-native | 123 |

## Catatan pemeriksaan Fase 0

- **Pesan panic luapan float:** **[B]** program
  `state x: float = 1e308 * 10.0; cetak(float_bit(x));` menghasilkan
  `alir panic [overflow]: overflow aritmetika (baris 1, kolom 24)` dengan kode
  keluar 70 pada interpreter dan C hasil generate. Pesan tidak berbunyi
  "overflow aritmetika int"; tidak ada perubahan kata yang diperlukan.
- **Fuzz baseline:** Makefile lokal default `FUZZ_DIFF_N=10`,
  `FUZZ_MUT_N=20`, satu seed (`1`). CI PR memakai satu seed
  (`github.run_number`), `60` diff dan `120` mutasi; nightly `300`/`600`.
- **Waktu gate lokal:** sekitar 7,7 menit pada Termux (termasuk harness
  `run.sh` ~6 menit); CI Ubuntu selesai sekitar 5,5 menit untuk seluruh job
  paralel.
