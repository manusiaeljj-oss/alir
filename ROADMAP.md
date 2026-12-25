# ROADMAP Alir

Status saat ini: rilis **v3.7.1** (tambalan pengerasan input, CI/sanitizer sadar lingkungan, differential compiler, penjaga teks runtime, gerbang rilis mekanis; lihat `CHANGELOG.md`).
Ringkasan migrasi v0.2.9 tetap ada di `MIGRATION.md`; garis v0.2 terakhir
bertag **v0.2.9**. Compiler v0.2 tetap self-hosting dan mandiri
(tidak butuh `stage0.c` atau JavaScript).

## Strategi cabang v3.0.0

- Garis v0.2 ditutup dengan tag `v0.2.9`; seed v0.2 (`selfhost/compiler.c`)
  dibekukan dan tidak diubah.
- Pengembangan v3 dilakukan di branch `v3`, lalu masuk `main` sebagai
  `v3.0.0` dengan `VERSION=3.0.0`, `v3/compiler.c` kanonik, tag `v3.0.0`,
  paket `dist/alir-3.0.0.tar.gz`, dan CHANGELOG/MIGRATION tersendiri.
- Utang yang masih terbuka pada v3.0.0: budget ADR 0004 sudah direvisi
  tertulis; penegakan visibilitas `publik` dibuang dari klaim (kata kunci
  hanya dekorasi); `alir migrate` tidak diperlukan karena `--kompat-v02`.

## Selesai

- v0.1 pipeline demo (`legacy/v0.1/bootstrap.c`, diarsipkan), v0.2 native subset.
- Self-hosting: `compiler.alir` mengompilasi dirinya, fixpoint byte-identik.
- Tipe statis `int` / `teks` / `bool` / struct / enum, arity, cek indeks.
- Cek runtime indeks, overflow, bagi/modulo nol (`--fast` mematikannya).
- Folding konstanta dan elisi cek indeks berbasis interval (`buf[i]`,
  `buf[i + 1]`, `buf[i * 2]`, `buf[i / 2]`, `buf[i % 3]`).
- Elisi cek indeks untuk loop menurun (`i > n`, `i >= n`) di kedua compiler;
  dijaga oleh syarat `0 <= lo` dan `hi < size`, jadi loop menurun yang mulai
  di luar batas tetap memakai `alir_idx`.
- Elisi cek overflow pada update counter loop (`i = i + 1` / `i = i - 1`) bila
  interval loop membuktikan hasilnya tetap dalam `int64`; arah update harus
  cocok dan `i <= INT64_MAX - 1` untuk loop menaik. Langkah selain satu dan
  variabel non-induksi tetap memakai `alir_addsub`.
- Batas eksplisit pada buffer internal compiler (token, output, prelude) dan
  pesan galat yang jelas untuk input terlalu besar, tidak lagi `index out of
  range` dari array internal.
- Benchmark `make bench` yang benar-benar jalan (Alir checked/fast, C, Rust, Go).
- Rust oracle (differential test) dan suite M4/arith/types/v0.2.
- `--fast`, `dist.sh`, paket rilis, CI GitHub Actions, sanitizer ASan+UBSan.
- Inisialisasi nol untuk variabel lokal (skalar & `int[N]`), batas `IV_LIMIT`
  pada analisis interval variabel, penolakan ukuran array `<= 0`, dan batas
  eksplisit `256` array di `compiler.alir` & `stage0.c`.
- Hardening keamanan runtime & compiler: guard pointer `NULL` pada
  `cetak_teks`/`tulis_teks`/`tulis_galat`/`panjang`/`baca_file`, penolakan
  NUL byte dan karakter non-printable di literal string, guard `INT64_MIN`
  di `outn`, serta batas kedalaman nesting blok (`128`) dan ekspresi (`256`).
- Heap string: builtin `alokasi_teks`, `teks_salin`, `teks_gabung`, dan
  `bebas_teks` (malloc/free dengan cek null, ukuran negatif, dan OOM) di
  kedua compiler, plus `teks_dari_arr` untuk membangun `teks` dari potongan
  array `int`.
