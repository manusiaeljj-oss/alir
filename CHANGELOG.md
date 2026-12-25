# Changelog Alir

Format mengikuti urutan terbaru di atas. Perubahan setelah rilis terbaru
dikumpulkan di bagian "Belum dirilis" sampai rilis berikutnya dibuat.

## v3.7.1 - 2026-12-25

Rilis tambalan: **tidak ada fitur bahasa baru dan tidak ada perubahan perilaku
program valid**; korpus emas v3.5.0/v3.6.0/v3.7.0 tetap identik. Fokus:
build yang benar-benar hijau di GCC/Clang/Ubuntu (dan Alpine sebagai
peringatan), gerbang rilis mekanis, pengurangan kelas bug teks runtime /
masukan panjang / perbedaan stage-1 vs kanonik. ADR 0016 **diterima**;
ADR 0009/0017/0018 tetap **diusulkan**. `jalankan` tetap tidak ada.

### Diperbaiki (PR #16–#19 dan temuan tambalan)

- PR #16: `_POSIX_C_SOURCE 200809L` sebelum include pertama agar `pwrite`
  terdeklarasi di glibc `-std=c11 -Werror` (sudah masuk garis v3.6.0).
- PR #17/#18: helper `ffi_fparse`/`ffi_fcall`/`ffi_ffmt`, `ffi_coll*`,
  `ffi_coll_append/read/pb_write`, `env_read`, `envptr_null` ditandai
  `__attribute__((used)) static` agar stage-1 GCC `-O2` tidak membuangnya
  (link gagal). `alir_f_pred` dipecah menjadi satu pernyataan per baris
  (`-Wmisleading-indentation`) di header dan `rt_text.flow`; jalur panic
  memeriksa indeks `alir_srcfiles` terhadap ukuran array (`-Warray-bounds`);
  `examples/alir-desain/reference.c` bebas warning stringop/indentasi;
  `skills/install.sh` bersih shellcheck (`CDPATH=''`).
- PR #19: `baris_sumber_file` (diagnostik source map) menyalin baris >256 byte
  ke `cli_tmp[256]` tanpa batas (SIGSEGV stage-1 / panic kanonik); kini
  memotong langsung dari `rawsrc`; tes negatif `14_long_line_diag`.
- Fase 2: `cli_mod_diag` (diagnostik tabrakan/visibilitas modul) menyalin
  snippet baris >256 byte ke `cli_tmp[256]` — global-buffer-overflow ASan
  (`cli_tmp` 2048 B) dan panic `indeks`/`teks_dari_arr di luar batas` pada
  kanonik/stage-1; kini memakai `rawsrc` dengan batas 300 byte. Diagnostik
  snippet mengganti byte NUL dengan `?` agar stage-1 (seed `fputs`) dan
  kanonik (byte-panjang) identik. `--kompat-v02` menolak `impor` berjalur
  >8192 byte sebelum membaca `cli_pbuf` di luar batas.
- CI: `trap_check.py` dipaksa memakai `cc` palsu lewat `CC` eksplisit agar
  tidak mewarisi `CC=clang` matriks dan meninggalkan `.o` saat SIGINT.

### Fase 0 — Baseline dan inventaris

- `v3/bench/BASELINE-v3.7.1.md`: commit `20ad8b2`, status seluruh job CI
  `main`, akar masalah Alpine (`ld: cannot find -lubsan`), baseline gate lokal
  Clang 21.1.8, metrics 13238 LOC / `compiler.c` 1765479 B / stage-1 844856 B;
  pesan panic overflow float sudah `overflow aritmetika` (bukan "... int").

### Fase 1 — Sanitizer sadar lingkungan (Alpine/musl)

- `v3/tests/lib/sanitizer.sh` mem-probe kompilasi+taut `int main(){return 0;}`
  dengan flag `-fsanitize` yang sama; runtime tidak tersedia mencetak
  `SKIP (runtime sanitizer tidak tersedia: ...)` dan keluar 77.
- Ringkasan harness kini `v3 harness: N lulus, M dilewati, F gagal`;
  `expected-count` mengunci `N+M`; `ALIR_REQUIRE_SANITIZERS=1` mengubah skip
  menjadi gagal dan dipasang di job Ubuntu CI (`v3`, `v3-compilers`,
  `dist-smoke`). Alpine melewati `bitops.sh`/`float_core.sh`/`float_math.sh`
  dengan 3 skip (bukan 3 gagal) dan `dist-smoke-alpine` hijau.
- `bitops.sh`, `float_core.sh`, `float_math.sh`, `sanitize.sh` memakai helper;
  `v3/tests/lib/test-sanitizer.sh` menguji cabang skip/wajib/tersedia;
  `v3/docs/harness.md` ditambahkan; `sanitize.sh` juga sadar runtime ASan/UBSan.

### Fase 2 — Pengerasan masukan dan differential compiler

- Korpus masukan buruk statis `v3/tests/robust/` (20 kasus, manifest
  `cases.tsv`, 3 mode `--run`/`--emit-c`/`--typecheck`): baris 300/4096/1 MiB,
  identifier 100.000 byte, literal teks 1 MiB, 10^4 kurung/blok bersarang,
  berkas kosong/komentar/CRLF/CR murni, byte NUL, UTF-8 invalid/BOM, berkas
  tepat 8 MiB dan 8 MiB+1, siklus impor, jalur impor >8192 byte, diagnostik
  modul baris panjang, source map baris panjang. Root >8 MiB memakai kode
  keluar 2 sesuai ADR 0004 (root tidak terbaca); kasus lain keluar 1 dengan
  diagnostik.
- `v3/tests/diff_compiler.py`: differential stage-1 vs kanonik pada
  `programs/*.alir`, `frontend/neg/*.alir`, korpus robust (3 mode), dan mutasi
  (kode keluar, stdout, stderr setelah normalisasi path) — 114 kasus statis
  0 beda (termasuk regresi `--kompat-v02` jalur impor panjang).
- `make -C v3 test-fuzz` menjalankan differential compiler + fuzz mutasi
  multi-seed (`FUZZ_SEEDS`, default `1 2 3 4 5`); CI PR `FUZZ_DIFF_N=60`,
  `FUZZ_MUT_N=60` per seed (300 mutasi, 0 gagal), nightly tetap lebih besar.
- `v3/tests/sanitize.sh` membangun stage-1 (`build/compiler.c`) **dan**
  kanonik (`v3/compiler.c`) dengan ASan/UBSan lalu menjalankan korpus robust
  pada keduanya; bersih tanpa laporan sanitizer.
- `v3/compiler.c` diregenerasi fixpoint; LOC efektif 13249, `compiler.c`
  1766815 B, stage-1 844968 B (dalam batas keras ADR 0015); harness 220 cek.

### Fase 3 — Penjaga teks runtime dan simbol toolchain

- ADR 0019: memilih opsi (B) untuk v3.7.1 — duplikasi teks runtime
  dipertahankan dan dijaga `v3/tests/rt-sync.py` (`RF_TXT_*` ==
  `alir_float_rt.h`+`alir_float_wrap.c`, `CL_HDR_*` == `alir_coll_rt.h`,
  `CL_WRP_*` == `alir_coll_wrap.c`, setelah decode escape Alir); opsi (A)
  generate dari header dicatat untuk v3.8.
