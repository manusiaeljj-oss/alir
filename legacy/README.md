# Legacy

Arsip jalur lama Alir. **Tidak dikembangkan lagi**; compiler aktif ada di
[`../selfhost/`](../selfhost/).

## `v0.1/` — pipeline demo

| File | Isi |
|---|---|
| `bootstrap.c`, `bootstrap.flow` | compiler/demo pipeline v0.1 (hanya integer, stage `tambah/kurang/kali/bagi`, teks, daftar, `baca_lipat`) |
| `transpiler.js`, `transpiler.test.js` | transpiler JavaScript lama + tesnya |
| `main.flow` | program contoh pipeline v0.1 |

Dari root repo:

```
make demo   # build bootstrap C, kompilasi bootstrap.flow, jalankan
make test   # tes transpiler JS (butuh Node.js)
```

File di sini tetap dirawat sebatas tesnya lulus. Fitur baru hanya masuk ke
compiler v0.2.

## `stage0/` — bootstrap C lama (dipensiunkan)

`stage0.c` adalah transpiler Alir v0.2 → C yang dulu dipakai membangun
`compiler.alir` dan sebagai compiler kedua untuk tes pembanding. Dibekukan di
sini; **tidak dibangun dan tidak diuji**. Build sekarang di-seed dari
`selfhost/compiler.c`. Manual: `gcc -std=c11 legacy/stage0/stage0.c -o stage0`.
Riwayat lengkapnya tetap ada di git.
