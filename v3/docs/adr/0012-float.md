# ADR 0012 — Tipe `float` (IEEE-754 binary64)

- Status: **diterima** (2026-12-24; diimplementasikan di v3.6.0)
- Tanggal: 2026-12-24
- Terkait: ADR 0001 (memori/panic), ADR 0003 (IR/verifier/optimizer),
  ADR 0005 (nilai C), ADR 0008 (frame watermark), ADR 0010 (operator bit),
  ADR 0013 (matematika/format/konversi bit)

## Konteks dan temuan dari kode

- Compiler v3 dibangun dari seed v0.2 (`selfhost/compiler.c`) yang tidak
  mengenal tipe float/`double`. Sumber compiler (`v3/compiler.alir`,
  `v3/src/*.flow`) hanya boleh memakai dialek v0.2: tidak ada literal float,
  tidak ada operator bit (`<<`/`&`), tidak ada `+%`. **[S]** Terlihat dari
  `selfhost/compiler.alir` (`parse_type` hanya int/teks/bool/ptr/struct/enum)
  dan `v3/src/ctx.flow` yang mengemulasikan bitop/wrapping dengan fungsi
  `m_*`.
- `ekstern` di seed hanya menerima tipe integer/`ptr`/`teks`/bool/struct;
  parameter diteruskan sebagai `int64_t`/`void *`, tetapi nilai balik `int`
  dipaksa `(int64_t)(int32_t)` (`selfhost/compiler.alir`, emit call FFI).
  **[S]** Karena itu fungsi C helper tidak boleh mengembalikan 64-bit bit
  float secara langsung; hasil 64-bit ditulis lewat pointer `ptr` yang
  dialokasikan dengan `alok(8)` atau buffer global.
- Seed menyertakan prelude C tetap; definisi helper C baru tidak ikut ke
  executable stage-1 hanya lewat `ekstern`. `sertakan` seed hanya menerima
  `#include <...>` (`selfhost/compiler.alir` `valid_include`). **[S]**
  `v3/src/interp.flow` sudah memakai `sertakan` + `ekstern` untuk `read`,
  `open`, `pwrite`, `close`; `v3/src/galat.flow` memakai `ekstern write`.
  Pada `--kompat-v02`, compiler v3 membuang baris `ekstern`/`sertakan` dan
  mengenali nama tersebut sebagai builtin internal (`builtin_id`). **[S]**
- Interpreter referensi (`v3/src/interp.flow`) mengeksekusi nilai sebagai
  `int64` di `daftar_int`. Nilai agregat dan teks memakai handle/arena;
  frame watermark (ADR 0008) memperlakukan tipe skalar sebagai aman. **[S]**
- Lexer saat ini memetakan `.` ke `K_DOT` (akses field) dan literal angka
  hanya `K_INT` (desimal/hex/biner). Tidak ada token `..`. **[S]** `1.5`
  saat ini menjadi `K_INT 1`, `K_DOT`, `K_INT 5`; `a.b` adalah identifier,
  dot, identifier sehingga tidak ambigu dengan angka.
- Panic runtime (`v3/src/ctx.flow`, `v3/src/interp.flow`, `rt_text.flow`):
  kode 1 `overflow`, 2 `bagi-nol`, 3 `modulo-nol`, 4 `indeks`, 5 `rentang`,
  6 `argumen`, 7 `alokasi`, 8 `panic`, 9 `handle-basi` (runtime; ADR 0009).
  Kode keluar 70. **[S]** Di `unchecked`, cek overflow/bagi nol/indeks/cacah
  geser dimatikan; operasi raw (`O_RADD` dst.) membungkus secara
  terdefinisi. **[S]**
- Spec §6 belum punya konversi int→teks yang dinamai khusus; keluaran int
  memakai `cetak`/`tulis_galat_int`, dan konversi teks↔array memakai
  `teks_dari_arr`/`byte_teks`. Nama builtin baru mengikuti usulan ADR 0013
  (`ke_float`, `ke_int`, `float_cetak`, ...).

## Keputusan

### Representasi
- `float` adalah IEEE-754 binary64. Di interpreter dan backend C nilai
  disimpan sebagai pola bit 64-bit dalam `int64_t`; nol semua-bit adalah
  `+0.0`, sehingga inisialisasi nol arena/array/struct tetap benar. **[S+I]**
