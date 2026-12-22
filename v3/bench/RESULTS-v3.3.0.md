# Hasil benchmark v3.3.0 (frame watermark arena)

Perangkat: Termux aarch64, `cc` = clang 21.1.8, C11 `-O2`, beban perangkat
tinggi. Jalur C = `--emit-c` + `cc`; maxrss mencakup proses dasar. Angka
v3.1.0 dari `RESULTS-v3.1.0.md`; angka v3.3.0 dari
`ALIR_BENCH_TIMEOUT=3 make -C v3 bench`, dengan `bench/flat_check.py`
menguji kriteria datar N=1.000 vs N=100.000.

Reproduksi:

```bash
make -C v3 all
ALIR_BENCH_TIMEOUT=3 make -C v3 bench
```

## Benchmark baru

`loop_fungsi_teks` memanggil `kerja(i) -> int` 100.000 kali; di dalamnya
dibuat tiga `teks` turunan (salin/gabung). `loop_fungsi_bersarang` memanggil
`kerja(i) -> int` yang memanggil `bangun(i) -> teks` dua kali. Pada keduanya
loop top-level hanya memanggil fungsi pengembali skalar.

| Benchmark | C dtk | maxrss | delta maxrss vs baseline | `--mem-stats` | N=1.000 → 100.000 (sbyte/sinfo) |
|---|---:|---:|---:|---|---|
| `baseline_kosong` | 0,0121 | 15.316 KiB | 0 | obj=0 cell=0 sbyte=71 sinfo=4 rewind=0 | — |
| `loop_fungsi_teks` | 0,0218 | 15.316 KiB | 0 (≤ noise) | obj=0 cell=0 sbyte=82 sinfo=8 rewind=100000 reclaimed_bytes=6400000 | 66/8 → 66/8 (0%) |
| `loop_fungsi_bersarang` | 0,0427 | 15.316 KiB | 0 (≤ noise) | obj=0 cell=0 sbyte=79 sinfo=8 rewind=300000 reclaimed_bytes=16200000 | 58/8 → 58/8 (0%) |

`ALIR_MEM_LIMIT_BYTES=1048576` lulus pada kedua benchmark N=100.000
(`bench/flat_check.py`). Delta maxrss dihitung terhadap `baseline_kosong`
pada mesin yang sama, bukan angka absolut.

## Perbandingan dengan v3.1.0

| Benchmark | v3.1.0 `--mem-stats` | v3.3.0 `--mem-stats` | Catatan |
|---|---|---|---|
| `panggil_teks_kecil` (2 juta panggilan) | sbyte=12000068 sinfo=4000008 | sbyte=80 sinfo=8 rewind=2000000 | fungsi pengembali skalar kini datar |
| `gabung_loop` (20.000 append top-level) | sbyte=20056 sinfo=40008 | sbyte=20068 sinfo=40008 rewind=0 | sengaja tidak berubah: teks disimpan di frame top-level yang tidak di-rewind |
| `loop_fungsi_teks` (baru, 100.000) | — | sbyte=82 sinfo=8 rewind=100000 | datar terhadap N |
| `loop_fungsi_bersarang` (baru, 100.000) | — | sbyte=79 sinfo=8 rewind=300000 | datar terhadap N |

## Batas yang didokumentasikan

- Hasil `teks` yang ditugaskan ke variabel di frame yang tidak di-rewind,
  mis. `s = f(i)` di loop top-level, tetap menumpuk. Itu terlihat pada
  `gabung_loop` yang sengaja tidak berubah.
- Pola server 24/7 yang dianjurkan: loop top-level hanya memanggil handler
  yang mengembalikan skalar; seluruh teks sementara hidup di dalam handler.
- Reklamasi per-iterasi untuk loop top-level adalah kandidat ADR berikutnya.
- Interpreter referensi tidak diubah dan tetap menjadi pembanding
  differential; `loop_fungsi_teks` interpreter ~0,97 dtk/157 MiB,
  `loop_fungsi_bersarang` ~1,61 dtk/244 MiB pada mesin ini.
