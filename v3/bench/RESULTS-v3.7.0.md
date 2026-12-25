# Hasil benchmark dan verifikasi Alir v3.7.0

Mesin referensi: Termux Android (aarch64), Clang `-O2`, 2026-12-25. Semua
angka dapat direproduksi dari akar repositori dengan:

```bash
python3 v3/bench/run_v37.py
python3 v3/tests/metrics.py --root . --detail
make -C v3 test
make -C v3 check
```

## Anggaran compiler (ADR 0016)

| Metrik | v3.6.0 + PR #17 | v3.7.0 | Batas keras ADR 0015 |
|---|---:|---:|---:|
| LOC efektif compiler | 13.020 | 13.240 | ≤15.000 |
| `v3/compiler.c` kanonik | 1.690.177 B | 1.765.582 B | ≤3 MiB |
| Binary stage-1 `-O2` stripped | 816.264 B | 844.008 B | ≤1 MiB |
| Bootstrap seed → `compiler.alir` | ~238 ms | 300 ms | ≤500 ms |
| Self-host kanonik `--emit-c` | ~642 ms | 673 ms | ≤2.000 ms |
| Cek harness | 212 | 215 | deterministik |

Tidak ada revisi batas keras: seluruh metrik tetap di bawah batas ADR 0015.

## Koleksi native dan perakit (backend C `-O2`, `--mem-stats`)

| Program | Waktu | `daftar_bytes` | Output |
|---|---:|---:|---|
| `daftar_int_1e6` (10^6 dorong) | 0,0228 s | 8.261.280 B | `1000000 999999` |
| `daftar_float_1e6` (10^6 dorong) | 0,0252 s | 8.261.280 B | `1000000 4696837138094751744` |
| `perakit_1m` (1 MiB via 1024 potongan) | 0,0080 s | 1.156.715 B | `1048576 1048576` |
| `perakit_16m` (16 MiB via 16384 potongan) | 0,0474 s | 16.842.798 B | `16777216 16777216` |

`daftar_bytes` adalah puncak kapasitas buffer (1.000.000 elemen tumbuh ke
1.032.660 elemen × 8 B = 8.261.280 B). Perakit tumbuh linear: 1 MiB→16 MiB
(16×) menghabiskan 0,0474 s (≈5,9× waktu 1 MiB), bukan O(n²). Program
benchmark ada di `v3/bench/daftar_int_1e6.alir`,
`v3/bench/daftar_float_1e6.alir`, `v3/bench/perakit_1m.alir`, dan
`v3/bench/perakit_16m.alir`.

## Verifikasi fungsional

- `v3/tests/collections.sh`: differential interp==C untuk daftar int/float
  (termasuk `-0.0`, subnormal, `DBL_MAX`, mutasi lewat parameter), perakit,
  panic `handle-basi`/`indeks`/`rentang`/`argumen`, rewind datar, batas memori,
  dan `--explain-memory`; lulus pada `""`, `--no-opt`, `--no-unboxed`,
  `--no-frame-rewind`, `--poison-rewind`.
- `v3/tests/env_io.sh`: differential `ambil_env`/`ada_file` untuk array tetap,
  slice, modul impor, nilai kosong, kapasitas kecil/negatif, nama kosong/`=`/
  NUL/>8192, berkas/direktori/tautan/tautan putus, `--no-unboxed`/`--no-opt`.
- `lib/json/test.sh`: selftest emit/tokenizer/parse/aksesor/Unicode/invalid
  JSON/array 200 item pada lima mode; implementasi `lib/json/json.alir` tidak
  memakai `teks_gabung`.
- `examples/alir-desain/test.sh`: 16 fixture identik interp == C == acuan C
  (10 fixture baris lama + 6 fixture JSON/STL); STL biner interp == C
  byte-identik. Contoh `json_stl`: 140 segitiga, volume mesh 6.599,317469
  vs volume analitik 6.603,185789 (galat 0,059%), `tertutup=true`, berkas
  STL 7.084 B (84 + 50×140).
- `make -C v3 check`: `compiler.c` kanonik == stage2 == stage3 (fixpoint
  byte-identik); bootstrap seed v0.2 dan stage-1 GCC/Clang `-O0`/`-O2`.