- Operasi dihitung dengan C `double` di runtime helper (`memcpy` antara
  `int64_t`/`uint64_t` dan `double` untuk menghindari aliasing/UB). Satu
  semantik, satu kode inti C yang dipakai backend C hasil generate dan
  dipanggil interpreter lewat FFI. **[I]**
- Compiler tidak memakai float di sumbernya: literal diparse saat kompilasi
  dengan helper C `alir_f_parse` (validasi grammar + `strtod`/locale C karena
  `setlocale` tidak pernah dipanggil) yang menerima pointer+panjang dan
  menulis pola bit lewat buffer `ptr`; kode Alir membaca 8 byte dengan
  `ptr_byte` menjadi `int64`. Runtime program memakai helper yang sama.
  **[S+I]**
- Untuk stage-1 dari seed, definisi helper C disertakan lewat header
  `v3/src/alir_float_rt.h` dengan `sertakan "src/alir_float_rt.h"` dan
  `-I.` saat mengompilasi `build/compiler.c` (Makefile, `tests/run.sh`,
  `tests/sanitize.sh`). Kode C yang sama ditanam di prelude runtime
  (`rt_text.flow`) untuk `v3/compiler.c` kanonik dan program hasil generate;
  `alir_float_rt.h` + `alir_float_wrap.c` adalah sumber tunggalnya. Nama
  helper FFI (`ffi_fcall`, `ffi_fparse`, `ffi_ffmt`) dikenali sebagai builtin
  internal di `--kompat-v02` agar compiler v3 dapat mengompilasi dirinya
  sendiri. **[S+I]** Alternatif (menyalin penuh parser float ke Alir) ditolak
  karena pembulatan benar `strtod` sulit dijamin dan menambah LOC besar.

### Nilai dan semantik
- Tidak ada konversi implisit int↔float. `ke_float(i: int) -> float`
  (pembulatan ke terdekat-even seperti konversi C, tidak panic) dan
  `ke_int(f: float) -> int` (potong ke arah nol; di luar rentang int64 panic
  `rentang`). **[I]**
- Semua nilai float yang keluar dari kode terperiksa selalu terhingga:
  - `x / y` dengan `y == 0.0` (termasuk `0.0/0.0`) → panic `bagi-nol`;
  - hasil `+ - * /` tak terhingga (luapan) → panic `overflow`;
  - fungsi yang hasilnya non-hingga (lihat ADR 0013) → panic sesuai domain;
  - `ke_int` di luar `[-2^63, 2^63)` (nilai tepat `2^63` termasuk) panic
    `rentang`; tidak ada kode panic baru.
- `-0.0` dipertahankan (tidak dinormalkan): `-0.0 == 0.0` benar, urutan
  dan tanda hasil mengikuti IEEE-754; `float_cetak(-0.0)` menghasilkan
  `-0.0`. Underflow ke subnormal diizinkan tanpa flush-to-zero. **[I]**
- Operator: `+ - * /`, unary `-`, perbandingan `== != < <= > >=`. Tidak ada
  `%` untuk float; gunakan `sisa(a, b)` (ADR 0013). Operator wrapping
  `+% -% *%` dan bit tidak berlaku untuk float.
- Literal float: wajib ada digit di kedua sisi titik (`1.5`, `0.25`) atau
  eksponen (`2e-3`, `1E+4`); `1.` dan `.5` ditolak. Pemisah `_` boleh di
  antara digit seperti literal int. Hex/biner float tidak ada. Literal yang
  meluap menjadi Inf ditolak saat kompilasi dengan diagnostik baru `E2020`
  (kode keluar 1); underflow ke nol/subnormal diterima. Pola bit literal
  disimpan di AST/IR (`O_CONST` dengan register `T_FLOAT`) dan cgen
  memancarkan konstanta `int64_t` pola bit, bukan teks desimal. **[S+I]**
- `unchecked`: pemeriksaan `bagi-nol`/`overflow`/domain/rentang dimatikan.
  Hasil float boleh Inf/NaN; pembagian nol dihitung manual ke bit ±Inf/NaN
  agar tidak memicu UB/UBSan `float-divide-by-zero`; `ke_int` menjepit ke
  `INT64_MIN`/`INT64_MAX` tanpa cast C di luar rentang. `float_dari_bit`
  menerima pola apa pun di `unchecked`. **[I]**
