# Alir v3.7.1

Bahasa sistem kecil yang deterministik dan self-hosted. **Jaminan "aman
secara konstruksi" berlaku untuk PROGRAM yang dikompilasi compiler v3 di luar
blok `unchecked`** (overflow/indeks/tipe terperiksa, panic terstruktur, arena
tanpa free manual). Compiler v3 sendiri masih ditulis dalam dialek v0.x
(`v3/compiler.alir`, `v3/src/*.flow`) dan dibangun dengan `--kompat-v02`
karena memakai `daftar_int`; rencana dogfooding menyusul pada ADR 0007.

## Isi paket

| Path | Isi |
|---|---|
| `v3/compiler.alir` | sumber compiler v3 (Alir v0.x, modul di `v3/src/`) |
| `v3/compiler.c` | C11 kanonik = hasil v3 compile `compiler.alir` (stage-2) |
| `v3/src/` | lexer, parser, sema, IR, verifier, optimizer, interpreter, codegen |
| `v3/native/` | port native tahap pertama (`lexer.alir`) dan `galat.alir` |
| `v3/docs/` | spesifikasi, ADR 0001–0018, review v3.1, kebijakan warning |
| `v3/tests/` | harness 222 cek, fixture program/frame/diagnostik, `io/`, `compat/`, koleksi/perakit, lingkungan, fuzz, metrics, profile |
| `v3/bench/` | benchmark C/interpreter, `BASELINE-v3.0.1.md`, `RESULTS-v3.1.0.md`, `RESULTS-v3.3.0.md`, `RESULTS-v3.4.0.md`, `RESULTS-v3.5.0.md`, `RESULTS-v3.6.0.md`, `RESULTS-v3.7.0.md`, `BASELINE-v3.7.1.md`, `RESULTS-v3.7.1.md` |
| `lib/json/` | pustaka JSON v3.7.0 (emit `perakit` + tokenizer datar/parse) dan uji selftest |
| `v3/alir` | tooling `run`, `build`, `test`, `fmt` + manifest `alir.toml` |
| `selfhost/compiler.c` | seed v0.2 beku untuk bootstrap dari sumber |

## Build cepat

Langsung dari C kanonik:

```bash
cc -std=c11 -O2 -Wall -Wextra -Werror v3/compiler.c -o alir-v3
```

Atau bootstrap dari seed (lihat `v3/docs/adr/0002-bahasa-implementasi-dan-bootstrap.md`):

```bash
make -C v3 all           # build/seed -> build/alir-v3 + build/alir
make -C v3 check         # buktikan compiler.c kanonik == stage2 == stage3
make -C v3 test          # harness lengkap + differential lexer native
make -C v3 test-lexer-native # differential lexer native vs --tokens
make -C v3 test-sanitize # ASan/UBSan compiler v3 + C hasil generate
make -C v3 test-fuzz     # fuzz lokal cepat (seed bisa diatur)
make -C v3 test-fuzz-long
make -C v3 bench         # benchmark C + interpreter (bisa ALIR_BENCH_TIMEOUT=2)
make -C v3 metrics       # LOC efektif, ukuran binary, waktu bootstrap/self-host
make -C v3 profile       # top-N fungsi (nama Alir) + waktu per fase
make -C v3 docs-check    # path, ADR, versi, angka metrics
```

Dari repo root tersedia `make dist-check` dan `make release-check`.

## Menjalankan program

```bash
alir run program.alir [-- arg...]    # default: compile ke C lalu jalankan
alir run --interp program.alir       # paksa interpreter referensi
alir-v3 program.alir                 # interpreter referensi (lambat/boros)
alir-v3 --emit-c program.alir > program.c
cc -std=c11 -O2 -Wall -Wextra -Werror program.c -o program
```

