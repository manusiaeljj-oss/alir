# Desain Menuju Alir Self-Hosting

Dokumen ini merencanakan bagaimana Alir berhenti bergantung pada JavaScript dan C.
Target akhirnya: sebuah compiler Alir yang ditulis dalam Alir, yang bisa mengompilasi
source Alir (termasuk source dirinya sendiri) tanpa host JS/C.

Status singkat: **compiler sudah self-hosting (M3)**, tetapi C masih menjadi
target dan bootstrap awal (`stage0.c`) sudah dipensiunkan ke `legacy/stage0/`; build sekarang di-seed dari `compiler.c`. `compiler.alir` (ditulis dalam Alir v0.2)
mengompilasi seluruh subset v0.2, mengompilasi dirinya sendiri, dan mencapai
fixpoint: keluaran stage-1 == stage-2. Baseline pipeline Alir v0.1 + compiler
bootstrap C (`../legacy/v0.1/bootstrap.c`) tetap ada di repo (diarsipkan di `legacy/v0.1/`).

---

## 1. Definisi "self-hosting"

Self-hosting berarti rantai berikut berjalan tanpa JS dan tanpa C sebagai bahasa
implementasi compiler:

```
compiler Alir (ditulis dalam Alir)  --membaca-->  source .flow/.alir
                                    --menulis-->  C atau bytecode
```

C/GCC masih boleh dipakai sebagai *target* dan sebagai *stage-0 bootstrap*.
Yang harus hilang adalah ketergantungan pada JS/C sebagai **bahasa tempat logika
compiler ditulis**. Stage-0 (host sementara) selalu ada di proyek bahasa baru;
yang penting stage-1 dan seterusnya ditulis dalam Alir dan bisa membangun dirinya.

---

## 2. Kondisi baseline (Alir v0.1)

`../README.md` mendokumentasikan subset saat ini:

- pipeline data-flow: `10 -> tambah(5) -> kali(2) -> cetak`
- angka 64-bit, aritmetika, perbandingan, `pilih`
- teks literal + transformasi compile-time (`panjang`, `byte`, `gabung`, `potong`,
  `diawali`, `mengandung`, `huruf_kecil`, `huruf_besar`)
- daftar integer literal (`jumlah`, `panjang`, `byte(i)`)
- input byte (`baca_byte`) dan fold berbatas (`baca_lipat(n,awal) -> jumlahkan -> cetak`)
- `fungsi` tanpa parameter (di-inline), `ulang(n)` (unroll compile-time)
- dua implementasi: `../legacy/v0.1/transpiler.js` (JS) dan `../legacy/v0.1/bootstrap.c` (C)

Semua fitur di atas **dievaluasi/di-unroll saat compile-time** atau memakai
akumulator implisit. Tidak ada variabel, tidak ada state runtime umum.

---

## 3. Mengapa v0.1 belum bisa mengekspresikan compiler

Compiler butuh, minimal:

| Kebutuhan compiler | Tersedia di v0.1? |
|---|---|
| menyimpan posisi baca, buffer source, hasil parse | tidak (tanpa variabel) |
| membaca seluruh file source | tidak (`baca_lipat` hanya menjumlahkan byte) |
| bercabang per karakter/token | tidak (`pilih` hanya pilih dua konstanta) |
| mengulang selama kondisi | tidak (`ulang` hanya unroll konstanta) |
| fungsi berparameter + nilai balik | tidak (`fungsi` hanya transformasi tanpa parameter) |
| menulis teks C yang dibangun saat runtime | tidak (teks hanya literal statis) |
| mengindeks buffer dengan indeks runtime | tidak (indeks hanya compile-time) |

Karena itu, sebelum compiler-dalam-Alir masuk akal, Alir butuh **lapisan state
eksplisit yang tetap statis dan aman**. Itulah Alir v0.2 di bawah.

---

## 4. Alir v0.2 — fitur minimal dan usulan sintaks

Prinsip yang dipertahankan dari v0.1:

1. **State/array statis; heap hanya lewat builtin eksplisit.** Semua `state`
   dan array berukuran tetap dan dialokasikan statis; heap dipakai oleh builtin
   teks dinamis/`daftar_int`/pointer mentah dan metadata runtime (lihat §5).
2. **Bounds check runtime untuk setiap akses array.** Ukuran array adalah konstanta;
   compiler menyisipkan pemeriksaan `0 <= indeks < ukuran` sebelum akses, sehingga
   indeks runtime yang salah menghentikan program dengan galat, bukan menulis di
   luar batas; lihat §5.
