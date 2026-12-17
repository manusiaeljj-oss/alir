# ROADMAP Alir

Status saat ini: rilis **v0.2.6** (tag + GitHub Release). Compiler v0.2 sudah
self-hosting dan mandiri (tidak butuh `stage0.c` atau JavaScript).

## Selesai

- v0.1 pipeline demo (`bootstrap.c`), v0.2 native subset.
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

## Berikutnya

- Diagnostik runtime menyertakan nomor baris sumber (mis. `(baris N)`).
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
