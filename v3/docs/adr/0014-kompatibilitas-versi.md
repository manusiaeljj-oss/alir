# ADR 0014 — Kebijakan kompatibilitas dan penguncian versi

- Status: **diterima** (2026-12-24; diimplementasikan di v3.6.0)
- Tanggal: 2026-12-24
- Terkait: ADR 0002 (bootstrap), ADR 0004 (budget), `MIGRATION.md`

## Konteks

Aplikasi/pustaka Alir (mis. aplikasi desain 3D di repo terpisah) harus
tetap berjalan ketika compiler naik. Sebelum v3.6.0, perubahan bahasa
dicatat di `MIGRATION.md`, tetapi tidak ada berkas kunci versi, perintah
`--versi`, atau korpus emas yang memaksa perilaku lama mekanis. **[S]**
`v3/alir` sudah mengenal `run/build/test/fmt` dan `alir.toml` (`nama`,
`utama`, `uji`); `v3/tests/version-check.py` memeriksa string versi di
dokumen, bukan kompatibilitas program. **[S]**

## Keputusan

### Aturan evolusi bahasa
- Perubahan bahasa **tambahan** (fitur/opsi baru) boleh masuk rilis minor
  tanpa flag.
- Perubahan yang memecah program valid lama hanya boleh lewat flag
  `--kompat-*` yang dipertahankan minimal satu rilis minor dengan
  peringatan di stderr dan dicatat di `MIGRATION.md`. Tidak ada flag
  `--kompat-*` v3.6.0 untuk float/I/O (semuanya tambahan; hanya nama
  builtin baru yang dapat menabrak identifier pengguna — dicatat).
- Semantik program v3.5.0 yang valid (termasuk keluaran, stderr panic, kode
  keluar) wajib identik di v3.6.0. **[S+I]**

### Berkas kunci `ALIR_VERSION`
- Berisi satu baris `MAJOR.MINOR.PATCH` (spasi/newline di ujung
  diabaikan). Format lain = galat konfigurasi.
- Lokasi proyek ditentukan tanpa pencarian induk tersembunyi:
  - `alir build`/`alir test` pada direktori proyek: berkas `ALIR_VERSION`
    di direktori proyek/manifest (`alir.toml`).
  - `alir run berkas.alir` / `alir run` (entri default): berkas
    `ALIR_VERSION` di direktori berkas entri (untuk entri default di
    direktori proyek). Pemanggilan langsung `alir-v3 berkas.alir` tidak
    memeriksa `ALIR_VERSION` (penguncian adalah fitur tooling `alir`);
    `alir-v3 --versi` tetap tersedia.
- Tidak ada `ALIR_VERSION` = tidak ada pemeriksaan (kompatibel mundur;
  program/test lama tetap jalan tanpa peringatan).
- Perbandingan numerik per komponen (tanpa pre-release):
  - sama → lanjut tanpa pesan;
  - versi di berkas **lebih baru** dari compiler → **galat** kode keluar 2,
    pesan `alir: ALIR_VERSION meminta <x>, compiler <y> lebih lama`;
    program tidak dijalankan/dibangun;
  - versi di berkas **lebih lama** → **peringatan** ke stderr
    `alir: peringatan: proyek menargetkan Alir <x>, compiler <y>`, lalu
    lanjut (bukan galat);
  - format rusak → galat kode keluar 2.
- Pemeriksaan juga berlaku saat `alir run --interp` dan `alir build`.
  Untuk `alir test` tanpa manifest, aturan mengikuti direktori proyek.

### Perintah versi
- `alir --versi` dan `alir-v3 --versi` mencetak tepat satu baris
  `alir <MAJOR.MINOR.PATCH>` ke stdout lalu keluar 0 (mudah diparse:
  field kedua semver). Versi compiler diambil dari konstanta
  `ALIR_VERSION_STR` di `compiler.alir`; `tests/version-check.py` memeriksa
  kesamaannya dengan `VERSION`.

### Korpus emas kompatibilitas
- `v3/tests/compat/` menyimpan program dari rilis sebelumnya beserta
  `*.expected` (stdout), `*.err` (stderr bila ada), dan `*.rc` (kode
  keluar; default 0). Setiap rilis minor menambah korpus rilis sebelumnya
  (v3.5.0 untuk v3.6.0; v3.6.0 untuk v3.7.0, dst.).
- Runner `v3/tests/compat/run.sh` menjalankan setiap program pada
  interpreter dan C (`--emit-c`, compile `-O0 -Werror`) dan mewajibkan
  stdout/stderr/kode keluar identik dengan emas; dijalankan oleh
  `tests/run.sh` (gate 7 mekanis).
- Korpus awal v3.6.0 mencakup fitur v3.5: aritmetika/overflow, bitop,
  string/struct/array/slice, I/O stdin/file, panic (overflow/bagi-nol/
  rentang/indeks), dan contoh `alir-token` yang diperkecil/dijalankan.

### Skrip `scripts/naik-versi-check.sh`
- Pemakaian:
  `scripts/naik-versi-check.sh [--lama <compiler>] [--baru <compiler>] <proyek>`
  (atau env `ALIR_LAMA`, `ALIR_BARU`; default baru = `v3/build/alir-v3`,
  harus sudah dibangun; `--lama` wajib).
- Skrip menjalankan proyek dengan kedua compiler lewat pembungkus
  `v3/alir` (perintah `run` atau `test` sesuai manifest; build bila perlu),
  menangkap stdout/stderr/kode keluar, dan membandingkannya persis.
  Perbedaan (atau kegagalan salah satu compiler) → keluar 1 dengan
  perbedaan; sama → keluar 0. Bila `--lama` tidak diberikan, dipakai
  compiler dari `ALIR_LAMA`; bila tidak ada juga, skrip gagal dengan pesan
  jelas (bukan diam-diam sukses). Compiler terkunci dapat berupa salinan
  binari/kanonik rilis lama atau `v3/build/alir-v3` yang dikunci di CI.
- Skrip tidak mengunduh rilis; penguncian versi dilakukan oleh
  `ALIR_VERSION` + korpus emas + pemanggilan skrip dengan binari lama.

## Alternatif yang ditolak
- Mencari `ALIR_VERSION` hingga root filesystem: hasil bergantung lokasi
  dan sulit diprediksi; ditolak. **[I]**
- Menjadikan versi berbeda sebagai galat: menghambat peningkatan compiler;
  peringatan untuk versi lebih lama lebih ramah. **[I]**
- Mengunci hash compiler/OS: terlalu rapuh lintas platform; versi bahasa
  dan korpus emas lebih tepat.

## Rencana tes
- Unit `--versi` (wrapper dan compiler) bentuk `alir 3.6.0`.
- Proyek temp dengan `ALIR_VERSION`: sama (tanpa pesan), lebih lama
  (peringatan, kode 0, keluaran program benar), lebih baru (galat kode 2,
  tidak menjalankan program), format rusak (galat kode 2).
- `v3/tests/compat/run.sh` mencakup beberapa kasus v3.5.0 dan wajib hijau
  di interpreter + C; dijalankan dalam harness.
- `scripts/naik-versi-check.sh` diuji dengan compiler baru vs dirinya/
  salinan (keluar 0) dan dengan proyek yang keluarannya berbeda (keluar 1).
