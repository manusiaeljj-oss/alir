# Harness uji v3

`make -C v3 test` menjalankan `v3/tests/run.sh` lalu differential lexer
native (`v3/tests/lexer-native.sh`). Ringkasan akhir harness berbentuk:

```text
v3 harness: <N> lulus, <M> dilewati, 0 gagal
```

`expected-count` mengunci jumlah cek `N + M` (sekarang 217). Cek yang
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
  ringkasan menjadi `v3 harness: 214 lulus, 3 dilewati, 0 gagal` (total 217).
- `ALIR_REQUIRE_SANITIZERS=1`: runtime yang tidak tersedia menjadi `FAIL`
  dan menghentikan tes; ini wajib dipakai job Ubuntu/CI.

`v3/tests/sanitize.sh` (target `test-sanitize`) memakai probe yang sama untuk
`-fsanitize=address,undefined,...`; bila runtime tidak ada ia mencetak `SKIP`
dan keluar 0, kecuali `ALIR_REQUIRE_SANITIZERS=1` yang membuatnya gagal.

`v3/tests/lib/test-sanitizer.sh` menguji ketiga cabang helper dengan compiler
tiruan (tersedia, skip, wajib), sehingga perilaku skip sendiri selalu diuji.
