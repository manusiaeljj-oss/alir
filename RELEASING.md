# Langkah rilis Alir

1. Perbarui `VERSION`, `CHANGELOG.md` (entri `## v<versi> - YYYY-MM-DD`),
   `README.md`, `v3/README.md`, `v3/docs/spec.md`, dan `MIGRATION.md`.
2. Untuk perubahan batas/metrik, perbarui ADR terkait. Perubahan batas ADR
   diajukan berstatus "diusulkan" sampai disetujui reviewer.
3. Jalankan:
   ```bash
   make -C v3 metrics
   make -C v3 docs-check
   make release-check
   ```
4. `make release-check` menjalankan pemeriksaan versi, docs-check,
   `make dist-check` (ekstrak tarball bersih lalu `all check test bench`),
   serta seluruh gerbang v3 (`check`, `test`, `test-sanitize`, `test-fuzz`).
5. Periksa hasil `dist/alir-<versi>.tar.gz` dan sha256-nya. Tarball memuat
   seluruh pohon yang dirujuk dokumen dan Makefile (termasuk `v3/bench`,
   `v3/tests`, `selfhost`, `stdlib`, `examples`, `legacy`, `.github`).
6. Setelah disetujui: merge PR, buat tag `v<versi>` pada commit di `main`,
   push tag, buat GitHub Release dengan aset `alir-<versi>.tar.gz` dan catatan
   dari `CHANGELOG.md`.
7. Jangan mengubah `selfhost/`; seed v0.2 beku. Jangan menciptakan kembali
   branch fase yang sudah dihapus setelah merge.

Catatan: `make -C v3 bench` menjalankan jalur C dan interpreter; untuk smoke
cepat pakai `ALIR_BENCH_TIMEOUT=2 make -C v3 bench`.
