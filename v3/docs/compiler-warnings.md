# Kebijakan peringatan C (v3.2)

Semua C hasil generate compiler v3, `v3/compiler.c` kanonik, dan pemanggilan
`cc` di `v3/Makefile`, `v3/alir`, `v3/tests/run.sh`, `v3/tests/sanitize.sh`,
serta `v3/bench/run.py` memakai `-std=c11 -O2 -Wall -Wextra -Werror` (sanitizer
menambah `-fsanitize=address,undefined`).

Supresi yang tetap ada dan alasannya:

1. **`ALIR_UNUSED` (`__attribute__((unused))`) pada fungsi bantuan runtime dan
   fungsi hasil generate.** Bahasa mengizinkan fungsi pengguna yang tidak
   dipanggil, dan runtime C selalu memancarkan seluruh helper untuk semua
   program. Atribut ini hanya mematikan `-Wunused-function` untuk simbol yang
   memang boleh tidak dipakai; tidak mengubah kode atau semantik.
2. **`-Wno-unused-function` (seed) serta `-Wno-unused-function -Wno-unused-variable -Wno-unused-but-set-variable
   -Wno-parentheses-equality` (C stage-1 hasil seed
   v0.2)** hanya saat membangun seed v0.2 beku (`selfhost/compiler.c`) dan C
   stage-1 yang dihasilkan seed (`build/alir-v3` di `v3/Makefile`,
   `alir-v3.c` di `v3/tests/run.sh`, `v3.c` di `sanitize.sh`). Alasan:
   `selfhost/` tidak boleh disentuh dan codegen v0.2 tidak memancarkan
   `ALIR_UNUSED`/penanda variabel lokal. Semua C yang dihasilkan compiler v3
   dan `v3/compiler.c` kanonik tetap dikompilasi penuh dengan
   `-Wall -Wextra -Werror` tanpa supresi.
3. **`v3/compiler.c` versi v0.2 lama** tidak dibangun ulang; ia hanya oracle
   seed dan suite regresi v0.2.

Tidak ada flag `-w` yang digunakan.

## Aturan helper runtime C (v3.7.1)

- Helper `static` yang hanya dirujuk lewat label assembler
  (`__asm__("nama")`) wajib memakai `__attribute__((used))`; tanpa itu GCC
  `-O2` dapat membuang definisi dan stage-1 gagal link. Daftar simbol yang
  diperiksa ada di `v3/tests/toolchain-symbols.sh`.
- Satu baris satu pernyataan di C tertanam (`rt_text.flow` dan header) agar
  `-Wmisleading-indentation` tidak muncul di GCC/Clang.
- Teks C tertanam harus sinkron byte-per-byte dengan header/wrapper; dijaga
  `v3/tests/rt-sync.py` (ADR 0019 opsi B). v3.8 berencana membangkitkan teks
  dari satu sumber (opsi A).