3. **Data-flow tetap ada.** Pipeline v0.1 tetap valid; v0.2 hanya menambah bentuk
   imperatif yang diperlukan. Pipeline adalah gula untuk assignment/ekspresi.

### 4.1 Tipe dan memori

- Tiga tipe nilai dasar: `int` (integer bertanda 64-bit / `int64_t` di C),
  `teks` (string literal ASCII, pointer byte), dan `bool` (`benar`/`salah`,
  tetap direpresentasikan `int64_t` 0/1 di C). Semuanya diperiksa statis: tidak
  ada konversi implisit antar tipe. Struktur adalah tipe nilai tambahan yang
  berisi field bertipe dasar (lihat 4.2a).
- Array: `int[N]`, elemen `int`, ukuran `N` konstanta positif, statis. Array
  hanya boleh `int`; `teks[N]` ditolak. Array bukan nilai first-class — hanya
  boleh dioper ke `tulis_arr`/`baca_file` atau diindeks.
- Teks literal dipakai lewat builtin (`panjang`, `byte_teks`, `tulis_teks`).
  Teks dinamis di heap tersedia lewat `alokasi_teks`, `teks_salin`,
  `teks_gabung`, `teks_dari_arr`, dan `bebas_teks`; `daftar_int` serta pointer
  mentah `alok` juga memakai heap (lihat §5 untuk batas keamanannya).
- Kode hasil generate memakai `malloc`/`calloc`/`free` hanya untuk runtime
  metadata dan builtin heap tersebut, bukan untuk `state`/array pengguna.

### 4.2 State / variabel statis

```
state n: int;
state i: int;
state src: int[16384];
state digit: int[32];
```

- `state` di top-level menjadi variabel global statis.
- `state` di dalam blok/fungsi menjadi variabel lokal (stack), tetap berukuran tetap.
- Deklarasi: `state x: int;`, `state s: teks;`, `state b: bool;`,
  `state buf: int[N];`.
- Inisialisasi opsional dan dicek tipenya: `state x: int = 0;`,
  `state s: teks = "halo";`, `state b: bool = benar;`. Inisialisasi array
  tidak didukung.
- Nama yang sama tidak boleh dideklarasikan dua kali dalam satu scope; shadowing
  di scope anak tetap boleh.

Ini satu-satunya penambahan "state" dan sengaja eksplisit: tidak ada state diam
yang tersembunyi. Pipeline v0.1 tidak berubah.

### 4.2a Struktur (record)

```
struktur Titik {
    x: int;
    y: int;
    nama: teks;
    aktif: bool;
}
```

- `struktur` hanya boleh di top-level dan harus dideklarasikan sebelum dipakai
  (fungsi/global yang menyebut tipe ini harus berada setelah definisinya).
- Field boleh `int`, `teks`, `bool`, enum yang sudah dideklarasikan, atau struct
  lain yang sudah dideklarasikan sebelumnya (nested by value). Struct rekursif,
  forward reference, dan array field ditolak di v0.2.
- Array of struct didukung: `state ps: Titik[3];`. Elemen diakses dengan
  `ps[i].x` (termasuk rantai field nested), dapat dibaca/ditulis, disalin
  dengan `ps[i] = q` atau `q = ps[i]`, dan diteruskan ke fungsi sebagai nilai
  struct (`jumlah(ps[0])`). Variabel lokal diinisialisasi nol (`{0}`); array
  of struct global sudah nol secara default. Array `bool`, `teks`, dan `enum`
  serta array field tetap ditolak.
- Initializer agregat didukung pada deklarasi `state`: struct dan array satu
  dimensi (`int[N]`, `Titik[N]`) memakai list posisional, boleh lebih pendek
  atau kosong (sisanya nol), dan boleh nested untuk field struct. Initializer
  array harus berupa list; list untuk skalar dan jumlah elemen berlebih ditolak.
- Variabel struct boleh global atau lokal: `state p: Titik;`. Variabel lokal
  diinisialisasi nol (`{0}` di C); variabel global sudah nol secara default.
- Akses field: `p.x` untuk baca dan `p.x = nilai` untuk tulis; rantai seperti
  `k.awal.x` dan assignment seluruh inner struct `k.awal = q` didukung. Tipe
  field diperiksa statis.
