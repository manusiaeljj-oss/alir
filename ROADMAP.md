# ROADMAP Alir

Status saat ini: rilis **v3.5.0** (operator bit, I/O mentah, `alir-token`; lihat `CHANGELOG.md`).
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

## Berikutnya

- v3.6.0: terima ADR 0009 dan implementasikan `daftar_int` native (handle
  (indeks, generasi) + pensiun slot saat luapan, growth di luar arena,
  aturan escape §16, panic handle basi, kompatibilitas ADR 0008); mulai dari
  `daftar_int` saja, bukan generics.
- Dogfooding lanjutan sesuai ADR 0007: `parser.flow`, `ctx.flow`,
  `sema_tables.flow`, ...; target `test-parser-native`.
- Setelah `daftar_int`: pembacaan banyak berkas/chunk, `--sandbox-dir`,
  penulisan atomik, `ralat_terakhir()`, model n-gram/pencarian teks.
- Reklamasi per-iterasi untuk loop top-level (kandidat ADR 0010).
- Oracle independen pengganti `stage0` (sekarang tinggal `make rust-oracle` dan
  `.expected`): mis. interpreter referensi untuk differential test.
- Error yang bisa dipulihkan (recoverable), bukan langsung `exit`.
- Elisi indeks untuk stride konstan bukan satu (`i = i + 2`) dengan pelacakan
  langkah.
- Diagnostik compile lebih kaya: kolom dan potongan baris sumber.
- Sanitizer dijalankan di seluruh suite (bukan subset).

## Nanti

- Generics, trait, closure.
- Standard library di atas heap string.
- Slice dan array multidimensi.
- Pattern matching dan enum ber-payload.
- Backend native (bukan hanya C).
