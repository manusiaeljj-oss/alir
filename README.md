# Alir

<img src="assets/alir-icon.png" align="right" width="96" alt="Ikon Alir">

Alir adalah prototipe compiler bahasa pemrograman yang menghasilkan C11. Ada
dua jalur input:

- **v0.1 pipeline** — jalur demo lama: integer, stage `tambah/kurang/kali/bagi`,
  teks, daftar, dan `baca_lipat`.
- **v0.2 native** — subset imperatif dengan `state`, array, fungsi, `jika`,
  `selama`, `struktur`, dan `enum`. Ini fokus pengembangan saat ini.

Compiler v0.2 sudah **self-hosting**: `selfhost/compiler.alir` ditulis dalam
Alir v0.2 dan `selfhost/compiler.c` adalah artefak C yang dihasilkan dirinya
sendiri. Build standalone hanya membutuhkan GCC.

## Status

- M12 selesai: array of struct `Titik[N]`, akses `ps[i].field`, copy elemen,
  dan argumen struct.
- M13 selesai: initializer agregat posisional untuk `struktur`, `int[N]`, dan
  `Titik[N]`, termasuk nested list dan zero-fill; kedua compiler konsisten.
- M14 selesai: field `enum` di dalam `struktur`, termasuk initializer, assignment,
  equality, copy struct, dan akses field.
- Field `struktur` boleh bertipe struct lain (`k.awal.x`), termasuk assignment
  dan copy seluruh inner struct.
- Parameter dan nilai balik `struktur` didukung dan disalin by value.
- `enum` C-style dengan varian bernomor nol, parameter/return enum, dan
  equality enum sejenis.
- Korpus v0.2 saat ini 18 program (termasuk `18-heap.flow`); suite tipe 298
  cek; self-host fixpoint byte-identik.
- Target masih C/GCC. Belum ada backend native atau generics. Heap string
  tersedia lewat builtin `alokasi_teks`, `teks_salin`, `teks_gabung`, dan
  `bebas_teks`; `teks_dari_arr(arr, mulai, panjang)` membangun `teks` dari
  potongan array `int`. `bebas_teks` hanya menerima variabel `teks` dan
  mengosongkannya setelah `free`, sehingga double free/use-after-free menjadi
  galat runtime yang jelas, termasuk lewat alias `teks` atau teks non-heap.
  Pointer hasil `alok` dilacak ukurannya: `ptr_set`/`ptr_byte` menolak offset
  di luar ukuran alokasi dan pointer yang sudah dibebaskan.
- Modul: `impor "lib.flow";` di tingkat atas, sebelum deklarasi apa pun.
  Path relatif terhadap file pengimpor, impor bersifat transitif dan hanya
  diterapkan sekali per path; siklus (`impor siklus`) dan nama fungsi ganda
  (`nama ganda`) ditolak saat compile. Tidak ada namespace: isi file yang
  diimpor menyatu ke ruang nama yang sama.

## Coba cepat

Demo v0.1 tidak memerlukan Node.js:

```bash
make demo
```

Compiler v0.2 standalone:

```bash
make selfhost
./selfhost/build/alir-standalone program.flow > program.c
gcc -std=c11 -O2 -Wall -Wextra -Werror program.c -o program
./program
```

Mode default tetap checked, tetapi pemeriksaan yang terbukti aman sudah
dieliminasi saat kompilasi:

- indeks array yang terbukti aman lewat analisis konstanta/interval
  (`buf[i]`, `buf[i + 1]`, `buf[i * 2]`);
- loop menurun (`i > n`, `i >= n`) selama `0 <= lo` dan `hi < size`;
- akses array dalam kondisi loop yang didahului guard kapasitas short-circuit
  (`i >= 0 && i < 10 && buf[i] ...`) hanya selama kondisi dievaluasi;
- update counter loop `i = i + 1` / `i = i - 1` bila interval loop membuktikan
  hasilnya muat di `int64` (arah harus cocok, dan `i <= INT64_MAX - 1` untuk
  loop menaik).

Sisanya memakai helper checked. Mode unchecked (performa maksimum) tersedia
lewat `--fast`, yang menghapus semua pemeriksaan runtime
`alir_idx`/`alir_addsub`/`alir_muldivmod`/`alir_neg` dari kode hasil. Berlaku
untuk `alir-compiler`, `stage0`, dan binary standalone:

```bash
./selfhost/build/alir-standalone --fast program.flow > program.c
```

Contoh `program.flow`:

```alir
struktur Titik {
    x: int;
    y: int;
}

fungsi jumlah(p: Titik) -> int {
    kembali p.x + p.y;
}

state p: Titik;
p.x = 3;
p.y = 4;
cetak(jumlah(p));
```

Keluaran: `7`.

## Bahasa v0.2

### Deklarasi dan tipe

```alir
state n: int = 5;
state nama: teks = "Alir";
state aktif: bool = benar;
state angka: int[3];
state p: Titik;
state ps: Titik[3];
```

Tipe yang didukung: `int` (64-bit), `teks`, `bool`, `int[N]`, `Titik[N]` satu
dimensi, nama `struktur`, dan nama `enum`. Array hanya boleh berisi `int` atau
struct; array `teks`, `bool`, dan `enum` ditolak. Variabel lokal diinisialisasi
nol.

### Kendali dan fungsi

```alir
fungsi kuadrat(x: int) -> int {
    kembali x * x;
}

state i: int = 0;
selama (i < 3) {
    jika (i == 1) {
        cetak(kuadrat(i));
    } selain {
        cetak(i);
    }
    i = i + 1;
}
```

Perbandingan dan `&& || !` menghasilkan `bool`; `benar`/`salah` adalah literal
boolean. Kondisi menerima `int` atau `bool`.

### Struktur

```alir
struktur Titik {
    x: int;
    y: int;
}

struktur Kotak {
    awal: Titik;
    akhir: Titik;
    nama: teks;
}

state k: Kotak;
k.awal.x = 0;
k.akhir.x = 10;
state t: Titik;
t = k.awal;          # copy seluruh inner struct
k.awal = t;
```

Struct harus dideklarasikan sebelum dipakai. Field boleh `int`, `teks`, `bool`,
`enum`, atau struct lain yang sudah dideklarasikan. Struct rekursif, forward
reference, dan array field ditolak. Struct dan array satu dimensi mendukung
initializer agregat posisional dengan zero-fill. Array of struct didukung:

```alir
state ps: Titik[3];
ps[0].x = 3;
ps[1] = ps[0];       # copy elemen
cetak(ps[1].x);
```

Assignment dan pemanggilan fungsi menyalin nilai struct; field `teks` menyalin
pointer, bukan isi string.

### Enum

```alir
enum Warna {
    Merah,
    Hijau,
    Biru
}

state w: Warna = Hijau;
jika (w == Hijau) {
    cetak(1);
}
```

Varian ditulis sebagai nama bare (`Hijau`, bukan `Warna.Hijau`) dan bernomor
nol. Enum boleh menjadi parameter/return; equality hanya dengan enum yang sama.
Enum ditolak di aritmetika, kondisi, indeks, `cetak`, dan array; field struct bertipe enum didukung.

### Builtin

`cetak`, `cetak_teks`, `tulis_teks`, `tulis_galat`, `tulis_galat_int`,
`tulis_byte`, `tulis_arr`, `panjang`, `byte_teks`, `teks_eq(a, b)`,
`baca_file(path, arr, kapasitas)`, `arg`, `argc`, `keluar`.

`teks_eq` membandingkan dua `teks` dengan `strcmp` dan mengembalikan `bool`.
Perbandingan `==` langsung pada `teks` masih ditolak.

Heap string tersedia lewat `alokasi_teks(n)`, `teks_salin(t)`,
`teks_gabung(a, b)`, `teks_dari_arr(arr, mulai, panjang)`, dan `bebas_teks(v)`.
`bebas_teks` hanya menerima variabel `teks`; runtime melacak alokasi sehingga
double-free, use-after-free lewat alias, dan pembebasan teks non-heap menjadi
galat runtime yang jelas.

Pointer mentah dan daftar integer tersedia lewat `alok(n)`, `bebas(p)`,
`ptr_set(p, offset, nilai)`, `ptr_byte(p, offset)`, `daftar_baru()`,
`daftar_panjang(d)`, `daftar_dorong(d, nilai)`, `daftar_ambil(d, indeks)`,
`daftar_ubah(d, indeks, nilai)`, dan `daftar_bebas(d)`. Ukuran alokasi `alok`
dilacak runtime: `ptr_set`/`ptr_byte` menolak offset di luar batas dan pointer
yang sudah dibebaskan.