- Assignment seluruh struct `q = p;` menyalin semua field (semantik nilai C).
- Struct tidak boleh dipakai di aritmetika, perbandingan, kondisi, indeks,
  atau builtin yang mengharapkan `int`/`teks`/`bool`.
- Parameter dan nilai balik struct didukung dan disalin by value (termasuk
  nilai pointer `teks`, bukan isi string). Mutasi parameter tidak mengubah
  argumen pemanggil.
- Initializer agregat struct dan array satu dimensi didukung secara posisional;
  field assignment pada hasil fungsi sementara ditolak.

### 4.2b Enum

```
enum Warna {
    Merah,
    Hijau,
    Biru
}
```

- `enum` hanya boleh di top-level dan harus dideklarasikan sebelum dipakai.
- Varian adalah nama polos (`Merah`), dipisah koma, dan bernomor 0, 1, 2, ...
  Varian harus unik di seluruh enum; enum kosong ditolak.
- Karena varian pertama bernilai 0, variabel enum tanpa inisialisasi sama
  dengan varian pertama.
- Variabel enum boleh global/lokal dan boleh diberi initializer varian:
  `state w: Warna = Hijau;`.
- Enum boleh menjadi parameter dan nilai balik fungsi; assignment dan operan
  fungsi harus bertipe enum yang sama.
- `==`/`!=` hanya boleh antara dua nilai enum bertipe sama dan menghasilkan
  `bool`.
- Enum ditolak di aritmetika, kondisi, indeks array, `cetak` dan builtin
  integer/teks, array enum, serta campuran dengan `int`. Field struct bertipe
  enum didukung.
- Tidak ada nilai diskriminan eksplisit, pattern matching, atau payload di
  v0.2.

### 4.3 Ekspresi dan operator

```
+  -  *  /  %        aritmetika integer (pembagian memotong ke nol)
<  >  <=  >=          perbandingan int, hasil bool
==  !=                kesamaan int/bool, hasil bool
&&  ||  !             logika bool, hasil bool (short-circuit seperti C)
benar  salah          literal bool
( )                  pengelompokan
```

Literal: desimal `123`, string `"teks"` dengan escape `\\ \" \n \r \t`.
Indeks array: `nama[ekspresi]`.

### 4.4 Kendali

```
jika kondisi {
    ...
} selain jika kondisi_lain {
    ...
} selain {
    ...
}

selama kondisi {
    ...
}

kembali ekspresi;
```

`selain jika` adalah gula untuk `selain { jika ... }`.
Tidak ada `break`/`continue` di v0.2 (bisa ditambahkan nanti); compiler bisa
memakai flag loop.

### 4.5 Fungsi berparameter dan nilai balik

```
fungsi tambah(a, b) {
    kembali a + b;
}

fungsi tulis_int(x) {
    ...
    kembali 0;
}
```

- Parameter dan nilai balik bertipe `int`, `teks`, atau `bool` (default `int`
  bila anotasi dihilangkan): `fungsi f(a: teks, b: bool) -> bool`.
- Pemanggilan fungsi diperiksa statis: jumlah argumen harus sama dan tipe tiap
  argumen harus cocok dengan parameter; tipe `kembali` harus cocok dengan tipe
  balik fungsi.
- Fungsi boleh memakai `state` global; `state` lokal juga boleh.
- Tanpa parameter: `fungsi utama() { ... }`.
- Rekursi didukung secara semantik (C mendukungnya); kedalaman tetap dibatasi
  stack host, jadi pemakaian rekursi harus dijaga.

### 4.6 Output teks / string builder

Compiler harus bisa menulis C. v0.2 menyediakan output byte langsung:

- `tulis_teks(s)` — tulis string ke stdout tanpa newline.
- `tulis_byte(n)` — tulis satu byte.
- `cetak(n)` — tulis integer + newline (debug).
- `cetak_teks(s)` — tulis string + newline.
- `tulis_galat(s)` — tulis ke stderr.
- `tulis_galat_int(n)` — tulis integer ke stderr (dipakai untuk nomor baris).
- `tulis_arr(arr, mulai, panjang)` — tulis byte dari array.
- `panjang(s)` — panjang `teks` (byte).
- `byte_teks(s, i)` — byte ke-`i` dari `teks`.
- `teks_eq(a, b)` — kesamaan dua `teks`, menghasilkan `bool`.
- `baca_file(path, arr, kapasitas)` — `path` bertipe `teks`, `arr` array `int`.

