# Migrasi Alir v0.2.9 → v3.0.0

Dokumen ini merangkum **semua yang diterapkan/diubah** pada rilis v3.0.0 dan
**apa yang wajib diganti** saat naik dari garis v0.2.9. Compiler v0.2 tetap
tersedia sebagai seed beku dan suite regresi; produksi baru memakai `v3/`.

## v3.7.0 → v3.7.1

Rilis tambalan v3.7.1 tidak menambah fitur bahasa dan tidak mengubah perilaku
program valid (korpus emas v3.5.0/v3.6.0/v3.7.0 tetap identik). Yang perlu
diketahui:

1. Diagnostik snippet sumber kini mengganti byte NUL dengan `?` agar keluaran
   stage-1 (seed) dan kompiler kanonik identik; baris panjang tidak lagi
   menyalin di luar buffer `cli_tmp` (ditemukan ASan pada diagnostik modul
   baris >256 byte).
2. Mode `--kompat-v02`: `impor` dengan jalur >8192 byte ditolak dengan
   `alir-v3: path impor terlalu panjang` (keluar 1) sebelum membaca buffer.
   Berkas root >8 MiB tetap menghasilkan diagnostik root tidak terbaca dengan
   kode keluar 2 sesuai ADR 0004; batas `--limit` lain tetap keluar 1.
3. Ringkasan harness kini `v3 harness: N lulus, M dilewati, F gagal` dan
   `expected-count` mengunci `N+M` (220). Tes sanitizer yang runtime-nya tidak
   tersedia (Alpine/musl tanpa `libubsan`) mencetak `SKIP (...)` dan dihitung
   sebagai `dilewati`; `ALIR_REQUIRE_SANITIZERS=1` menjadikannya gagal dan
   wajib dipakai di CI Ubuntu.
4. `make -C v3 test-fuzz` menjalankan differential stage-1 vs kanonik dan
   fuzz mutasi multi-seed (`FUZZ_SEEDS`, default `1 2 3 4 5`); korpus masukan
   buruk statis ada di `v3/tests/robust/`.
5. ADR 0016 berstatus **diterima**; ADR 0009/0017/0018 tetap **diusulkan**;
   ADR 0019 (opsi B, `rt-sync`) diterima untuk v3.7.1. `ALIR_VERSION` contoh
   dan header STL `alir-desain` diperbarui ke 3.7.1.

## v3.6.0 → v3.7.0

Rilis v3.7.0 menambah koleksi native, perakit, lingkungan, pustaka JSON baru,
dan `alir-desain` tahap 2; program v3.6.0 yang valid tetap sama dan
`--kompat-v02` tetap memakai dialek seed. Yang perlu diketahui:

1. Tipe baru `daftar_int` (native), `daftar_float`, dan `perakit`; builtin
   baru `daftar_baru`, `daftar_dorong`, `daftar_ambil`, `daftar_ubah`,
   `daftar_panjang`, `daftar_bebas`, `daftar_f_baru`, `daftar_f_dorong`,
   `daftar_f_ambil`, `daftar_f_ubah`, `daftar_f_panjang`, `daftar_f_bebas`,
   `pb_baru`, `pb_tambah_teks`, `pb_tambah_int`, `pb_tambah_float`,
   `pb_tambah_byte`, `pb_panjang`, `pb_ke_teks`, `pb_tulis_file`, `pb_bebas`,
   `ambil_env`, dan `ada_file`. Nama-nama ini kini dicadangkan; identifier
   pengguna yang bentrok harus diganti. Di `--kompat-v02`, `daftar_f_*`,
   `perakit`, `pb_*`, `ambil_env`, `ada_file` ditolak; `daftar_*` tetap
   berarti daftar v0.2.
2. Handle `daftar_*`/`perakit` memakai generasi: setelah `daftar_bebas`/
   `pb_bebas` atau rewind frame, handle lama panic `handle-basi` (kode 9,
   keluar 70), bukan menunjuk data baru. Indeks di luar panjang panic
   `indeks`. `pb_tambah_byte` di luar 0..255 panic `rentang`; digit
   `pb_tambah_float` di luar 0..17 panic `argumen`. `--mem-stats` kini
   mencetak kolom tambahan `daftar=` dan `daftar_bytes=` setelah
   `reclaimed_bytes=`; skrip yang mem-parse baris lama harus menyesuaikan.