- `v3/tests/toolchain-symbols.sh`: membangun stage-1 dengan GCC dan Clang
  `-O2 -Werror` dan memeriksa `nm` memuat sembilan simbol
  `ffi_coll*`/`ffi_fcall`/`ffi_fparse`/`ffi_ffmt`/`env_read`/`envptr_null`.
- `v3/docs/compiler-warnings.md`: aturan helper `static` ber-label asm wajib
  `__attribute__((used))` dan satu baris satu pernyataan di C tertanam.
- `v3/tests/sanitize.sh`: kompiler kanonik dibangun dengan `-O0` (kompilasi
  ASan jauh lebih cepat untuk fungsi generated besar) dan batas stack proses
  dinaikkan (`ulimit -s 65536`) khusus korpus robust ber-ASan/UBSan.

### Fase 4 — Gerbang rilis mekanis dan penutupan

- `scripts/release-gate.sh <versi>` menolak kecuali working tree bersih,
  `HEAD == origin/main`, VERSION/CHANGELOG/README konsisten, semua job wajib
  di `.github/required-jobs.txt` pada HEAD `success` (Alpine ditandai
  `opsional:`), dan `make -C v3 all check docs-check release-check` hijau pada
  build bersih; skrip tidak membuat tag, hanya mencetak `SIAP TAG`.
- `RELEASING.md` diperbarui dengan prosedur dan definisi selesai;
  `.github/required-jobs.txt` ditambahkan; `v3/Makefile` menambah target
  `release-check`, `test-rt-sync`, `test-toolchain`.
- ADR 0016 **diterima** dengan data final v3.7.1 (tanpa revisi batas keras);
  `v3/bench/RESULTS-v3.7.1.md`, `VERSION=3.7.1`, `MIGRATION.md`,
  `ROADMAP.md`, spec/README, `ALIR_VERSION` contoh dan header STL
  `alir-desain` diperbarui ke 3.7.1.
- Verifikasi rilis: fixpoint GCC/Clang `-O0`/`-O2`, harness 220 cek,
  sanitizer GCC/Clang bersih (SKIP=0 di Ubuntu), fuzz multi-seed, korpus
  robust & differential 0 beda, korpus emas identik, `dist-smoke` hijau,
  Alpine hijau dengan 3 skip; tarball `dist/alir-3.7.1.tar.gz` (SHA-256 di
  catatan rilis GitHub), tag `v3.7.1` + GitHub Release.

## v3.7.0 - 2026-12-25

Rilis v3.7.0 menambahkan koleksi native `daftar_int`/`daftar_float`, perakit
byte/teks `perakit`, builtin lingkungan `ambil_env`/`ada_file`, pustaka JSON
baru di `lib/json/`, dan `alir-desain` tahap 2 (masukan JSON, `bangun-stl`
biner, volume/ketertutupan mesh). Program v3.6.0 yang valid tetap berperilaku
sama; mode `--kompat-v02` mempertahankan dialek seed dan menolak tipe/builtin
baru. `jalankan` tidak disertakan di rilis ini. ADR 0009/0016/0017/0018
berstatus **diusulkan** sampai diterima reviewer.

### Fase 0 — ADR, anggaran, dan CI
- ADR 0009 final untuk `daftar_int`/`daftar_float` (handle generasi 39/24
  bit, buffer di luar arena, `ndaftar` pada `AlirMark`, panic `handle-basi`
  kode 9), ADR 0016 anggaran v3.7.0, ADR 0017 `perakit`, ADR 0018
  `ambil_env`/`ada_file` dan penundaan `jalankan`.
- Matriks CI `v3-compilers` GCC/Clang × `-O0`/`-O2` (`fail-fast: false`) dan
  smoke test Alpine/musl non-gating; `v3/bench/RESULTS-v3.7.0.md` disiapkan.

### Fase 1 — `daftar_int`/`daftar_float` native
- Tipe `daftar_int`/`daftar_float` dan builtin `daftar_baru`, `daftar_dorong`,
  `daftar_ambil`, `daftar_ubah`, `daftar_panjang`, `daftar_bebas`, varian
  `daftar_f_*`; handle generasi mencegah ABA setelah `daftar_bebas`/rewind;
  slot dan buffer di luar arena; pertumbuhan 4→8→…→256 lalu `cap+cap/4+192`.
- Runtime bersama `v3/src/alir_coll_rt.h` + wrapper C dan FFI interpreter;
  `AlirMark.ndaftar`, rewind membebaskan buffer dan memaafkan slot ≥ mark;
  `--mem-stats` ditambah `daftar=`/`daftar_bytes=`; `reclaimed_bytes`
  menghitung buffer koleksi; batas memori memeriksa pertumbuhan sebelum
  `realloc`.
- Escape/rewind mengikuti aturan `teks`; `--explain-memory`, `--no-opt`,
  `--no-unboxed`, `--no-frame-rewind`, `--poison-rewind` identik interp==C.

### Fase 2 — `perakit` byte/teks
- Tipe `perakit` dan builtin `pb_baru`, `pb_tambah_teks`, `pb_tambah_int`,
  `pb_tambah_float`, `pb_tambah_byte`, `pb_panjang`, `pb_ke_teks`,
  `pb_tulis_file`, `pb_bebas`; kapasitas awal 64 byte, format fixed 0..17
  digit, panic `rentang`/`argumen`/`handle-basi` sesuai ADR 0017.
- Benchmark 10^6 `daftar_dorong` int/float dan perakit 1 MiB/16 MiB linear;
  hasil di `v3/bench/RESULTS-v3.7.0.md`.

### Fase 3 — Lingkungan `ambil_env`/`ada_file`
- `ambil_env(nama,a,kapasitas) -> int` (array tetap/slice, tanpa penulisan
  parsial, nilai kosong 0, gagal -1) dan `ada_file(path) -> int` (1/0/-1)
  dengan validasi jalur/nama ≤8192 byte dan semantik `getenv`/`access` POSIX.
- Satu semantik di interpreter (FFI internal) dan backend C (varian `_val`/
  `_slice`/`_tabel`); compiler kanonik memakai helper internal `env_read`/
  `access`; differential termasuk `--no-unboxed` dan modul impor.

### Fase 4 — Pustaka JSON baru `lib/json/`
- `lib/json/json.alir`: emit `json_pb_*`/`json_escape`/`json_teks` di atas
  `perakit`; tokenizer datar `json_token` (stride 3: jenis, awal, akhir) di
  atas `daftar_int`; validator `json_valid`/`json_valid_objek`, aksesor
  `json_cari_kunci`/`json_array_ke`/`json_token_*`, decode string/Unicode,
  serta pembungkus kompatibilitas API lama (`HasilJsonTeks`, `json_ambil_*`).
- Uji `lib/json/test.sh` (interp==C, lima mode, escape/Unicode, invalid JSON,
  array 200 item) dan larangan `teks_gabung` di implementasi; `v3/stdlib/`
  lama dipertahankan.

### Fase 5 — `alir-desain` tahap 2
- `examples/alir-desain/ukur.alir`: masukan JSON (`benda`/`objek` array atau
  akar array, alias dimensi `a/b/c`, `x/y/z`, `dimensi`, `r`/`jari_jari`,
  `t`/`tinggi`, kerapatan global/per benda), perintah/argumen `bangun-stl`,
  mesh terindeks kotak/bola/silinder, volume bertanda, pemeriksaan
  ketertutupan edge, penulis STL biner float32, dan keluaran `mesh` di JSON.