Setiap builtin diperiksa statis oleh compiler: aritas dan tipe argumen.
`cetak`, `tulis_byte`, `tulis_galat_int`, dan `keluar` menerima `int`;
`tulis_teks`, `cetak_teks`, `tulis_galat`, `panjang`, dan `teks_eq` menerima
`teks` pada posisi yang sesuai; `byte_teks` menerima `teks, int`; `argc()`
mengembalikan `int`, `arg(n)` mengembalikan `teks`, `teks_eq` mengembalikan
`bool`.

"String builder" dilakukan dengan menulis potongan literal + `tulis_int` yang
didefinisikan di Alir (lihat `compiler.alir`). Ini cukup untuk membangun C.

### 4.7 I/O byte dan file

- `baca_file(path, arr, kapasitas)` — baca file ke array, kembalikan jumlah byte,
  atau `-1` bila gagal membuka/membaca atau kapasitas terlalu kecil. Tidak ada
  alokasi dinamis.
- `argc()` — jumlah argumen command line.
- `arg(n)` — argumen ke-n sebagai string.
- `keluar(kode)` — keluar proses.

Dengan ini compiler bisa membaca source dan menulis hasil.

### 4.8 Array

```
state buf: int[4096];
buf[0] = 65;
state x: int = buf[0] + 1;
```

Setiap indeks array — konstanta maupun runtime — diperiksa saat program berjalan
oleh helper `alir_idx`; indeks di luar `0..N-1` menghentikan program dengan pesan
galat. Ini menutup akses di luar batas tanpa memerlukan analisis rentang statis
(lihat §5).

### 4.9 Ringkasan builtin

| Builtin | Arti |
|---|---|
| `cetak(n)` | integer + newline |
| `cetak_teks(s)` | string + newline |
| `tulis_teks(s)` | string tanpa newline |
| `tulis_galat(s)` | string ke stderr |
| `tulis_galat_int(n)` | integer ke stderr |
| `tulis_byte(n)` | satu byte ke stdout |
| `tulis_arr(a,m,p)` | byte dari array |
| `panjang(s)` | panjang string |
| `byte_teks(s,i)` | byte ke-i string |
| `teks_eq(a,b)` | kesamaan dua string (bool) |
| `baca_file(p,a,k)` | baca file ke array |
| `argc()` / `arg(n)` | argumen proses |
| `keluar(k)` | keluar |

Nama-nama ini dicadangkan; fungsi pengguna tidak boleh memakainya.

---

## 5. Model keamanan dan batas statis

- Array global ditempatkan di `.bss`/`.data` dan array lokal di stack, tetapi
  kode hasil generate memakai heap untuk metadata runtime, teks dinamis
  (`alokasi_teks`, `teks_salin`, `teks_gabung`, `teks_dari_arr`), `daftar_int`,
  dan pointer mentah `alok`. Metadata alokasi dikunci oleh alamat mentah;
  handle/pointer/teks basi dapat tampak sah lagi bila alamatnya didaur ulang
  oleh alokator untuk objek baru (ABA; lihat README).
- **Keputusan ABA:** tidak ditutup total pada milestone ini. Handle `teks`/`ptr`/
  `daftar_int` tetap alamat mentah agar ABI FFI C dan literal string tidak
  berubah. Karantina alamat menahan memori sebesar total blok yang pernah
  dibebaskan (tak terbatas untuk proses panjang; karantina berbatas tetap
  menyisakan jendela ABA), sedangkan tag generasi memerlukan representasi
  pointer+generasi atau tabel handle berindeks beserta indireksi/cek tambahan.
  Karena itu jaminan runtime dibatasi pada penolakan akses/double-free selama
  alamat belum didaur ulang; tes non-sanitizer di `test-ffi.sh`,
  `test-builtins.sh`, dan `test-daftar.sh` mengunci perilaku ABA setelah reuse.
- Ukuran array wajib konstanta. Compiler menolak ukuran <= 0.
- Setiap akses array memakai helper `alir_idx(indeks, ukuran)` yang memeriksa
  `0 <= indeks < ukuran` saat runtime dan menghentikan program bila dilanggar.
- `teks_eq` menolak pointer `NULL` dan membandingkan byte dengan `strcmp`.
- `byte_teks` memeriksa indeks terhadap `strlen`; `tulis_arr` memeriksa
  `start`/`length` terhadap kapasitas array; `baca_file` menolak `capacity`
  yang melebihi ukuran array dan melaporkan kegagalan buka/baca (mengembalikan
  -1).
