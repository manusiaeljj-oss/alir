# Spesifikasi Bahasa Alir v3.7

Status: **v3.7.1 (2026-12-25)**. v3.7 menambahkan koleksi native `daftar_int`/
`daftar_float` (handle generasi, buffer di luar arena, rewind), perakit
byte/teks `perakit`, builtin lingkungan `ambil_env`/`ada_file`, pustaka JSON
baru di `lib/json/` (emit perakit + tokenizer datar), serta `alir-desain`
tahap 2 (masukan JSON, `bangun-stl` biner, volume/ketertutupan mesh). v3.7.1
adalah rilis tambalan tanpa fitur bahasa baru: pengerasan masukan/diagnostik,
sanitizer sadar lingkungan, differential compiler, penjaga teks runtime, dan
gerbang rilis mekanis. Semantik inti v3.6/v3.7 tetap; ADR 0009/0017/0018
berstatus **diusulkan**, ADR 0016 **diterima**. `jalankan` tidak ada di
v3.7.x. Dokumen ini adalah sumber kebenaran untuk implementasi compiler `v3/`.

Keputusan arsitektur ada di `adr/`:
- `0001-model-memori-dan-error.md` — arena, kepemilikan, panic.
- `0002-bahasa-implementasi-dan-bootstrap.md` — compiler ditulis dalam Alir v0.x, seed `compiler.c`.
- `0003-ir-verifier-optimizer.md` — IR, verifier, bukti, `--explain-checks`.
- `0004-budget-dan-batas-resource.md` — budget kecil dan batas yang dapat dikonfigurasi.
- `0005-representasi-nilai-c.md` — nilai agregat C, slice, ambang, `--no-unboxed`.
- `0009-daftar-int-native.md` — koleksi native `daftar_int`/`daftar_float` (v3.7).
- `0016-budget-v3.7.md` — anggaran compiler v3.7.0 (diterima; data final v3.7.1).
- `0017-perakit-teks-byte.md` — perakit byte/teks `perakit`.
- `0018-lingkungan-dan-proses.md` — `ambil_env`, `ada_file`, keputusan `jalankan`.
- `0019-sinkron-teks-runtime.md` — penjaga sinkronisasi teks runtime C (opsi B).

## 0. Visi dan non-goals

Alir v3.0 adalah bahasa sistem kecil yang aman by-construction,
deterministik, self-hosted, dan cukup dibangun dengan GCC + libc. Kode C hasil
compiler bebas UB kecuali di blok `unchecked` yang eksplisit.

**Non-goals v3.0** (sengaja ditunda): LSP, WASM/LLVM, REPL, `alir lint`,
`alir doc`, generics, konkurensi, `Result`/`Opsi`, build inkremental.
Dibahas lagi setelah v3.0 stabil.

## 1. Prinsip

1. **Aman secara konstruksi.** Program v3 yang valid di luar `unchecked` tidak
   boleh mengalami *undefined behavior*: overflow, bagi/modulo nol, indeks di
   luar batas, dan pointer liar menjadi panic terstruktur yang deterministik.
2. **Eksplisit.** Tidak ada konversi tipe implisit. Wrapping ditulis `+%`,
   `-%`, `*%`, `-%x`. Optimasi yang menghilangkan pemeriksaan wajib disertai
   bukti di IR yang diperiksa ulang verifier.
3. **Deterministik.** Urutan evaluasi kiri-ke-kanan; variabel lokal nol;
   pesan panic memuat kode, baris, kolom.
4. **Kecil dan portabel.** Target utama C11 + libc, tanpa runtime eksternal.

## 2. Leksikal

- Sumber adalah byte; identifier ASCII `[A-Za-z_][A-Za-z0-9_]*`.
- Komentar: `# ...`, `// ...`, dan `/* ... */` (tidak bersarang).
- Kata kunci: `state`, `fungsi`, `kembali`, `jika`, `selain`, `selama`,
  `struktur`, `enum`, `benar`, `salah`, `impor`, `unchecked`, `publik`,
  `sebagai`, `kosong`, `henti`, `lanjut`.
- Literal integer: desimal, `0x` heksadesimal, `0b` biner; `_` sebagai
  pemisah. Rentang `-9223372036854775808..9223372036854775807`; literal di
  luar rentang ditolak saat kompilasi.
- Literal float: desimal dengan digit di kedua sisi titik (`1.5`, `0.25`)
  atau eksponen (`2e-3`, `1E+4`, `1.5e3`); pemisah `_` hanya di antara digit;
  tidak ada hex/biner float; `1.` dan `.5` ditolak. Nilai diparse dengan
  pembulatan benar (locale C) menjadi binary64; literal yang meluap menjadi
  Inf ditolak saat kompilasi dengan `E2020` (kode keluar 1); underflow ke
  nol/subnormal diterima. Token float (`K_FLOAT`) menyimpan teks sumber;
  `alir fmt` tidak mengubah teks literal.
- Literal teks: `"..."`; escape `\n \r \t \\ \" \0 \xHH`. NUL dan byte biner
  diperbolehkan karena panjang disimpan eksplisit.
- Operator dan tanda baca:
  `+ - * / % +% -% *% == != < <= > >= && || ! & | ^ ~ << >> >>>`
  `= += -= *= /= %= ( ) { } [ ] , ; : -> .`
  Aturan token terpanjang: `&&`/`&`, `||`/`|`, `>>`/`>>>`/`>`; `<<` dan `>>>`
  adalah satu token. Mode `--kompat-v02` tidak berubah untuk program v0.2
  yang valid.
- Setiap token membawa lokasi `berkas:baris:kolom`.

## 3. Tipe

