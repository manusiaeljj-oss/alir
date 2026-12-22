# Alir v3.1.0

Compiler bahasa sistem kecil yang aman secara konstruksi, deterministik, dan
self-hosted. Compiler inti ditulis dalam dialek Alir v0.x (`compiler.alir`)
dan dibangun dari seed beku `selfhost/compiler.c`.

v3.1.0 merepresentasikan array/struktur kecil sebagai **nilai C asli** di
stack/statis untuk mode native. `--no-unboxed` dan `--kompat-v02` tetap
memakai tabel lama; semantik bahasa tidak berubah. `alir run` default memakai
jalur C, `--interp` memaksa interpreter referensi.

## Isi paket

| Path | Isi |
|---|---|
| `v3/compiler.alir` | sumber compiler v3 (Alir v0.x, modul di `v3/src/`) |
| `v3/compiler.c` | C11 kanonik = hasil v3 compile `compiler.alir` (stage-2) siap dikompilasi |
| `v3/src/` | lexer, parser, sema, IR, verifier, optimizer, interpreter, codegen |
| `v3/docs/` | spesifikasi bahasa dan ADR 0001–0005 |
| `v3/tests/` | harness 174 cek + fixture program/diagnostik |
| `v3/alir` | tooling `run`, `build`, `test`, `fmt` + manifest `alir.toml` |
| `selfhost/compiler.c` | seed v0.2 untuk bootstrap dari sumber |

## Build cepat

Langsung dari C hasil self-host:

```bash
cc -std=c11 -O2 -w v3/compiler.c -o alir-v3
```

Atau bootstrap dari seed (jalur ADR 0002):

```bash
make -C v3 all          # build/seed -> build/alir-v3 + build/alir
make -C v3 check        # buktikan v3/compiler.c kanonik == stage2 == stage3
make -C v3 test         # harness lengkap (differential, optimizer, limit, fixpoint)
make -C v3 test-sanitize # ASan/UBSan compiler v3 + C hasil generate
make -C v3 test-fuzz    # fuzzing differential + mutasi compiler
```

Definisi seed/fixpoint ada di `docs/adr/0002-bahasa-implementasi-dan-bootstrap.md`:
`selfhost/compiler.c` adalah seed v0.2 beku; `v3/compiler.c` adalah C
kanonik hasil v3 compile `compiler.alir`, dan CI memeriksa
`stage2.c == stage3.c == v3/compiler.c`.

## Menjalankan program

```bash
./alir-v3 program.alir
./alir-v3 --kompat-v02 program_v02.alir
./alir-v3 --emit-c program.alir > program.c
cc -std=c11 -O2 -w program.c -o program
./program
```

Mode diagnostik: `--tokens`, `--parse`, `--typecheck`, `--dump-ir`,
`--explain-checks`, `--explain-memory`, `--no-opt`, `--no-unboxed`,
`--mem-stats`, `--limit nama=nilai`. Batas kompilasi diatur lewat
`ALIR_LIMIT_<NAMA>`; batas memori runtime lewat `ALIR_MEM_LIMIT_BYTES`.

## Tooling

```bash
./alir build [direktori|berkas.alir]
./alir run [opsi] [berkas.alir] [-- arg...]
./alir test [direktori]
./alir fmt berkas.alir...
```

Manifest `alir.toml`:

```toml
nama = "aplikasi"
utama = "src/main.alir"
uji = "tests"
```

## Dokumen

- `v3/docs/spec.md` — spesifikasi bahasa dan CLI
- `v3/docs/adr/0001-model-memori-dan-error.md` — arena, teks/array, panic
- `v3/docs/adr/0002-bahasa-implementasi-dan-bootstrap.md` — seed dan fixpoint
- `v3/docs/adr/0003-ir-verifier-optimizer.md` — IR, bukti, `--explain-checks`
- `v3/docs/adr/0004-budget-dan-batas-resource.md` — batas resource
- `v3/docs/adr/0005-representasi-nilai-c.md` — nilai agregat C dan slice

## Benchmark jujur (v3.0.0)

Termux aarch64, clang/gcc 21.1.8, `-std=c11 -O2`, load referensi ~29:

| Metrik | Hasil | Batas ADR 0004 revisi |
|---|---:|---:|
| LOC efektif compiler | 8.837 | ≤10.000 keras / ≤9.000 target |
| `v3/compiler.c` kanonik | 1.307.188 B | ≤3 MiB keras / ≤2 MiB target |
| Binary stage-1 `-O2` stripped | 429.824 B | ≤512 KiB keras / ≤450 KiB target |
| `-Oz` stripped (pembanding) | 264.920 B | bukan gate |
| Bootstrap seed → `compiler.alir` (median) | ~166 ms | ≤500 ms / ≤300 ms |
| Self-host kanonik `--emit-c` (median) | ~727 ms | ≤2.000 ms / ≤1.000 ms |
| Harness penuh | ~45 dtk | fixpoint CI ≤60 dtk |

Batas keras lama (binary 256 KiB, self-host 100 ms @ `-O2`) tidak realistis
untuk 8.837 LOC + interpreter + optimizer + verifier; alasan dan profil ada
di `docs/adr/0004-budget-dan-batas-resource.md`.

## Benchmark memori v3.1.0

| Benchmark | v3.0.1 | v3.1.0 |
|---|---:|---:|
| `panggil_array_lokal` maxrss | ~137 MiB | ~15 MiB |
| `array_isi_jumlah` maxrss | ~160 MiB | ~15 MiB |
| `panggil_array_lokal` waktu | ~0,133 dtk | ~0,012 dtk |
| `array_isi_jumlah` waktu | ~0,196 dtk | ~0,031–0,042 dtk |
| `fib40` | ~0,87 dtk | ~0,80 dtk |

Angka maxrss C mencakup proses dasar ~15 MiB. `--mem-stats` mencetak
`obj=0 cell=0` untuk ketiga benchmark array/struct, yaitu tabel runtime tidak
lagi tumbuh per pemanggilan.

## Batasan yang diketahui

- Semua pemeriksaan runtime aktif di luar `unchecked "alasan" { ... }`.
- `publik` diterima pada deklarasi tingkat atas tetapi **tidak ditegakkan**;
  klaim visibilitas sudah dihapus dari spesifikasi. Alias impor ditulis
  ulang tekstual (`alias.nama` -> `nama`); seluruh deklarasi modul berbagi
  ruang nama program.
- `alir migrate` tidak dibuat: korpus v0.2 diterima lewat `--kompat-v02`.
- Batas resource compiler memakai default ADR 0004 dan dapat diubah lewat
  `--limit`/`ALIR_LIMIT_<NAMA>`.