- String literal dibatasi ASCII printable + `\n \r \t`.
- Type checker menolak campuran `int`/`teks` (mis. `cetak("hi")`,
  `tulis_teks(1)`, `s + 1`), assignment beda tipe, `kembali` beda tipe, array
  sebagai nilai, indeks non-array, dan indeks non-`int`. Struct diperiksa
  field-nya; field yang tidak ada, assignment field beda tipe, akses field pada
  non-struct, dan operasi struct yang tidak didukung ditolak saat kompilasi.
  Enum diperiksa tipenya: varian tak dikenal, campuran enum dengan `int` atau
  enum lain, dan operasi enum yang tidak didukung ditolak saat kompilasi.
- Kondisi `jika`/`selama` menerima `int` atau `bool`; perbandingan dan operator
  logika menghasilkan `bool`. `int` masih diterima agar korpus lama dan pola
  `while (1)` tetap valid.
- Compiler membatasi kedalaman ekspresi (256); input bersarang dalam ditolak
  dengan diagnostic, bukan stack overflow. Batas kapasitas lain (512 fungsi,
  ekspresi datar maksimum 127 suku, tabel simbol 8192) dicatat di README dan
  dikunci `test-capacity.sh`. Sejak `stage0` dipensiunkan hanya ada satu
  implementasi yang dirawat, sehingga perubahan kapasitas atau semantik cukup
  diterapkan dan diuji di satu tempat; pembanding independen yang tersisa
  adalah `make rust-oracle` dan file `.expected`.
- Kode C hasil generate memakai ekstensi GNU: statement expression `({ ... })`
  untuk temporer evaluasi kiri-ke-kanan dan `__attribute__((...))` pada runtime.
  Target kompilasi membutuhkan frontend kompatibel GCC/Clang; C ISO ketat tanpa
  ekstensi GNU belum didukung.
- Global top-level di-scan lebih dulu (nama, tipe, ukuran array) dan
  dideklarasikan sebelum fungsi, sehingga fungsi boleh merujuk global yang
  ditulis setelahnya; inisialisasi tetap berjalan pada urutan source.
- Tidak ada evaluasi `system()`/`exec` di runtime hasil generate.

---

## 6. Rencana bootstrap bertahap

### Stage 0 — host sementara (dipensiunkan)

**Status: dipensiunkan.** `stage0.c` diarsipkan di `legacy/stage0/` (dibekukan,
tidak dibangun dan tidak diuji). Build normal di-seed dari `compiler.c`. Teks
di bawah dipertahankan sebagai catatan sejarah bootstrap.

`stage0.c` (C) menerjemahkan Alir v0.2 ke C. Ini *bukan* bagian akhir; ia hanya
membuat bahasa bisa dijalankan untuk menulis stage-1. `stage0.c` adalah jalur
development/regenerasi dan tidak ditujukan untuk kode tak tepercaya. Pada
jalur sukses ia membebaskan seluruh alokasi lexer/parser/AST/output; jalur
error keluar lewat `die()` dan diserahkan ke OS. Pesan error impor tidak
mengutip path impor.

```
compiler.alir (Alir v0.2) --stage0--> compiler.c --gcc--> alir-compiler
```

### Stage 1 — compiler Alir ditulis dalam Alir

`compiler.alir` (sudah ada di folder ini) adalah stage-1: ia mengompilasi
seluruh subset Alir v0.2 (state, array, struktur, enum, if/else, while, fungsi, builtin)
menjadi C, dan ditulis dalam Alir v0.2. Ia dijalankan sebagai binary native
setelah dibangun oleh stage-0.

Stage-1 sudah diperluas sampai bisa mengompilasi **Alir v0.2** termasuk
dirinya sendiri.

### Stage 2 — self-host penuh

Ketika `compiler.alir` bisa mengompilasi `compiler.alir` menjadi C, dan hasilnya
identik perilakunya, kita punya self-hosting:

```
compiler.c (dari compiler.alir) --gcc--> alir-compiler-1
alir-compiler-1 compiler.alir -> compiler2.c
gcc compiler2.c -> alir-compiler-2
# alir-compiler-1 dan alir-compiler-2 harus setara
```

Setelah itu JS dan stage0.c tidak lagi diperlukan untuk build normal.
`compiler.c` hasil self-host disimpan di repo sebagai artefak bootstrap, jadi
build standalone cukup:

```
gcc compiler.c -o alir-standalone
./alir-standalone compiler.alir > compiler2.c
cmp compiler.c compiler2.c   # harus identik
```

### Stage 3 — lepas C sebagai target (opsional)

Menulis backend bytecode/ELF sendiri. Ini jauh di luar cakupan sekarang; C tetap
target yang wajar untuk sementara.

---

## 7. Milestone dan kriteria lulus

| Milestone | Kriteria |
|---|---|
| M0 (selesai) | baseline v0.1 hijau, 12/12 tes |
| M1 (selesai) | DESIGN.md + `compiler.alir` subset integer berjalan via stage0 |
| M2 (selesai) | `compiler.alir` mengompilasi seluruh v0.2 (state, if, while, fungsi) |
| M3 (selesai) | `compiler.alir` mengompilasi dirinya sendiri; output stage-1 == stage-2 (SHA1 identik) |
| M4 (selesai) | pemeriksaan batas runtime untuk semua akses array, byte_teks, tulis_arr, baca_file; indeks konstanta (literal dan aritmetika datar seperti `2 + 3`) di luar batas ditolak saat kompilasi; aritmetika diperiksa (overflow, bagi/modulo nol, INT64_MIN); tidak ada akses di luar batas atau UB aritmetika |
| M5 (selesai) | build standalone tanpa JS dan tanpa `stage0.c`: `compiler.c` di-commit, `standalone.sh` hanya butuh GCC, dan binary hasilnya mereproduksi `compiler.c` byte-identik |
| M8 (selesai) | `struktur` dengan field `int`/`teks`/`bool`, akses/tulis field, assignment salinan, cek tipe field, larangan bentuk struct yang belum didukung; kedua compiler konsisten dan self-host tetap byte-identik |
| M9 (selesai) | `enum` C-style dengan varian bernomor nol, variabel global/lokal, parameter/nilai balik enum, equality enum sejenis, penolakan campuran `int`/enum dan operasi tak didukung; kedua compiler konsisten dan self-host tetap byte-identik |
| M10 (selesai) | parameter dan nilai balik `struktur` by value, copy semantics, signature C bertipe struct, penolakan assignment field pada nilai sementara; kedua compiler konsisten dan self-host tetap byte-identik |
| M11 (selesai) | field struct bertipe struct sebelumnya, akses rantai `k.awal.x`, assignment/copy inner struct, penolakan struct rekursif dan forward reference; kedua compiler konsisten dan self-host tetap byte-identik |
| M12 (selesai) | array of struct `Titik[N]` global/lokal, akses/tulis `ps[i].field` dan field nested, copy elemen `ps[i] = q` / `q = ps[i]`, argumen struct, zero-init lokal, batas runtime; penolakan array `bool`/`teks`/`enum`, array field, initializer array, dan builtin array `int`; kedua compiler konsisten dan self-host tetap byte-identik |
| M13 (selesai) | initializer agregat posisional pada `state` untuk struct, `int[N]`, dan `Titik[N]`; nested list, zero-fill, ekspresi struct sejenis, penolakan list skalar/array skalar/elemen berlebih/tipe salah; kedua compiler konsisten dan self-host tetap byte-identik |
| M14 (selesai) | field struct bertipe enum, mendukung initializer, assignment, equality, copy struct, dan akses `k.w`; penolakan assignment `int` ke field enum dan `cetak` enum; kedua compiler konsisten dan self-host tetap byte-identik |

---

## 8. Yang sudah diimplementasikan di folder ini

- `DESIGN.md` — dokumen ini.
- `../legacy/stage0/stage0.c` — (arsip) bootstrap C lama untuk Alir v0.2;
  dipensiunkan, tidak lagi dibangun maupun diuji.
- `compiler.alir` — **compiler yang ditulis dalam Alir v0.2**. Mem-parse penuh
  subset v0.2 (`state`, array, `struktur`, `enum`, ekspresi, `jika/selain jika/selain`,
  `selama`, `fungsi` berparameter + `kembali`, builtin) dan meng-emit C. Identifier user
  di-prefix `u_` agar tidak bentrok dengan helper runtime atau kata kunci C.
  Jalur pipeline v0.1 (`tambah/kurang/kali/bagi`) dipertahankan untuk
  kompatibilitas.