- Modules/imports: `impor "lib.flow";` tingkat atas sebelum deklarasi, path
  relatif terhadap file pengimpor, transitif, sekali per path, dengan galat
  `impor siklus` dan `nama ganda`; diuji `selfhost/test-modules.sh` (4 kasus)
  dan masuk `make test-all`.
- Perbaikan soundness analisis interval: fakta dari cabang `jika` tidak lagi
  bocor ke `selain`, dan fakta lokasi loop tidak dipakai saat mengompilasi
  kondisi `selama`; `selfhost/test-soundness.sh` (32 uji untuk kedua compiler)
  masuk `make test-all`. Rilis v0.2.4 dan v0.2.5 memiliki celah elisi cek
  indeks ini; pengguna wajib naik ke v0.2.6.
- Elisi cek indeks pada kondisi loop scanner `compiler.alir` dipulihkan dengan
  guard kapasitas short-circuit (`var >= 0 && var < kapasitas && arr[var]...`)
  yang hanya berlaku selama kondisi dievaluasi; akses di body loop tetap
  memakai pemeriksaan ketat.
- Hardening `bebas_teks`: hanya menerima variabel `teks`, menolak literal atau
  hasil panggilan saat compile, dan mengosongkan variabel setelah `free`
  sehingga double free/use-after-free menjadi galat runtime yang jelas.
- Dukungan FFI pointer mentah (`ptr`, `alok`, `bebas`, `ptr_set`, `ptr_byte`)
  dan `daftar_int` di kedua compiler; `ptr` dan `daftar_int` dipisah sebagai
  tipe berbeda sehingga tidak bisa dicampur.
- Perbaikan keamanan v0.2.7: assignment ber-kurung `(x) = ...` menginvalidasi
  bukti range; header `sertakan` menolak newline/kontrol/injeksi; return FFI
  `int` di-sign-extend; alias `bebas_teks` dan teks non-heap ditolak; ukuran
  `alok` dilacak sehingga `ptr_set`/`ptr_byte` menolak offset di luar batas dan
  pointer yang sudah dibebaskan. Semua pengguna disarankan naik ke v0.2.7.
- Regression test baru untuk soundness range, type confusion `ptr`/`daftar_int`,
  injeksi header, sign-extension FFI, alias `bebas_teks`, dan batas pointer
  masuk `test-soundness.sh`, `test-daftar.sh`, `test-builtins.sh`, dan
  `test-ffi.sh`; `make test-all` lulus 100%.
- Optimasi performa v0.2.8: cache `panjang` di loop scanner/emitter compiler,
  I/O runtime `baca_file`/`tulis_arr` ber-buffer 4096 byte, dan metadata
  panjang teks heap untuk `panjang`/`byte_teks`/salin/gabung tanpa `strlen`
  berulang. Self-compile turun dari min ~49 ms ke ~27 ms dan program teks
  berat dari min ~84 ms ke ~37 ms; fixpoint tetap byte-identik. Batasan
  residual risk metadata berbasis alamat mentah didokumentasikan di README.
- Diagnostik runtime menyertakan nomor baris sumber `(baris N)` di mode default
  (statement awal yang gagal, kondisi `jika`/`selama` tiap evaluasi, baris
  callee, dan init `state` global); `--fast` tidak meng-emit pelacakan baris.
  Dikunci `selfhost/test-diagnostics.sh` dan ekspektasi galat suite runtime.
- `stage0` dipensiunkan: build di-seed dari `compiler.c`, `stage0.c` diarsipkan di
  `legacy/stage0/`, tes jadi satu-compiler.
- Rilis v0.2.9: perbaikan soundness elisi cek indeks, urutan evaluasi
  kiri-ke-kanan, diagnostik runtime `(baris N)`, `stdlib/` (`teks`, `json`),
  contoh HTTP server, dan hardening `stage0`; rincian di `CHANGELOG.md`.

## Selesai di v3.2.0 dan v3.3.0

