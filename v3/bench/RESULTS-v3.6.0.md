# Hasil benchmark dan verifikasi Alir v3.6.0

Dicatat 2026-12-24 pada perangkat pengembangan Termux aarch64 (Android),
`cc` = clang 21.1.8, `-std=c11 -O2 -Wall -Wextra -Werror` (kecuali disebut
lain). Angka absolut bergantung perangkat/beban; pembanding utama adalah
kesamaan bit, batas keras, dan tren.

## Fitur v3.6.0

- **Tipe `float`** (ADR 0012): IEEE-754 binary64 sebagai pola bit 64-bit,
  literal wajib digit di kedua sisi titik atau eksponen, tanpa konversi
  implisit (`ke_float`/`ke_int`), hasil terperiksa terhingga (bagi nol →
  `bagi-nol`, luapan → `overflow`, `ke_int` di luar rentang → `rentang`),
  `-0.0` dipertahankan, underflow subnormal diizinkan, `unchecked` bebas UB
  dengan hasil IEEE terdefinisi. Opcode IR `O_FADD/FSUB/FMUL/FDIV/FNEG`,
  perbandingan memakai opcode perbandingan dengan operand `T_FLOAT`.
- **Matematika/format/bit** (ADR 0013): `akar`, `mutlak`, `lantai`, `langit`,
  `potong`, `min_f`, `maks_f`, `sisa`, `sin`, `cos`, `atan2`, `eksp`, `log`,
  `pangkat`, `float_cetak`, `float_cetak_tetap`, `float_valid`,
  `float_dari_teks`, `float_bit`, `float_dari_bit`, `f32_bit`,
  `f32_dari_bit`. Implementasi matematika deterministik sendiri di runtime
  C (tanpa `libm`/`-lm`); `akar` memakai `fsqrt`/`sqrtsd` (pembulatan benar
  IEEE); transendental memakai reduksi argumen + polinomial dengan toleransi
  uji 1e-12 relatif/absolut (1e-11 untuk sin/cos |arg|=1000).
- **Kompatibilitas** (ADR 0014): `alir --versi`/`alir-v3 --versi`,
  `ALIR_VERSION` (sama = sunyi, lebih lama = peringatan dan lanjut, lebih
  baru/rusak = galat kode 2), korpus emas `v3/tests/compat/` (6 kasus v3.5.0),
  `scripts/naik-versi-check.sh`.
- **Contoh `examples/alir-desain/`**: `ukur.alir` + pembungkus `ukur`
  (volume, massa, kotak pembatas; JSON; kode galat stabil), 10 fixture +
  implementasi acuan `reference.c`, benchmark `bench_grid.alir`, dan
  `skills/desain-3d/` + `skills/install.sh`.

## Verifikasi gate

- `make -C v3 all check test test-sanitize test-fuzz`: hijau.
  - Fixpoint: `v3/compiler.c == stage2 == stage3` byte-identik.
  - Harness: **212 lulus, 0 gagal**; lexer-native **121 berkas identik**.
  - Sanitizer compiler + C hasil generate (ASan+UBSan+`shift`+
    `float-divide-by-zero`+`float-cast-overflow`): OK.
  - Fuzz differential (termasuk float) dan fuzz mutasi compiler: 0 gagal.
- `make -C v3 test-fuzz-long` dan `make -C v3 docs-check`: hijau.
- `make release-check`: hijau (fixpoint, docs, dist-check, smoke tarball).
- C kanonik `v3/compiler.c` dikompilasi dengan
  `-std=c11 -O2 -Wall -Wextra -Werror` oleh GCC dan Clang: nol warning.
- Grid float (`tests/float_core.sh`): 12 nilai tepi × operator × optimizer
  hidup/mati; interpreter == C bit-demi-bit; keputusan panic (`bagi-nol`,
  `overflow`, `rentang`) dan kode keluar 70 sama; C bersih di
  `-fsanitize=undefined,float-divide-by-zero,float-cast-overflow`; literal
  tidak valid/overflow (`E2008`/`E2007`/`E1005`/`E2020`) diuji; struct,
  array, slice, `--no-unboxed`, `--no-frame-rewind`, `--poison-rewind` sama.
- `tests/float_math.sh`: vektor emas cetak/parse, round-trip 10^5 nilai acak
  bit-demi-bit (interpreter dan C), 100+ vektor matematika/f32 dibandingkan
  Python `math`/`struct`, panic domain/format/parse/bit, `unchecked` bebas
  UBSan; `LC_ALL=de_DE.UTF-8` tidak mengubah keluaran bila locale tersedia.
- `examples/alir-desain/test.sh`: 10 fixture identik antara interpreter, C,
  implementasi acuan C, dan fixture; pembungkus CLI OK.