- `compiler.c` — artefak bootstrap C yang dihasilkan `compiler.alir` sendiri.
  Di-commit sebagai seed build; build standalone tidak memerlukan JS.
- `examples/program.flow` + `examples/program.expected` — input/keluaran uji v0.1.
- `examples/bad.flow` — input invalid untuk uji penolakan.
- `examples/v02/*.flow` + `*.expected` — korpus uji v0.2 (17 program): state,
  if/else-if/else, while, fungsi/recursion, array, teks, logika, byte.
- `build.sh`, `test.sh` — build dan uji pipeline v0.1.
- `test-v02.sh` — uji korpus v0.2: kompilasi dengan `alir-compiler`, build
  dengan `-Werror`, bandingkan stdout dengan `.expected`.
- `test-m4.sh` — uji batas runtime (array, `byte_teks`, `tulis_arr`,
  `baca_file`) dan penolakan indeks konstan saat kompilasi;
  memeriksa exit status, stdout, stderr, serta nomor baris diagnostik.
- `test-arith.sh` — uji aritmetika diperiksa: overflow tambah/kurang/kali,
  bagi/modulo nol, `INT64_MIN / -1`, `INT64_MIN % -1`, negasi `INT64_MIN`, dan
  kasus valid.
- `test-eval-order.sh` — uji urutan evaluasi operand/argumen kiri-ke-kanan
  (perbandingan/equality, call bertingkat, struct/ptr/daftar, argumen array dan
  builtin) pada mode default/`--fast`, dan `-O0`..`-O3`.
- `test-capacity.sh` — mengunci batas kapasitas `compiler.alir` yang
  didokumentasikan.
- `standalone.sh` — build standalone dari `compiler.c` dengan GCC saja, lalu
  memeriksa fixpoint terhadap `compiler.c`.
- `test-standalone.sh` — menyalin hanya `compiler.alir`, `compiler.c`, dan
  contoh ke direktori sementara (tanpa `stage0.c`/JS), build, verifikasi
  fixpoint, lalu jalankan korpus v0.1/v0.2 dan cek M4/aritmetika.

Alur:

```
compiler.c (seed) --gcc--> build/alir-seed
compiler.alir --alir-seed--> build/compiler.dev.c --gcc--> alir-compiler  (dev)
compiler.c --gcc--> alir-standalone
alir-standalone compiler.alir -> compiler2.c   (harus == compiler.c)
contoh.flow --alir-standalone--> hasil.c --gcc--> program
```

---

## 9. Yang masih terblokir

1. **Analisis rentang statis masih terbatas.**
   Setiap akses array diperiksa saat runtime (M4), dan indeks konstanta
   (literal, negasi, serta aritmetika datar `+ - * / %`) di luar batas sudah
   ditolak saat kompilasi. Ekspresi dengan tanda kurung seperti
   `buf[(2 + 3)]` dan rentang variabel belum dibuktikan saat kompilasi;
   keduanya masih bergantung pada cek runtime.
2. **Belum ada backend selain C.** "Bebas dari C" baru tercapai di Stage 3;
   sekarang C masih target. `stage0.c` tidak lagi dipakai oleh build normal
   (M5), hanya sebagai jalur regenerasi/bootstrap awal.
3. **Pesan galat sudah menyertakan nomor baris** di compiler
   (`compiler: line N: ...`), dan diagnostik runtime mode default juga
   diakhiri `(baris N)` lewat `_Thread_local alir_baris` (tanpa biaya di
   `--fast`). Arity dan tipe builtin diperiksa di compiler, begitu juga
   arity/tipe fungsi pengguna.
4. **Deteksi mode input heuristik.** Program v0.2 yang diawali digit bisa
   disalahartikan sebagai pipeline v0.1.

---

## 10. Langkah berikutnya (urut)

1. Perluas analisis statis: dukung tanda kurung dan buktikan rentang variabel
   sederhana; indeks konstanta datar sudah ditolak saat kompilasi.
2. Jadikan `bool` satu-satunya tipe kondisi; `teks_eq` sudah tersedia untuk
   kesamaan teks, sedangkan `==` pada `teks` masih ditolak.
3. Tambah tipe struct/record: sintaks, tabel field, akses field, dan codegen C.
4. Hilangkan heuristik pipeline: pakai penanda mode eksplisit atau coba parse
   v0.2 lebih dulu lalu fallback ke pipeline.
5. Tambah backend selain C (Stage 3) bila target "tanpa C" dikejar.