- `examples/alir-desain/reference.c` diperluas untuk JSON + mesh/STL;
  fixture bertambah 6 (JSON dasar/array/galat/skema + STL JSON/baris) menjadi
  16; `skills/desain-3d/` diperbarui.

### Fase 6 — Rilis dan verifikasi
- `VERSION=3.7.0`; `compiler.alir`/`alir --versi` 3.7.0; `compiler.c`
  kanonik diregenerasi dan fixpoint; korpus compat ditambah kasus v3.6.0.
- LOC efektif 13.240, `compiler.c` 1.765.582 B, stage-1 844.008 B,
  bootstrap ~300 ms, self-host ~673 ms; harness 215 cek; tarball
  `dist/alir-3.7.0.tar.gz`, tag `v3.7.0`, dan GitHub Release.
- Diperbaiki: build stage-1 GCC `-O1/-O2` kini menandai helper FFI
  `__attribute__((used))` agar tidak dibuang tautan.


## v3.6.0 - 2026-12-24

Rilis bahasa dan alat offline: tipe `float` IEEE-754 binary64, matematika
deterministik tanpa `libm`, cetak/parse float, konversi bit f32/f64, kebijakan
kompatibilitas/penguncian versi, dan contoh penerimaan `examples/alir-desain/`
dengan skill desain 3D. Semantik program v3.5.0 yang valid tidak berubah;
interpreter referensi tetap menjadi oracle. Fase 4 `daftar_int` native (ADR
0009) tidak dikerjakan; ADR 0009 tetap diusulkan untuk v3.7.

### Fase 0 — ADR dan penelusuran
- ADR 0012 (float), 0013 (matematika/format/bit), 0014 (kompatibilitas/versi),
  dan 0015 (revisi budget v3.6.0) ditulis dari kode: `interp.flow`/seed tidak
  punya float, `ekstern` seed hanya int/ptr dan memaksa balikan int32, lexer
  memakai `.` untuk field, nama builtin baru mengikuti §6, panic code dan
  perilaku `unchecked` dicatat.
- Keputusan utama float: representasi pola bit binary64 di register int64,
  satu inti C untuk interpreter (FFI) dan backend C; literal diparse dengan
  `strtod` locale C; tanpa pelipatan konstanta float; target x86-64 SSE2/
  aarch64; tanpa `libm`/`-lm` (implementasi matematika sendiri) karena gate
  tautan compiler tidak memakai `-lm`.

### Fase 1 — Tipe `float` inti
- Token `K_FLOAT`, node `N_FLOAT`, tipe `T_FLOAT`; literal wajib digit di
  kedua sisi titik atau eksponen (`1.5`, `2e-3`, `0.25`; `1.`/`.5`/`1e`
  ditolak), `_` di antara digit, overflow literal `E2020`; `-0.0`
  dipertahankan, underflow subnormal diizinkan.
- IR `O_FADD/FSUB/FMUL/FDIV/FNEG`, perbandingan float memakai opcode
  perbandingan dengan operand `T_FLOAT`; verifier memeriksa tipe; optimizer
  tidak melipat float dan menganggap interval float tak diketahui.
- Runtime C `alir_float_rt.h` + `alir_float_wrap.c`: operasi terperiksa
  (`bagi-nol` untuk `/0.0`, `overflow` untuk hasil non-hingga, `rentang` untuk
  `ke_int` di luar `[-2^63,2^63)`), `unchecked` manual tanpa UB, helper FFI
  `ffi_fcall/fparse/ffmt` untuk interpreter, header disertakan stage-1 dengan
  `-I.` dan ditanam di prelude runtime kanonik.
- `ke_float`, `ke_int`, `float_bit`, `float_dari_bit`, `f32_bit`,
  `f32_dari_bit`; float di struct/array/slice/nilai C/tabel/frame watermark.
- Tes `v3/tests/float_core.sh`: grid 12 nilai tepi × operator × optimizer
  hidup/mati bit-demi-bit vs Python/acuan, panic, literal, unchecked UBSan,
  storage/`--no-unboxed`/frame; `native/lexer.alir` ikut mengenali float;
  fuzz differential diperluas dengan float; `tests/sanitize.sh` memakai
  `float-divide-by-zero`/`float-cast-overflow` dan program `float_core`.

### Fase 2 — Matematika, cetak/parse, konversi bit
- Builtin `akar`, `mutlak`, `lantai`, `langit`, `potong`, `min_f`, `maks_f`,
  `sisa`, `sin`, `cos`, `atan2`, `eksp`, `log`, `pangkat`, `float_cetak`,
  `float_cetak_tetap`, `float_valid`, `float_dari_teks` (plus konversi bit
  Fase 1). `akar` memakai `fsqrt`/`sqrtsd`; transendental memakai reduksi
  argumen + polinomial deterministik; `float_cetak` memilih presisi `%g`
  1..17 pertama yang round-trip; `float_cetak_tetap` digit 0..17; parse
  menolak integer polos/NaN/Inf/hex dan menerima `_`; `-0.0` dicetak `-0.0`;
  tanpa `setlocale`.
- Runtime C generik `alir_bi_float_op`/`alir_bi_fmath`; interpreter memakai
  `ffi_fcall`/`ffi_ffmt`/`ffi_fparse`; `unchecked` menghasilkan NaN/Inf bit
  deterministik, `ke_int` menjepit, `float_dari_teks` invalid tetap panic.
- Tes `v3/tests/float_math.sh`: vektor emas cetak/parse, round-trip 10^5
  nilai acak bit-demi-bit (interpreter dan C), 100+ vektor matematika/f32 vs
  Python, batas `FLT_MAX`/subnormal, `LC_ALL=de_DE.UTF-8`, panic domain/
  format/parse/bit, unchecked UBSan; program `float_math` masuk daftar
  harness/sanitizer.

### Fase 3 — Kompatibilitas dan penguncian versi
- `alir --versi`/`alir-v3 --versi` mencetak `alir 3.6.0`.
- `ALIR_VERSION` di `v3/alir`: sama = sunyi; lebih lama = peringatan stderr
  lalu lanjut; lebih baru/rusak = galat kode keluar 2; berlaku untuk
  `build`/`run` (`--interp` juga)/`test`; tanpa berkas = tanpa pemeriksaan.
- Korpus emas `v3/tests/compat/` (6 kasus v3.5.0: aritmetika, bitop,
  struct/nilai, string, stdin, panic) + `run.sh`; wajib identik
  stdout/stderr/kode keluar di interpreter dan C.
- `scripts/naik-versi-check.sh [--lama BIN] [--baru BIN] proyek`: build +
  run + test dengan dua compiler, bandingkan keluaran, keluar bukan nol bila
  berbeda; `v3/tests/version.sh` menguji pin/versi/corpus/skrip.
- ADR 0015 merevisi budget dengan data (LOC 13.020, stage-1 816.264 B):
  batas keras LOC 15.000 (target 14.000), stage-1 1 MiB (target 900 KiB);
  `metrics_check.py` memakai batas baru.