| Tipe | Arti |
|---|---|
| `int` | integer 64-bit bertanda, dua komplemen. |
| `float` | IEEE-754 binary64; nilai disimpan sebagai pola bit 64-bit. |
| `bool` | `benar` / `salah`. |
| `teks` | untai byte immutable dengan panjang eksplisit. |
| `kosong` | tipe unit; hanya nilai balik fungsi. |
| `T[N]` | array tetap berukuran `N` (literal > 0, ≤ `1<<30`), tipe nilai. |
| `T[]` | slice `(ptr, panjang)`; hanya boleh tipe parameter fungsi. |
| `struktur Nama` | rekaman tipe nilai. |
| `enum Nama` | varian bernomor nol. |
| `daftar_int` | koleksi dinamis `int`; handle generasi 64-bit (ADR 0009). |
| `daftar_float` | koleksi dinamis `float` (pola bit binary64). |
| `perakit` | perakit byte/teks dinamis (ADR 0017). |

Aturan:

- Tidak ada pointer bebas di level bahasa. Hanya `teks` dan slice yang
  membawa pointer, dan keduanya membawa panjang.
- `teks` dan `T[N]` bersemantik nilai saat disalin/dikembalikan/dioper.
  Data heap teks dialokasikan di arena runtime (ADR 0001), tidak pernah
  dibebaskan manual.
- **Slice** hanya boleh menjadi tipe parameter fungsi. Tidak boleh disimpan
  (global/lokal/field/elemen), tidak boleh dikembalikan. Argumen `T[N]` atau
  slice otomatis menjadi slice saat dikirim ke parameter `T[]`.
- `struktur` boleh berisi field skalar, `teks`, enum, struktur lain yang
  dideklarasikan lebih dulu, atau array tetap. Struct rekursif/forward ditolak.
- `enum Nama { Varian, ... }`: varian adalah nama polos, unik, bernomor
  0,1,2,...; minimal satu varian.
- Tipe harus dideklarasikan sebelum dipakai, kecuali fungsi yang boleh saling
  memanggil dan `state` global yang boleh dirujuk dari fungsi.
- Tidak ada konversi implisit antar tipe (termasuk `int` ↔ `bool` dan
  `int` ↔ `float`). Gunakan `ke_float(i)` dan `ke_int(f)`.
- Semua nilai `float` yang dihasilkan kode terperiksa terhingga (tidak ada
  NaN/Inf yang lolos); `-0.0` dipertahankan sebagai nilai berbeda bit tetapi
  `-0.0 == 0.0` benar. Underflow ke subnormal diizinkan tanpa flush.
- `float` adalah tipe nilai skalar 8 byte; boleh disimpan di `state`,
  `struktur`, array tetap `float[N]`, slice `float[]`, dan ikut aturan nilai
  C (`--no-unboxed`/tabel) serta frame watermark seperti `int`.
- `daftar_int`/`daftar_float`/`perakit` adalah handle skalar 64-bit ke tabel
  runtime di luar arena (kapasitas awal 4 elemen/64 byte, tumbuh 2× di bawah
  256 lalu `cap + cap/4 + 192`). Handle yang sudah dibebaskan (`daftar_bebas`/
  `pb_bebas`) atau melewati rewind frame menjadi basi dan panic `handle-basi`
  (kode 9, keluar 70); indeks di luar `0..panjang-1` panic `indeks` (kode 4).
  Daftar/perakit mengikuti aturan escape dan rewind frame seperti `teks`
  (ADR 0009/0017); mode `--kompat-v02` mempertahankan `daftar_int` v0.2 dan
  menolak `daftar_float`/`perakit`/`daftar_f_*`/`pb_*`.

## 4. Ekspresi

Prioritas dari longgar ke ketat: `||`, `&&`, `== !=`, `< <= > >=`,
`|`, `^`, `&`, `<< >> >>>`, `+ - +% -%`, `* / % *%`, unary `- ! -% ~`, lalu
postfix (panggilan, indeks, field).

- Operator bit hanya untuk `int` dan menghasilkan `int`: `a & b`, `a | b`,
  `a ^ b`, `~a` (komplemen dua komplemen; bukan `-a-1` di C), dan geser
  `a << n`, `a >> n` (aritmetik, membulat ke -∞), `a >>> n` (logis).
- Cacah geser wajib `0..63`; di luar itu panic `rentang` (kode keluar 70).
  Tidak ada penyamaran cacah diam-diam di luar `unchecked`. Didalam
  `unchecked`, pemeriksaan cacah dimatikan dan hasil memakai `n & 63`,
  sehingga C yang dihasilkan tetap bebas UB. `<<` yang kehilangan bit atau
  membalik tanda **tidak panic**; geser adalah operasi bit, bukan perkalian
  terperiksa (gunakan `*` untuk perkalian terperiksa).
- `& | ^` lebih ketat dari `== !=` dan relasional, sehingga `a & b == c`
  dibaca `(a & b) == c`. Mencampur operator `&`, `|`, `^` yang berbeda tanpa
  kurung, atau merantai operator geser (`1 << 2 << 3`), adalah galat
  kompilasi (`E2012`/`E2013`). Kurung memulihkan pengelompokan.
- Emisi C dan interpreter memakai `uint64_t` untuk operasi bit. Konversi
  `uint64_t` ke `int64_t` di luar rentang ditentukan implementasi menurut
  C11, tetapi dua komplemen di GCC dan Clang; grid uji v3.5 memverifikasi
  nilai dan keputusan panic interpreter sama dengan C di bawah UBSan.

- Operator `float`: `+ - * /`, unary `-`, dan `== != < <= > >=` hanya untuk
  dua operand `float` (tidak campur `int`); hasil aritmetika `float` dan
  perbandingan `bool`. Tidak ada `%` untuk float (gunakan `sisa(a, b)`).
  Pembagian dengan `0.0`/`-0.0` panic `bagi-nol`; hasil `+ - * /` yang
  menjadi tak terhingga panic `overflow`; hasil operasi lain yang tak
  terhingga mengikuti panic domain di §6. `ke_int` panic `rentang` di luar
  `[-2^63, 2^63)`. Tidak ada kode panic baru.
