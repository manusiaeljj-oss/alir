# Baseline benchmark v3.0.1

Diukur pada Termux aarch64, `cc` = clang 21.1.8, C11 `-O2`, beban perangkat
tinggi. Jalur C = `alir-v3 --emit-c` lalu `cc`; interpreter = `alir-v3
berkas.alir` dengan batas data 1,5 GiB dan timeout.

| Benchmark | C dtk | C maxrss KiB | Interpreter |
|---|---:|---:|---|
| `gabung_loop` (20.000 gabung) | 0,0051 | 14.716 | 4,57 dtk / 1.101.672 KiB (berhenti: batas data) |
| `panggil_teks_kecil` (2 juta panggilan) | 0,0896 | 46.324 | >12 dtk / 956.528 KiB (timeout) |
| `panggil_array_lokal` (200 ribu × `int[64]`) | 0,1331 | 137.416 | — |
| `array_isi_jumlah` (20 ribu × `int[1000]`) | 0,1957 | 159.860 | — |
| `struct_loop` (50 ribu × struct lokal) | 0,0113 | 14.720 | — |
| `fib40` | 0,8666 | 14.724 | — |

Angka maxrss mencakup baseline proses C (~14 MiB). Kolom interpreter diisi
sebagian karena program kuadratik/eksponensial interpreter melewati batas
waktu atau batas data; ini juga menunjukkan mode default `alir-v3 berkas.alir`
adalah interpreter referensi yang lambat dan boros memori (lihat Fase 1).
