# ADR 0018 — Lingkungan (`ambil_env`, `ada_file`) dan keputusan `jalankan`

- Status: **diusulkan** (menunggu penerimaan reviewer)
- Tanggal: 2026-12-24
- Terkait: ADR 0004 (batas resource), ADR 0011 (I/O), ADR 0014
  (kompatibilitas/versi)

## Konteks

Aplikasi/CLI Alir membutuhkan deteksi lingkungan sederhana: membaca variabel
lingkungan tanpa pointer mentah, dan memeriksa keberadaan berkas/direktori
sebelum membuka/menulis. v3.6.0 hanya punya `baca_file`/`tulis_file` yang
mengembalikan -1 untuk berkas hilang, tanpa cara membedakan "tidak ada" dari
"ada" untuk direktori, dan tanpa akses lingkungan selain `argc`/`arg`. **[S]**

Menjalankan proses eksternal (`jalankan`) sempat dipertimbangkan untuk
integrasi agen/aplikasi, tetapi v3.7.0 **tidak** mengerjakannya: perlu desain
keamanan injeksi argumen, pewarisan fd, timeout, batas keluaran, dan
pembersihan lingkungan yang layak ADR sendiri; aplikasi desain tidak
membutuhkannya karena arahnya dibalik (agen memanggil aplikasi, bukan
sebaliknya), dan deteksi agen dilakukan oleh pemasang skill di shell. **[I]**

## Keputusan

### `ambil_env(nama, a, kapasitas) -> int`
- Menyalin nilai byte variabel lingkungan ke array/slice `int[]` (pola
  `baca_file`): menerima `int[N]` atau slice `int[]`; elemen ditulis sebagai
  byte 0..255. **[I]**
- Mengembalikan jumlah byte nilai; `-1` bila variabel tidak ada, nama tidak
  sah, atau nilai lebih panjang dari `kapasitas`/array. Tidak ada penulisan
  parsial: panjang nilai dihitung lebih dulu; bila terlalu panjang/array
  terlalu kecil → -1 tanpa mengubah elemen. **[I]**
- Nama harus `teks` non-kosong, panjang ≤8192 byte, tanpa byte NUL dan tanpa
  `=`; pelanggaran → -1. Nilai kosong yang ada (`NAMA=`) mengembalikan 0
  (bukan -1); `kapasitas` negatif atau > panjang array → -1. Nilai lingkungan
  dianggap byte ASCII/UTF-8 apa adanya; NUL tidak mungkin ada di nilai POSIX.
  **[S+I]** (`getenv` C string)
- Tidak ada pointer mentah di permukaan bahasa; buffer nama sementara
  dibebaskan sebelum kembali.

### `ada_file(path) -> int`
- Mengembalikan `1` bila jalur ada (berkas, direktori, atau tautan yang
  menunjuk target yang ada), `0` bila tidak ada (termasuk tautan putus),
  `-1` untuk jalur tidak sah: `teks` kosong, panjang >8192 byte, atau berisi
  byte NUL. Pemeriksaan memakai `access(path, F_OK)` semantik POSIX
  (mengikuti tautan; tanpa membuka berkas). Kegagalan izin dibaca sebagai 0
  (tidak dapat dipastikan ada). **[S+I]**

### Satu semantik, dua implementasi
- Backend C (`v3/src/rt_text.flow` runtime) menyediakan wrapper `_val`/
  `_slice`/`_tabel` untuk `ambil_env` (seperti `baca_file`) dan `ada_file`,
  memakai `getenv`/`access` libc dan helper validasi jalur yang ada.
- Interpreter (`v3/src/interp.flow`) memakai `ekstern` libc `getenv`/`access`
  (preseden `galat.flow`/I/O FFI), dengan validasi yang sama di Alir; source
  map panic/baris tetap milik interpreter. Untuk compiler kanonik
  (`--kompat-v02`), nama/helper internal `env_read`/`access` dipetakan ke
  builtin internal dan helper runtime C agar stage-1/kanonik tetap bisa
  ditulis dalam v0.x (helper `env_read` menyalin nilai `getenv` ke buffer
  teralokasi sehingga validasi `ptr_byte` seed tetap terpenuhi).
- Tes diferensial membuktikan interpreter == C untuk seluruh tabel semantik
  tepi di bawah, termasuk `--no-unboxed` dan modul.

### Keputusan `jalankan` (ditunda, dijadwalkan ulang)
`jalankan` tidak ada di v3.7.0 dan namanya tidak menjadi builtin. Alternatif
yang dipertimbangkan: `jalankan(path, argv[], batas_keluaran, timeout)`
dengan fork/exec, tanpa shell, fd tertutup, batas waktu, dan status keluar
terstruktur; ditolak untuk rilis ini karena kebutuhan belum terbukti dan
permukaan keamanannya besar. Dijadwalkan ditinjau ulang di v4.0 (atau ADR
khusus lebih awal bila aplikasi membutuhkan). **[I]**

## Tabel semantik tepi

| Kasus | `ambil_env` | `ada_file` |
|---|---|---|
| ada, nilai "abc", kapasitas ≥3 | 3, array=abc | 1 |
| ada, nilai kosong (NAMA=) | 0 | — |
| tidak ada | -1 | 0 |
| nilai lebih panjang dari kapasitas | -1 (tanpa tulis) | — |
| kapasitas negatif / > array | -1 | — |
| nama kosong / berisi `=` / NUL / >8192 | -1 | — |
| jalur kosong / NUL / >8192 | — | -1 |
| berkas biasa / direktori / tautan ke ada | — | 1 |
| tautan putus / tidak ada | — | 0 |

## Alternatif yang ditolak
- **`getenv` mengembalikan `teks` tanpa batas:** `getenv` adalah pointer
  C tanpa panjang; menyalin ke array dengan kapasitas eksplisit menghindari
  pointer mentah dan alokasi tersembunyi. **[I]**
- **`ada_file` membuka berkas:** `baca_file` sudah melakukannya; pemeriksaan
  keberadaan harus murah dan tidak mengubah berkas. **[I]**
- **`jalankan` di v3.7.0:** alasan keamanan dan kebutuhan di atas; ditunda.
  **[I]**
- **Mencari `ALIR_VERSION` / env melalui `/proc/self/environ` di program
  pengguna:** Linux-only; `ambil_env` portabel selama libc POSIX. **[I]**

## Rencana tes
- Variabel ada/tidak ada/kosong/terlalu panjang/kapasitas kecil; nama kosong,
  berisi `=`, NUL, >8192; array tetap dan slice; `--no-unboxed`.
- `ada_file` untuk berkas, direktori, tautan ke berkas, tautan putus, jalur
  tidak ada, jalur kosong/NUL/>8192; `tulis_file` tetap sama.
- Differential interpreter vs C untuk semua kasus di atas dan modul impor;
  program v3.6.0 tetap identik; `jalankan` ditolak sebagai builtin tidak
  dikenal.

## Konsekuensi
- `ambil_env` dan `ada_file` menjadi builtin baru tercadang (`MIGRATION.md`);
  tes I/O harness diperluas; dokumentasi spec/§6 diperbarui di v3.7.0.