Mode/opsi compiler: `--tokens`, `--parse`, `--typecheck`, `--dump-ir`,
`--explain-checks`, `--explain-memory`, `--no-opt`, `--no-unboxed`,
`--mem-stats`, `--no-frame-rewind`, `--poison-rewind`, `--opt-stats`,
`--kompat-v02`, `--versi`, `--limit nama=nilai`. `--opt-stats` mencetak statistik
optimizer per fungsi ke stderr.
Batas kompilasi diatur lewat `ALIR_LIMIT_<NAMA>`; batas memori runtime lewat
`ALIR_MEM_LIMIT_BYTES`. Mode native v3.2 memakai sistem modul ber-namespace
(ADR 0006); opsi usang `--kompat-modul` dihapus di v3.3 dan kini ditolak.
Mode native v3.3 memakai frame watermark arena (ADR 0008); `--explain-memory`
melaporkan status per fungsi, `--no-frame-rewind` mematikan rewind, dan
`--poison-rewind`/`ALIR_POISON_REWIND=1` membuat handle basi panic.

## Tooling

```bash
alir build [direktori|berkas.alir]
alir run [opsi] [berkas.alir] [-- arg...]
alir test [direktori]
alir fmt berkas.alir...
alir --versi
```

Manifest `alir.toml`: `nama = "..."`, `utama = "src/main.alir"`,
`uji = "tests"`. Berkas `ALIR_VERSION` (`x.y.z`) di akar proyek/entri
mengunci versi: lebih lama = peringatan lalu lanjut, lebih baru/rusak =
galat kode 2; tanpa berkas = tanpa pemeriksaan (ADR 0014). Korpus emas
kompatibilitas ada di `v3/tests/compat/`.

Contoh penerimaan v3.7.0: `examples/alir-desain/ukur.alir` + pembungkus
`examples/alir-desain/ukur` (input teks baris atau JSON, output JSON satu
baris, perintah `bangun-stl` untuk mesh STL biner dengan volume/ketertutupan;
16 fixture dan acuan C di `examples/alir-desain/test.sh`), benchmark
`examples/alir-desain/bench_grid.alir`, pustaka `lib/json/json.alir`, serta
skill `skills/desain-3d/` dan pemasang `skills/install.sh`.

## Dokumen

- `v3/docs/spec.md` — spesifikasi bahasa dan CLI
- `v3/docs/harness.md` — ringkasan harness, skip sadar lingkungan, `ALIR_REQUIRE_SANITIZERS`
- `v3/docs/review-v3.1.md` — tabel temuan review v3.1 dan status perbaikan
- `v3/docs/compiler-warnings.md` — kebijakan warning/`ALIR_UNUSED`
- `v3/docs/adr/0001-model-memori-dan-error.md` — arena, teks/array, panic
- `v3/docs/adr/0002-bahasa-implementasi-dan-bootstrap.md` — seed dan fixpoint
- `v3/docs/adr/0003-ir-verifier-optimizer.md` — IR, bukti, `--explain-checks`
- `v3/docs/adr/0004-budget-dan-batas-resource.md` — batas resource (usulan v3.2)
- `v3/docs/adr/0005-representasi-nilai-c.md` — nilai agregat C dan slice
- `v3/docs/adr/0006-sistem-modul.md` — namespace, `publik`, alias, source map
- `v3/docs/adr/0007-rencana-dogfooding.md` — celah dan urutan port native
- `v3/docs/adr/0008-frame-watermark-arena.md` — frame watermark arena dan aturan frame-aman
- `v3/docs/adr/0009-daftar-int-native.md` — final `daftar_int`/`daftar_float` native v3.7.0 (handle generasi, buffer luar arena, rewind)
- `v3/docs/adr/0010-operator-bit.md` — operator bit (`& | ^ ~ << >> >>>`, chk_shift)
- `v3/docs/adr/0011-builtin-io.md` — builtin `baca_stdin` dan `tulis_file`
- `v3/docs/adr/0012-float.md` — tipe `float` IEEE-754 binary64
- `v3/docs/adr/0013-matematika-format-bit.md` — matematika, cetak/parse float, konversi bit
- `v3/docs/adr/0014-kompatibilitas-versi.md` — kebijakan kompatibilitas dan penguncian versi
- `v3/docs/adr/0015-budget-v3.6.md` — revisi budget compiler v3.6.0 (`float`)
- `v3/docs/adr/0016-budget-v3.7.md` — anggaran compiler v3.7.0 (diterima; data final v3.7.1)
- `v3/docs/adr/0017-perakit-teks-byte.md` — perakit byte/teks `perakit`
- `v3/docs/adr/0018-lingkungan-dan-proses.md` — `ambil_env`, `ada_file`, keputusan `jalankan`
- `v3/docs/adr/0019-sinkron-teks-runtime.md` — penjaga sinkronisasi teks runtime C (opsi B; opsi A untuk v3.8)