### Fase 4 — Contoh penerimaan `alir-desain`
- `examples/alir-desain/ukur.alir` + pembungkus `examples/alir-desain/ukur`:
  masukan baris `kotak`, `bola`, `silinder`, `bahan` (kerapatan/nama;
  default 1.0 g/cm³); keluaran JSON satu baris `ok:true` dengan `benda[]`
  (`jenis`, `volume`, `massa_g`, `kotak_pembatas`) dan `total`, atau
  `ok:false` dengan kode galat tetap (`masukan-terlalu-besar`, `tanpa-benda`,
  `jenis-tidak-dikenal`, `argumen-jumlah`, `angka-tidak-valid`,
  `nilai-tidak-valid`, `bahan-tidak-valid`), `baris`, dan `saran`; angka
  dicetak 6 desimal via `float_cetak_tetap`.
- Fixture `examples/alir-desain/fixtures/` (10 kasus) + `reference.c`
  (acuan C) + `test.sh`: interpreter == C == acuan == fixture; pembungkus
  CLI diuji.
- Benchmark `bench_grid.alir` (grid 128³, jari-jari 1): median 73 ms
  (73/73/74), volume `4.192871`, galat relatif `0,000974` (<1e-2),
  `--mem-stats` `obj=0 cell=0 sbyte=87 sinfo=14 rewind=1
  reclaimed_bytes=254`; rincian di `v3/bench/RESULTS-v3.6.0.md`.
- `skills/desain-3d/` (`SKILL.md` + `references/` format, kode galat, contoh
  benda) dan `skills/install.sh` (deteksi opencode/Claude Code,
  `--proyek`/`--global`, `--dry-run`, `--hapus`, `--agen`, idempoten, menolak
  menimpa direktori tanpa penanda); `skills/test-install.sh` lulus dengan
  HOME sementara; verifikasi manual `opencode v2.6.1` dipasang di
  `.opencode/skills/desain-3d` (sesi agen penuh tidak dijalankan; pengukuran
  opsional 10 tugas tidak diklaim).

### Fase 5 — Rilis dan verifikasi
- `VERSION=3.6.0`; `CHANGELOG.md`, `MIGRATION.md`, `README.md`, `ROADMAP.md`,
  `v3/README.md`, `v3/docs/spec.md` (float, literal, operator, builtin,
  panic, optimizer, determinisme/`libm`, runtime, versi), dan
  `v3/bench/RESULTS-v3.6.0.md`; ADR 0012/0013/0014/0015 berstatus diterima.
- Gate: `make -C v3 all check test test-sanitize test-fuzz` hijau; harness
  **212 lulus**; lexer-native **121 berkas identik**; `test-fuzz-long`,
  `docs-check`, `release-check` hijau; C kanonik lolos
  `-std=c11 -O2 -Wall -Wextra -Werror` GCC dan Clang.
- Metrics final: LOC efektif **13.020** (≤15.000), `v3/compiler.c`
  **1.690.177 B** (≤3 MiB), stage-1 stripped **816.264 B** (≤1 MiB),
  bootstrap seed ~238 ms, self-host ~642 ms.
- Paket `dist/alir-3.6.0.tar.gz`; tag `v3.6.0` + GitHub Release.
- Menggabungkan perbaikan PR #16: `cg_head` mendefinisikan
  `_POSIX_C_SOURCE 200809L` sebelum `#include` pertama agar `pwrite`
  terdeklarasi di glibc `-std=c11 -Werror`; `v3/compiler.c` kanonik
  diregenerasi (+67 B dari basis v3.5.0).

## v3.5.0 - 2026-12-24

Rilis bahasa dan alat offline: operator bit, I/O mentah, dan uji penerimaan
tokenizer BPE. Tidak ada perubahan perilaku pada program v3.4.0 yang valid;
interpreter referensi tetap. Fase 4 (`daftar_int` native, ADR 0009) opsional
dan **tidak dikerjakan**; ADR 0009 tetap berstatus diusulkan untuk rilis
berikutnya.

### Fase 0 — ADR dan perapian spec
- ADR 0010 (operator bit) dan ADR 0011 (builtin I/O) ditulis dengan keputusan,
  alternatif yang ditolak, tabel semantik tepi, dan rencana tes; keduanya
  diimplementasikan dan berstatus diterima di rilis ini. Tanda sumber
  **[S]**, **[I]**, **[S+I]** dipakai.
- `spec.md` tidak lagi memiliki dua bagian `## 13`: EBNF §13, representasi
  runtime §14, modul native §15, memori frame-aman §16.

### Fase 1 — Operator bit (ADR 0010)
- Token/operator baru: `& | ^ ~ << >> >>>` dengan aturan token terpanjang.
  Hanya `int` → `int`, tanpa konversi implisit. Presedensi:
  `||`, `&&`, `== !=`, `< <= > >=`, `|`, `^`, `&`, geser, `+ - +% -%`,
  `* / % *%`, unary `- ! -% ~`, postfix. `& | ^` lebih ketat dari
  perbandingan; mencampur operator bit berbeda atau merantai geser tanpa
  kurung adalah galat kompilasi (`E2012`/`E2013`).
- Cacah geser `0..63`; di luar itu panic `rentang`. Di dalam `unchecked`,
  cek dimatikan dan hasil memakai `n & 63` sehingga C tetap bebas UB. `~a`
  memakai komplemen `uint64_t`, bukan `-a-1`; `>>` memakai rumus aritmetik
  tanpa UB; `>>>` logis.
- IR baru `O_BAND/BOR/BXOR/BNOT/SHL/SHR/USHR` dan `O_CHK_SHIFT`; verifier
  memeriksa tipe dan bukti elisi (pk=9); `--explain-checks` mengenali
  `chk_shift`; interpreter memakai helper bit identik.
- Optimizer: folding bit/geser/`~`, interval `x & m`/`x & 255` → `[0,m]`,
  `x >>> k` non-negatif untuk `k >= 1`, `x >> k` menyusutkan rentang,
  `~x` memetakan `[-hi-1,-lo-1]` dua komplemen, `x << k` hanya menyempit
  bila tanpa-bungkus terbukti; `chk_shift` dielisi dengan bukti `0..63`.
- Tes: `tests/programs/bitops.alir`, `tests/bitops.sh` (grid nilai tepi ×
  cacah valid/tidak, interpreter vs C opt/no-opt, panic, UBSan
  `-fsanitize=undefined,shift`, presedensi, `alir fmt`, bukti
  `buf[i & 255]` menghapus `chk_bounds`); `fuzz_diff.py` diperluas dengan
  operator bit. `native/lexer.alir` ikut mengenali token baru.

### Fase 2 — Builtin I/O (ADR 0011)
- `baca_stdin(a, kapasitas) -> int`: baca biner fd 0 sampai EOF/kapasitas,
  bacaan pendek dan `EINTR` diulang, stdin kosong = 0, masukan > kapasitas
  = -1, kapasitas > panjang array/slice = -1, fd 0 dikonsumsi; tanpa
  `isatty`/terjemahan baris baru; batas 8 MiB.