3. `perakit`/daftar mengikuti aturan escape frame-aman seperti `teks`;
   `--explain-memory` melaporkan fungsi yang dimatikan. Buffer koleksi di
   luar arena dihitung terhadap `ALIR_MEM_LIMIT_BYTES`/
   `ALIR_RUNTIME_LIMIT_BYTES` dan dibebaskan rewind/free.
4. `ambil_env(nama,a,kapasitas)` menerima array/slice `int`; nilai kosong
   menghasilkan `0`, nama/nilai tidak valid atau kapasitas salah `-1`, dan
   tidak ada penulisan parsial. `ada_file(path)` mengembalikan 1/0/-1 dengan
   semantik `access(F_OK)`. `jalankan` **tidak** disertakan di v3.7.0.
5. Pustaka JSON baru ada di `lib/json/json.alir` (emit di atas `perakit`,
   tokenizer datar `json_token` berbasis `daftar_int`, parse/aksesor,
   kompatibilitas terbatas `HasilJsonTeks`/`HasilJsonInt`/`json_ambil_*`).
   `v3/stdlib/json.alir` dan `v3/stdlib/teks.alir` lama tidak dihapus dan
   tetap kompatibel; jangan mencampur nama publik keduanya dalam satu impor
   tanpa alias.
6. `examples/alir-desain/ukur.alir` kini menerima masukan JSON selain baris
   teks, mendukung perintah/argumen `bangun-stl <berkas>` (atau field JSON
   `bangun_stl`/`stl`) untuk menulis STL biner float32, dan menambahkan field
   `mesh` (`berkas`, `segitiga`, `volume`, `tertutup`) pada keluaran JSON bila
   STL diminta. Keluaran untuk masukan baris lama tanpa `bangun-stl` tetap
   byte-identik. `ALIR_VERSION` contoh diperbarui ke 3.7.0.
7. `lib/json/` dan `examples/alir-desain/` tidak dihitung ke LOC compiler;
   ADR 0009/0016/0017/0018 berstatus usulan hingga diterima reviewer.

## v3.5.0 → v3.6.0

Rilis v3.6.0 menambah `float` binary64, matematika/format/parse/konversi bit,
dan penguncian versi; semantik inti v3.5 tetap dan program valid lama tetap
berperilaku sama (dibuktikan korpus `v3/tests/compat/`). Yang perlu
diketahui:

1. Tipe baru `float` dan literal float (`1.5`, `2e-3`, `0.25`; digit wajib di
   kedua sisi titik atau eksponen, `1.`/`.5` ditolak, `_` di antara digit
   boleh). Tidak ada konversi implisit `int` ↔ `float`: gunakan `ke_float`
   dan `ke_int`. Literal yang meluap ditolak saat kompilasi (`E2020`).
2. Builtin baru: `ke_float`, `ke_int`, `float_bit`, `float_dari_bit`,
   `f32_bit`, `f32_dari_bit`, `akar`, `mutlak`, `lantai`, `langit`, `potong`,
   `min_f`, `maks_f`, `sisa`, `sin`, `cos`, `atan2`, `eksp`, `log`, `pangkat`,
   `float_cetak`, `float_cetak_tetap`, `float_valid`, `float_dari_teks`.
   Nama-nama ini kini dicadangkan untuk builtin; identifier pengguna yang
   bentrok harus diganti. Tidak ada flag `--kompat-*` baru (perubahan aditif);
   nama builtin baru adalah pengecualian yang dicatat di sini.
3. Aritmetika float: `+ - * /`, unary `-`, perbandingan; tidak ada `%`
   (gunakan `sisa`); `+= -= *= /=` berlaku untuk float, `%=` tidak.
   `/ 0.0` panic `bagi-nol`, hasil non-hingga panic `overflow`, `ke_int` di
   luar `[-2^63,2^63)` panic `rentang`, domain/format/parse/bit panic
   `argumen`; tidak ada kode panic baru. `-0.0` dipertahankan dan `-0.0 ==
   0.0` benar. `unchecked` mematikan cek float dengan hasil IEEE terdefinisi
   dan C bebas UB (pembagian nol manual, `ke_int` menjepit).
