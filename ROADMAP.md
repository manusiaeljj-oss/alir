# ROADMAP Alir

Status saat ini: rilis **v0.2.1** (tag + GitHub Release). Compiler v0.2 sudah
self-hosting dan mandiri (tidak butuh `stage0.c` atau JavaScript).

## Selesai

- v0.1 pipeline demo (`bootstrap.c`), v0.2 native subset.
- Self-hosting: `compiler.alir` mengompilasi dirinya, fixpoint byte-identik.
- Tipe statis `int` / `teks` / `bool` / struct / enum, arity, cek indeks.
- Cek runtime indeks, overflow, bagi/modulo nol (`--fast` mematikannya).
- Folding konstanta dan elisi cek indeks berbasis interval (`buf[i]`,
  `buf[i + 1]`, `buf[i * 2]`, `buf[i / 2]`, `buf[i % 3]`).
- Rust oracle (differential test) dan suite M4/arith/types/v0.2.
- `--fast`, `dist.sh`, paket rilis, CI GitHub Actions, sanitizer ASan+UBSan.

## Berikutnya

- Diagnostik runtime menyertakan nomor baris sumber (mis. `(baris N)`).
- Error yang bisa dipulihkan (recoverable), bukan langsung `exit`.
- Elisi indeks untuk stride konstan dan loop turun (`i--`), dengan pelacakan
  langkah yang aman.
- Diagnostik compile lebih kaya: kolom dan potongan baris sumber.
- Sanitizer dijalankan di seluruh suite (bukan subset).

## Nanti

- Modules/imports.
- Generics, trait, closure.
- Heap string dan standard library.
- Slice dan array multidimensi.
- Pattern matching dan enum ber-payload.
- Backend native (bukan hanya C).