- `+% -% *%` dan operator bit hanya untuk `int`. Assignment gabungan
  `+= -= *= /=` berlaku untuk `int` dan `float`; `%=` hanya `int`.
- Semua operasi float memakai helper C inti yang sama di interpreter dan
  backend C; setiap operasi adalah satu langkah IEEE binary64 terpisah (tanpa
  kontraksi FMA). Target didukung: x86-64 SSE2 dan aarch64; `-ffast-math`
  dan x87 tidak didukung. `float_bit` membandingkan pola bit secara eksak.
- Aritmetika terperiksa: `a + b`, `a - b`, `a * b` panic `overflow` bila
  hasil tidak muat di `int`; `a / b` dan `a % b` panic `bagi-nol`/`modulo-nol`
  bila `b == 0`, dan `overflow` untuk `INT64_MIN / -1` serta `INT64_MIN % -1`.
  Pembagian memotong ke nol; tanda `%` mengikuti dividen (seperti C).
- Wrapping (dua komplemen, selalu terdefinisi): `+%`, `-%`, `*%`, `-%x`.
  Contoh: `9223372036854775807 +% 1 == -9223372036854775808`.
- `< <= > >=` untuk dua `int` atau dua `float` (tidak campur); hasil `bool`.
- `== !=` untuk `int`, `bool`, `teks` (perbandingan isi), `float`, dan enum
  bertipe sama; `-0.0 == 0.0` benar.
- `&& || !` hanya untuk `bool`; `&&`/`||` short-circuit kiri-ke-kanan.
- `a[i]`: `i: int`; untuk array, slice, dan teks (menghasilkan byte 0..255).
  Di luar `0..panjang-1` panic `indeks`; indeks literal konstan di luar batas
  ditolak saat kompilasi.
- `s.f`: `s` struktur yang memiliki field `f`.
- Panggilan: jumlah dan tipe argumen persis sama dengan parameter.
- Urutan evaluasi operand, argumen, dan elemen initializer kiri-ke-kanan.

## 5. Pernyataan dan program

```
state x: T = ekspresi;      # deklarasi; inisialisasi opsional (nol)
state a: T[N];
state a: int[3] = {1, 2};   # initializer posisional; sisanya nol
x = ekspresi;
x += ekspresi;              # += -= *= /= %= ; terperiksa
ekspresi;                   # hanya panggilan
jika (kondisi) { ... } selain jika (kondisi) { ... } selain { ... }
selama (kondisi) { ... }
henti;
lanjut;
kembali ekspresi;           # atau `kembali;` di fungsi kosong
unchecked "alasan" { ... }  # melepas pemeriksaan runtime (lihat §7)
{ ... }
```

- Kondisi `jika`/`selama` harus `bool`; mode `--kompat-v02` menerima `int`
  dengan arti `!= 0`.
- Variabel lokal nol bila tanpa inisialisasi.
- Initializer agregat hanya pada deklarasi `state`; elemen boleh bersarang
  untuk field struktur/array; kelebihan elemen ditolak.
- Target assignment adalah lvalue: variabel, indeks, atau field dari lvalue.
- `kembali` harus cocok tipe balik. Fungsi non-`kosong` wajib menjamin
  `kembali` di semua jalur (diperiksa statis).
- Semua deklarasi `state` wajib beranotasi tipe.

### 5.1 Program dan eksekusi

Berkas `.alir` adalah modul. Pernyataan tingkat atas yang dapat dieksekusi
(termasuk `state` global beserta inisialisasinya) dijalankan sesuai urutan
sumber saat program mulai. `fungsi`, `struktur`, `enum` tidak dieksekusi.
Proses selesai normal dengan kode keluar 0 (kecuali `keluar(kode)`).

Fungsi boleh merujuk `state` global yang dideklarasikan belakangan dan saling
memanggil.

## 6. Builtin