- v3.2.0: sistem modul native (ADR 0006), `publik`/alias/source map, lexer
  native pertama (ADR 0007), flag `--kompat-modul` usang.
- v3.3.0 Fase 1: `--kompat-modul` dihapus.
- v3.3.0 Fase 2: frame watermark arena + analisis frame-aman (ADR 0008),
  `--explain-memory`, `--no-frame-rewind`, `--poison-rewind`, telemetri
  `--mem-stats` `rewind/reclaimed_bytes`, differential tiga arah.
- v3.3.0 Fase 3: benchmark `loop_fungsi_teks`/`loop_fungsi_bersarang` datar
  terhadap N, `RESULTS-v3.3.0.md`, batas top-level didokumentasikan.

## Selesai di v3.4.0

- Fase 0: `make -C v3 profile`, `--opt-stats`, baseline
  `RESULTS-v3.4.0.md`, `docs-check` lintas mesin dan CI.
- Fase 1: optimizer versi/epoch + dirty blok; optimizer 115,5 ms (34,7%
  baseline), golden bukti identik.
- Fase 2: lexer byte cache/`lpeek` inline, akses baris IR, urutan alokasi
  global (`cli_ebuf` sebelum `rawsrc`); `--tokens` turun >30%.
- Fase 3: `cg_lit_tok`/`cg_emit_cstr` octal/escape ringkas, runtime
  `alir_obj_new`/`alir_str_concat`, roundtrip 256 byte.
- Fase 4: indeks hash sema + `vfind_fnrow` O(1); self-host final 61,6%
  baseline (target ≤65%).
- Fase 5: ADR 0009 (usulan `daftar_int` native), port native `galat_byte`,
  data pengukuran native vs `--kompat-v02`.

## Selesai di v3.5.0

- Fase 0: ADR 0010/0011 (diterima), spec dirapikan (EBNF §13, runtime §14,
  modul §15, memori §16).
- Fase 1: operator bit `& | ^ ~ << >> >>>`, aturan kurung wajib, `chk_shift`,
  interval optimizer, UBSan/grid/fuzz.
- Fase 2: `baca_stdin`/`tulis_file` untuk array/slice/tabel, validasi sebelum
  membuka berkas, harness `v3/tests/io/`.
- Fase 3: `examples/alir-token/` (BPE byte-level) identik dengan fixture
  `minbpe.BasicTokenizer`, interpreter == C, benchmark 1 MB/10 MB.
- Fase 4 (opsional) tidak dikerjakan: ADR 0009 tetap diusulkan.
- Fase 5: rilis 3.5.0, docs/spec/migration, `RESULTS-v3.5.0.md`.

## Selesai di v3.6.0

- Fase 0: ADR 0012 (float), 0013 (matematika/format/bit), 0014
  (kompatibilitas/versi), 0015 (revisi budget v3.6.0).
- Fase 1: `float` binary64, literal + `E2020`, tanpa konversi implisit,
  operasi terperiksa/`unchecked` bebas UB, `ke_float`/`ke_int`, konversi bit,
  storage struct/array/slice/nilai C/frame, grid/UBSan/fuzz.
- Fase 2: matematika deterministik tanpa `libm`, `float_cetak`/
  `float_cetak_tetap`, `float_valid`/`float_dari_teks`, `f32_bit`/
  `f32_dari_bit`, vektor emas + round-trip 10^5.
- Fase 3: `--versi`, `ALIR_VERSION` (peringatan/galat), korpus emas
  `v3/tests/compat/`, `scripts/naik-versi-check.sh`.
- Fase 4: `examples/alir-desain/` (`ukur`, 10 fixture, acuan C,
  `bench_grid.alir`), `skills/desain-3d/` + `skills/install.sh`; manual
  `opencode v2.6.1` dipasang di `.opencode/skills/desain-3d`.
- Fase 5: rilis 3.6.0, spec/MIGRATION/README/RESULTS-v3.6.0.md, tarball.
- Fase 4 `daftar_int` native (ADR 0009) tidak dikerjakan; ADR tetap diusulkan.

