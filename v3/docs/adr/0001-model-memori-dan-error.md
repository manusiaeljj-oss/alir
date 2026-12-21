# ADR 0001 — Model memori dan penanganan error

- Status: diterima (diimplementasikan pada v3.0.0; catatan append in-place
  v3.0.1 dan representasi nilai C v3.1.0 ditambahkan)
- Tanggal: 2026-12-20

## Konteks

Alir v3.0 harus aman by-construction: tidak ada pointer mentah di level
bahasa, tidak ada UB di luar blok `unchecked`, dan tidak ada manajemen memori
manual oleh pemakai. Keputusan ini mengikat implementasi compiler maupun
runtime hasil generate.

## Keputusan

### 1. Nilai dengan panjang eksplisit

- `teks` = `(ptr, len)` immutable, byte UTF-8/biner. Panjang selalu dibawa.
- `T[N]` = array tetap, ukuran bagian dari tipe, semantik nilai.
- `T[]` = slice `(ptr, len)`, **hanya** parameter fungsi. Slice tidak boleh
  disimpan, dikembalikan, atau ditangkap; argumen `T[N]`/slice dikonversi
  otomatis. Dengan begitu umur slice selalu ⊆ pemanggilan.
- Tidak ada tipe pointer di permukaan bahasa v3.0.

### 2. Arena: siapa membebaskan

- **Runtime hasil generate** memiliki satu arena proses (bump allocator).
  Semua teks/objek dinamis (`teks_gabung`, `teks_salin`, `alokasi_teks`,
  `teks_dari_arr`) dialokasikan di arena itu. Arena dibebaskan sekaligus saat
  proses keluar; tidak ada `free` manual (tidak ada `bebas_teks`, `alok`,
  `bebas` di bahasa aman v3.0).
- **Konsekuensi:** memori tumbuh sebesar total alokasi selama proses hidup.
  Program panjang yang membangun teks tanpa batas dalam loop akan memakai
  memori tanpa batas; ini batasan v3.0 yang didokumentasikan. Region per-iterasi
  atau pemilik lain (refcount/GC) ditunda ke v3.x.
- **Catatan v3.0.1 (2026-12-21):** untuk pola `s = teks_gabung(s, x)` di
  loop, runtime menambahkan byte operand kanan langsung di puncak tabel byte
  bila `start(s) + panjang(s)` sama dengan puncak. Total byte yang dibangun
  menjadi linear terhadap total byte hasil, bukan kuadratik terhadap panjang
  akhir; handle lama tetap valid karena panjang disimpan per handle dan byte
  lamanya tidak berubah. Arena tetap tanpa free, dan tabel `alir_sinfo`
  masih tumbuh satu entri per hasil gabung/salin/alokasi, jadi metadata tetap
  O(n) meskipun byte total juga O(n). Bila operand kiri bukan di puncak
  (mis. turunan lama setelah induk ditambah), jalur salin tetap dipakai.
- **Catatan v3.1.0 (2026-12-21):** agregat kecil (array/struktur hingga
  4096 byte; array skalar langsung hingga 8192 byte) memakai nilai C datar di
  stack/statis pada backend native (ADR 0005). Ini menghapus pertumbuhan tabel
  `alir_objs`/`alir_cells` per pemanggilan untuk agregat lokal dan membuat
  akses array/field langsung. Agregat di atas ambang, total frame >16 KiB,
  `--no-unboxed`, dan `--kompat-v02` tetap memakai arena tabel lama.
  Metadata string `alir_sinfo` tetap tumbuh per hasil teks (ditunda ke v3.2).
  Rekursi dalam dengan agregat nilai memakai stack C per frame; tidak ada
  panic kedalaman baru, dan `unchecked` pada array nilai dapat merusak stack.
- **Compiler** memiliki satu arena per sesi kompilasi (`Ctx`). Semua AST, IR,
  tabel simbol, dan buffer keluaran dialokasikan dari arena sesi dan
  dibebaskan saat sesi selesai. Tidak ada arena global dan tidak ada state
  mutable antar-sesi; dua sesi kompilasi berurutan atau bersamaan tidak
  berbagi memori mutable.
- Vektor dinamis di dalam compiler memakai kapasitas checked (overflow ukuran
  dan alokasi diperiksa) dan hanya hidup di arena sesi.

### 3. Aritmetika dan pemeriksaan runtime

- `+ - * / %`, negasi unary `-`: selalu terperiksa (overflow, bagi/modulo nol,
  `INT64_MIN / -1` dan `INT64_MIN % -1`).
- `+% -% *%` dan `-%x`: wrapping eksplisit, dihitung pada `uint64_t`
  (terdefinisi di C), dikonversi kembali ke `int64_t`.
- Indeks array/slice/teks, `tulis_byte`, `tulis_arr`, `baca_file`, `arg`:
  terperiksa terhadap panjang/rentang.
- `unchecked "alasan" { ... }` adalah satu-satunya jalan melewati
  pemeriksaan. Alasan tertulis wajib (string literal), dan daftar blok
  `unchecked` beserta berapa cek yang dilepas dicatat di keluaran
  `--explain-checks`. Perilaku di dalam blok `unchecked` berada di luar
  jaminan keamanan (dapat memicu UB C).

### 4. Error handling: panic terstruktur

- Tidak ada `Result`/`Opsi` di v3.0 (ditunda ke v3.x).
- Kegagalan runtime = panic terstruktur, cetak ke stderr:
  `alir panic [<kode>]: <pesan> (baris <N>, kolom <M>)`
  lalu keluar dengan kode **70**. Kode: `overflow`, `bagi-nol`, `modulo-nol`,
  `indeks`, `rentang`, `argumen`, `alokasi`, `panic`.
- Tidak ada unwinding/longjmp; panic tidak dapat ditangkap.
- Galat kompilasi keluar dengan kode **1** dan format `berkas:baris:kolom:
  error[KODE]: pesan` + snippet + saran. Galat pemakaian CLI = 2. Galat
  internal compiler = 3 (tidak boleh terjadi; dilaporkan sebagai bug).

## Alternatif yang ditolak

- Refcount per-teks: menambah beban dan kompleksitas pada setiap penyalinan
  agregat; ditunda sampai ada kebutuhan terukur.
- Manual free (`bebas_teks`): sumber double-free/use-after-free; v0.2 sudah
  menunjukkan biaya metadata dan jendela ABA.
- `Result`/`Opsi` di v3.0: memperluas tipe dan codegen sebelum inti stabil.

## Catatan implementasi (v3.0.0, 2026-12-21)

- Runtime hasil generate memakai tabel objek/sel/byte-string dinamis tanpa
  batas arena tetap; kegagalan alokasi menjadi panic `alokasi` (kode 70).
- Compiler memakai `Ctx` per sesi untuk AST/IR/tabel simbol; buffer sumber
  global (`rawsrc`) hanya scratch driver CLI satu proses.
- `tulis_galat` interpreter menulis byte per byte melalui helper `galat_byte`
  (FFI `write` pada seed; builtin kompat pada compiler v3) sehingga byte NUL
  ikut tertulis.