- `tulis_file(path, a, mulai, panjang) -> int`: create-or-truncate, ulang
  tulis pendek, byte elemen dinormalkan `v % 256`, kembalikan `panjang` atau
  -1. Validasi jalur (≤8192, tanpa NUL) dan irisan **sebelum** membuka/
  memotong berkas; `panjang=0` membuat/mengosongkan berkas; kegagalan tulis
  di tengah dapat meninggalkan berkas parsial (tanpa atomik/`--sandbox-dir`).
- Runtime C menyediakan varian `_val`, `_slice`, dan tabel untuk kedua
  builtin; prelude menyertakan `<unistd.h>/<fcntl.h>/<errno.h>` dan memakai
  `read`/`open`/`write`/`close` POSIX. Interpreter referensi memakai FFI
  internal yang sama (deklarasi `ekstern` dibuang di `--kompat-v02`; helper
  runtime kompat memetakan `alok/bebas/ptr_*/read/open/pwrite/close`).
- Harness `v3/tests/io/` + `tests/io.sh`: stdin kosong/tepat/kapasitas+1,
  kapasitas > array, pipa vs berkas vs `<&-`, jalur tidak ada/direktori/
  direktori tak bisa ditulis, jalur >8192/NUL, `panjang=0`, irisan di luar
  rentang, perlindungan berkas fixture, byte keluaran; interpreter vs C
  (val/slice/tabel `--no-unboxed`). Spec menyatakan klaim keselamatan I/O
  secara jujur (batas memori terbukti, kegagalan = -1, determinisme
  bersyarat input identik).

### Fase 3 — Uji penerimaan `alir-token` (BPE byte-level)
- `examples/alir-token/main.alir`: pelatih/encoder/decoder mengikuti
  `minbpe.BasicTokenizer` (byte 0..255, merge 256+i, tie-break kemunculan
  pertama, encode merge berindeks terendah, decode pohon merge). Memakai
  array tetap + operator bit + `baca_file`/`tulis_file`; tanpa `daftar_int`
  native. Pasangan disimpan di array rapat `kiri * vocab + kanan`.
- Fixture `corpus.txt`, `holdout.txt`, `corpus.model`, `corpus.ids`,
  `holdout.ids` dihasilkan `reference/gen_reference.py` memakai minbpe asli
  (MIT; fallback setara disertakan). Model, id encode korpus/holdout, dan
  decode round-trip byte-identik; interpreter == C; `alir run` dan
  `--interp` lulus (`examples/alir-token/test.sh`).
- Benchmark (vocab 384 = 128 merge): 1 MB via `main.alir` **3.129,8 ms**
  (median 3), `cell=2547456` (≈19,4 MiB); 10 MB via `bench10.alir`
  (`train2`, dua berkas 5 MB) **31.152,5 ms** (1 run), `cell=15155648`
  (≈115,6 MiB). Batas array dan analisis kompleksitas `O(T×M)` dicatat di
  `v3/bench/RESULTS-v3.5.0.md`.

### Fase 4 — `daftar_int` native (opsional, tidak dikerjakan)
- ADR 0009 tetap **diusulkan**; tidak ada perubahan `daftar_int` native di
  v3.5.0. `alir-token` memakai array tetap. `smap_*` tetap menunggu ADR 0009.

### Fase 5 — Rilis dan verifikasi
- `spec.md` memperbarui operator bit, presedensi/kurung, `baca_stdin`/
  `tulis_file`, `unchecked`, `chk_shift`, EBNF, dan runtime; `MIGRATION.md`,
  `README.md`, `ROADMAP.md`, `v3/README.md` diperbarui.
- Gate: `make -C v3 all check test test-sanitize test-fuzz` hijau; harness
  **202 lulus**; lexer-native 113 berkas identik; `make -C v3 test-fuzz-long`
  dan `make release-check` hijau; C kanonik dikompilasi dengan `-Werror` oleh
  GCC/Clang (di perangkat ini `cc`/clang).
- Metrics final: LOC efektif **12.324** (≤13.000), `v3/compiler.c`
  **1.470.467 B** (≤3 MiB; string runtime C dipadatkan agar stage-1 muat),
  stage-1 stripped **654.608 B** (batas keras ≤640 KiB), bootstrap seed
  ~165 ms, self-host ~488 ms.
- Paket `dist/alir-3.5.0.tar.gz`.

## v3.4.0 - 2026-12-23

Rilis performa compiler dan persiapan dogfooding: optimizer lebih cepat,
lexer/akses data dirapikan, output C lebih kecil, runtime startup/teks
dioptimasi, tabel simbol memakai indeks hash, dan `galat.flow` diport ke
native. Tidak ada perubahan semantik bahasa inti; interpreter referensi
tidak diubah.

### Fase 0 — baseline, profil, `--opt-stats`, docs-check lintas mesin
- `make -C v3 profile` membangun `compiler.c` dengan `-pg` (fallback
  instrumentasi bila toolchain tidak mendukung) dan mencetak top-N fungsi
  dengan nama Alir + waktu per fase.
- `--opt-stats` mencetak per fungsi: jumlah blok, passes, iterasi fixpoint,
  `opt_merge` berubah/sama.
- `docs-check`/`metrics_check`: LOC, ukuran `compiler.c`, jumlah cek harness
  dicek persis; ukuran binary stage-1 dan waktu hanya dicek terhadap batas
  keras ADR 0004 (bisa hijau di perangkat/CI berbeda).
- CI v3 menjalankan `make -C v3 docs-check`; `spec.md` menjelaskan `rewind=`.
- Baseline v3.3.0 dan metode ukur dicatat di `v3/bench/RESULTS-v3.4.0.md`.

### Fase 1 — optimizer
- Fakta perbandingan `cmp` memakai epoch + versi operan (ABA aman dalam
  analisis), copy propagation memakai versi/epoch, tabel konstanta memakai
  epoch, fixpoint memakai blok kotor (dirty), batas interval dimuat malas,
  replay melewati propagasi, dan indeks merge/load inkremental.
- Optimizer turun dari 332,8 ms ke 115,5 ms (34,7%; target ≤60%) pada
  pengukuran berpasangan; golden `--emit-c`/`--explain-checks` korpus 0
  byte berbeda.

### Fase 2 — lexer dan akses data
- `lpeek` dihapus/di-inline; `lex_token`, `slice_is`, `slice_eq` meng-cache
  `c.src`; loop membaca byte sekali per karakter; `nx2` tak terpakai dihapus.
- Akses baris `ir_ins` dihitung sekali per instruksi di optimizer;
  `cli_ebuf` dipindah sebelum `rawsrc` agar startup tidak menyalin ulang
  array besar (hemat ~40 ms; limit/semantik tetap).
- `--tokens` turun 131,5 → 69,8 ms (53,1%; target lexer ≤70%); golden C
  byte-identik; investigasi 162 `alir_str_concat` (98 salin non-append,
  ~5,1 MB) dicatat.

