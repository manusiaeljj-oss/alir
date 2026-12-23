# ADR 0007 — Rencana dogfooding compiler ke subset aman

- Status: diterima untuk tahap pertama v3.2.0 (lexer native)
- Tanggal: 2026-12-22

## Konteks

Compiler v3 (`v3/compiler.alir` + `v3/src/*.flow`, ~10.920 LOC efektif)
masih ditulis dalam dialek v0.x dan dibangun dengan `--kompat-v02`. Ia
memakai `daftar_int` (daftar handle heap) secara masif dan satu FFI `write`
di `src/galat.flow`. Program pengguna sudah aman secara konstruksi di mode
native, tetapi compiler itu sendiri belum lolos `--typecheck` native.

## Inventaris celah bahasa

Dihitung dari sumber compiler (perkiraan kemunculan, 2026-12-22):

| Fitur yang dipakai compiler | Ada di v3 native? | Catatan |
|---|---|---|
| `daftar_int` (`daftar_baru/ambil/ubah/dorong/panjang/bebas`) | **tidak** (hanya `--kompat-v02`) | 242 `daftar_ambil`, 124 `daftar_ubah`, 65 `daftar_baru`, 64 `daftar_panjang`, 53 `daftar_dorong`, 148 anotasi tipe `daftar_int` |
| `ekstern fungsi write` (FFI `write` di `galat.flow`) | **tidak** | dapat diganti builtin `tulis_galat`/`tulis_byte` |
| `ptr`, `alok`, `bebas`, `ptr_set`, `ptr_byte` | tidak dipakai compiler | hanya di suite v0.2/kompat |
| `bebas_teks` | tidak dipakai compiler v3 | `--kompat-v02` no-op; arena runtime |
| `T[]` slice, `T[N]` array nilai C, `struktur`, `enum`, `teks`, `bool` | **ya** | dipakai di `v3/native/lexer.alir` |

## Opsi pengganti struktur data

1. **Array tetap berkapasitas + penghitung panjang** (`int[CAP]` + `len`),
   sesuai batas resource ADR 0004. Sudah dibuktikan di lexer native
   (`LBUF int[1048576]`, `teks` untuk sumber). Kelebihan: nol runtime heap,
   deterministik; kekurangan: kapasitas tetap harus dipilih per struktur
   (token, AST, IR) dan harus dicek terhadap limit ADR 0004.
2. **Pustaka vektor aman baru di bahasa** (mis. `vektor_int` di stdlib
   berbasis pertumbuhan array/arena). Lebih nyaman untuk port masif, tetapi
   menambah fitur bahasa/stdlib dan harus melewati review ADR baru; ditunda
   sampai array tetap terbukti tidak cukup.
3. Tetap `daftar_int` hanya di `--kompat-v02`; tidak dipakai kode native.

Keputusan tahap pertama: **opsi 1** (array tetap + penghitung), tanpa
perubahan bahasa.

## Hasil pengukuran array besar dan lexer native

- `v3/native/lexer.alir` (native, tanpa `daftar_int`) ~300 LOC; seluruh
  korpus 92 berkas (tests, stdlib, selfhost/examples) identik 0 mismatch
  dengan `alir-v3 --tokens`, termasuk galat lexer (`make -C v3
  test-lexer-native`).
- Lexer native memakai `state LBUF: int[1048576]` global. Karena melewati
  ambang nilai C ADR 0005, array ini jatuh ke jalur tabel (objek 8 MiB;
  `--explain-memory` melaporkan "melewati ambang"), bukan stack/statis nilai
  C. Untuk pemakaian ini cukup cepat: pada `v3/compiler.alir` (62.662 byte,
  14.427 token) median 0,0266 dtk (~542.000 token/dtk) vs `alir-v3 --tokens`
  0,0200 dtk (~721.000 token/dtk), yaitu ~0,75x; dua pass (validasi lalu
  cetak) dan operasi checked menjelaskan selisihnya.
- Prasyarat sebelum port parser/IR: butuh pembacaan streaming atau buffer
  input lebih kecil/bertahap (atau kapasitas per-modul) agar tidak selalu
  mengalokasikan tabel 8 MiB; jika kecepatan menjadi target, optimasi satu
  pass + buffer token perlu ditambahkan. Tidak ada perubahan bahasa yang
  diminta pada tahap ini.

## Urutan port berikutnya (estimasi LOC sumber v3.1/v3.2)

| Urutan | Modul | LOC | Alasan/ketergantungan |
|---:|---|---:|---|
| 0 | `src/galat.flow` | 8 | **selesai** (`v3/native/galat.alir`) di v3.4.0; smap_* menunggu ADR 0009 |
| 1 | `src/lexer.flow` | 281 | **selesai** di `v3/native/lexer.alir` |
| 2 | `src/parser.flow` | 751 | butuh token/AST vektor aman; bergantung lexer |
| 3 | `src/ctx.flow` | 903 | tabel simbol/tipe; butuh vektor |
| 4 | `src/sema_tables.flow` | 496 | resolver/tipe; setelah ctx |
| 5 | `src/sema.flow` | 800 | typechecker; setelah sema_tables |
| 6 | `src/ir.flow` | 1144 | lowering IR; setelah sema |
| 7 | `src/verify.flow` | 739 | verifier; setelah IR |
| 8 | `src/opt.flow` | 1050 | optimizer interval; setelah verifier |
| 9 | `src/interp.flow` | 1053 | interpreter referensi; setelah IR |
| 10 | `src/cgen.flow` | 1861 | backend C; setelah IR |
| 11 | `compiler.alir` driver | 1705 | CLI/ekspansi modul; terakhir |

Total ~10.920 LOC; urutan ini menjaga setiap tahap dapat diuji differential
terhadap modul lama sebelum modul berikutnya dipindah. `v3/compiler.alir`
tetap dibangun dengan seed v0.2 (`--fast` untuk stage-1 karena batas output
seed 1 MiB; canonical `v3/compiler.c` tetap C penuh) selama transisi.
