# Alir — compiler mandiri (self-hosted)

Compiler bahasa Alir v0.2. Menghasilkan file C yang self-contained, lalu
diubah GCC menjadi executable. Tidak butuh Node.js, stage0, atau runtime
tambahan. Paket ini hanya butuh **GCC + libc**.

## Isi paket

| File | Fungsi |
|---|---|
| `compiler.c` | Sumber compiler (self-hosted; bisa membangun dirinya) |
| `compiler.alir` | Sumber compiler dalam bahasa Alir (untuk verifikasi fixpoint) |
| `Makefile` | Build compiler + contoh aplikasi |
| `example/main.alir` | Program contoh |
| `LICENSE` | Lisensi (MIT) |

## Cepat mulai

```bash
make            # build compiler -> build/alir
make demo       # build + jalankan contoh -> "Halo, Alir" lalu 7 (dua baris)
```

## Memakai di repo lain

1. Vendor `compiler.c` (dan `compiler.alir` opsional untuk verifikasi) ke repo
   Anda, lalu build compiler sekali:

   ```bash
   cc -std=c11 -O2 -Wall -Wextra -Werror compiler.c -o tools/alir
   ```

2. Tulis program Alir, mis. `src/main.alir`.
3. Terjemahkan ke C, lalu ke executable:

   ```bash
   tools/alir src/main.alir > build/main.c
   cc -std=c11 -O2 -Wall -Wextra -Werror build/main.c -o build/app
   ./build/app
   ```

## File hasil

- `build/main.c` — file C mandiri hasil compiler (artefak utama).
- `build/app` — executable dari GCC.

## Mode `--fast` (opsional)

Default: semua cek runtime aktif (`alir_idx`, overflow, bagi/modulo nol).
Tambahkan `--fast` saat menerjemahkan untuk memakai operator C mentah tanpa
cek, demi performa maksimum:

```bash
tools/alir --fast src/main.alir > build/main.c
```

## Verifikasi mandiri (opsional)

```bash
./build/alir compiler.alir > build/self.c
cmp compiler.c build/self.c && echo "fixpoint OK"
```

Atau jalankan semuanya sekaligus (fixpoint + uji perilaku kecil: struct/enum,
impor, cek runtime, dan galat kompilasi):

```bash
make check
```

## Catatan platform

`compiler.c` ditulis dalam C11, tetapi kode C yang dihasilkan (dan `compiler.c`
sendiri) memakai ekstensi GNU (`__attribute__`) dan `_Thread_local`, jadi
praktisnya butuh **GCC atau Clang**. Binary hasil build khusus
arsitektur/platform build-nya; build ulang di tiap target. Program hasil juga
butuh GCC/Clang untuk menjadi executable.

## Catatan builtin cetak

`cetak_teks(x)` mencetak teks **dengan newline di akhir**, sedangkan
`tulis_teks(x)` mencetak teks apa adanya tanpa newline. Karena itu contoh
`example/main.alir` memakai `tulis_teks` agar "Halo, Alir" tampil di satu baris.
