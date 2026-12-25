# ADR 0019 — Penjaga duplikasi teks runtime C

- Status: **diterima** (keputusan rilis tambalan v3.7.1)
- Tanggal: 2026-12-25
- Terkait: ADR 0017, prinsip sumber tunggal v3.8

## Konteks

Header/wrapper runtime C (`v3/src/alir_float_rt.h`,
`v3/src/alir_float_wrap.c`, `v3/src/alir_coll_rt.h`,
`v3/src/alir_coll_wrap.c`) disertakan oleh stage-1 dari seed lewat
`sertakan`, sedangkan compiler kanonik dan C hasil generate menanam salinan
teks yang sama di `v3/src/rt_text.flow` (`RF_TXT_*`, `CL_HDR_*`, `CL_WRP_*`).
PR #18 harus mengubah atribut `__attribute__((used))` dan peringatan
`-Wmisleading-indentation` di dua tempat; perbaikan sebelumnya (ffi_* dibuang
GCC `-O2`, `if` satu baris) juga menunjukkan duplikasi manual rawan drift.

## Keputusan

Pilih **opsi (B)** untuk v3.7.1:

1. Pertahankan duplikasi teks tertanam agar byte `compiler.c` tidak berubah
   tanpa alasan pada rilis tambalan.
2. Tambahkan `v3/tests/rt-sync.py` yang men-decode string Alir di
   `rt_text.flow` (escape `\n \r \t \0 \\ \" \xHH`) lalu membandingkan
   byte-per-byte dengan isi keempat berkas header/wrapper. Tes gagal bila
   ada perbedaan, indeks hilang, atau grup kosong; dijalankan harness.
3. Tambahkan `v3/tests/toolchain-symbols.sh`: membangun stage-1
   (`build/compiler.c`) dengan GCC dan Clang `-O2 -Werror` (yang tersedia)
   dan memeriksa sembilan simbol `ffi_coll`, `ffi_coll_append`,
   `ffi_coll_read`, `ffi_coll_pb_write`, `ffi_fcall`, `ffi_fparse`,
   `ffi_ffmt`, `env_read`, `envptr_null` terdefinisi lewat `nm`.
4. Dokumentasikan aturan di `v3/docs/compiler-warnings.md`: helper `static`
   yang hanya dirujuk lewat `__asm__("nama")` wajib
   `__attribute__((used))`; satu baris satu pernyataan di C tertanam.

Opsi (A) — membangkitkan `rt_text.flow` dari header dengan skrip dan
memeriksa hasilnya di CI — ditunda ke **v3.8** karena akan mengubah
`compiler.c` secara luas dan keluar dari aturan emas rilis tambalan.

## Konsekuensi

- Perubahan header/wrapper tanpa memperbarui `rt_text.flow` langsung merah di
  `make -C v3 test` (dan CI).
- Simbol helper yang dibuang kompiler saat `-O2` tertangkap sebelum link,
  tanpa menunggu kegagalan GCC/Clang matriks.
- v3.8 dapat mengganti opsi (B) dengan opsi (A) tanpa mengubah semantik.