- Penyimpanan: 8 byte, tipe nilai seperti `int`; berlaku di struct, array
  tetap, slice, array nilai C (`--no-unboxed`/tabel tetap didukung). Tidak
  membutuhkan aturan frame baru di spec §16 karena skalar tidak menyimpan
  handle arena. **[S+I]**

### IR, verifier, optimizer, C
- Opcode baru: `O_FADD`, `O_FSUB`, `O_FMUL`, `O_FDIV`, `O_FNEG`; konstanta
  float memakai `O_CONST` dengan register bertipe `T_FLOAT` berisi pola bit.
  Perbandingan memakai `O_EQ/O_NE/O_LT/O_LE/O_GT/O_GE` dengan operand
  `T_FLOAT`; verifier menerima kedua tipe (harus sama) dan menolak campuran.
  Konversi dan builtin lain lewat `O_BUILTIN`; `ke_int` dalam `unchecked`
  ditandai flag `F_UC`.
- Optimizer: tidak ada pelipatan konstanta float pada v3.6.0; interval
  float dianggap tak diketahui (`[INT64_MIN, INT64_MAX]`) dan fakta
  perbandingan float tidak dipakai untuk elisi cek int. Copy propagation
  boleh untuk `O_MOV`; tidak ada penyederhanaan identitas `x + 0.0`/`x * 1.0`.
- Determinisme: semua operasi adalah fungsi C `double` satu-langkah terpisah
  yang menerima/mengembalikan pola bit, sehingga tidak ada ekspresi
  multiply-add yang dapat dikontraksi FMA; runtime memuat
  `#pragma STDC FP_CONTRACT OFF`. Target didukung: x86-64 SSE2 dan aarch64
  (IEEE binary64); x87/`-ffast-math` tidak didukung. Dokumentasikan
  kompilasi dengan `-ffp-contract=off` untuk jaminan tambahan; gate menguji
  GCC/Clang `-O0`/`-O2` menghasilkan output identik. **[S+I]**
- `alir fmt` tidak mengubah token literal (hanya spasi/indentasi), sehingga
  teks literal float dipertahankan.

## Alternatif yang ditolak
- Soft-float penuh di Alir: lambat, besar, dan membutuhkan ribuan LOC;
  tidak memberi semantik IEEE yang lebih baik daripada helper C. **[I]**
- Memakai `ekstern` mengembalikan `double` langsung: seed tidak punya tipe
  `double` dan memaksa balikan `int32`. **[S]**
- Mengubah/mengganti seed v0.2: melanggar ADR 0002 (seed beku) dan fixpoint
  seed. **[S]**
- Literal float tanpa digit di kedua sisi (`1.`/`.5`): ambigu dengan akses
  field/`..` dan mudah salah baca; ditolak. **[I]**

## Rencana tes
- Grid nilai tepi `{+0.0, -0.0, subnormal terkecil, 1, -1, 0.1, 0.2,
  2^53, 2^53+2, DBL_MAX, 1e308, -1e308}` × operator × optimizer hidup/mati;
  interpreter vs C bit-demi-bit (`float_bit`) untuk nilai dan keputusan
  panic (kode keluar 70, kode panic sama).
- `ke_int`: `2^63`, `-2^63`, `2^63-1024`, `±0.9999999999999999`, pecahan
  negatif (potong ke nol), nilai di luar rentang panic.
- Literal: valid/tidak valid (`1.`, `.5`, `1e`, `1e+`, overflow `1e400`,
  `-0.0`, `2e-3`, `0.25`, `1_0.2_5`), diagnostik `E2020`.
- C hasil generate bersih di
  `-fsanitize=undefined,float-divide-by-zero,float-cast-overflow`; fuzz
  differential diperluas dengan float; seluruh korpus v3.5 tetap identik.
- Float di struct/array/slice/nilai C/tabel/frame watermark (interp == C,
  poison/no-rewind); `--no-unboxed`, `--no-opt`, `--explain-checks`.
- Determinisme GCC/Clang `-O0`/`-O2` dan `-ffp-contract=off`.