4. Matematika memakai implementasi sendiri di runtime (tanpa `libm`/`-lm`);
   transendental tidak dijamin correctly-rounded atau bit-identik dengan libm
   (toleransi 1e-12; `akar` hardware correctly-rounded di x86-64/aarch64).
   Target: binary64 IEEE, `-ffast-math`/x87 tidak didukung. C hasil generate
   berubah tekstual (prelude runtime float + helper, sebagian string runtime
   dipindah ke global); golden teks C v3.5 tidak berlaku.
5. Tooling: `alir --versi`/`alir-v3 --versi`; berkas `ALIR_VERSION` di akar
   proyek (atau direktori entri `alir run`) diperiksa oleh `alir
   build/run/test`: lebih lama → peringatan stderr, lebih baru/rusak → galat
   kode keluar 2, tanpa berkas → tidak diperiksa. Pemanggilan langsung
   `alir-v3 berkas.alir` tidak memeriksa `ALIR_VERSION`. Korpus emas
   `v3/tests/compat/` dan `scripts/naik-versi-check.sh` tersedia untuk
   mengunci perilaku antar rilis. Build stage-1 dari seed memakai `-I v3`
   (`sertakan "src/alir_float_rt.h"`); kompilasi `v3/compiler.c` kanonik
   tetap tanpa `-I`/`-lm`.
6. `examples/alir-desain/` (`ukur`, fixture, `reference.c`, `bench_grid.alir`)
   dan `skills/desain-3d/` + `skills/install.sh` adalah contoh/pemasang baru;
   bukan bagian bahasa. `daftar_int` native (ADR 0009) tetap diusulkan dan
   tidak diimplementasikan di v3.6.0; string builder ditunda ke v3.7.

## v3.4.0 → v3.5.0

Rilis v3.5.0 menambah operator bit, I/O mentah, dan uji penerimaan
`alir-token`; semantik inti v3.4 tetap dan interpreter referensi tidak
berubah. Yang perlu diketahui:

1. Token/operator baru `& | ^ ~ << >> >>>`. Program lama yang valid tidak
   berubah; karakter tersebut sebelumnya ditolak sebagai karakter tak dikenal
   (kecuali `&&`/`||` yang tetap token logika). `& | ^` lebih ketat dari
   `== !=`/relasional; mencampur `& | ^` berbeda atau merantai geser tanpa
   kurung kini galat kompilasi (`E2012`/`E2013`) — tambahkan kurung.
2. Geser `<< >> >>>` hanya untuk `int`, cacah wajib `0..63` (panic `rentang`
   di luar itu). Di `unchecked`, cacah dimatikan dan hasil memakai `n & 63`;
   `<<` tidak panic saat kehilangan bit/membalik tanda. Jangan pakai `<<`
   sebagai pengganti perkalian terperiksa.
3. Builtin baru `baca_stdin(a, kapasitas)` dan
   `tulis_file(path, a, mulai, panjang)`, tersedia untuk array `int[N]` dan
   slice `int[]` (backend C varian `_val`/`_slice`/tabel). `tulis_file`
   memvalidasi jalur (≤8192, tanpa NUL) dan irisan sebelum membuka/memotong
   berkas dan mengembalikan `-1` untuk permintaan tidak sah — berbeda dari
   `tulis_arr` yang panic `indeks`. Kegagalan tulis di tengah dapat
   meninggalkan berkas parsial; tidak ada jaminan atomik/`--sandbox-dir`.
   `baca_stdin` mengonsumsi stdin, biner, tanpa `isatty`; `/dev/stdin` tidak
   dipakai karena dapat mereset offset berkas reguler.
4. C hasil generate kini menyertakan `<unistd.h>`, `<fcntl.h>`, `<errno.h>`
   dan memakai I/O POSIX untuk dua builtin baru; target tetap C11 + libc
   POSIX (Linux/Android). `--explain-checks` mengenali `chk_shift`; golden
   teks C berubah lagi karena helper runtime baru dan pemadatan indentasi
   prelude C.
