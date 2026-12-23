# Spesifikasi Bahasa Alir v3.4

Status: **v3.4.0 (2026-12-23)**. v3.4 menambahkan pengukuran/profil
(`--opt-stats`, `make profile`), optimasi optimizer/lexer/akses data, output
C literal ringkas (octal/escape, tetap semantik byte sama), runtime yang lebih
hemat, indeks hash sema, dan port native `galat_byte` (ADR 0009 masih
usulan). Semantik bahasa inti tidak berubah; ADR 0005/0006/0008 merinci
representasi nilai C, modul, dan frame watermark.
Dokumen ini adalah sumber kebenaran untuk implementasi compiler `v3/`.

Keputusan arsitektur ada di `adr/`:
- `0001-model-memori-dan-error.md` — arena, kepemilikan, panic.
- `0002-bahasa-implementasi-dan-bootstrap.md` — compiler ditulis dalam Alir v0.x, seed `compiler.c`.
- `0003-ir-verifier-optimizer.md` — IR, verifier, bukti, `--explain-checks`.
- `0004-budget-dan-batas-resource.md` — budget kecil dan batas yang dapat dikonfigurasi.
- `0005-representasi-nilai-c.md` — nilai agregat C, slice, ambang, `--no-unboxed`.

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
- Literal teks: `"..."`; escape `\n \r \t \\ \" \0 \xHH`. NUL dan byte biner
  diperbolehkan karena panjang disimpan eksplisit.
- Operator dan tanda baca:
  `+ - * / % +% -% *% == != < <= > >= && || ! = += -= *= /= %=`
  `( ) { } [ ] , ; : -> .`
- Setiap token membawa lokasi `berkas:baris:kolom`.

## 3. Tipe

| Tipe | Arti |
|---|---|
| `int` | integer 64-bit bertanda, dua komplemen. |
| `bool` | `benar` / `salah`. |
| `teks` | untai byte immutable dengan panjang eksplisit. |
| `kosong` | tipe unit; hanya nilai balik fungsi. |
| `T[N]` | array tetap berukuran `N` (literal > 0, ≤ `1<<30`), tipe nilai. |
| `T[]` | slice `(ptr, panjang)`; hanya boleh tipe parameter fungsi. |
| `struktur Nama` | rekaman tipe nilai. |
| `enum Nama` | varian bernomor nol. |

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
- Tidak ada konversi implisit antar tipe (termasuk `int` ↔ `bool`).

## 4. Ekspresi

Prioritas dari longgar ke ketat: `||`, `&&`, `== !=`, `< <= > >=`,
`+ - +% -%`, `* / % *%`, unary `- ! -%`, lalu postfix (panggilan, indeks,
field).

- Aritmetika terperiksa: `a + b`, `a - b`, `a * b` panic `overflow` bila
  hasil tidak muat di `int`; `a / b` dan `a % b` panic `bagi-nol`/`modulo-nol`
  bila `b == 0`, dan `overflow` untuk `INT64_MIN / -1` serta `INT64_MIN % -1`.
  Pembagian memotong ke nol; tanda `%` mengikuti dividen (seperti C).
- Wrapping (dua komplemen, selalu terdefinisi): `+%`, `-%`, `*%`, `-%x`.
  Contoh: `9223372036854775807 +% 1 == -9223372036854775808`.
- `< <= > >=` hanya untuk `int`; hasil `bool`.
- `== !=` untuk `int`, `bool`, `teks` (perbandingan isi), dan enum bertipe
  sama.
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
| `argc()` | `() -> int` | jumlah argumen proses |
| `arg(i)` | `int -> teks` | argumen ke-`i`; di luar batas panic `argumen` |
| `keluar(kode)` | `int -> kosong` | keluar proses |

Pustaka standar port v3 tersedia di `v3/stdlib/teks.alir` dan
`v3/stdlib/json.alir` (API sama dengan `stdlib/` v0.2 tanpa `bebas_teks`;
dialokasikan di arena). `tulis_galat` menulis seluruh byte `teks`, termasuk
byte NUL, ke stderr.

