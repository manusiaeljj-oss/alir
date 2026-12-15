# Benchmark Alir

Membandingkan program yang sama di Alir (mode checked dan `--fast`), C, Rust,
dan Go. Setiap program dijalankan beberapa kali; waktu tercepat yang dilaporkan.

## Menjalankan

```bash
make bench          # 5 putaran per program
RUNS=9 make bench   # lebih banyak putaran
```

`bench/run.sh` membangun compiler mandiri dari `compiler.c` (sekalian memeriksa
fixpoint bootstrap), mengompilasi setiap `bench/programs/*.alir`, lalu mengukur.
Kolom Rust dan Go dilewati bila `rustc` / `go` tidak ada.

## Program

| Nama   | Isi |
|--------|-----|
| arith  | loop aritmetika dengan modulo |
| bounds | akses array berulang dengan indeks `i % 1024` |
| fib    | rekursi Fibonacci `fib(30)` |
| rev    | loop menurun `i >= 0` atas array (cek indeks dielisi) |

Setiap program menghasilkan keluaran yang sama di semua bahasa; `run.sh`
memeriksanya dan melaporkan bila ada yang berbeda.

## Catatan keamanan

- `alir-check` memakai cek runtime (indeks, overflow, bagi/modulo nol).
- `alir-fast` memakai operator C mentah tanpa cek.
- `c -O2` dan `rust -O` (release) tidak memeriksa overflow bilangan bulat.