## Selesai di v3.7.0

- Fase 0: ADR 0009 final, ADR 0016/0017/0018, matriks CI GCC/Clang × O0/O2
  dan smoke Alpine non-gating.
- Fase 1: `daftar_int`/`daftar_float` native (handle generasi, buffer luar
  arena, `ndaftar`, rewind/poison/batas memori, `--mem-stats` diperluas).
- Fase 2: `perakit` byte/teks (`pb_*`) linear; benchmark 10^6 daftar dan
  1/16 MiB perakit.
- Fase 3: `ambil_env`/`ada_file` (ADR 0018; `jalankan` ditunda).
- Fase 4: pustaka JSON baru `lib/json/` (emit `perakit`, tokenizer datar
  `daftar_int`, validasi/aksesor/Unicode).
- Fase 5: `alir-desain` tahap 2 (masukan JSON, `bangun-stl` STL biner, volume/
  ketertutupan mesh, acuan C, 16 fixture) dan pembaruan skill `desain-3d`.
- Fase 6: rilis 3.7.0, docs/spec/MIGRATION/README/RESULTS-v3.7.0.md, tarball.
- ADR 0009/0016/0017/0018 berstatus diusulkan hingga diterima reviewer.

## Selesai di v3.7.1 (rilis tambalan)

- Fase 0: baseline `v3/bench/BASELINE-v3.7.1.md`, inventaris CI main, akar
  masalah Alpine (`cannot find -lubsan`), verifikasi pesan panic overflow
  float; perbaikan `trap_check` agar tidak mewarisi `CC` matriks CI.
- Fase 1: tes sanitizer sadar lingkungan (`v3/tests/lib/sanitizer.sh`),
  `SKIP` dihitung terpisah di ringkasan harness, `ALIR_REQUIRE_SANITIZERS=1`
  di CI Ubuntu, Alpine hijau dengan 3 skip; `v3/docs/harness.md`.
- Fase 2: korpus masukan buruk statis `v3/tests/robust/`, differential
  stage-1 vs kanonik `v3/tests/diff_compiler.py`, fuzz multi-seed (5×60),
  sanitizer stage-1 + kanonik untuk korpus; perbaikan `cli_mod_diag`
  global-buffer-overflow, perbedaan diagnostik byte NUL, dan jalur impor
  panjang `--kompat-v02`.
- Fase 3: ADR 0019 opsi B (`rt-sync`), tes simbol `ffi_*`/`env_*` GCC/Clang
  `-O2`, aturan `__attribute__((used))`/satu pernyataan per baris.
- Fase 4: gerbang rilis `scripts/release-gate.sh`, `.github/required-jobs.txt`,
  `RELEASING.md`, ADR 0016 diterima, `RESULTS-v3.7.1.md`, rilis 3.7.1.
- Tidak ada fitur bahasa baru; korpus emas v3.5.0/v3.6.0/v3.7.0 identik.

## Berikutnya

- Terima ADR 0009/0016/0017/0018 dan dogfooding lanjutan sesuai ADR 0007:
  `parser.flow`, `ctx.flow`, `sema_tables.flow`, ...; target
  `test-parser-native`.
- v3.8: bangkitkan teks runtime dari satu sumber (ADR 0019 opsi A);
  pertimbangkan `daftar` untuk struct (titik 3D sebagai satu elemen) dari
  Flowform v0.1; pustaka geometri (`vec3`, transformasi, SDF, marching cubes)
  dan aplikasi desain v0.1 di repo terpisah.
- v3.9: renderer perangkat lunak + PNG (CRC32), kelayakan cetak, protokol alat
  agen (CLI JSON/MCP).
- v4.0: simulasi massa/pusat gravitasi/statis; matematika bit-identik penuh
  bila dibutuhkan.

## Nanti

- Generics, trait, closure.
- Standard library di atas heap string.
- Slice dan array multidimensi.
- Pattern matching dan enum ber-payload.
- Backend native (bukan hanya C).