## Metrics (diukur oleh `make -C v3 metrics`)

| Metrik | Hasil | Batas ADR 0004 (v3.2) |
|---|---:|---:|
| LOC efektif compiler | 13253 | ≤15000 keras / ≤14000 target (ADR 0015) |
| `v3/compiler.c` kanonik | 1766965 B | ≤3 MiB keras / ≤2 MiB target |
| Binary stage-1 `-O2` stripped | 844968 B | ≤1 MiB keras / ≤900 KiB target (ADR 0015) |
| Bootstrap seed → `compiler.alir` (median) | 338 ms | ≤500 ms / ≤300 ms |
| Self-host kanonik `--emit-c` (median) | 725 ms | ≤2000 ms / ≤1000 ms |

Angka deterministik (LOC, ukuran `compiler.c`, jumlah cek harness) diperiksa
persis oleh `make docs-check`; ukuran binary stage-1 dan waktu hanya
diperiksa terhadap batas keras ADR 0004/0015 karena bergantung platform/mesin.

## Benchmark memori

Hasil lengkap dan perintah reproduksi: `v3/bench/RESULTS-v3.7.1.md`,
`v3/bench/BASELINE-v3.7.1.md`, `v3/bench/RESULTS-v3.7.0.md`,
`v3/bench/RESULTS-v3.6.0.md`, `v3/bench/RESULTS-v3.5.0.md`,
`v3/bench/RESULTS-v3.4.0.md`, `v3/bench/RESULTS-v3.3.0.md`,
`v3/bench/RESULTS-v3.1.0.md`; baseline: `v3/bench/BASELINE-v3.0.1.md`.
Jalankan `make -C v3 bench` (reproduksi angka maxrss + `--mem-stats` +
`v3/bench/flat_check.py`). Ringkas pada perangkat referensi:

| Benchmark | v3.1.0 `--mem-stats` | v3.3.0 `--mem-stats` |
|---|---|---|
| `panggil_teks_kecil` (2 juta) | sbyte=12000068 sinfo=4000008 | sbyte=80 sinfo=8 rewind=2000000 |
| `loop_fungsi_teks` (baru) | — | sbyte=82 sinfo=8, datar N=1.000→100.000 |
| `loop_fungsi_bersarang` (baru) | — | sbyte=79 sinfo=8, datar N=1.000→100.000 |
| `gabung_loop` (top-level) | sbyte=20056 sinfo=40008 | sbyte=20068 sinfo=40008 (batas yang diterima) |

`loop_fungsi_teks`/`loop_fungsi_bersarang` lulus
`ALIR_MEM_LIMIT_BYTES=1048576` pada N=100.000. Delta maxrss dihitung
terhadap `baseline_kosong` pada mesin yang sama, bukan angka absolut.
`alir run` memakai jalur C; interpreter referensi tetap lambat/boros.

## Status dan batas

- **Jaminan keamanan** hanya untuk program pengguna yang dikompilasi compiler
  v3 di luar `unchecked`. Compiler v3 sendiri masih memakai dialek v0.x,
  `daftar_int`, dan `--kompat-v02`; rencana port ada di ADR 0007 dan bukti
  tahap pertama adalah `v3/native/lexer.alir` (lihat ADR 0007).
- `unchecked` pada array nilai C menjadi akses pointer stack langsung; indeks
  liar dapat merusak stack.
