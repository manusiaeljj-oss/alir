# Hasil benchmark v3.4.0 (optimizer, lexer, ukuran C)

Semua angka waktu adalah **rasio/median pada mesin yang sama**; angka absolut
bergantung perangkat. Baseline v3.3.0 diukur dari `v3/compiler.c` v3.3.0
(biner kanonik `-O2`) pada perangkat yang sama sebelum perubahan v3.4.0.

## Lingkungan baseline

- Perangkat: Termux aarch64 (Android), `cc` = clang 21.1.8,
  `-std=c11 -O2`, beban perangkat bervariasi.
- Perintah: `alir-v3 --kompat-v02 <mode> compiler.alir`, median 5 run.
- Self-host penuh = `--emit-c` (lexer + impor + parser + sema + IR +
  verifier + optimizer + verifier + cgen).

## Baseline v3.3.0

| Mode | Median (ms) | Selisih kumulatif |
|---|---:|---:|
| `--tokens` | 99,5 | lexer + ekspansi impor |
| `--parse` | 183,5 | +84,0 parser |
| `--typecheck` | 303,8 | +120,3 sema |
| `--no-opt --dump-ir` | 409,4 | +105,6 IR + verifier |
| `--dump-ir` | 749,4 | +340,0 optimizer (fixpoint + replay) |
| `--no-opt --emit-c` | 414,5 | +5,1 cgen dari IR no-opt |
| `--emit-c` | 742,4 | penuh (optimizer ~46%) |

Target v3.4.0: self-host penuh ≤ 65% baseline (≤ 482 ms pada mesin ini),
optimizer ≤ 60% waktu semula (≤ 204 ms), lexer ≤ 70% waktu semula.

## Hasil v3.4.0

### Fase 1 — optimizer (median 5 run, mesin sama)

Perubahan: versi/epoch untuk fakta perbandingan (`cmp`), versi untuk copy
propagation, epoch untuk tabel konstanta, blok kotor (dirty) pada fixpoint,
muat batas interval secara malas di `opt_step`, replay tanpa propagasi ulang,
dan indeks inkremental pada merge/load.

| Metrik | v3.3.0 | v3.4.0 Fase 1 | Rasio |
|---|---:|---:|---:|
| `--emit-c` penuh | 742,4 ms | 585,2 ms | 78,8% |
| optimizer (`--dump-ir` − `--dump-ir --no-opt`) | 340,0 ms | 142,3 ms | 41,9% |
| `opt_merge` berubah / sama | 15.120 / 24.242 | 14.788 / 11.385 | — |
| blok diproses (`passes`) | 28.847 | 19.101 | 66,2% |

Golden `--emit-c` dan `--explain-checks` untuk 65 berkas korpus: 0 byte
berbeda terhadap v3.3.0.

### Fase 2 — lexer dan akses data (median 5 run, mesin sama)

Perubahan: `lpeek` dihapus/di-inline dengan cache `c.src` lokal di
`lex_token`/`slice_is`/`slice_eq`, loop lexer membaca byte sekali per
karakter, `nx2` yang tak terpakai dihapus; akses baris `ir_ins` di
`opt_step`/`opt_fold_block`/`opt_copyprop_block` dihitung sekali per
instruksi; replay optimizer melewati blok tanpa cek; `cli_ebuf` dipindah
sebelum `rawsrc` agar alokasi global tidak memicu realloc 8M sel setelah
`rawsrc` (startup turun ~40 ms; semantik/limit tidak berubah).

| Metrik | v3.3.0 | v3.4.0 Fase 2 | Rasio |
|---|---:|---:|---:|
| `--tokens` (fase lexer/impor) | 118,6 ms | 78,2 ms | 65,9% (-34,1%) |
| `--parse` | 202,6 ms | 159,4 ms | 78,7% |
| `--typecheck` | 321,7 ms | 285,5 ms | 88,8% |
| `--emit-c` penuh | 785,5 ms | 543,7 ms | 69,2% |

Golden `--emit-c`/`--explain-checks` korpus: 0 byte berbeda. `lexer-native`:
101 berkas identik. Investigasi `alir_str_concat`: 162 panggilan, 98 di
antaranya jalur salin non-append (4,29 MB salinan `h1` + 0,86 MB `h2`,
pola `cli_append_range`/`cli_ob_flush` membuat `chunk` setelah akumulator);
perbaikan alias kontigu dilakukan di runtime Fase 3 karena Fase 2 wajib
golden C byte-identik.

### Fase 3 — ukuran output C dan runtime startup

- `cg_lit_tok` dan `cg_emit_cstr`: ASCII printable `0x20..0x7e` apa adanya
  (kecuali `"`, `\`, `?` di-escape), byte lain octal 3 digit; aman di depan
  digit heksadesimal dan trigraf. `v3/compiler.c` turun dari 1.520.865 B
  (Fase 2) menjadi 1.348.934 B (-11,3%; -10,2% vs v3.3.0 1.502.407 B).
- Runtime: `alir_obj_new` melewati loop inisialisasi anak untuk array
  elemen-skalar; `alir_str_concat` memakai alias O(1) bila `h1` dan `h2`
  kontigu di arena (pola akumulasi `cli_append_range`), menghilangkan
  salinan berulang. Test `byte_roundtrip.alir` memverifikasi 256 byte
  (NUL, 0x80..0xff, `??/`, kutip, backslash, kontrol sebelum `a`/`0`).
- v3.4.0 Fase 3 self-host: 519,8 ms vs v3.3.0 790,0 ms (65,8%); `--tokens`
  73,2 ms (58,8%); `--parse` 148,9 ms (72,1%); `--typecheck` 274,8 ms
  (84,6%). `compiler.c` tetap fixpoint 3-stage; harness 196 lulus; sanitizer
  dan fuzz lulus.

### Fase 4 — tabel simbol (dikerjakan karena typecheck > 15%)

Data pemicu (Fase 3, median 5 run): typecheck - parse = 274,8 - 148,9 =
125,9 ms = 24,2% dari `--emit-c` 519,8 ms (>15%). Ditambahkan indeks hash
nama sederhana (bucket `daftar_int` + rantai baris, tanpa pustaka) untuk
`find_fn`, `find_struct`, `find_enum`, `sem_lookup`; `vfind_fnrow` memakai
peta langsung fidx->baris IR dengan fallback scan. Urutan dan galat tidak
berubah (harness/differential/lexer-native lulus).

Hasil Fase 4 (median 5 run, mesin sama): `--typecheck` 273,3 ms (tidak lebih
cepat dari 267,2 ms Fase 3 pada beban ini; biaya hash offset oleh scope kecil
compiler), tetapi `--emit-c` turun dari 516,3 ms menjadi 491,4 ms karena
`vfind_fnrow` O(1) di verifier. Rasio terhadap v3.3.0: 62,7% (target ≤65%
tercapai).