5. `examples/alir-token/` adalah contoh/uji penerimaan baru; `alir-token`
   memakai array tetap, bukan `daftar_int` native. ADR 0009 tetap
   **diusulkan**; tidak ada perubahan pada `daftar_int` native di rilis ini.
6. Nama FFI internal `alok`, `bebas`, `ptr_set`, `ptr_byte`, `read`, `open`,
   `pwrite`, `close` dikenali hanya di `--kompat-v02` untuk bootstrap/
   interpreter compiler; ini bukan bagian bahasa aman v3 dan jangan dipakai
   program pengguna baru.

## v3.3.0 → v3.4.0

Rilis ini berfokus pada performa compiler dan persiapan dogfooding; sintaks
dan semantik bahasa inti tidak berubah, dan interpreter referensi tetap.
Yang perlu diketahui:

1. Opsi baru `--opt-stats` (stderr) mencetak statistik optimizer per fungsi;
   `make -C v3 profile` mencetak top-N fungsi (nama Alir) + waktu per fase.
2. C hasil `--emit-c` berubah secara tekstual karena `cg_lit_tok`/
   `cg_emit_cstr` kini memakai octal 3 digit untuk byte non-printable dan
   meng-escape `?` (trigraf); perilaku byte tetap sama. Golden teks C v3.3
   tidak berlaku lagi; golden `--explain-checks` dan semantik tidak berubah.
3. Runtime hasil generate dioptimasi (`alir_obj_new` untuk array skalar,
   `alir_str_concat` alias kontigu O(1)); tidak ada perubahan API pengguna.
4. `v3/native/galat.alir` mem-port `galat_byte` (tanpa FFI `write`);
   `daftar_int` native masih berupa usulan di ADR 0009 (v3.5.0).
5. `docs-check` tidak lagi membandingkan ukuran binary/waktu antar mesin;
   metrik deterministik (LOC, ukuran `compiler.c`, jumlah cek) tetap persis.

## v3.2.0 → v3.3.0

Rilis v3.3.0 menghapus flag usang dan menambahkan frame watermark arena untuk
program native. Perubahan wajib di antarmuka CLI dan perilaku modul:

1. Flag usang `--kompat-modul` **dihapus**. Pemanggilan dengan flag itu kini
   gagal sebagai opsi tidak dikenal (kode keluar 2, pesan
   `opsi tidak dikenal: --kompat-modul`). Modul yang masih bergantung pada
   ekspansi teks lama harus dimigrasikan:
   - beri `publik` pada deklarasi yang dipakai lintas modul (akses non-publik
     = `E4001` dengan saran lokasi);
   - gunakan `impor "x" sebagai A;` lalu rujuk `A.nama` bila dua modul
     mengekspor nama publik sama (`E4002`), atau ganti nama yang bertabrakan;
   - baca `v3/docs/adr/0006-sistem-modul.md` untuk aturan namespace/alias.
   `--kompat-v02` tetap tersedia untuk korpus v0.2 dan bootstrap compiler.
2. Flag baru v3.3 untuk memori arena: `--no-frame-rewind`,
   `--poison-rewind`, serta keluaran `--mem-stats` yang menambah `rewind=` dan
   `reclaimed_bytes=`. `--explain-memory` kini juga melaporkan status frame
   watermark per fungsi.
3. Sumber yang valid tidak perlu diubah perilakunya: fungsi yang lolos
   analisis frame-aman hanya memakai rewind arena internal; jaminan memori
   interpreter referensi tidak berubah.

## v3.1.0 → v3.2.0

Ada perubahan perilaku modul yang wajib diperhatikan di mode native:

1. Tandai deklarasi yang dipakai lintas modul dengan `publik`.
2. Ganti akses `alias.nama` rahasia menjadi publik, atau tambahkan `publik`
   di definisi; akses non-publik kini `E4001` dengan saran lokasi.
3. Bila dua modul yang diimpor tanpa alias mengekspor nama publik sama (atau
   bertabrakan dengan deklarasi lokal), gunakan `impor "..." sebagai Alias`
   dan rujuk `Alias.nama`; error `E4002` muncul di titik impor.
4. Perbarui stdlib ke API `publik` v3.2 (sudah disediakan di
   `v3/stdlib/teks.alir` dan `v3/stdlib/json.alir`; API publik tidak berubah).