| Builtin | Tipe | Arti |
|---|---|---|
| `cetak(x)` | `int -> kosong` | integer + newline ke stdout |
| `cetak_teks(s)` | `teks -> kosong` | teks + newline |
| `tulis_teks(s)` | `teks -> kosong` | teks tanpa newline |
| `tulis_galat(s)` | `teks -> kosong` | teks ke stderr |
| `tulis_galat_int(x)` | `int -> kosong` | integer ke stderr |
| `tulis_byte(x)` | `int -> kosong` | satu byte; di luar 0..255 panic `rentang` |
| `tulis_arr(a, mulai, panjang)` | `(int[], int, int) -> kosong` | tulis byte `a[mulai..mulai+panjang)` |
| `panjang(x)` | `teks`/`T[N]`/`T[]` -> `int` | panjang dalam byte/elemen |
| `byte_teks(s, i)` | `(teks, int) -> int` | byte ke-`i`, terperiksa |
| `teks_eq(a, b)` | `(teks, teks) -> bool` | kesamaan isi (kompatibilitas v0.2) |
| `baca_file(path, a, kapasitas)` | `(teks, int[], int) -> int` | baca ke `a`; jumlah byte atau -1 |
| `baca_stdin(a, kapasitas)` | `(int[], int) -> int` | baca byte fd 0 ke `a[0..]`; jumlah byte atau -1 |
| `tulis_file(path, a, mulai, panjang)` | `(teks, int[], int, int) -> int` | tulis byte irisan ke berkas; jumlah byte atau -1 |
| `argc()` | `() -> int` | jumlah argumen proses |
| `arg(i)` | `int -> teks` | argumen ke-`i`; di luar batas panic `argumen` |
| `keluar(kode)` | `int -> kosong` | keluar proses |
| `ke_float(i)` | `int -> float` | konversi exact/round-to-nearest-even (C cast) |
| `ke_int(f)` | `float -> int` | potong ke nol; di luar `[-2^63,2^63)` panic `rentang` |
| `float_bit(f)` | `float -> int` | pola bit binary64 apa adanya |
| `float_dari_bit(i)` | `int -> float` | pola bit; NaN/Inf panic `argumen` |
| `f32_bit(f)` | `float -> int` | 32 bit rendah konversi binary32; di luar rentang hingga panic `overflow` |
| `f32_dari_bit(i)` | `int -> float` | 32 bit rendah binary32; NaN/Inf panic `argumen` |
| `akar(f)` | `float -> float` | sqrt terbulatkan benar; `f < 0` panic `argumen` |
| `mutlak(f)` | `float -> float` | nilai mutlak (hapus bit tanda) |
| `lantai(f)`, `langit(f)`, `potong(f)` | `float -> float` | floor, ceil, trunc |
| `min_f(a,b)`, `maks_f(a,b)` | `(float,float) -> float` | minimum/maksimum sederhana |
| `sisa(a,b)` | `(float,float) -> float` | fmod; `b == 0` panic `bagi-nol` |
| `sin(f)`, `cos(f)` | `float -> float` | radian; aproksimasi deterministik |
| `atan2(y,x)` | `(float,float) -> float` | atan2 kuadran IEC |
| `eksp(f)` | `float -> float` | e^f; luapan panic `overflow` |
| `log(f)` | `float -> float` | log natural; `f <= 0` panic `argumen` |
| `pangkat(a,b)` | `(float,float) -> float` | a^b; domain panic `argumen`, luapan `overflow` |
| `float_cetak(f)` | `float -> teks` | desimal terpendek yang round-trip |
| `float_cetak_tetap(f,digit)` | `(float,int) -> teks` | `digit` 0..17 tanpa eksponen; di luar panic `argumen` |
| `float_valid(s)` | `teks -> bool` | validasi grammar desimal (lihat bawah) |
| `float_dari_teks(s)` | `teks -> float` | parse; tidak valid/Inf/luapan panic `argumen` |
| `daftar_baru()` | `() -> daftar_int` | daftar int kosong |
| `daftar_dorong(d,v)` / `daftar_ubah(d,i,v)` | `(daftar_int,int[,int]) -> int` | tambah/ubah; mengembalikan nilai |
| `daftar_ambil(d,i)` / `daftar_panjang(d)` | `(daftar_int[,int]) -> int` | baca/panjang |
| `daftar_bebas(d)` | `daftar_int -> int` | bebaskan seketika; handle jadi basi |
| `daftar_f_baru()` | `() -> daftar_float` | daftar float kosong |
| `daftar_f_dorong(d,v)` / `daftar_f_ubah(d,i,v)` | `(daftar_float,int/float) -> float` | tambah/ubah; mengembalikan nilai |
| `daftar_f_ambil(d,i)` | `(daftar_float,int) -> float` | baca elemen |
| `daftar_f_panjang(d)` / `daftar_f_bebas(d)` | alias `daftar_panjang`/`daftar_bebas` untuk daftar float |
| `pb_baru()` | `() -> perakit` | perakit kosong |
| `pb_tambah_teks(pb,s)` / `pb_tambah_int(pb,n)` | `(perakit,teks/int) -> int` | tambah byte; panjang baru |
| `pb_tambah_float(pb,f,digit)` | `(perakit,float,int) -> int` | fixed `digit` 0..17; panjang baru |
| `pb_tambah_byte(pb,b)` | `(perakit,int) -> int` | byte 0..255; di luar panic `rentang` |
| `pb_panjang(pb)` / `pb_ke_teks(pb)` / `pb_bebas(pb)` | `perakit -> int/teks/int` | panjang/salin ke teks/bebas |
| `pb_tulis_file(path,pb)` | `(teks,perakit) -> int` | tulis isi ke berkas; jumlah byte atau -1 |
| `ambil_env(nama,a,kapasitas)` | `(teks,int[],int) -> int` | salin nilai env ke array/slice; panjang, 0 kosong, -1 gagal (ADR 0018) |
| `ada_file(path)` | `teks -> int` | 1 ada, 0 tidak ada/tautan putus, -1 jalur tidak sah |

Pustaka standar port v3 tersedia di `v3/stdlib/teks.alir` dan
`v3/stdlib/json.alir` (API sama dengan `stdlib/` v0.2 tanpa `bebas_teks`;
dialokasikan di arena). `tulis_galat` menulis seluruh byte `teks`, termasuk
byte NUL, ke stderr.

`baca_file`, `baca_stdin`, dan `tulis_file` menerima array `int` maupun slice
`int[]`; backend C menyediakan varian nilai (`_val`) dan slice (`_slice`),
serta varian tabel untuk mode tabel. `baca_stdin` membaca biner dari fd 0
sampai EOF atau kapasitas (kapasitas dibatasi 8 MiB): stdin kosong
mengembalikan `0`, masukan lebih besar dari kapasitas mengembalikan `-1`,
bacaan pendek diulang, `EINTR` diulang, dan fd 0 yang sudah EOF pada
panggilan berikutnya mengembalikan `0`. Tidak ada pemeriksaan `isatty` atau
penerjemahan baris baru. `tulis_file` membuat atau memotong berkas, menulis
`a[mulai..mulai+panjang)` dengan nilai elemen dinormalkan `v % 256` ke 0..255,
mengulang tulis pendek, dan mengembalikan `panjang` atau `-1`. Jalur >8192
byte, jalur berisi NUL, jalur yang gagal dibuka, atau irisan tak sah
dinyatakan `-1` **sebelum** berkas dibuka/dipotong sehingga permintaan tak
sah tidak punya efek samping; `tulis_arr` tetap panic `indeks` untuk irisan
tak sah karena tidak menyentuh berkas. Kegagalan tulis di tengah dapat
meninggalkan berkas parsial; tidak ada jaminan atomik atau sandbox direktori.

Keamanan I/O dibelah jujur: batas memori terbukti (kapasitas array/slice
diperiksa sebelum menulis, jalur ≤8192 byte, baca ≤8 MiB); kegagalan I/O
(berkas tidak ada, direktori, izin, pipa putus/`EBADF`) dikembalikan sebagai
`-1` tanpa merusak memori; determinisme bersyarat pada byte masukan/keluaran
yang identik karena stdin dan berkas adalah dunia luar.

