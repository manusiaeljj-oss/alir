# ADR 0011 — Builtin I/O mentah: `baca_stdin` dan `tulis_file`

- Status: **diterima** (2026-12-24; diimplementasikan di v3.5.0)
- Tanggal: 2026-12-24
- Terkait: ADR 0005 (nilai C), ADR 0007 (dogfooding), ADR 0008 (frame
  watermark), ADR 0010 (operator bit)

## Konteks

Spesifikasi v3.3/v3.4 §6 hanya menyediakan `baca_file(path, a, kapasitas)`
dan keluaran stdout/stderr (`cetak*`, `tulis_*`). Alat baris perintah offline
membutuhkan input biner dari stdin dan penulisan berkas biner.
`v3/src/interp.flow` menjalankan program referensi di C hasil seed;
`v3/src/rt_text.flow` menyediakan runtime C hasil generate. `baca_file`
sudah memiliki tiga varian C: tabel (`alir_bi_baca_file`), array nilai
(`_val`), dan slice (`_slice`), mengembalikan `-1` pada kegagalan, membatasi
kapasitas baca 8 MiB, jalur ≤8192 byte tanpa NUL, dan tanpa penerjemahan
baris baru. Fitur baru wajib memiliki kedua varian nilai dan slice.

## Keputusan yang diusulkan

### `baca_stdin(a, kapasitas) -> int`
- Array/slice `int` atau array nilai C; menulis byte 0..255 ke elemen
  `a[0..n-1]`. Mengembalikan jumlah byte atau `-1`.
- Ulangi `read` sampai EOF atau kapasitas, bacaan pendek normal, `EINTR`
  diulang. Tidak memakai `isatty`. Selalu biner (fd 0 tanpa terjemahan
  baris baru). **[S+I]**
- stdin kosong = `0`; masukan lebih besar dari kapasitas = `-1` (sama
  dengan `baca_file`); kapasitas negatif atau > panjang array/slice =
  `-1`; kapasitas dibatasi 8 MiB seperti `baca_file`.
- stdin dikonsumsi: panggilan berikutnya pada fd 0 yang sudah EOF
  menghasilkan `0`. Bila masukan melebihi kapasitas, byte yang sudah
  dibaca hingga deteksi kelebihan dikonsumsi; sisa pipe dapat tetap ada.
  **[I]**
- Tidak ada `fopen("/dev/stdin")` karena pada berkas reguler dapat
  membuat deskriptor offset baru dan melanggar "dikonsumsi". Alasan ini
  dicatat dari pemeriksaan semantik `/proc/self/fd`. **[I]**

### `tulis_file(path, a, mulai, panjang) -> int`
- Create-or-truncate berkas `path`, tulis byte `a[mulai..mulai+panjang)`
  (nilai elemen diperlakukan seperti `tulis_arr`: `v % 256` dinormalkan ke
  0..255), ulangi tulis pendek, kembalikan jumlah byte tertulis
  (`panjang`) atau `-1`.
- **Validasi jalur dan irisan sebelum membuka/memotong berkas** agar
  permintaan tidak sah tidak punya efek samping. **[S+I]** Jalur >8192
  byte, berisi NUL, atau gagal dibuka = `-1`; irisan tak sah
  (`mulai < 0`, `panjang < 0`, atau di luar `0..panjang-array`) = `-1`.
  Konvensi ini berbeda dari `tulis_arr` (yang panic `indeks` saat irisan
  tidak sah), dan perbedaan itu disengaja karena `tulis_file` tidak boleh
  memotong berkas sebelum validasi; `tulis_arr` tidak punya efek samping
  berkas.
- Kegagalan tulis di tengah dapat meninggalkan berkas parsial; tidak ada
  rollback. Varian atomik (temp+fsync+rename) dan `--sandbox-dir`
  ditunda. `ralat_terakhir()` hanya usulan untuk rilis berikutnya, bukan
  bagian v3.5.0. **[I]**