5. Untuk menjaga perilaku lama sementara, pakai `--kompat-modul` (usang,
   dihapus di v3.3). `--kompat-v02` tetap perilaku lama untuk korpus v0.2.
6. Diagnostik/panic/`--explain-checks` kini menunjuk berkas dan baris asli
   modul impor (tidak ada perubahan kode program yang diperlukan).

## v3.0.1 → v3.1.0: tidak ada perubahan wajib

v3.1.0 hanya mengubah representasi backend C untuk agregat (array/struktur)
di mode native. Sintaks, semantik, stdlib, dan kode sumber Alir yang valid
tidak perlu diubah. Yang perlu diketahui:

- `alir run` kini default mengompilasi ke C lalu menjalankan; gunakan
  `--interp` bila ingin interpreter referensi (lambat/boros memori).
- `--no-unboxed` memaksa backend tabel lama; `--explain-memory` menjelaskan
  keputusan nilai C vs tabel per variabel/field.
- `--mem-stats` dan `ALIR_MEM_LIMIT_BYTES` tersedia untuk mengukur/membatasi
  tabel runtime hasil generate.
- `--kompat-v02`, seed `selfhost/compiler.c`, dan interpreter referensi tetap
  seperti v3.0.1.

## 1. Wajib diganti (checklist upgrade)

### Compiler dan build
- **Ganti compiler produksi:** jangan memakai `selfhost/compiler.c` sebagai
  compiler utama. `selfhost/compiler.c` adalah **seed v0.2 beku** hanya untuk
  bootstrap stage-1. Compiler v3 kanonik adalah `v3/compiler.c` (hasil v3
  compile `v3/compiler.alir`):
  ```bash
  cc -std=c11 -O2 -w v3/compiler.c -o alir-v3
  # atau bootstrap penuh dari seed:
  make -C v3 all
  make -C v3 check     # stage2.c == stage3.c == v3/compiler.c
  ```
- **Ganti invokasi CLI lama:** perintah compiler v3 adalah
  `alir-v3 [run] [opsi] berkas.alir [-- arg...]`; mode `--emit-c`,
  `--run` (default), `--tokens`, `--parse`, `--typecheck`, `--dump-ir`,
  `--explain-checks`, `--no-opt`, `--limit`, `--kompat-v02`.
- **Ganti tooling projekt:** gunakan `v3/alir build|run|test|fmt` dengan
  manifest `alir.toml` (`nama`, `utama`, `uji`); hasil build ada di
  `build/<nama>`.
- **Ganti pipeline C:** C hasil `--emit-c` adalah C11 mandiri dengan runtime
  sendiri; kompilasi dengan `cc -std=c11 -O2 -w prog.c -o prog`.
- **Ganti gate budget CI** mengikuti revisi ADR 0004 (lihat §5). Batas lama
  binary 256 KiB / self-host 100 ms @ `-O2` tidak berlaku lagi.

### Bahasa dan semantik yang wajib disesuaikan
- **Kondisi `int` tidak lagi implisit:** `jika (x)`/`selama (x)` wajib
  `bool`; tulis `x != 0`, atau compile dengan `--kompat-v02` untuk korpus
  v0.2.
- **`--fast` dihapus:** ganti dengan blok eksplisit
  `unchecked "alasan" { ... }`. Alasan wajib (tidak boleh kosong), jumlah
  cek yang dilepas dicatat di `--explain-checks`; di luar blok itu semua
  overflow/bagi-nol/modulo-nol/indeks diperiksa dan panic terstruktur.
- **`bebas_teks` / free manual dihapus dari bahasa aman:** teks/agregat
  dialokasikan di arena runtime tanpa free. Di mode `--kompat-v02`,
  `bebas_teks` hanya no-op. Hapus pemanggilan free saat memakai v3 native.
- **Pointer/FFI mentah bukan bagian permukaan v3 aman:** `ptr`, `alok`,
  `bebas`, `ptr_set`, `ptr_byte`, `ekstern`, `sertakan` tidak dipakai kode
  pengguna v3 aman. `daftar_int`/`daftar_*` hanya tersedia di
  `--kompat-v02` (dipakai untuk bootstrap compiler). Gunakan array tetap
  `T[N]` dan slice parameter `T[]` untuk kode baru.
