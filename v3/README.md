# Alir v3.2.0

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
| `v3/native/` | port native tahap pertama (`lexer.alir`) |
| `v3/docs/` | spesifikasi, ADR 0001–0008, review v3.1, kebijakan warning |
| `v3/tests/` | harness 175+ cek, fixture program/diagnostik, fuzz, metrics |
| `v3/bench/` | benchmark C/interpreter, `BASELINE-v3.0.1.md`, `RESULTS-v3.1.0.md` |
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
`--mem-stats`, `--no-frame-rewind`, `--poison-rewind`, `--kompat-v02`,
`--limit nama=nilai`.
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
```

Manifest `alir.toml`: `nama = "..."`, `utama = "src/main.alir"`,
`uji = "tests"`.

## Dokumen

- `v3/docs/spec.md` — spesifikasi bahasa dan CLI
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

## Metrics (diukur oleh `make -C v3 metrics`)

| Metrik | Hasil | Batas ADR 0004 (v3.2) |
|---|---:|---:|
| LOC efektif compiler | 11306 | ≤13000 keras / ≤12000 target |
| `v3/compiler.c` kanonik | 1497802 B | ≤3 MiB keras / ≤2 MiB target |
| Binary stage-1 `-O2` stripped | 611824 B | ≤640 KiB keras / ≤600 KiB target |
| Bootstrap seed → `compiler.alir` (median) | 168 ms | ≤500 ms / ≤300 ms |
| Self-host kanonik `--emit-c` (median) | 757 ms | ≤2000 ms / ≤1000 ms |

Angka deterministik (LOC/ukuran) diperiksa `make docs-check` terhadap
`v3/tests/metrics.py`; waktu memakai toleransi lebar karena bergantung mesin.

## Benchmark memori

Hasil lengkap dan perintah reproduksi: `v3/bench/RESULTS-v3.1.0.md`;
baseline: `v3/bench/BASELINE-v3.0.1.md`. Jalankan `make -C v3 bench`
(reproduksi angka maxrss + `--mem-stats`). Ringkas pada perangkat referensi:

| Benchmark | v3.0.1 maxrss | v3.1.0+ maxrss | v3.1.0 waktu |
|---|---:|---:|---:|
| `panggil_array_lokal` | ~137 MiB | ~15 MiB | ~0,012 dtk |
| `array_isi_jumlah` | ~160 MiB | ~15 MiB | ~0,031–0,042 dtk |
| `struct_loop` | ~14,7 MiB | ~15,1 MiB | ~0,011 dtk |

`alir run` memakai jalur C; interpreter referensi tetap lambat/boros
(mis. 2 juta panggilan teks ~956 MiB sebelum timeout).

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
- Batas resource compiler mengikuti ADR 0004 revisi v3.2 yang disetujui
  2026-12-22.
