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