- **`teks ==` dan `teks !=` sah langsung** di v3 (perbandingan isi);
  `teks_eq` tetap ada untuk kompatibilitas.
- **Fungsi tanpa `->` bertipe `kosong`**; gunakan `kembali;` tanpa nilai.
  Fungsi non-`kosong` wajib menjamin `kembali` di semua jalur (statis).
- **Array/slice:** `T[N]` ukuran literal `1..1<<30`; `T[]` hanya parameter
  fungsi (read-only, tidak boleh disimpan/dikembalikan); argumen `T[N]`
  otomatis menjadi slice saat dikirim ke `T[]`. Struct boleh berisi field
  skalar, teks, enum, struct sebelumnya, array tetap; forward/self struct
  ditolak.
- **Literal dan index:** rentang `-9223372036854775808..9223372036854775807`
  (termasuk `-0x8000...`/`-0b100...`), `_` hanya di antara digit; indeks
  literal array/teks di luar batas ditolak saat compile (termasuk di
  `unchecked`).
- **Override wrapping eksplisit:** `+%`, `-%`, `*%`, `-%x` untuk aritmetika
  dua komplemen terdefinisi; operator biasa selalu checked.
- **Format error/panic baru:**
  - compile: `berkas:baris:kolom: error[KODE]: pesan` + snippet + baris
    `= saran: ...`, keluar **1**;
  - pemakaian CLI salah: keluar **2**;
  - galat internal compiler: keluar **3**;
  - panic runtime: `alir panic [<kode>]: <pesan> (baris N, kolom M)`,
    keluar **70** dengan kode `overflow`, `bagi-nol`, `modulo-nol`,
    `indeks`, `rentang`, `argumen`, `alokasi`, `panic`.
- **Impor:** `impor "path.alir";` relatif terhadap berkas pengimpor,
  dideduplikasi per path, siklus ditolak, impor hanya di tingkat atas
  (nested ditolak), batas `modul`/`total-sumber-bytes`. Bentuk
  `impor "path" sebagai alias;` menulis ulang akses `alias.nama` menjadi
  `nama`. **Visibilitas `publik` tidak ditegakkan**: `publik` hanya dekorasi
  dan seluruh deklarasi modul berbagi ruang nama; jangan andalkan pembatasan
  akses.
- **`alir migrate` tidak dibuat:** sintaks v0.2 tetap diterima lewat
  `--kompat-v02`; korpus v0.2 lulus differential test. Perbedaan sintaks
  yang disengaja cukup ditangani flag tersebut atau perubahan kecil di atas.

### Pustaka standar
- **Ganti `stdlib/teks.alir` dan `stdlib/json.alir` dengan port v3:**
  gunakan `v3/stdlib/teks.alir` dan `v3/stdlib/json.alir`. API tetap sama,
  tetapi seluruh `bebas_teks` dihapus (arena runtime) dan `json.alir`
  mengimpor `teks.alir` dari direktori `v3/stdlib/`. Perbarui path impor
  proyek Anda; hapus pemanggilan `bebas_teks` pada nilai hasil stdlib.

## 2. Semua yang diterapkan/diubah di v3.0.0

### Bahasa dan runtime
- Tipe `int`/`bool`/`teks`/`kosong`/`struktur`/`enum`/`T[N]`/`T[]`, teks
  byte-panjang eksplisit (termasuk NUL), semantik nilai untuk teks, array,
  struct, parameter, dan nilai balik.
- Aritmetika checked + wrapping eksplisit + pembagian/modulo C truncate
  toward zero; panic terstruktur kode keluar 70; semantik `tulis_galat`
  byte-penuh termasuk NUL.
- `unchecked` beralasan, pengecekan statis return, shadowing scope, enum
  varian unik, struktur tanpa rekursi/forward, initializer agregat
  posisional dengan zero-fill.
- `tulis_*`, `panjang`, `byte_teks`, `teks_eq`, `baca_file`, `argc/arg`,
  `keluar`, `alokasi_teks`, `teks_salin`, `teks_gabung`, `teks_dari_arr`;
  `daftar_int` dan `bebas_teks` hanya di `--kompat-v02`.

