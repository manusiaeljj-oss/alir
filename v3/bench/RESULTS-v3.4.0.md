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

Diisi setelah Fase 1–3 selesai.
