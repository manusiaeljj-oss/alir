# Harness uji v3

`make -C v3 test` menjalankan `v3/tests/run.sh` lalu differential lexer
native (`v3/tests/lexer-native.sh`). Ringkasan akhir harness berbentuk:

```text
v3 harness: <N> lulus, <M> dilewati, 0 gagal
```

`expected-count` mengunci jumlah cek `N + M` (sekarang 221; termasuk korpus robust, rt-sync, dan simbol toolchain). Cek yang
dilewati tidak dihitung sebagai lulus: jumlahnya dilaporkan terpisah dan
tidak boleh hilang diam-diam.

## Sanitizer sadar lingkungan

Tes yang membutuhkan runtime sanitizer C (`v3/tests/bitops.sh`,
`v3/tests/float_core.sh`, `v3/tests/float_math.sh`) memakai
`v3/tests/lib/sanitizer.sh`. Helper memeriksa kemampuan compiler dengan
mengompilasi dan menautkan `int main(void){return 0;}` memakai flag
`-fsanitize=...` yang sama dengan tes.

- Runtime tersedia: tes berjalan normal (dihitung lulus).
- Runtime tidak tersedia (mis. Alpine/musl tanpa `libubsan`) dan
  `ALIR_REQUIRE_SANITIZERS` bukan `1`: tes mencetak
  `SKIP (runtime sanitizer tidak tersedia: ...)` lalu keluar 77; harness
  menambah penghitung `dilewati`. Pada Alpine ketiga tes itu dilewati dan
  ringkasan menjadi `v3 harness: 218 lulus, 3 dilewati, 0 gagal` (total 221).
- `ALIR_REQUIRE_SANITIZERS=1`: runtime yang tidak tersedia menjadi `FAIL`
  dan menghentikan tes; ini wajib dipakai job Ubuntu/CI.

`v3/tests/sanitize.sh` (target `test-sanitize`) memakai probe yang sama untuk
`-fsanitize=address,undefined,...`; bila runtime tidak ada ia mencetak `SKIP`
dan keluar 0, kecuali `ALIR_REQUIRE_SANITIZERS=1` yang membuatnya gagal.

`v3/tests/lib/test-sanitizer.sh` menguji ketiga cabang helper dengan compiler
tiruan (tersedia, skip, wajib), sehingga perilaku skip sendiri selalu diuji.

## Korpus masukan buruk dan differential compiler

`v3/tests/robust/run.sh` menjalankan korpus statis `v3/tests/robust/cases.tsv`
(20 kasus × 3 mode: `--run`, `--emit-c`, `--typecheck`, ditambah 1
regresi `--kompat-v02`) dan mencetak `robust: 61 lulus, 0 gagal`; harness
menghitungnya sebagai satu cek.
Kasus mencakup baris 300/4096/1 MiB, identifier 100.000 byte, literal teks
1 MiB, 10^4 kurung/blok bersarang, berkas kosong/komentar/CRLF/CR, byte NUL,
UTF-8 invalid/BOM, berkas tepat 8 MiB dan 8 MiB+1, siklus impor, jalur impor
>8192 byte, diagnostik modul pada baris >256 byte, dan source map pada baris
panjang. Root >8 MiB memakai kode keluar 2 sesuai ADR 0004 (berkas root tidak
terbaca); kasus lain keluar 1 dengan diagnostik.

`v3/tests/diff_compiler.py <stage1> <kanonik>` membandingkan kode keluar,
stdout, dan stderr (path dinormalisasi) pada `programs/*.alir`,
`frontend/neg/*.alir`, korpus robust (tiga mode), dan opsional mutasi.
`make -C v3 test-fuzz` menjalankan differential ini dan fuzz mutasi
multi-seed (`FUZZ_SEEDS`, default `1 2 3 4 5`) untuk stage-1 vs kanonik.

## Sinkronisasi runtime dan simbol toolchain

- `v3/tests/rt-sync.py` membandingkan byte `RF_TXT_*`, `CL_HDR_*`, `CL_WRP_*`
  di `v3/src/rt_text.flow` dengan `alir_float_rt.h`+`alir_float_wrap.c`,
  `alir_coll_rt.h`, dan `alir_coll_wrap.c` (ADR 0019 opsi B).
- `v3/tests/toolchain-symbols.sh` membangun stage-1 dengan GCC dan Clang
  `-O2 -Werror` (yang terpasang) lalu memeriksa `nm` memuat sembilan simbol
  `ffi_*`/`env_*`; pada Ubuntu CI kedua compiler diuji.