**Keputusan penanganan ABA.** Handle `teks`, `ptr`, dan `daftar_int` tetap
berupa alamat mentah agar kompatibel dengan FFI C dan literal string, dan
metadata runtime dikunci oleh alamat itu. Jika alamat yang sudah dibebaskan
didaur ulang oleh alokator untuk objek baru, alias/pointer/handle basi tidak
dapat dibedakan dari referensi sah ke objek baru tersebut: ia dapat "hidup
lagi" (ABA). Menutup ABA total tidak diambil pada milestone ini karena:

- karantina (menahan blok bebas agar tidak pernah dipakai ulang) membuat
  pemakaian memori tumbuh sebesar total alokasi yang pernah dibebaskan; pada
  server/loop panjang ini tidak terbatas, sedangkan karantina berbatas hanya
  menunda reuse dan tetap menyisakan jendela ABA;
- tag generasi menuntut representasi handle berubah (pointer+generasi atau
  tabel handle berindeks), yang merusak ABI `ptr`/`teks` dengan FFI dan literal
  string serta menambah indireksi/pemeriksaan pada setiap akses.

Karena itu runtime hanya menjamin penolakan use-after-free/double-free selama
alamat belum dipakai ulang. `test-ffi.sh`, `test-builtins.sh`, dan
`test-daftar.sh` menguji baik penolakan sebelum reuse maupun perilaku alias ABA
setelah reuse tanpa sanitizer (quarantine ASan dapat menyembunyikan reuse).

FFI: `sertakan "header.h";` menambahkan include C dan `ekstern fungsi`
mendeklarasikan fungsi C dengan tipe Alir (misalnya `ptr` untuk buffer mentah).

## Build dan tes

```bash
make selfhost        # gcc compiler.c -> selfhost/build/alir-standalone
make selfhost-test   # standalone corpus + type checks
```

Suite lengkap dijalankan dari `selfhost/`:

```bash
./test.sh            # v0.1 + fixpoint compiler.c byte-identik
./test-v02.sh        # 18 program v0.2, stage0 vs alir-compiler vs expected
./test-modules.sh    # impor: basic, nested, siklus, nama ganda
./test-arith.sh      # overflow, bagi/modulo nol, INT64_MIN, urutan aritmetika
./test-eval-order.sh # urutan evaluasi operand/argumen (kedua compiler, O0..O3)
./test-m4.sh         # batas array, byte_teks, tulis_arr, baca_file
./test-builtins.sh   # rentang tulis_byte/keluar (0..255), nama reserved, keamanan teks
./test-ffi.sh        # FFI pointer, sign-extension, validasi header sertakan
./test-daftar.sh     # daftar_int, pertumbuhan, batas, double-free, type confusion
./test-soundness.sh  # 34 uji soundness interval/bounds-check elision, kedua compiler
./test-types.sh      # 298 cek tipe, arity, struct/enum/nested array/initializer
./test-capacity.sh   # batas kapasitas kedua compiler yang berbeda
./test-standalone.sh # tree tanpa stage0.c/JS: fixpoint + korpus penuh
./test-sanitize.sh   # compiler + program di bawah ASan/UBSan
```

Jalankan semuanya sekaligus dengan `make test-all` (dan `make test-sanitize`).
Bandingkan performa dengan C/Rust/Go memakai `make bench`.

`test-v02.sh` mengompilasi setiap contoh dengan kedua compiler, membangun
hasilnya dengan `-Werror`, menjalankan keduanya, lalu membandingkan stdout
dengan `.expected`. `test-standalone.sh` membuktikan build standalone tidak
memerlukan `stage0.c` atau JavaScript.

`make test` menjalankan tes transpiler JavaScript lama; itu bukan suite
compiler v0.2.

## Rilis

Rilis terbaru: **v0.2.8**. Versi ada di `VERSION`. Paket rilis (compiler +
`Makefile` + contoh + lisensi) dibuat dengan:

```bash
./dist.sh      # -> dist/alir-<versi>.tar.gz
```

## Struktur repo