- `skills/test-install.sh`: HOME sementara; proyek/global, deteksi agen,
  `--dry-run` tidak menulis, `--hapus` bersih, idempoten, `--agen` filter,
  penolakan menimpa direktori pengguna tanpa penanda; `sh -n` lulus
  (shellcheck tidak terpasang).
- Kompatibilitas: `v3/tests/compat/run.sh` 6 kasus v3.5.0 identik; seluruh
  korpus harness v3.5 tetap lulus; `scripts/naik-versi-check.sh` sama = 0,
  compiler palsu yang berbeda = bukan nol.

## Metrik compiler (ADR 0015)

| Metrik | v3.6.0 | Batas keras baru | Target |
|---|---:|---:|---:|
| LOC efektif compiler | **13.020** | ≤15.000 | ≤14.000 |
| `v3/compiler.c` kanonik | **1.690.110 B** | ≤3 MiB | ≤2 MiB |
| Binary stage-1 `-O2` stripped | **816.232 B** | ≤1 MiB (1.048.576 B) | ≤900 KiB |
| Bootstrap seed → `compiler.alir` | ~270 ms | ≤500 ms | ≤300 ms |
| Self-host kanonik `--emit-c` | ~661 ms | ≤2.000 ms | ≤1.000 ms |

Alasan revisi budget ada di `v3/docs/adr/0015-budget-v3.6.md` (runtime float
C ikut tertaut ke stage-1 karena interpreter memanggil helper yang sama).

## Benchmark `alir-desain/bench_grid.alir` (volume bola, grid 128³)

Masukan: 128×128×128 titik pusat sel pada kubus [-1,1]³, hitung titik dengan
x²+y²+z² ≤ 1, volume = `count/N³ * 8`, jari-jari 1. Dibangun dengan
`alir-v3 --emit-c --mem-stats` lalu `cc -std=c11 -O2 ...`; dijalankan 3 kali
pada mesin yang sama.

| Run | Waktu wall-clock |
|---|---:|
| 1 | 73 ms |
| 2 | 73 ms |
| 3 | 74 ms |
| **Median** | **73 ms** |

Keluaran program:
```text
grid=128 titik=1099136 volume=4.192871 analitik=4.188790 galat=0.000974
```
`--mem-stats` (dicetak runtime saat keluar):
```text
alir-stats: obj=0 cell=0 sbyte=87 sinfo=14 rewind=1 reclaimed_bytes=254
```
Galat relatif 0,000974 < 1e-2 (target benchmark). `cell=0` karena hanya
skalar/string kecil yang dialokasikan dan frame watermark mem-rewind string
sementara; ini data awal performa/memori sebelum geometri SDF, bukan klaim
skalabilitas.

## Benchmark `ukur` fixture

`examples/alir-desain/test.sh` menjalankan 10 fixture (dasar, benda harian,
komentar, 7 galat) pada interpreter dan C; seluruh keluaran byte-identik
dengan `reference.c` dan fixture tersimpan. Contoh prompt `kotak 10 20 30;
bahan kerapatan 1.24 plastik; bola 5; silinder 4 12` menghasilkan volume bola
`523.598776` dan total volume `7126.784565`.

## Verifikasi manual skill (opencode)

- `opencode --version` → `opencode v2.6.1`.
- `skills/install.sh --agen=opencode` dengan `HOME` sementara memasang ke
  proyek temp `.opencode/skills/desain-3d/` berisi `SKILL.md` (frontmatter
  `name` + `description`) dan `references/`; `opencode --standalone debug
  agents` berjalan dan mendaftar agen build (bukti CLI hidup di lingkungan
  ini). Pemeriksaan sesi agen penuh yang benar-benar memuat skill tidak
  dijalankan karena memerlukan layanan/port/kredensial model; yang
  diverifikasi adalah berkas terpasang di jalur resmi `.opencode/skills`
  (dan `.claude/skills` untuk Claude Code) serta lolos tes pemasang.
- Pengukuran opsional 10 tugas "ramah-AI" dengan agen ber-skill tidak
  menghasilkan data independen baru (tidak ada sesi agen terpisah yang
  dijalankan di lingkungan ini); fixture mekanis 10 kasus di atas lulus dan
  skill berisi alur tulis → jalankan → baca JSON → perbaiki. Ini bukan klaim
  tingkat keberhasilan agen.

## Reproduksi cepat

```bash
cd v3
make all check test test-sanitize test-fuzz
make docs-check
cd ..
make release-check
examples/alir-desain/test.sh v3/build/alir-v3
ALIR_BIN=v3/build/alir-v3 examples/alir-desain/ukur < examples/alir-desain/fixtures/dasar.in
```