Builtin float (ADR 0012/0013):

- Konversi: tidak ada konversi implisit; `ke_float` tidak panic untuk
  `int` apa pun (pembulatan ke terdekat-even), `ke_int` memotong ke arah nol
  dan memeriksa rentang sebelum cast C (menghindari UB), `-0.0` menjadi 0.
- Matematika memakai implementasi deterministik sendiri di runtime (tanpa
  `libm`/`-lm`): `akar` memakai instruksi hardware `fsqrt`/`sqrtsd`
  (pembulatan benar; fallback Newton di target lain), `mutlak`/`lantai`/
  `langit`/`potong`/`min_f`/`maks_f`/`sisa` eksak; `sin`/`cos`/`atan2`/
  `eksp`/`log`/`pangkat` memakai reduksi argumen + polinomial (bukan
  correctly-rounded; toleransi uji 1e-12 relatif/absolut, 1e-11 untuk
  sin/cos |arg|<=1000). Tidak ada jaminan bit-identik dengan libm; hasil
  bit-identik antar platform untuk target C11 binary64 yang didukung.
- Cetak: `float_cetak` mencoba presisi `%g` 1..17 dan memilih pertama yang
  bila diparse `strtod` mengembalikan pola bit sama; menghilangkan
  `.`/`e` ditambah `.0`; `-0.0` dicetak `-0.0`; eksponen mengikuti `%g`
  (`1e+21`, `5e-324`). `float_cetak_tetap` memakai `%.*f` digit 0..17
  (`-0.0` mempertahankan tanda). Runtime tidak pernah memanggil
  `setlocale`; hasil tidak bergantung pada `LC_ALL` dan koma desimal ditolak.
- Parse: grammar `angka := [+-]? (digit+ ('.' digit+)? | '.' digit+) (('e'|'E') [+-]? digit+)?`
  dengan syarat ada titik **atau** eksponen (integer polos seperti `"1"`
  ditolak), digit `_` dibuang sebelum `strtod`, panjang ≤4096 byte, tanpa
  spasi/NaN/Inf/hex. Underflow diterima; luapan → `float_dari_teks` panic
  `argumen` (di `unchecked` menjadi ±Inf), `float_valid` salah.
- Konversi bit: `float_dari_bit` menolak pola NaN/Inf (`argumen`);
  `f32_bit` memeriksa `|f| <= FLT_MAX` sebelum cast ke binary32 (rounding
  terdekat-even; subnormal diterima) dan panic `overflow` bila di luar;
  `f32_dari_bit` memakai 32 bit rendah dan menolak NaN/Inf (`argumen`).
- Di `unchecked`: pemeriksaan bagi-nol/luapan/domain/rentang dimatikan;
  hasil boleh NaN/Inf; `ke_int` menjepit ke `INT64_MIN`/`INT64_MAX`;
  `float_dari_bit`/`f32_dari_bit` menerima pola apa adanya; `float_dari_teks`
  tetap panic `argumen` untuk teks tidak valid tetapi luapan menghasilkan
  ±Inf; `float_cetak_tetap` tetap memeriksa `digit`. Pembagian nol dihitung
  manual ke bit ±Inf/NaN agar C hasil generate tetap bebas UB.
- v3.7.0 menyediakan `perakit` untuk merakit byte/teks secara linear
  (`pb_tambah_*` + `pb_ke_teks`/`pb_tulis_file`); `teks_gabung` tetap ada untuk
  teks pendek/kompatibilitas. Pustaka JSON baru ada di `lib/json/json.alir`
  (emit di atas `perakit`, tokenizer datar di atas `daftar_int`, validasi dan
  aksesor); `v3/stdlib/json.alir` lama dipertahankan untuk kompatibilitas.
  `ambil_env`/`ada_file` mengikuti tabel semantik ADR 0018; `jalankan` tidak
  tersedia di v3.7.0.

Teks dinamis (dialokasikan di arena runtime, tanpa free manual):

| Builtin | Tipe |
|---|---|
| `alokasi_teks(n)` | `int -> teks` (isi byte nol) |
| `teks_salin(s)` | `teks -> teks` |
| `teks_gabung(a, b)` | `(teks, teks) -> teks` |
| `teks_dari_arr(a, mulai, panjang)` | `(int[], int, int) -> teks` |

`bebas_teks`, `alok`, `bebas`, `ptr_set`, `ptr_byte` (FFI/pointer mentah
v0.2) bukan bagian dari bahasa aman v3.1. Nama `daftar_*`/`pb_*`/`ambil_env`/
`ada_file` adalah builtin bahasa aman v3.7 (lihat tabel di atas); helper FFI
internal compiler `ffi_fcall`, `ffi_fparse`, `ffi_ffmt`, `ffi_coll*`,
`env_read`, `getenv`, `access` hanya ada di `--kompat-v02` untuk
interpreter/compiler; bukan bahasa pengguna. `jalankan` bukan builtin.

## 7. `unchecked`

`unchecked "alasan" { ... }` menonaktifkan pemeriksaan runtime (overflow, bagi
nol, batas indeks) di dalam blok. Alasan wajib berupa literal teks dan dicatat
di keluaran `--explain-checks` beserta lokasi dan jumlah cek yang dilepas.
Blok ini satu-satunya tempat program dapat memicu UB; optimizer tidak memberi
jaminan keamanan di dalamnya dan tidak mengubah cek di dalamnya. Pada v3.1,
indeks `unchecked` ke array nilai C menjadi akses pointer langsung; indeks di
luar batas dapat merusak stack C (bukan hanya tabel objek). Khusus geser bit,
`unchecked` mematikan cek cacah dan memakai `n & 63` sehingga pergeseran
tetap terdefinisi dan bebas UB di C (berbeda dari akses indeks `unchecked`).
Untuk `float`, `unchecked` mematikan cek `bagi-nol`/`overflow`/domain/rentang
(menerapkan §6 di atas) dan tetap bebas UB di C (pembagian nol manual, cast
`ke_int` menjepit).