- `publik` ditegakkan di mode modul native (ADR 0006); `--kompat-v02`
  tetap memakai perilaku lama.
- `publik`/alias/namespace tidak mengubah semantik program satu-berkas.
- `alir migrate` tidak dibuat: korpus v0.2 diterima lewat `--kompat-v02`.
- Frame watermark arena (ADR 0008) membuat fungsi native yang mengembalikan
  skalar dan mengalokasikan `teks`/agregat sementara menjadi datar terhadap
  jumlah panggilan. Hasil `teks` yang disimpan di frame top-level (mis.
  `s = f(i)` di loop top-level) tetap menumpuk; pola server 24/7 adalah loop
  top-level hanya memanggil handler pengembali skalar. Mode `--kompat-v02`
  tidak memakai rewind.
- v3.4.0 mengoptimasi compiler tanpa mengubah semantik: optimizer versi/epoch
  dan blok kotor, lexer/akses data, literal C ringkas (octal/escape), runtime
  array/teks, indeks hash sema, dan `v3/native/galat.alir` (tanpa FFI
  `write`). Self-host final ~61,6% baseline v3.3.0 pada mesin ukur yang sama;
  rincian di `v3/bench/RESULTS-v3.4.0.md`.
- v3.5.0 menambahkan operator bit dengan aturan kurung wajib + `chk_shift`,
  builtin I/O mentah `baca_stdin`/`tulis_file`, dan uji penerimaan
  `examples/alir-token/` (BPE byte-level) yang identik dengan fixture
  `minbpe.BasicTokenizer`; Lihat `v3/bench/RESULTS-v3.5.0.md` untuk benchmark
  1 MB/10 MB.
- v3.6.0 menambahkan `float` binary64 (tanpa NaN/Inf di kode terperiksa,
  `unchecked` bebas UB), matematika deterministik tanpa `libm`, cetak/parse
  float, konversi bit f32/f64, `--versi`/`ALIR_VERSION`, korpus emas
  `v3/tests/compat/`, contoh `examples/alir-desain/` (`ukur`) dan skill
  `skills/desain-3d/`; benchmark grid 128³ dan rincian di
  `v3/bench/RESULTS-v3.6.0.md`.
- v3.7.0 menambahkan `daftar_int`/`daftar_float` native (handle generasi,
  buffer di luar arena, rewind/poison/batas memori), `perakit` byte/teks,
  `ambil_env`/`ada_file`, pustaka `lib/json/` (emit + tokenizer datar/parse),
  dan `alir-desain` tahap 2 (masukan JSON, `bangun-stl` biner, volume/
  ketertutupan mesh, acuan C); ADR 0009/0016/0017/0018 tetap berstatus
  **diusulkan** sampai diterima reviewer; `jalankan` tidak ada di v3.7.0.
  Compiler tetap ditulis dalam dialek v0.x/`--kompat-v02`; `smap_*` masih
  memakai `daftar_int` kompat dan `examples/alir-token` memakai array tetap.
- v3.7.1 adalah rilis tambalan: tanpa fitur bahasa baru; pengerasan masukan
  (baris/identifier/literal panjang, NUL, UTF-8/BOM, 8 MiB, siklus/jalur impor
  panjang), tes sanitizer sadar lingkungan + `ALIR_REQUIRE_SANITIZERS`,
  differential stage-1 vs kanonik, fuzz multi-seed, penjaga teks runtime
  (`rt-sync`), tes simbol GCC/Clang `-O2`, dan gerbang rilis
  `scripts/release-gate.sh`. ADR 0016 **diterima**; ADR 0009/0017/0018 tetap
  **diusulkan**; rincian di `v3/bench/RESULTS-v3.7.1.md`.
- Batas resource compiler mengikuti ADR 0015 (revisi budget v3.6.0);
  batas resource kompilasi (`--limit`) mengikuti ADR 0004.
- `cg_head` mendefinisikan `_POSIX_C_SOURCE 200809L` sebelum include
  pertama (PR #16) agar `pwrite` terdeklarasi di glibc `-std=c11 -Werror`.