### Fase 3 — ukuran output C dan runtime
- `cg_lit_tok`/`cg_emit_cstr`: printable ASCII apa adanya kecuali `"`, `\`,
  `?` (trigraf), byte lain octal 3 digit. `v3/compiler.c` turun
  1.520.865 → 1.355.828 B lanjutan (total -9,7% vs v3.3.0).
- `alir_obj_new` melewati inisialisasi anak untuk array skalar;
  `alir_str_concat` memakai alias O(1) saat `h1`/`h2` kontigu (menghapus
  salinan berulang `cli_append_range`).
- Test `v3/tests/programs/byte_roundtrip.alir` untuk seluruh 256 byte
  (NUL, 0x80–0xff, `??/`, kutip, backslash, kontrol sebelum `a`/`0`).

### Fase 4 — tabel simbol (karena typecheck >15%)
- Indeks hash nama sederhana (bucket + rantai baris `daftar_int`, tanpa
  pustaka) untuk `find_fn`, `find_struct`, `find_enum`, `sem_lookup`;
  `vfind_fnrow` memakai peta langsung fidx→baris IR dengan fallback scan.
- Typecheck - parse = 130,2 ms dari emit 473,6 ms (27,5% pada data akhir),
  sehingga fase ini dikerjakan; urutan/ galat tidak berubah.
- `--emit-c` final 473,6 ms vs baseline 769,0 ms = 61,6% (target ≤65%).

### Fase 5 — persiapan `daftar_int` native dan dogfooding
- ADR 0009 (status diusulkan): `daftar_int` native — generation counter +
  jaminan statis handle tidak lolos frame, kepemilikan buffer saat growth 2x,
  kapasitas/`alir_cells` + panic `indeks` 70 lewat `alir_chk_bounds`,
  kompatibilitas ADR 0008, dan data pemicu opsi 2 ADR 0007.
- `v3/native/galat.alir` mem-port `galat_byte` (`tulis_galat`, byte NUL
  dipertahankan) tanpa FFI `write`; `smap_*` menunggu `daftar_int` native.
- Pengukuran native vs `--kompat-v02` pada modul native dicatat di ADR 0009
  (lexer ~1,05x lebih lambat pada runtime, galat driver ~0,73x pada 50.000
  panggilan).

### Verifikasi
- `make -C v3 all check` fixpoint 3-stage; harness 197 lulus; lexer-native
  102 berkas identik; sanitizer dan fuzz bersih; `make release-check` lulus.
- Metrik: LOC efektif 11.482, `v3/compiler.c` 1.355.818 B, stage-1 stripped
  622.752 B (batas keras ≤640 KiB), bootstrap seed 180 ms, self-host 516 ms.
- Paket `dist/alir-3.4.0.tar.gz`.

## v3.3.0 - 2026-12-22

Rilis ini menghapus flag usang `--kompat-modul` dan menambahkan frame
watermark arena untuk program native v3, tanpa mengubah interpreter referensi
maupun semantik bahasa inti.

### Fase 3 v3.3 — benchmark dan rilis
- Benchmark baru `v3/bench/loop_fungsi_teks.alir` dan
  `v3/bench/loop_fungsi_bersarang.alir`, plus `baseline_kosong.alir`.
  `v3/bench/flat_check.py` memverifikasi `sbyte`/`sinfo` datar N=1.000 vs
  N=100.000 (<10%) dan lulus `ALIR_MEM_LIMIT_BYTES=1048576`; `v3/bench/run.py`
  mengurai format `--mem-stats` baru.
- Hasil di `v3/bench/RESULTS-v3.3.0.md`: `panggil_teks_kecil` turun dari
  sbyte=12.000.068/sinfo=4.000.008 ke sbyte=80/sinfo=8; benchmark baru
  datar terhadap N dengan delta maxrss ≤ noise terhadap baseline.
- Batas didokumentasikan di `v3/docs/spec.md` dan `v3/README.md`: teks yang
  disimpan di frame top-level tetap menumpuk; pola server adalah loop
  top-level hanya memanggil handler berskala.
- `VERSION=3.3.0`, `MIGRATION.md`, `README.md`, `ROADMAP.md`,
  `v3/README.md`, dan paket `dist/alir-3.3.0.tar.gz` diperbarui.

### Fase 2 v3.3 — frame watermark arena (ADR 0008)
- Analisis statik frame-aman di call graph (escape global/parameter,
  `unchecked`, `ekstern`, callee tercemar, tipe kembalian); fungsi native
  frame-aman memasang `AlirMark` dan me-rewind `alir_objs`/`alir_cells`/
  `alir_sbytes`/`alir_sinfo` pada setiap jalur `kembali`.
- Kembalian `teks` yang dialokasikan di frame disalin, di-rewind, lalu
  dialokasikan ulang di frame pemanggil; literal teks dipanaskan sebelum
  watermark pertama. Jalur cepat append `teks_gabung` dipertahankan.
- Flag `--no-frame-rewind`, `--poison-rewind` (+ `ALIR_POISON_REWIND=1`),
  `--explain-memory` alasan frame, `--mem-stats` `rewind=`/
  `reclaimed_bytes=`. Mode `--kompat-v02` tetap tanpa rewind.
- Fixture `v3/tests/frame/` untuk escape global, propagasi callee, rekursi,
  kembali dini bersarang, kembalian teks (param/literal/gabung), pemanggilan
  bersarang `g(f(x), f(y))`, panic, tulis parameter, dan `unchecked`.
  Differential tiga arah interpreter vs C `--no-frame-rewind` vs C
  rewind+poison (0 mismatch), termasuk sanitizer dan fuzz.

### Fase 1 v3.3 — hapus `--kompat-modul`
- Flag usang `--kompat-modul` dihapus dari `v3/compiler.alir` dan teks bantuan;
  pemakaiannya kini ditolak sebagai opsi tidak dikenal (kode keluar 2).
- Harness modul menguji penolakan flag tersebut; suite modul native
  (`E4001`–`E4003`, alias `sebagai`, source map lintas berkas) tetap lulus.
- Dokumentasi (`v3/README.md`, `v3/docs/spec.md`, `MIGRATION.md`) menjelaskan
  migrasi modul ke `publik`/alias; `v3/compiler.c` kanonik diregenerasi.

## v3.2.0 - 2026-12-22

Rilis yang membereskan temuan review v3.1.0 dan memulai dogfooding. Rincian
status per temuan ada di `v3/docs/review-v3.1.md`.

### Fase 1 — integritas rilis
- `dist.sh` kini memuat seluruh pohon yang dirujuk dokumen/Makefile/CI
  (`v3/bench`, `v3/tests`, `selfhost`, `stdlib`, `examples`, `legacy`,
  `release`, `.github`, `Makefile`, `RELEASING.md`, dll). `BASELINE-v3.0.1.md`
  dan `RESULTS-v3.1.0.md` sama-sama ada di tarball.
- `make dist-check` mengekstrak tarball ke direktori kosong, memeriksa path
  dokumen, lalu menjalankan `make -C v3 all check test` dan `bench` smoke
  dari tarball. `make release-check` menjalankan version-check, docs-check,
  dist-check, dan seluruh gerbang. Langkah rilis di `RELEASING.md`.

### Fase 2 — kebersihan build dan CI
- Generator memakai `ALIR_UNUSED` untuk helper/fungsi/variabel yang sah tak
  dipakai; tidak ada lagi flag `-w`. Semua C hasil v3 dan `v3/compiler.c`
  kanonik bersih `-Wall -Wextra -Werror` (gcc & clang). Supresi hanya untuk
  seed v0.2 beku/stage-1 seed dan tercatat di `v3/docs/compiler-warnings.md`.
- Fuzz dipisah: `test-fuzz` cepat lokal vs `test-fuzz-long` (N/seed), seed
  dicetak, kegagalan menyimpan artefak seed+kasus dan perintah reproduksi.
  CI memakai seed=`run_number` di PR, nightly panjang, artefak diunggah, dan
  matriks gcc/clang.
- `v3/alir` mendaftarkan berkas sementara dengan `trap EXIT/INT/TERM`;
  `tests/trap_check.py` menguji SIGINT dan memastikan TMPDIR kosong.

### Fase 3 — dokumentasi jujur dan metrics
- `make -C v3 metrics` mencetak LOC efektif, ukuran `compiler.c`, binary
  stage-1, waktu seed-bootstrap/self-host. `make docs-check` memeriksa angka
  README terhadap metrics, daftar ADR terhadap direktori, path, dan versi.
- README ditulis ulang dengan bagian "Status dan batas": jaminan aman hanya
  untuk program pengguna di luar `unchecked`; compiler sendiri masih dialek
  v0.x/`--kompat-v02`/`daftar_int`.
- ADR 0004 direvisi dan disetujui 2026-12-22: LOC ≤13.000/≤12.000, binary
  stage-1 ≤640/600 KiB, dengan rincian LOC per berkas dan pertumbuhan
  v3.0.0→v3.1.0 (8.837→9.818).

### Fase 4 — sistem modul native (ADR 0006)
- Namespace per berkas untuk modul impor; root tidak di-mangle agar program
  satu-berkas stabil. `publik` ditegakkan (E4001 dengan saran
  `tambahkan publik di <berkas>:<baris>`), nama tak ada = E4003, tabrakan
  impor tanpa alias = E4002 di titik impor.
- Alias `sebagai A` hanya membuka `A.nama`; impor tanpa alias memasukkan nama
  publik ke ruang nama bila tidak bertabrakan. Siklus/dedup/limit tetap;
  impor bersarang ditolak parser (E2008).
- Source map ekspansi: diagnostik, panic runtime (baris/kolom), dan
  `--explain-checks` menunjuk berkas+baris asli modul. `--kompat-modul` usang
  mempertahankan perilaku lama; `--kompat-v02` tidak berubah.
- Stdlib `teks.alir`/`json.alir` memakai `publik` pada API; migrasi di
  `MIGRATION.md`. Fuzz diperluas dengan program multi-modul.

### Fase 5 — dogfooding tahap pertama (ADR 0007)
- `v3/native/lexer.alir`: lexer native v3 aman (~300 LOC, tanpa `daftar_int`,
  FFI, atau ptr). Differential terhadap `alir-v3 --tokens` untuk 92 berkas
  korpus (tests, stdlib, selfhost/examples), termasuk kasus galat lexer:
  0 mismatch (`make -C v3 test-lexer-native`).
- `--tokens` kini membaca berkas akar apa adanya agar format token native
  identik, termasuk berkas yang mengandung `impor`.
- ADR 0007 mencatat celah bahasa (daftar_int, FFI `write`), opsi pengganti,
  urutan port 11 modul ~10.861 LOC, dan pengukuran: lexer native ~0,027 dtk
  vs compiler `--tokens` ~0,020 dtk pada `compiler.alir` (62.662 byte,
  14.427 token), ~0,75x; array `int[1048576]` jatuh ke tabel 8 MiB dan
  streaming buffer dicatat sebagai prasyarat port berikutnya.

### Bootstrap
- Seed v0.2 beku dibatasi output C 1 MiB per bagian; karena sumber compiler
  tumbuh melewati batas itu, stage-1 dari seed dibangun dengan `seed --fast`
  (didokumentasikan di ADR 0002/0007). `v3/compiler.c` kanonik tetap C penuh
  yang dihasilkan mode `--kompat-v02`, dan fixpoint byte-identik OK.

## v3.1.0 - 2026-12-21

Rilis nilai agregat: backend C native merepresentasikan array/struktur kecil
sebagai nilai C asli (stack/statis) alih-alih handle ke tabel global. Tidak
ada perubahan semantik/sintaks bahasa; interpreter referensi dan `selfhost/`
tidak diubah. `--kompat-v02` dan `--no-unboxed` tetap memakai tabel lama.

### Fase 0 — alat ukur
- Flag `--mem-stats` menanamkan `ALIR_STATS` dan mencetak puncak
  `obj/cell/sbyte/sinfo` runtime ke stderr (deterministik, nol overhead saat
  mati). Batas memori runtime opsional lewat `ALIR_MEM_LIMIT_BYTES` (alias
  `ALIR_RUNTIME_LIMIT_BYTES`); melewati batas = panic `alokasi` kode 70.
- `v3/bench/` berisi `gabung_loop`, `panggil_teks_kecil`,
  `panggil_array_lokal`, `array_isi_jumlah`, `struct_loop`, `fib40` dan
  target `make -C v3 bench`; baseline v3.0.1 di
  `v3/bench/BASELINE-v3.0.1.md`.

### Fase 1 — `alir run` lewat C
- `alir run` mengompilasi ke C dengan `cc` ke berkas sementara, menjalankan
  dengan `argv[0]`/argumen/stdin/kode keluar/format panic yang sama seperti
  jalur interpreter, dan fallback ke interpreter bila `cc` tidak ada.
  `--interp` memaksa interpreter; `alir-v3 berkas.alir` tetap interpreter
  referensi yang lambat dan boros memori.

### Fase 2–5 — nilai C
- ADR 0005 mendokumentasikan bukti satu-pemilik IR, inventaris op/builtin,
  slice `AlirSlice{handle,len,ptr}`, global statis, ABI parameter/return,
  ambang, rekursi dalam, `unchecked`, dan split native/kompat.
- Array skalar `int/bool/enum/teks` lokal/global, struct flat, lalu agregat
  bersarang (struct dalam struct, array dalam struct, array of struct, array
  multidimensi) menjadi nilai C datar `AlirVec<slot>`. Salinan assignment/
  parameter/return memakai `memcpy`; field/elemen memakai offset slot;
  initializer nol tetap nol.
- Ambang: struct/agregat ber-agregat ≤4096 byte; array skalar langsung ≤8192
  byte (agar `int[1000]` tertutup); total nilai C per frame ≤16384 byte.
  Tipe yang lintas ambang/berbagi struktur dipaksa tabel agar representasi
  konsisten; `--explain-memory` melaporkan keputusan dan alasan per variabel/
  field.
- `--no-unboxed` tersedia untuk differential: seluruh program aktif harus
  menghasilkan keluaran identik dengan backend nilai C.

### Fase 6 dan pengujian
- `--explain-memory` melaporkan `nilai C (stack/statis)` atau `tabel` +
  alasan (mode, melewati ambang, total frame, lintas ambang/kesamaan).
- Harness v3: **174 lulus, 0 gagal**; differential interpreter vs C tetap 0
  mismatch. Fuzz differential diperluas dengan struct/array bersarang,
  salin/kirim/return. Sanitizer dan fuzzing lulus.
- Helper cek aritmetika memakai `__builtin_add/sub/mul_overflow` (semantik
  panic sama) agar target performa array tercapai.
- `v3/compiler.c` kanonik diregenerasi; fixpoint OK.

### Angka memori (perangkat referensi)
| Benchmark | v3.0.1 | v3.1.0 |
|---|---:|---:|
| `panggil_array_lokal` maxrss | ~137 MiB | ~15 MiB |
| `array_isi_jumlah` maxrss | ~160 MiB | ~15 MiB |
| `panggil_array_lokal` waktu | ~0,133 dtk | ~0,012 dtk |
| `array_isi_jumlah` waktu | ~0,196 dtk | ~0,031–0,042 dtk |
| `struct_loop` maxrss | ~14,7 MiB | ~15,1 MiB (proses dasar) |
| `fib40` | ~0,87 dtk | ~0,80 dtk |

Mode interpreter tetap lambat/boros (mis. 2 juta panggilan teks ~956 MiB
sebelum timeout); ini alasan `alir run` default memakai C.

## v3.0.1 - 2026-12-21

Patch memori untuk pembangunan `teks` di loop. Tidak ada perubahan semantik
bahasa, sintaks, builtin, atau interpreter referensi.

### Perbaikan runtime
- **`teks_gabung` linear untuk pola `s = teks_gabung(s, x)`.** Bila operand
  kiri berakhir tepat di puncak tabel byte runtime, byte operand kanan
  ditambahkan di tempat; entri `alir_sinfo` baru memakai start yang sama
  dengan panjang gabungan. Handle lama tetap valid karena setiap handle
  menyimpan panjangnya sendiri. Bila operand kiri bukan di puncak (mis.
  turunan lama setelah induk ditambah), jalur salin lama tetap dipakai.
- Aliasing aman: operand kanan dibaca lewat offset setelah `realloc`, jadi
  `s + s` dan turunan dari induk yang sama tidak memakai pointer basi.
  Panjang kosong, byte NUL, dan overflow panjang mengikuti jalur panic
  `alokasi` yang sudah ada. Append pada literal yang di-cache juga tidak
  mengubah nilai literal tersebut.
- Maxrss loop 20.000 gabung pada perangkat referensi turun dari ~194 MiB
  (198.924 KiB) menjadi ~4 MiB (3.792 KiB); loop 50.000 karakter juga linear.

### Pengujian
- Program regresi baru: `gabung_loop` (50.000 karakter), `gabung_alias`
  (induk/turunan dan `s + s`), `gabung_nul`, dan `gabung_kosong`.
- `v3/tests/run.sh` menambah cek maxrss loop 20.000 gabung (<40 MiB) dan
  `v3/tests/sanitize.sh` menjalankan program gabung baru.
- `v3/compiler.c` kanonik diregenerasi; fixpoint, differential, sanitizer,
  dan fuzzing tetap lulus.

## v3.0.0 - 2026-12-21

Rilis besar pertama **Alir v3.0**: bahasa sistem kecil yang aman secara
konstruksi, deterministik, dan self-hosted, dengan compiler inti di `v3/`
ditulis dalam dialek Alir v0.x dan dibangun dari seed v0.2 yang dibekukan.
Compiler v0.2 dan korpus regresinya tetap dipertahankan. Ringkasan semua
perubahan dan daftar wajib ganti dari v0.2.9 ke v3.0 ada di
[`MIGRATION.md`](MIGRATION.md).

### Perubahan repo/compiler v0.2 setelah v0.2.9 (termasuk dalam rilis ini)

### Compiler / build / tes
- **`stage0` dipensiunkan.** `stage0.c` (dulu di selfhost) dipindah ke `legacy/stage0/stage0.c`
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

### Bahasa dan compiler v3
- Tipe `int` checked 64-bit, `bool`, `teks` byte-panjang eksplisit, `kosong`,
  `struktur`, `enum`, array tetap `T[N]`, dan slice parameter `T[]`.
- Aritmetika checked (`overflow`, `bagi-nol`, `modulo-nol`, `INT64_MIN / -1`),
  wrapping eksplisit `+%`, `-%`, `*%`, `-%x`, serta semantik nilai untuk
  struktur/array/teks.
- `unchecked "alasan" { ... }` melepas pemeriksaan dengan alasan wajib dan
  pencatatan jumlah cek di `--explain-checks`.
- Pipeline: lexer+span -> parser/AST -> resolver/typechecker -> IR tiga-alamat
  -> verifier independen -> optimizer interval/bukti -> backend C11, ditambah
  interpreter referensi IR dan differential test.
- Optimizer: constant folding sadar overflow, copy propagation, analisis
  interval per blok, fakta cabang `&&`/`||`/`jika`/`selain`, pembuktian cek,
  dan `--explain-checks` / `--no-opt`.
- Batas resource ADR 0004 lengkap (`--limit nama=nilai` dan
  `ALIR_LIMIT_<NAMA>`), diagnostik `berkas:baris:kolom` + snippet + saran,
  panic terstruktur kode keluar 70.
- Impor pra-lex dengan dedup/siklus/batas, alias `sebagai` (`alias.nama`
  ditulis ulang ke `nama`), mode `--kompat-v02`, dan `tulis_galat` menulis
  byte NUL apa adanya.
- `v3/compiler.c` kanonik = hasil v3 compile `compiler.alir`; CI memeriksa
  `stage2.c == stage3.c == v3/compiler.c`.
- Visibilitas `publik` lintas-modul **belum ditegakkan** dan klaimnya sudah
  dibuang dari spesifikasi/README; `publik` hanya dekorasi.
- `alir migrate` diputuskan tidak dibuat: korpus v0.2 diterima lewat
  `--kompat-v02` dan lulus differential test.

### Tooling dan pengujian
- Subperintah `alir run`, `alir build`, `alir test`, `alir fmt` lewat
  `v3/alir` + manifest `alir.toml`.
- Port pustaka standar `stdlib/teks.alir` dan `stdlib/json.alir` ke
  `v3/stdlib/` (tanpa `bebas_teks`, arena runtime) beserta uji differential.
- Harness `v3/tests/run.sh`: frontend negatif, korpus v0.2 differential,
  panic, optimizer, `--explain-checks`, limit CLI/env, impor/alias, tooling,
  fuzzing deterministik, fixpoint kanonik.
- `v3/tests/sanitize.sh` (ASan/UBSan compiler + C hasil generate) dan
  `v3/tests/fuzz_diff.py` / `fuzz_compiler.py` terhubung ke target Make dan CI.
- Paket rilis `alir-3.0.0.tar.gz` memuat sumber v3, `v3/compiler.c`
  kanonik, seed v0.2, dokumen, dan tes.

### Catatan batas ADR 0004 (direvisi)
- Profiling: `--tokens` ~233 ms, `--typecheck` ~310 ms, `--no-opt --emit-c`
  ~430 ms, `--emit-c` ~727 ms; seed bootstrap ~166 ms; binary stage-1 `-O2`
  stripped ~430 KiB (`-Oz` ~265 KiB) untuk 8.837 LOC. Batas lama 256 KiB /
  100 ms @ `-O2` tidak realistis tanpa membuang fitur inti.
- Revisi tertulis di ADR 0004: LOC ≤10.000 (target 9.000), seed bootstrap
  ≤500 ms (target 300 ms), self-host kanonik ≤2.000 ms (target 1.000 ms),
  binary stage-1 `-O2` ≤512 KiB (target 450 KiB), `compiler.c` ≤3 MiB
  (target 2 MiB), fixpoint CI ≤60 dtk (target 20 dtk).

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