## 8. Panic runtime

```
alir panic [<kode>]: <pesan> (baris <N>, kolom <M>)
```

Kode: `overflow`, `bagi-nol`, `modulo-nol`, `indeks`, `rentang`, `argumen`,
`alokasi`, `panic` (runtime juga mengenal `handle-basi` kode 9 untuk ADR 0009).
Kode keluar proses: **70**. Tidak ada unwinding. Cacah geser di luar
`0..63` memakai `rentang`. Float memakai kode yang sama: bagi nol `bagi-nol`,
luapan `overflow`, `ke_int`/digit `rentang` untuk `ke_int` dan `argumen`
untuk domain/parse/konversi bit/format digit. Tidak ada kode panic float
baru; pesan `overflow` runtime tetap memakai pesan lama (kontrak yang diuji
adalah kode panic dan kode keluar).

## 9. Optimizer dan justifikasi

Lihat ADR 0003, ADR 0010, dan ADR 0012. Ringkas: lowering selalu menghasilkan `chk_*`
(termasuk `chk_shift`; float memakai operasi helper terperiksa tanpa
`chk_*`); verifier memeriksa IR dan setiap `eliminated` wajib
punya bukti interval; optimizer melipat konstanta yang aman, copy propagation,
analisis interval per-blok, dan elisi cek berbukti; `--explain-checks`
mencetak keputusan + bukti + blok `unchecked`; `--no-opt` mempertahankan
semua cek. Aturan interval bit: `x & m` dengan operand non-negatif memberi
`[0, m]`/`[0, hi]` (mis. `x & 255` → `[0,255]`), `x >>> k` (`k >= 1`)
non-negatif, `x >> k` menyusutkan rentang, `~x` memetakan `[lo,hi]` ke
`[-hi-1,-lo-1]` dua komplemen, dan `x << k` hanya menyempit bila
tanpa-bungkus terbukti. `chk_shift` dielisi hanya dengan bukti `0..63`. Float tidak dilipat
konstanta dan intervalnya dianggap tak diketahui; fakta perbandingan float
tidak dipakai untuk elisi cek int; tidak ada penyederhanaan `x + 0.0` atau
`x * 1.0` (ADR 0012).

## 10. Implementasi, bootstrap, dan kompatibilitas

- Compiler v3 ditulis dalam **Alir v0.x** dan dibangun dari seed
  `selfhost/compiler.c`; bukan dalam C. Jalur inkremental v0.2 → v0.3
  (namespace, tabel benchmark) → v0.4 (slice, arena) → v3.0 (ADR 0002).
- Seed v0.2 dibekukan sampai interpreter referensi lulus; oracle Rust
  dipertahankan.
- Kompatibilitas v0.2: keyword/sintaks v0.2 diterima. Perbedaan yang disengaja:
  kondisi `int` butuh `--kompat-v02`; `==` pada `teks` kini sah; fungsi tanpa
  `->` bertipe `kosong`; heap string memakai arena (tanpa `bebas_teks`).
- **Keputusan `alir migrate`:** tidak dibuat pada v3.0.0. Sintaks v0.2
  tetap diterima lewat `--kompat-v02` dan seluruh korpus v0.2 lulus
  differential test interpreter vs backend C; perbedaan yang disengaja
  (kondisi `int` butuh flag, `teks ==`, `tulis_galat` byte-penuh, tanpa
  `bebas_teks` efektif) terdokumentasi di atas dan diuji harness.
- Korpus v0.2 (`selfhost/examples/v02`) menjadi suite regresi.

## 11. Batas resource

Default dan nama limit ada di ADR 0004; semuanya dapat diubah lewat
`--limit nama=nilai` atau `ALIR_LIMIT_<NAMA>`. Melebihi batas = diagnostik
kompilasi yang jelas, bukan crash/OOM liar.

## 12. Tooling inti (fase 5)

`alir build`, `alir run`, `alir test`, `alir fmt`; manifest `alir.toml`;
`alir run` default mengompilasi ke C lalu menjalankan (fallback interpreter
bila `cc` tidak ada); `--interp` memaksa interpreter referensi.
`impor "berkas.alir";` dan `impor "berkas.alir" sebagai alias;`; diagnostik
`berkas:baris:kolom` + snippet + saran. Sejak v3.2 mode native menegakkan
namespace per modul dan visibilitas `publik` (ADR 0006); `--kompat-v02`
memakai perilaku tekstual lama. Build inkremental
menyusul.

Implementasi v3.0:

- `v3/alir` adalah pembungkus tipis; compiler inti tetap `v3/compiler.alir`
  yang dibangun dari seed (`make -C v3 compiler` menghasilkan `build/alir`
  dan `build/alir-v3`). `v3/compiler.c` adalah C kanonik hasil v3 compile
  `compiler.alir` (lihat ADR 0002) dan diperiksa CI; `make -C v3 check`
  membuktikan `stage2.c == stage3.c == v3/compiler.c`.
- `alir run [opsi] [berkas.alir] [-- arg...]` mengompilasi ke C lalu
  menjalankan (fallback interpreter bila `cc` tidak ada; `--interp` memaksa
  interpreter). Tanpa berkas, entri diambil dari `alir.toml` (`utama`) atau
  `main.alir`/`src/main.alir`.
- `alir-v3 --opt-stats` mencetak statistik optimizer per fungsi ke stderr;
  `make -C v3 profile` mencetak top-N fungsi (nama Alir) + waktu per fase.
- `alir build [opsi] [direktori|berkas.alir]` menghasilkan C lalu biner
  `build/<nama>` di direktori proyek (default nama = `nama` manifest atau
  nama direktori).
