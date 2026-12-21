# Changelog Alir

Format mengikuti urutan terbaru di atas. Perubahan setelah rilis terbaru
dikumpulkan di bagian "Belum dirilis" sampai rilis berikutnya dibuat.

## Belum dirilis

### Compiler / build / tes
- **`stage0` dipensiunkan.** `selfhost/stage0.c` dipindah ke `legacy/stage0/`
  (dibekukan; tidak dibangun, tidak diuji). `selfhost/build.sh` sekarang
  di-seed dari `compiler.c` yang di-commit (seed -> `compiler.alir` ->
  `alir-compiler`; `build/compiler.dev.c` identik dengan `compiler.c`).
- Seluruh suite tes disederhanakan jadi satu compiler. Tes lintas-compiler
  (stage0 vs `alir-compiler`) dan tes khusus stage0 (kapasitas yang berbeda,
  cleanup sanitizer stage0) dihapus; nama tes lain tidak berubah. Pembanding
  independen yang tersisa: `make rust-oracle` dan file `.expected`.
- `test-types`, `test-ffi`, `test-daftar` kini selalu memakai `build.sh` dan
  `alir-compiler` (sebelumnya memilih `build/alir-standalone` bila tanpa stage0).
- `test-capacity` tidak lagi melewati (skip) tesnya saat `stage0.c` tidak ada.

### Repo
- File jalur v0.1 (`bootstrap.c`, `bootstrap.flow`, `main.flow`,
  `transpiler.js`, `transpiler.test.js`) dipindah ke `legacy/v0.1/` dengan
  `git mv` (riwayat commit tetap). Root repo kini hanya berisi hal yang aktif.
  Lihat `legacy/README.md`.
- `make` tanpa argumen sekarang membangun compiler v0.2 (`make selfhost`),
  bukan bootstrap v0.1. `make demo` dan `make test` tetap bekerja untuk jalur
  v0.1 dengan path baru; artefak build v0.1 keluar di `legacy/v0.1/`.

### Audit soundness (dari rilis v0.2.3)
- **Pipeline v0.1.** `read_int` sekarang menangani `-9223372036854775808`
  (INT64_MIN) dengan benar; mode default mengevaluasi pipeline di waktu
  kompilasi dengan cek overflow, bagi-nol, dan `INT64_MIN / -1`, menolak
  masukan invalid dengan pesan `compiler:` yang jelas; mode `--fast` tetap
  menghasilkan C yang valid untuk INT64_MIN.
- **Lexer.** Literal integer dengan nol di depan dinormalkan sebelum cek
  rentang; string yang memuat `??` / trigraph kini di-escape (`\?`) sehingga
  C yang dihasilkan tidak berubah makna.
- **Scope fungsi.** Body fungsi kini berbagi scope dengan parameter (sesuai
  aturan C); mendeklarasikan ulang parameter di body ditolak dengan pesan
  jelas, sedangkan shadowing di blok bersarang tetap legal.
- **Lvalue & urutan evaluasi.** Lvalue ber-kurung (`(a)[i]`, `(x) = ...`)
  dipertahankan; assignment dengan LHS berupa indeks array dievaluasi
  kiri-ke-kanan (alamat target dihitung sebelum RHS) bahkan ketika RHS
  memanggil fungsi yang memutasi indeks — mencegah elisi cek batas yang tidak
  aman sekaligus menjamin semantik kiri-ke-kanan.
- **Analisis konstanta.** Analisis ekspresi konstanta tidak lagi meluap saat
  mengalikan ekspresi besar; kedalaman `cc`/`li`/`iv` dibatasi agar masukan
  yang sangat dalam ditolak alih-alih membuat compiler crash.
- **Kedalaman & kapasitas token.** Array token diberi padding lookahead; invokasi
  fungsi memakai `lp_invalidate()` alih-alih `lp_count = 0` agar tidak
  merusak pelacakan loop.
