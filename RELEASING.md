# Prosedur rilis Alir

Rilis tambalan (patch) tidak boleh mengandalkan "lolos di perangkat sendiri";
bukti yang sah adalah job CI wajib yang hijau pada commit yang akan di-tag.

## Persiapan

1. Semua perubahan ada di `main` lewat PR per fase; branch fase sudah di-merge.
2. Perbarui `VERSION`, `CHANGELOG.md` (`## v<versi> - YYYY-MM-DD`),
   `README.md`, `v3/README.md`, `v3/docs/spec.md`, `MIGRATION.md`, dan
   `v3/bench/` (`RESULTS-v<versi>.md`). Perubahan batas/metrik dicatat di ADR.
3. Regenerasi `v3/compiler.c` sampai fixpoint; perbarui angka metrics di
   README/ADR. `make -C v3 docs-check` harus hijau.
4. Pastikan `.github/required-jobs.txt` memuat seluruh job CI wajib (nama
   persis job GitHub Actions); job Alpine ditandai `opsional:`.

## Gerbang mekanis sebelum tag

Jalankan setelah perubahan final di-push ke `main`:

```bash
scripts/release-gate.sh <versi>
```

Skrip menolak (kode keluar bukan nol) kecuali:

- `git status` bersih dan `HEAD == origin/main`;
- `VERSION`, `CHANGELOG.md`, `README.md`, dan `version-check.py` konsisten
  dengan `<versi>`;
- semua job wajib di `.github/required-jobs.txt` pada commit `HEAD` berstatus
  `success` (diambil lewat `gh api`; job opsional dicatat sebagai peringatan);
- `make -C v3 all check docs-check release-check` hijau pada build bersih
  (`ALIR_REQUIRE_SANITIZERS=1` sehingga SKIP sanitizer dihitung gagal).

Skrip **tidak** membuat tag. Ia hanya mencetak `SIAP TAG` atau alasan
penolakan.

## Tag dan rilis

1. Buat tag `v<versi>` pada commit `main` yang sudah dicetak `SIAP TAG`, lalu
   push tag (jangan pernah menandai commit yang CI-nya merah).
2. Tarball `dist/alir-<versi>.tar.gz` harus dibangun dari commit yang sama.
   Jalankan `make dist-check` (atau `./dist.sh`) dan catat SHA-256-nya:
   `sha256sum dist/alir-<versi>.tar.gz`.
3. Buat GitHub Release dengan catatan dari `CHANGELOG.md`, unggah aset
   `alir-<versi>.tar.gz` dari artefak CI bila tersedia (atau tarball yang
   dibangun dari commit tag), dan cantumkan SHA-256 di catatan rilis.
4. Jangan mengubah `selfhost/` (seed v0.2 beku) dan jangan menciptakan ulang
   branch fase yang sudah dihapus.

## Definisi selesai rilis

- CI hijau pada commit yang di-tag: seluruh job wajib
  `.github/required-jobs.txt` `success`; `dist-smoke` hijau; `dist-smoke-alpine`
  hijau atau tercatat sebagai peringatan dengan akar masalah **[B]**.
- `scripts/release-gate.sh <versi>` mencetak `SIAP TAG` (dijalankan sebelum
  tag dibuat).
- `make -C v3 all check` fixpoint GCC/Clang `-O0`/`-O2`; `make -C v3 test`
  0 gagal; `ALIR_REQUIRE_SANITIZERS=1` (SKIP = 0); `test-sanitize`,
  `test-fuzz` multi-seed, differential stage-1 vs kanonik, dan korpus robust
  bersih.
- Korpus emas `v3/tests/compat/` (v3.5.0/v3.6.0/v3.7.0) identik; tidak ada
  perubahan perilaku program valid.
- `docs-check`, `release-check`, `dist-smoke` hijau; tarball dibangun dari
  commit tag; SHA-256 dicatat di catatan rilis/artefak.

Catatan: `make -C v3 bench` menjalankan jalur C dan interpreter; untuk smoke
cepat pakai `ALIR_BENCH_TIMEOUT=2 make -C v3 bench`.