- `alir test [direktori]` menjalankan `uji` manifest (berkas skrip atau
  direktori berisi `*.alir`), atau `tests/run.sh` bila ada; berkas uji
  `.alir` dibandingkan dengan `.expected` bila tersedia.
- `alir fmt berkas...` merapikan indentasi spasi di luar string/komentar
  (tidak mengubah token); format kanonik penuh dapat menyusul.
- `alir.toml` memakai pasangan `kunci = "nilai"`: `nama`, `utama`, dan
  `uji` (opsional); baris komentar `#` diabaikan.
- Impor diekspansi sebelum lexer dengan pemetaan span (relatif terhadap
  berkas pengimpor, dedup path, tolak siklus, batas `modul` dan
  `total-sumber-bytes`). Mode native: namespace per modul, `publik`
  ditegakkan (E4001), tabrakan impor tanpa alias ditolak di titik impor
  (E4002), alias `sebagai A` hanya membuka `A.nama`, dan source map membuat
  diagnostik/panic/`--explain-checks` menunjuk berkas+baris asli.
  `--kompat-modul` dihapus di v3.3 (ditolak sebagai opsi tidak dikenal);
  `--kompat-v02` tidak berubah.

Versi dan kompatibilitas (ADR 0014): `alir --versi` / `alir-v3 --versi`
mencetak `alir <MAJOR.MINOR.PATCH>`. Berkas `ALIR_VERSION` di direktori
proyek (atau direktori berkas entri untuk `alir run`) berisi satu baris
`x.y.z`: sama = tanpa pesan; lebih lama dari compiler = peringatan ke stderr
lalu lanjut; lebih baru = galat kode keluar 2; format rusak = galat kode
keluar 2. Tidak ada berkas = tidak ada pemeriksaan. Korpus emas
`v3/tests/compat/` (program v3.5.0 + stdout/stderr/kode keluar) wajib
identik di interpreter dan C; `scripts/naik-versi-check.sh --lama BIN
--baru BIN proyek` membandingkan hasil build+tes proyek antar compiler.

## 13. Tata bahasa ringkas (EBNF)

```
program   := item*
item      := struktur | enum | fungsi | state_decl | impor | stmt
struktur  := "struktur" IDENT "{" (IDENT ":" type ";")* "}"
enum      := "enum" IDENT "{" IDENT ("," IDENT)* ","? "}"
fungsi    := "fungsi" IDENT "(" params? ")" ("->" type)? block
params    := param ("," param)*
param     := IDENT ":" type
type      := base_type array_suffix?
base_type := "int" | "bool" | "teks" | "float" | "kosong" | IDENT
array_suffix := "[" INT? "]"
state_decl:= "state" IDENT ":" type ("=" init)? ";"
init      := expr | "{" (init ("," init)*)? ","? "}"
stmt      := state_decl | "kembali" expr? ";" | "jika" ...
           | "selama" "(" expr ")" block | "henti" ";" | "lanjut" ";"
           | "unchecked" STRING block | block
           | lvalue assign_op expr ";" | expr ";"
block     := "{" stmt* "}"
```

Ekspresi mengikuti prioritas §4 (`||` terlonggar sampai unary `~` dan
postfix terketat); `& | ^` tidak boleh dicampur tanpa kurung dan operator
geser tidak boleh dirantai tanpa kurung. Literal float: `float := digit+
digit* '.' digit+ eksponen? | digit+ eksponen` dengan `eksponen := ('e'|'E')
('+'|'-')? digit+` dan pemisah `_` di antara digit; literal integer memakai
`int` (desimal/0x/0b).

## 14. Representasi runtime dan flag v3.1

- Backend native memakai nilai C datar (`AlirVec<slot>`) untuk array/struktur
  yang memenuhi ambang ADR 0005; agregat besar, `--no-unboxed`, dan
  `--kompat-v02` memakai tabel `alir_objs`/`alir_cells` lama.
- `--explain-memory` mencetak keputusan per variabel/field: nilai C
  (stack/statis) atau tabel, beserta alasan (mode, ambang, total frame,
  lintas ambang/kesamaan struktur).
- `--mem-stats` mencetak puncak `obj=`, `cell=`, `sbyte=`, `sinfo=` ke stderr
  saat keluar (deterministik; `ALIR_STATS` mati secara default).
- Batas memori runtime opsional: `ALIR_MEM_LIMIT_BYTES` (alias
  `ALIR_RUNTIME_LIMIT_BYTES`), dihitung dari kapasitas tabel runtime;
  melewati batas = panic `alokasi` kode 70. Ini terpisah dari
  `--limit arena-bytes` milik sesi kompilasi.
- `alir-v3 berkas.alir` tanpa `--emit-c` tetap menjalankan interpreter
  referensi (lambat/boros memori); gunakan `alir run` untuk jalur C.
- Literal float diparse saat kompilasi oleh helper C `alir_f_parse`
  (`strtod` locale C) lewat FFI internal; compiler sendiri tetap ditulis
  tanpa float. Stage-1 dari seed menyertakan `src/alir_float_rt.h` dengan
  `-I.`; `v3/compiler.c` kanonik dan program hasil generate menanam kode C
  yang sama di prelude runtime (`rt_text.flow`). Nama helper internal:
  `alir_f_*`, `ffi_fcall`, `ffi_fparse`, `ffi_ffmt`; tidak butuh `-lm`.
- Helper runtime bit (`alir_band/bor/bxor/bnot/shl/shr/ushr/chk_shift`) dan
  I/O (`alir_bi_baca_stdin*`, `alir_bi_tulis_file*`) ada di prelude C hasil
  generate. `baca_stdin`/`tulis_file` memakai POSIX `read`/`open`/`write`/
  `close`; prelude menyertakan `<unistd.h>`, `<fcntl.h>`, `<errno.h>`.
  `tulis_file` menormalkan elemen `int` dengan `v % 256` seperti `tulis_arr`.
  Varian `--no-unboxed`/`--kompat-v02` memakai helper tabel; mode default
  memilih `_val` untuk array nilai dan `_slice` untuk parameter slice.
