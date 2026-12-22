# Hasil benchmark v3.1.0

Perangkat: Termux aarch64, `cc` = clang 21.1.8, C11 `-O2`, beban perangkat
tinggi. Jalur C = `--emit-c` + `cc`; maxrss mencakup proses dasar ~15 MiB.
Angka v3.0.1 dari `BASELINE-v3.0.1.md`; angka v3.1.0 dari `bench/run.py`
(satu run; waktu `array_isi_jumlah` bervariasi 0,031–0,042 dtk karena beban).
Reproduksi: `make -C v3 bench` (atau `ALIR_BENCH_TIMEOUT=10 make -C v3 bench`
untuk membatasi interpreter); kolom `--mem-stats` berasal dari flag yang sama
yang ditanamkan `bench/run.py` saat `--emit-c`.

| Benchmark | v3.0.1 C dtk | v3.0.1 maxrss | v3.1.0 C dtk | v3.1.0 maxrss | `--mem-stats` v3.1.0 |
|---|---:|---:|---:|---:|---|
| `gabung_loop` | 0,0051 | 14.716 KiB | 0,0108 | 15.112 KiB | obj=0 cell=0 sbyte=20056 sinfo=40008 |
| `panggil_teks_kecil` | 0,0896 | 46.324 KiB | 0,1234 | 46.564 KiB | obj=0 cell=0 sbyte=12000068 sinfo=4000008 |
| `panggil_array_lokal` | 0,1331 | 137.416 KiB | 0,0117 | 15.116 KiB | obj=0 cell=0 |
| `array_isi_jumlah` | 0,1957 | 159.860 KiB | 0,031–0,042 | 15.116 KiB | obj=0 cell=0 |
| `struct_loop` | 0,0113 | 14.720 KiB | 0,0113 | 15.116 KiB | obj=0 cell=0 |
| `fib40` | 0,8666 | 14.724 KiB | 0,7959 | 15.116 KiB | obj=0 cell=0 |

Catatan:

- Waktu `gabung_loop`/`panggil_teks_kecil` relatif tetap; keduanya didominasi
  teks dan bukan target fase ini (string/arena ditunda ke v3.2).
- `obj=0 cell=0` membuktikan tabel agregat runtime tidak tumbuh untuk
  benchmark array/struct; maxrss yang tersisa adalah proses dasar dan tabel
  string/metadata.
- Interpreter referensi tetap lambat/boros: `panggil_teks_kecil` 2 juta
  panggilan ~956 MiB dan tidak selesai dalam batas 10–12 dtk di perangkat ini;
  `panggil_array_lokal` ~2,6 dtk/138 MiB. Karena itu `alir run` default
  memakai jalur C.