Teks dinamis (dialokasikan di arena runtime, tanpa free manual):

| Builtin | Tipe |
|---|---|
| `alokasi_teks(n)` | `int -> teks` (isi byte nol) |
| `teks_salin(s)` | `teks -> teks` |
| `teks_gabung(a, b)` | `(teks, teks) -> teks` |
| `teks_dari_arr(a, mulai, panjang)` | `(int[], int, int) -> teks` |

`bebas_teks`, `alok`, `bebas`, `ptr_set`, `ptr_byte`, `daftar_*` (FFI/pointer
mentah v0.2) bukan bagian dari bahasa aman v3.1.

## 7. `unchecked`

`unchecked "alasan" { ... }` menonaktifkan pemeriksaan runtime (overflow, bagi
nol, batas indeks) di dalam blok. Alasan wajib berupa literal teks dan dicatat
di keluaran `--explain-checks` beserta lokasi dan jumlah cek yang dilepas.
Blok ini satu-satunya tempat program dapat memicu UB; optimizer tidak memberi
jaminan keamanan di dalamnya dan tidak mengubah cek di dalamnya. Pada v3.1,
indeks `unchecked` ke array nilai C menjadi akses pointer langsung; indeks di
luar batas dapat merusak stack C (bukan hanya tabel objek).

## 8. Panic runtime

```
alir panic [<kode>]: <pesan> (baris <N>, kolom <M>)
```

Kode: `overflow`, `bagi-nol`, `modulo-nol`, `indeks`, `rentang`, `argumen`,
`alokasi`, `panic`. Kode keluar proses: **70**. Tidak ada unwinding.

## 9. Optimizer dan justifikasi

Lihat ADR 0003. Ringkas: lowering selalu menghasilkan `chk_*`; verifier
memeriksa IR dan setiap `eliminated` wajib punya bukti interval; optimizer
melipat konstanta yang aman, copy propagation, analisis interval per-blok,
dan elisi cek berbukti; `--explain-checks` mencetak keputusan + bukti + blok
`unchecked`; `--no-opt` mempertahankan semua cek.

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
base_type := "int" | "bool" | "teks" | "kosong" | IDENT
array_suffix := "[" INT? "]"
state_decl:= "state" IDENT ":" type ("=" init)? ";"
init      := expr | "{" (init ("," init)*)? ","? "}"
stmt      := state_decl | "kembali" expr? ";" | "jika" ...
           | "selama" "(" expr ")" block | "henti" ";" | "lanjut" ";"
           | "unchecked" STRING block | block
           | lvalue assign_op expr ";" | expr ";"
block     := "{" stmt* "}"
```

## 13. Representasi runtime dan flag v3.1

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

## 14. Modul native (v3.2)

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

## 15. Memori frame-aman (frame watermark arena, v3.3)

Arena runtime bersifat append-only dan tanpa free manual. Sejak v3.3.0,
fungsi yang lolos analisis **frame-aman** memasang watermark `AlirMark {
nobj, ncell, nsbyte, nsinfo }` saat masuk dan mengembalikan keempat pointer
ke mark saat keluar (ADR 0008). Rewind tidak universal.

Fungsi F frame-aman bila semua berlaku:
1. F tidak menugaskan `teks` atau agregat berisi `teks`/berstatus tabel ke
   `state` tingkat-atas, field, atau elemennya.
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
deterministik. `--mem-stats` melaporkan `rewind=` dan `reclaimed_bytes=`;
`rewind=` menghitung jumlah pemanggilan `alir_arena_rewind` pada fungsi yang
memasang watermark (termasuk jalur yang tidak membebaskan byte), sedangkan
fungsi yang dilewati analisis kebutuhan alokasi tidak memasang watermark dan
tampak `rewind=0`. `reclaimed_bytes=` menghitung byte arena yang benar-benar
dipotong (byte sbyte/sinfo/cell/objek).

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
