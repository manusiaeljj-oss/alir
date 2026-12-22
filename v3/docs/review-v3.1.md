# Tinjauan temuan v3.1.0

Status awal diperiksa ulang di mesin ini pada 2026-12-22 (branch `v3.2-fase-0`).
Tabel ini diperbarui pada tiap fase v3.2.0.

| # | Temuan | Status awal (reproduksi) | Fase perbaikan | Status akhir |
|---|---|---|---|---|
| 1 | `v3/bench/` hilang dari tarball; `make -C v3 bench` gagal dari tarball; klaim 137→15 MiB tak terverifikasi | **Terbukti**: ekstrak `dist/alir-3.1.0.tar.gz` → `v3/bench` tidak ada; `dist.sh` hanya menyalin subset; nama `BASELINE-v3.0.1.md` vs rujukan `RESULTS-v3.1.0.md` | Fase 1 | **selesai**: tarball memuat `v3/bench` (baseline+results+program+runner) dan seluruh pohon yang dirujuk; `make dist-check` dari tarball bersih hijau (`all check test bench`); `RELEASING.md` + `make release-check` |
| 2 | Compiler sendiri tidak lolos `--typecheck` mode native (`daftar_int`), tetapi README berbunyi seolah compiler ikut "aman secara konstruksi" | **Terbukti**: `./v3/build/alir-v3 --typecheck v3/compiler.alir` → `E3003 daftar_int bukan bagian bahasa Alir v3 aman` di `v3/compiler.alir:235:8`, keluar 1 | Fase 3 (kata-kata), Fase 5 (dogfooding) | **selesai**: README "Status dan batas" jujur + ADR 0007 inventaris celah/urutan port; bukti `v3/native/lexer.alir` native lulus differential 92 berkas 0 mismatch vs `--tokens` |
| 3 | Impor diekspansi teks, namespace tunggal; tabrakan lintas modul dan span diagnostik salah | **Terbukti**: `a.alir` (`publik helper`), `b.alir` (`helper`), `main.alir` impor `sebagai A`/`sebagai B` → `E3001` menunjuk `main.alir:3:8`, bukan `b.alir:1` | Fase 4 | **selesai**: ADR 0006; namespace per modul, `publik` ditegakkan (E4001, saran berkas:baris), alias & impor tanpa alias (E4002 di titik impor), source map untuk diagnostik/panic/`--explain-checks` menunjuk b.alir:1/2/3/4; `--kompat-modul` & `--kompat-v02` lama; stdlib publik; tes modul + fuzz multi-modul |
| 4 | README/ADR/CHANGELOG basi: LOC 8.837, ADR hanya 0001–0004, header Makefile "v3.0 phase 0" | **Terbukti**: LOC efektif hitungan ADR 0004 sekarang **9.818**; README belum menyebut ADR 0005; `v3/Makefile` baris 1 masih "Alir v3.0 — phase 0 harness" | Fase 3 | **selesai**: `make metrics` (awal Fase 3: LOC 9818/compiler.c 1322570 B/stage1 532960 B; akhir v3.2: 10920/1443849 B/593600 B), `make docs-check` memeriksa angka/ADR/path/versi (gagal saat README LOC diubah 9999), ADR 0004 revisi v3.2 disetujui 2026-12-22 (LOC ≤13000/≤12000, binary ≤640/600 KiB), header Makefile diperbarui |
| 5 | Fuzz hanya satu seed tetap (40/80, seed 1); tidak ada job panjang/terjadwal/artefak | **Terbukti**: `v3/Makefile:test-fuzz` hardcode `40 1` dan `80 1`; `.github/workflows/ci.yml` hanya menjalankan itu | Fase 2 | **selesai**: `test-fuzz` lokal cepat + `test-fuzz-long` berparameter N/seed; CI PR seed=`run_number` (60/120), nightly (300/600), artefak kegagalan diunggah, seed+perintah reproduksi dicetak |
| 6 | C hasil generate dikompilasi `-w`; warning `-Wall -Wextra` dibungkam | **Terbukti**: `-Wall -Wextra` pada `v3/compiler.c` = 29 warning `-Wunused-function`; C `arith.alir` = 47 warning `-Wunused-function` (gcc & clang); `-w` ada di `v3/Makefile`, `v3/alir`, `v3/tests/run.sh`, `sanitize.sh` | Fase 2 | **selesai**: `ALIR_UNUSED` pada helper runtime/fungsi/variabel generate; semua build v3 memakai `-Wall -Wextra -Werror` (gcc & clang); supresi hanya seed v0.2/stage-1 seed terdokumentasi di `v3/docs/compiler-warnings.md`; CI matriks gcc+clang |
| 7 | `v3/alir` memakai `mktemp` tanpa `trap`; file sementara tertinggal saat SIGINT | **Terbukti**: `tmp_file()` di `v3/alir` tidak mendaftarkan trap; `cmd_run` membuat `$ctmp` dan `$ctmp.bin` tanpa cleanup bila dihentikan | Fase 2 | **selesai**: `tmp_paths` + `trap EXIT/INT/TERM`; tes `tests/trap_check.py` mengirim SIGINT dan memastikan TMPDIR kosong |
| 8 | Workflow CI tidak ikut tarball | **Terbukti**: `tar -tzf dist/alir-3.1.0.tar.gz \| grep .github` kosong | Fase 1 | **selesai**: `.github/workflows/ci.yml` ikut tarball dan ditambah job `dist-smoke` |

## Catatan reproduksi

- Tarball: `tar -tzf dist/alir-3.1.0.tar.gz | grep 'v3/bench'` tidak mengeluarkan apa pun.
- Typecheck native: `v3/build/alir-v3 --typecheck v3/compiler.alir` keluar 1 dengan E3003.
- Modul: tiga berkas di direktori sementara; pesan galat menunjuk baris berkas utama karena ekspansi teks menghapus batas berkas.
- LOC efektif dihitung dari `v3/compiler.alir` + `v3/src/*.flow` kecuali `src/rt_text.flow`, tanpa baris kosong/komentar (`make -C v3 metrics`).
- Warning diukur dengan `gcc`/`clang -std=c11 -O2 -Wall -Wextra -c` (tanpa `-Wno-unused-function`).