### Compiler v3 dan pipeline
- Lexer + span `berkas:baris:kolom`, parser AST, resolver/typechecker.
- IR tiga-alamat dengan register per fungsi, global, label, argumen flat;
  verifier independen memeriksa bentuk, def-use, tipe, target label, flag,
  dan syarat bukti interval.
- Optimizer: folding sadar overflow, copy propagation per blok, dataflow
  interval, fakta cabang `jika`/`selain`/`&&`/`||` dan loop (widen),
  elisi `chk_*` hanya dengan bukti valid; `--explain-checks` mencetak id,
  lokasi, keputusan, bukti `[lo,hi]`, `pk`, sumber, dan daftar `unchecked`;
  `--no-opt` mempertahankan semua cek.
- Interpreter referensi IR dan backend C11 dengan runtime arena/objek/slice/
  teks; differential test keduanya.
- Pre-lex import expander (komentar `//`/`/* */`/`#`, alias, dedup, siklus,
  batas), `--kompat-v02` untuk korpus v0.2.
- Batas resource ADR 0004 (11 limit, default sama):
  `input-bytes`, `total-sumber-bytes`, `token`, `kedalaman-ast`,
  `jumlah-fungsi`, `jumlah-global`, `jumlah-simbol-scope`, `instruksi-ir`,
  `output-bytes`, `modul`, `arena-bytes`; atur via `--limit nama=nilai`
  atau `ALIR_LIMIT_<NAMA>` (nama huruf besar, `-`→`_`). Melebihi limit =
  diagnostik kode keluar 1; berkas root tidak terbaca = kode keluar 2.
- Seed/kanonik: `selfhost/compiler.c` seed v0.2 beku; `v3/compiler.c`
  kanonik = hasil v3 compile `v3/compiler.alir`; CI memeriksa
  `stage2.c == stage3.c == v3/compiler.c` dan typecheck/run program uji.
- Tooling `v3/alir`: `build`, `run`, `test`, `fmt`, manifest `alir.toml`,
  `run` subperintah di compiler.

### Pengujian dan CI
- Harness `v3/tests/run.sh`: **137 cek lulus** — frontend negatif, korpus
  v0.2 differential, panic, optimizer/`--explain-checks`, batas CLI/env,
  impor/alias, stdlib, tooling, fuzzing deterministik, fixpoint kanonik.
- `v3/tests/sanitize.sh`: ASan+UBSan untuk compiler v3 dan C hasil generate.
- `v3/tests/fuzz_diff.py` + `fuzz_compiler.py`: fuzzing differential dan
  mutasi korpus; target Make `test-fuzz` dan job CI `v3`.
- Paket rilis `alir-3.0.0.tar.gz` memuat sumber v3, `v3/compiler.c`
  kanonik, seed v0.2, dokumen, stdlib v3, dan tes.

## 3. Bekas v0.2.9 yang tetap dipertahankan
- `selfhost/compiler.c`, `selfhost/compiler.alir`, `legacy/stage0/stage0.c`,
  `selfhost/examples/v02/` (18 program + expected), `stdlib/` v0.2, dan
  seluruh suite v0.2 tetap sebagai oracle/regresi; tidak diubah.
- Korpus v0.2 lulus di v3 dengan `--kompat-v02` (differential interpreter
  vs backend C, 0 mismatch).

## 4. Catatan batas/batasan v3.0.0
- Budget ADR 0004 sudah direvisi tertulis: LOC 8.837 (hard 10.000),
  `v3/compiler.c` 1.300.859 B (hard 3 MiB/target 2 MiB), binary stage-1
  `-O2` stripped 429.824 B (hard 512 KiB/target 450 KiB), seed bootstrap
  ~166 ms (hard 500 ms), self-host kanonik ~727 ms (hard 2.000 ms). Batas
  lama 256 KiB/100 ms @ `-O2` tidak tercapai dan bukan lagi gate CI.
- `publik` belum ditegakkan (klaim sudah dihapus dari spesifikasi).
- `alir fmt` merapikan indentasi spasi di luar string/komentar; formatter
  kanonik penuh belum ada. Build inkremental tetap non-goal.