- Regresi untuk semua di atas ditambahkan di `selfhost/test-audit.sh` dan
  dijalankan oleh `make test-all`.


## v0.2.9 - 2026-12-19

Rilis ini memuat perbaikan soundness yang belum ada di v0.2.8; pengguna v0.2.8
disarankan naik.

### Compiler dan keamanan
- Perbaikan soundness elisi cek indeks: guard dengan `||` atau `==` pada
  kondisi loop tidak lagi menghilangkan cek akses array berikutnya, dan
  assignment ber-kurung `(i) = ...` / `(n) = ...` di body loop mematikan
  pelacakan interval loop. Rilis v0.2.8 belum memuat perbaikan ini.
- Urutan evaluasi operand aritmetika, perbandingan, dan argumen pemanggilan
  kini kiri-ke-kanan di kedua compiler (lihat P2 di bawah).
- Diagnostik runtime menyertakan nomor baris sumber `(baris N)` (lihat di
  bawah).

### Build dan CI
- Perbaikan CI yang merah sejak `e2f8c46` (PR #6): variabel tak terpakai di
  `emit_eq` (`-Werror`), sanitizer build `stage0`, pembanding `rust-oracle`
  terhadap suffix `(baris N)`, dan stress test HTTP di `-std=c11`.

### Pustaka standar dan contoh
- `stdlib/teks.alir` dan `stdlib/json.alir` beserta `test_teks.sh` /
  `test_json.sh`.
- Contoh HTTP/1.1 server dengan FFI C dan stress test (`examples/http-server/`),
  terintegrasi ke Makefile dan CI.

### Tindak lanjut review (P1–P11)


- **P1 — Hardening API HTTP.** `POST /api/tambah` membatasi `nilai` ke
  rentang `-10^12..10^12` dan jumlah item ke 10000; `GET /api/stats`
  mendeteksi overflow saat menjumlahkan nilai dan mengembalikan galat JSON
  alih-alih overflow terperiksa. Diuji di `examples/http-server/stress_test.sh`.
- **P2 — Urutan evaluasi operand dan argumen.** Operand aritmetika,
  perbandingan/equality, dan argumen pemanggilan dievaluasi kiri-ke-kanan.
  Kedua compiler memakai GNU statement expression dengan variabel sementara
  untuk memaksa urutan tersebut di C. Regresi ada di `selfhost/test-arith.sh`
  dan `selfhost/test-eval-order.sh`.
- **P3 — Indeks statis konstanta besar.** Pemeriksaan batas statis menolak
  indeks literal di atas batas fold, `INT64_MAX`, dan `INT64_MIN` tanpa
  meluap, sambil tetap menerima aritmetika indeks valid yang saling meniadakan.
  Diuji di `selfhost/test-m4.sh`.
- **P4 — Dokumentasi model memori dan klaim M4.** README/DESIGN membedakan
  `state`/array statis dari heap yang dipakai builtin teks/daftar/pointer dan
  menegaskan bahwa jaminan checked M4 bukan jaminan memori umum (`--fast`,
  pointer mentah/FFI, dan handle berbasis alamat dapat melewatinya).
- **P5 — Dokumentasi batas kapasitas.** Empat perbedaan batas antara
  `compiler.alir` dan `stage0` dicatat eksplisit beserta biaya perawatan dua
  implementasi; perilakunya dikunci `selfhost/test-capacity.sh` dan dirinci di
  bagian Batasan serta `selfhost/README.md`.
- **P6 — Deadline koneksi HTTP dan `Content-Length` ganda.** Setiap koneksi
  memiliki deadline absolut `CLOCK_MONOTONIC` yang dipakai untuk read dan write
  (arg(4) server, default 5000 ms, rentang 1..600000 ms), sehingga klien
  slowloris tidak bisa mereset anggaran; `Content-Length` ganda ditolak 400.
  State deadline berupa `_Thread_local` dan kontrak multi-thread dicatat di
  `examples/http-server/README.md`; stress test mencakup kedua kasus.
- **P7 — Cleanup `stage0` dan diagnostik impor.** Jalur sukses `stage0`
  membebaskan seluruh alokasi lexer/parser/AST/output; jalur error keluar lewat
  `die()` dan diserahkan ke OS. Pesan error impor tidak mengutip path. Diuji
  di `selfhost/test-modules.sh` dan `selfhost/test-sanitize.sh`.
- **P8 — Keputusan ABA.** Handle `teks`/`ptr`/`daftar_int` dipertahankan
  sebagai alamat mentah demi ABI FFI dan literal string; runtime menolak
  use-after-free/double-free selama alamat belum didaur ulang, sedangkan
  perilaku ABA setelah reuse didokumentasikan dan dikunci tes non-sanitizer
  (`test-ffi.sh`, `test-builtins.sh`, `test-daftar.sh`).

Perbaikan lanjutan setelah P1–P8:

- **P9 — Escape/unescape JSON.** `json_escape` kini meng-escape `\b`/`\f`
  dan byte kontrol lain sebagai `\u00XX` serta mempertahankan byte UTF-8
  (`>= 32`), tidak lagi membuang karakter non-ASCII. `json_unescape_slice`
  mendekode `\uXXXX` menjadi UTF-8, menggabungkan pasangan surrogate, dan
  memetakan surrogate tunggal ke U+FFFD. Diuji dengan byte kontrol, NUL
  tertanam, Unicode/surrogate, dan buffer >250 byte di `stdlib/test_json.sh`.
- **P10 — Framing HTTP ketat.** `baca_http_request` membatasi pembacaan body
  tepat sebesar `Content-Length`, menolak header/body terpotong (400),
  mengabaikan byte setelah body tanpa diproses sebagai request lain, dan
  menolak `Transfer-Encoding` (termasuk digabung dengan `Content-Length`)
  dengan 400. Pencarian akhir header memakai satu lintasan untuk `CRLFCRLF`
  dan `LF LF` sehingga body berisi `CRLFCRLF` tidak menggeser framing;
  request line dibatasi ke `HTTP/1.0`/`HTTP/1.1`; `Content-Type` HTML hanya
  untuk akhiran persis `.html`. Diuji di `examples/http-server/stress_test.sh`.
- **P11 — Prefix identifier konsisten di `stage0`.** `stage0.c` kini mem-prefix
  semua identifier user (variabel global/lokal, parameter, fungsi, nama array
  di `sizeof`) dengan `u_` seperti `compiler.alir`, sehingga nama valid yang
  bertabrakan dengan fungsi/builtin C (mis. `log`, `sin`, `exp`, `pow`) tidak
  lagi menghasilkan C yang gagal dikompilasi. Dikunci oleh kasus
  `user-prefix-c-collision` di `selfhost/test-builtins.sh`; `compiler.c` tetap
  byte-identik fixpoint.
- **Diagnostik runtime dengan nomor baris.** Pada mode default, pesan galat
  runtime kini diakhiri `(baris N)`, mis. `alir: index out of range
  (baris 3)` atau `alir: integer overflow (baris 2)`. Nomor baris adalah baris
  awal statement yang gagal; kondisi `jika`/`selama` memperbarui baris pada
  setiap evaluasi (termasuk iterasi loop berikutnya), pemanggilan fungsi
  melaporkan baris di fungsi yang dipanggil, dan inisialisasi `state` global
  melaporkan baris deklarasinya. Disimpan di variabel `_Thread_local
  alir_baris`; mode `--fast` tidak meng-emit pembaruan baris sama sekali.
  Dikunci oleh `selfhost/test-diagnostics.sh` dan ekspektasi galat di
  `test-arith.sh`, `test-builtins.sh`, `test-m4.sh`, `test-standalone.sh`,
  serta `test-soundness.sh`.