| Path | Isi |
|---|---|
| `bootstrap.c`, `bootstrap.flow` | compiler/demo pipeline v0.1 |
| `transpiler.js`, `transpiler.test.js` | transpiler JavaScript lama |
| `selfhost/stage0.c` | bootstrap C untuk membangun compiler v0.2 |
| `selfhost/compiler.alir` | compiler v0.2 yang ditulis dalam Alir |
| `selfhost/compiler.c` | artefak bootstrap mandiri, dihasilkan compiler sendiri |
| `selfhost/examples/v02/` | 18 program uji v0.2 + expected |
| `selfhost/DESIGN.md` | desain tipe, codegen, dan milestone |
| `selfhost/README.md` | detail compiler, tes, dan batasan |
| `stdlib/` | cikal bakal pustaka standar (`teks.alir`, `json.alir`) dan suite uji |
| `examples/http-server/` | contoh HTTP/1.1 server & REST API dengan FFI C + stress test |

## Tindak lanjut review (P1–P8)

Dua putaran review setelah rilis v0.2.8 ditindaklanjuti di commit `940fb53`
(P1–P5) dan `3b684d7` (P6–P8):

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

## Batasan

- Target keluaran C; GCC tetap diperlukan untuk membangun program hasil.
- Keluaran C memakai ekstensi GNU: GNU statement expression `({ ... })` untuk
  variabel sementara urutan evaluasi (dihasilkan kedua compiler) dan
  `__attribute__((...))` di runtime hasil generate. Target kompilasi
  memerlukan frontend yang kompatibel GCC/Clang (GCC/Clang dengan `-std=c11`
  masih menerima ekstensi ini); compiler C strict ISO tanpa ekstensi GNU belum
  didukung.
- `stage0.c` hanya jalur development/regenerasi dan bootstrap awal, bukan
  syarat build normal, dan tidak ditujukan untuk mengompilasi kode tak
  tepercaya (sebagian diagnostik masih dapat mengutip token input; pesan error
  impor tidak mengutip path impor). Pada jalur sukses `stage0` membebaskan
  seluruh alokasi lexer/parser/AST/output; jalur error keluar lewat `die()` dan
  diserahkan ke OS.
- Array hanya `int[N]` dan `Struct[N]`; belum ada slice atau array
  multidimensi.
- Belum ada pattern matching atau payload enum.
- Modul hanya berupa `impor` tingkat atas (tanpa namespace, alias, atau
  impor bersyarat); belum ada generics, trait, atau closure. Pustaka standar
  baru mencakup `stdlib/teks.alir` dan `stdlib/json.alir` di atas heap string
  (`bebas_teks` masih dikelola manual oleh pemanggil).
- Pemeriksaan indeks array dan overflow aritmetika dilakukan saat runtime;
  indeks konstan di luar batas ditolak saat compile. Rekursi tetap dibatasi
  stack proses, bukan sandbox. Mode `--fast` mematikan pemeriksaan runtime
  tersebut secara eksplisit; jaminan checked hanya berlaku pada mode default.
- Batas kapasitas kedua compiler belum seragam: `compiler.alir` menolak fungsi
  ke-513 (`too many functions`, maksimum 512) sedangkan `stage0` menerimanya;
  `stage0` menolak 2048 variabel lokal (tabel `Checker` 2048 entri,
  `too many variables`; 2047 diterima) sedangkan `compiler.alir` menerimanya
  hingga tabel simbol 8192 entri; `compiler.alir` menolak ekspresi datar 128
  suku dan seterusnya (`expression too complex`, maksimum 127 suku; batas
  kapasitas buffer per-level juga ada) sedangkan `stage0` menerimanya; dan
  `stage0` menolak rantai `selain jika` 300 cabang (`block nesting too deep`,
  batas kedalaman checker 128) sedangkan `compiler.alir` menerimanya. Keduanya
  tetap membatasi kedalaman ekspresi bersarang 256. Perbedaan ini berasal dari
  dua implementasi parser/checker/codegen terpisah dengan tabel statis
  berbeda; setiap perubahan kapasitas atau semantik harus diterapkan dan diuji
  di kedua compiler (biaya perawatan ganda). Perbedaan dan batasnya
  didokumentasikan di `selfhost/README.md`/`selfhost/DESIGN.md` dan dikunci
  oleh `selfhost/test-capacity.sh`.
- Baru diuji di Linux/GCC; platform dan compiler C lain belum diverifikasi.