- Nilai `float` direpresentasikan sebagai `int64_t` pola bit binary64 di
  register, array, struktur, dan sel tabel/nilai C; operasi memakai helper
  `alir_f_*`/`alir_bi_float_op` dalam `alir_float_rt.h` (tanpa `libm`, tanpa
  kontraksi FMA yang dapat diamati; target x86-64 SSE2/aarch64). Interpreter
  memanggil inti C yang sama lewat `ffi_fcall`/`ffi_fparse`/`ffi_ffmt` yang
  menulis hasil 64-bit melalui buffer `ptr`.

## 15. Modul native (v3.2)

- Setiap berkas adalah modul ber-namespace; deklarasi modul impor di-mangle.
  Root tidak di-mangle agar program satu-berkas stabil.
- Hanya deklarasi `publik` yang dapat diakses lintas modul. Akses non-publik
  = `E4001` dengan saran `tambahkan publik di <berkas>:<baris>`; nama tidak
  ada = `E4003`; tabrakan impor tanpa alias = `E4002`.
- `impor "x" sebagai A;` membuka `A.nama`. `impor "x";` memasukkan nama
  publik ke ruang nama tak-terkualifikasi bila tidak bertabrakan.
- Siklus impor ditolak; impor hanya di tingkat atas (nested = `E2008`);
  path dideduplikasi; batas modul/bytes berlaku.
- Source map memetakan semua diagnostik, panic runtime (baris/kolom), dan
  `--explain-checks` ke berkas dan baris asli.
- `--kompat-modul` dihapus di v3.3 (opsi tidak dikenal, keluar 2);
  `--kompat-v02` = perilaku v0.2 tidak berubah.

## 16. Memori frame-aman (frame watermark arena, v3.3)

Arena runtime bersifat append-only dan tanpa free manual. Sejak v3.3.0,
fungsi yang lolos analisis **frame-aman** memasang watermark `AlirMark {
nobj, ncell, nsbyte, nsinfo, ndaftar }` saat masuk dan mengembalikan pointer
ke mark saat keluar (ADR 0008/0009). `ndaftar` memotong tabel slot koleksi/
perakit dan membebaskan buffernya; generasi handle tetap monoton. Rewind
tidak universal.

Fungsi F frame-aman bila semua berlaku:
1. F tidak menugaskan `teks`, `daftar_int`/`daftar_float`, `perakit`, atau
   agregat berisi nilai berbahaya/berstatus tabel ke `state` tingkat-atas,
   field, atau elemennya.
2. F tidak menulis nilai tersebut melalui parameter slice/rujukan.
3. Semua callee F juga frame-aman (fixpoint di call graph; taint merambat ke
   pemanggil, termasuk rekursi).
4. F tidak memuat blok `unchecked` dan tidak memanggil `ekstern`.
5. Tipe kembalian F adalah skalar (`int`/`bool`/`enum`), tanpa nilai,
   `teks`, atau struct nilai-C datar tanpa `teks`.

Fungsi `init` tingkat-atas tidak pernah di-rewind. Mode `--kompat-v02`
(legacy dan bootstrap) tidak memakai rewind; fungsi native yang gagal syarat juga
berjalan tanpa rewind. `--explain-memory` mencetak `frame watermark: aktif`
atau `dimatikan: <alasan> (baris N)` per fungsi. `--no-frame-rewind`
menonaktifkan fitur; `--poison-rewind` / `ALIR_POISON_REWIND=1` menandai
memori yang dibebaskan agar pemakaian handle basi menjadi panic
deterministik. `--mem-stats` melaporkan `rewind=`, `reclaimed_bytes=`,
`daftar=`, dan `daftar_bytes=`; `rewind=` menghitung jumlah pemanggilan
`alir_arena_rewind` pada fungsi yang memasang watermark (termasuk jalur yang
tidak membebaskan byte), sedangkan fungsi yang dilewati analisis kebutuhan
alokasi tidak memasang watermark dan tampak `rewind=0`. `reclaimed_bytes=`
menghitung byte arena yang benar-benar dipotong ditambah kapasitas buffer
daftar/perakit yang dibebaskan rewind/free; `daftar=`/`daftar_bytes=` adalah
puncak slot aktif dan puncak byte kapasitas buffer koleksi/perakit. Batas
`ALIR_MEM_LIMIT_BYTES`/`ALIR_RUNTIME_LIMIT_BYTES` mencakup kapasitas buffer
koleksi/perakit di luar arena; pelanggaran menjadi panic `alokasi` sebelum
`realloc`.

Kembalian skalar/unit/struct nilai-C tanpa `teks` mereset pointer arena ke
mark. Kembalian `teks` yang dialokasikan setelah mark disalin ke buffer
sementara, di-rewind, lalu dialokasikan ulang di frame pemanggil; `teks` yang
dialokasikan sebelum mark (parameter/literal/global) tidak disalin. Agregat
tabel dan struct berisi `teks` yang dikembalikan belum di-rewind pada v3.3.0.

Batas yang diterima: hasil `teks` yang ditugaskan ke variabel di frame yang
tidak di-rewind (mis. `s = f(i)` di loop top-level) tetap menumpuk. Pola
server 24/7 yang dianjurkan adalah loop top-level hanya memanggil handler
yang mengembalikan skalar; seluruh teks sementara hidup di dalam handler.
Interpreter referensi tidak diubah dan menjadi pembanding differential.
Builtin I/O `baca_stdin`/`tulis_file` menulis ke array/slice yang sudah ada
atau berkas OS dan tidak mengalokasikan objek arena baru, sehingga tidak
mengubah aturan frame-aman. `float` adalah skalar tanpa handle arena; tidak
ada aturan frame baru. Builtin `float_cetak*` mengalokasikan `teks` arena
seperti `teks_gabung`, sehingga mengikuti aturan salvage teks pada return
frame-aman.