- `panjang = 0` tetap membuat/memotong berkas menjadi kosong dan
  mengembalikan `0` bila jalur valid.

### Implementasi
- Runtime C (`rt_text.flow`): helper `alir_bi_baca_stdin`,
  `_val`, `_slice` dan `alir_bi_tulis_file`, `_val`, `_slice`, memakai
  POSIX `read`/`open`/`write`/`close` (termasuk retry `EINTR` dan tulis
  pendek). Interpreter (`interp.flow`) memakai FFI libc yang sama lewat
  `ekstern` (preseden `galat.flow` yang memakai `write`), dengan satu
  semantik dan dua implementasi. Kode sumber compiler tetap dibangun seed
  v0.2; pointer FFI hanya dijalur `--kompat-v02` internal, bukan bahasa
  aman pengguna.
- Builtin baru tidak tersedia di luar mode native biasa? Tersedia untuk
  program v3 native; mode `--kompat-v02` tetap mengenali nama lama dan
  tidak berubah perilaku program valid.

### Batas keselamatan (diklaim jujur di spec)
- Batas memori terbukti: kapasitas array/slice diperiksa sebelum menulis,
  jalur ≤8192 byte, baca ≤8 MiB; tidak ada penulisan di luar buffer.
- I/O dapat gagal (berkas tidak ada, direktori, izin, pipa putus) tanpa
  merusak memori; kegagalan dikembalikan sebagai `-1`.
- Determinisme bersyarat pada input yang identik: stdin dan berkas adalah
  dunia luar; dengan byte masukan/keluaran sama, hasil program sama.
- Bukan jaminan atomisitas berkas atau isolasi sandbox.

## Tabel semantik tepi

| Kasus | `baca_stdin` | `tulis_file` |
|---|---|---|
| stdin kosong / `panjang=0` | `0` | buat/kosongkan, `0` |
| masukan tepat kapasitas | `kapasitas` | — |
| masukan kapasitas+1 | `-1` | — |
| kapasitas > array/slice | `-1` (sebelum baca) | — |
| jalur tidak ada | — | `-1` (tidak membuat) |
| jalur direktori | — | `-1` (tidak memotong) |
| direktori tak bisa ditulis | — | `-1` |
| jalur >8192 atau NUL | — | `-1` tanpa efek |
| irisan di luar rentang | — | `-1` tanpa memotong |
| fd 0 tertutup (`<&-`) | `-1` bila OS mempertahankan fd tertutup; `0` bila lingkungan menggantinya dengan `/dev/null` (mis. Termux) | — |
| pipa vs berkas | biner, dikonsumsi | — |

## Alternatif yang ditolak

- `fopen("/dev/stdin")`/`isatty`: tidak portabel, offset berkas reguler
  dapat tidak terpakai, dan `isatty` mengubah semantik biner. Ditolak.
- Tulis langsung tanpa validasi: berkas bisa terpotong walau irisan/jalur
  tidak sah. Ditolak.
- Tulis atomik temp+fsync+rename di v3.5.0: memerlukan kebijakan direktori
  dan biaya fsync; ditunda sebagai usulan v3.6+.
- `ralat_terakhir()` sekarang: menambah state global `errno` dan API baru;
  cukup usulan ADR berikutnya.

## Rencana tes

Harness `v3/tests/io/`: `nama.alir`, `nama.in` (stdin), `nama.expected`
(stdout), dan fixture berkas; setiap tes dijalankan di direktori sementara
baru oleh interpreter dan C, membandingkan stdout serta byte berkas
keluaran. Kasus: stdin kosong, tepat kapasitas, kapasitas+1, pipa vs
berkas vs `<&-`, jalur tidak ada, jalur direktori, direktori tak bisa
ditulis (skip jika root), jalur >8192 atau berisi NUL, `panjang=0`, irisan
di luar rentang. Ditambah differential byte berkas hasil.
