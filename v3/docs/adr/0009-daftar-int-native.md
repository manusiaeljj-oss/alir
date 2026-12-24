# ADR 0009 — Koleksi native `daftar_int`/`daftar_float`

- Status: **diusulkan** (final untuk v3.7.0; diimplementasikan, menunggu
  penerimaan reviewer)
- Tanggal: 2026-12-24 (keputusan final v3.7.0)
- Prasyarat: ADR 0001 (arena/panic), ADR 0005 (nilai C), ADR 0007
  (dogfooding), ADR 0008 (frame watermark arena), ADR 0012/0013 (`float`)

## Konteks

Compiler v3 masih memakai `daftar_int` sebagai koleksi dinamis di dialek
v0.x/`--kompat-v02`. Di sumber compiler v3.6.0 terdapat 82 `daftar_baru`,
296 `daftar_ambil`, 154 `daftar_ubah`, 67 `daftar_dorong`, 68
`daftar_panjang`, dan 179 anotasi tipe `daftar_int`. **[S]** Seed v0.2
menyediakan `daftar_int` dengan `build/seed`/`--kompat-v02` tanpa watermark
dan gagal dengan `alir: daftar tidak dikenal` (bukan panic), bukan semantik
yang layak untuk program pengguna v3.

Aplikasi desain (Flowform) membutuhkan koleksi yang tumbuh untuk vertex,
indeks segitiga, token JSON, dan buffer byte/teks. Kebutuhan ini tidak dapat
dipenuhi array tetap (batas awal tidak diketahui) maupun `teks_gabung`
(berbiaya kuadratik pada pola campuran; lihat ADR 0017). **[S+I]**

## Keputusan

### Tipe, API, dan nama builtin
Dua tipe koleksi baru di bahasa aman v3 (tersedia di mode native; mode
`--kompat-v02` mempertahankan `daftar_int` v0.2):

| Tipe | Elemen | Builtin | Tipe hasil |
|---|---|---|---|
| `daftar_int` | `int` (64-bit) | `daftar_baru()` | `daftar_int` |
| | | `daftar_dorong(d, v)` | `int` (nilai `v`, seperti v0.2) |
| | | `daftar_ambil(d, i)` | `int` |
| | | `daftar_ubah(d, i, v)` | `int` (nilai `v`) |
| | | `daftar_panjang(d)` | `int` |
| | | `daftar_bebas(d)` | `int` (0) |
| `daftar_float` | `float` (bit binary64) | `daftar_f_baru()` | `daftar_float` |
| | | `daftar_f_dorong(d, v)` | `float` (nilai `v`) |
| | | `daftar_f_ambil(d, i)` | `float` |
| | | `daftar_f_ubah(d, i, v)` | `float` (nilai `v`) |
| | | `daftar_panjang(d)` | `int` |
| | | `daftar_bebas(d)` | `int` (0) |

`daftar_panjang` dan `daftar_bebas` menerima kedua tipe daftar (pemeriksaan
tipe statis membedakan elemen lewat `TYK_DAFTAR` + `ty_a`). Varian float
memakai awalan `daftar_f_*` agar tidak membutuhkan overloading/generics dan
nama tetap stabil untuk ADR 0006/0014. Nama-nama ini menjadi builtin
tercadang di v3.7.0 (dicatat di `MIGRATION.md`). Di `--kompat-v02` nama
`daftar_f_*` ditolak agar dialek seed tidak berubah.

### Handle `(indeks, generasi)`
- Handle adalah satu `int64` positif: bit rendah 24 bit = `indeks + 1`
  (slot aktif 0..16.777.214), bit tinggi 39 bit = generasi (mulai 1).
  Nilai `0` tidak valid. **[I]**
- Pembuatan daftar mengambil generasi dari penghitung global monoton yang
  **tidak ikut di-rewind**. Slot baru menyimpan generasi itu. Handle lama
  dengan generasi berbeda ditolak dengan panic `handle-basi` (kode 9, keluar
  70); indeks di luar tabel aktif juga `handle-basi`, bukan segfault/ABA.
  **[S]** (slotmap, slotmap-careful, Weissflog)
- Penghitung generasi tidak pernah melilit. Bila ruang generasi 39 bit habis,
  pembuatan daftar ditolak dengan panic `alokasi` deterministik; slot tidak
  pernah dipakai ulang dengan generasi yang sama. Ini adalah kasus teoretis
  (±5,5×10^11 pembuatan daftar) dan diuji lewat unit C pemaksa batas, bukan
  menunggu hitungan nyata. **[I]**
- `daftar_bebas` membebaskan buffer dan menonaktifkan slot seketika; handle
  itu dan handle yang sudah melewati rewind frame menjadi basi (`handle-basi`).
  Slot tidak dipakai ulang oleh pembuatan berikutnya sampai rewind, sehingga
  tabel baris tetap monoton dalam satu frame.

### Penyimpanan dan interaksi frame watermark (ADR 0008)
- Header slot (`data, len, cap, generasi, jenis`) dan buffer elemen hidup di
  tabel runtime di luar arena `alir_cells`/`alir_sbytes`. Elemen `daftar_int`
  dan `daftar_float` disimpan sebagai `int64_t` (bit binary64 untuk float).
  **[I]**
- `AlirMark` mendapat bidang tambahan `ndaftar` = jumlah slot aktif saat
  fungsi frame-aman masuk. Saat `alir_arena_rewind`, semua slot dengan indeks
  `>= ndaftar` dibebaskan buffernya (diisi pola `0xA5` bila
  `--poison-rewind`/`ALIR_POISON_REWIND=1`), lalu tabel slot dipotong ke
  `ndaftar`. Generasi baru tetap dari penghitung global sehingga handle basi
  tidak dapat menunjuk daftar baru. **[I]**
- `daftar_dorong`/`daftar_ubah` yang dipanggil callee pada daftar milik
  pemanggil tidak menyentuh arena dan tidak mematikan rewind: slot pemanggil
  berada di bawah `ndaftar` callee, jadi rewind callee tidak membebaskannya.
  Alternatif "callee yang menumbuhkan daftar luar dianggap bocor dan mematikan
  rewind" ditolak karena fungsi pembantu pendorong menjadi tidak dapat
  di-rewind padahal daftarnya dimiliki pemanggil; dengan `ndaftar` rewind
  tetap O(1) amortis dan benar. **[I]**
- `daftar_dorong` ke daftar lokal frame-aman tumbuh di luar arena; saat frame
  kembali, buffer dibebaskan oleh rewind dan biaya memorinya datar terhadap
  jumlah panggilan.
- Aturan escape (§15) diperlakukan seperti `teks`: menugaskan handle ke
  `state` global, menulisnya lewat parameter, atau mengembalikannya
  mematikan frame rewind (alasan `menulis teks ke global`/`lewat parameter`/
  `tipe kembalian tidak di-rewind` pada `--explain-memory`). Daftar di dalam
  struct/array juga dianggap berbahaya (`cg_fdanger`/`cg_has_teks`). **[I]**

### Pertumbuhan, batas memori, dan panic
- Kapasitas awal 4 elemen (untuk `perakit` awal 64 byte); di bawah 256 elemen
  tumbuh 2×; pada/atas 256 elemen tumbuh `cap + cap/4 + 192` (kurva Go
  `threshold=256`, [`S+I`]). Perhitungan kapasitas baru memakai aritmetika
  `int64`/`size_t` terperiksa; luapan ukuran menjadi panic `alokasi`.
- Batas `ALIR_MEM_LIMIT_BYTES`/`ALIR_RUNTIME_LIMIT_BYTES` menghitung
  **kapasitas aktif** tabel runtime (arena + tabel slot daftar) dan
  **kapasitas buffer daftar** di luar arena. Sebelum `realloc` tumbuh,
  runtime memanggil hook memori dengan delta kapasitas; bila melewati batas
  → panic `alokasi` (kode 7) sebelum alokasi. Saat `daftar_bebas`/rewind
  membebaskan buffer, kapasitas buffer dikurangkan dari pemakaian (arena
  tabel tetap seperti v3.6: kapasitas puncak tidak menyusut). **[I]** Keputusan
  ini membuat loop frame yang membuat/membebaskan daftar besar tetap datar
  terhadap batas, bukan menabung kuota seumur proses.
- Indeks `daftar_ambil`/`daftar_ubah` di luar `0 <= i < panjang` menjadi
  panic `indeks` (kode 4), bukan crash. Handle basi/0/salah jenis menjadi
  `handle-basi` (kode 9) atau `argumen` bila jenis tidak cocok (tidak dapat
  terjadi dari kode terverifikasi).
- `--mem-stats` tetap mencetak format lama dan ditambah kolom `daftar=` dan
  `daftar_bytes=` (puncak slot aktif dan puncak byte kapasitas buffer daftar;
  deterministik). `reclaimed_bytes` ikut menghitung byte buffer daftar yang
  dibebaskan rewind/free. **[I]**

### Satu implementasi runtime untuk backend C dan interpreter
Inti runtime koleksi ditulis sekali dalam header C bersama (`alir_coll_rt.h`)
dengan fungsi status (`COLL_OK/STALE/INDEX/ALLOC/INVALID`) tanpa ketergantungan
pada panic/arena; wrapper backend C menerjemahkan status ke `alir_panic`
dengan baris/kolom program, sedangkan interpreter memanggil inti yang sama
lewat FFI internal (`ffi_coll`, `ffi_coll_append`, `ffi_coll_read`) lalu
memetakan status ke `ip_panic` dengan source map yang sama. Dengan begitu
pertumbuhan, generasi, dan batas indeks identik di kedua backend. **[S+I]**

## Alternatif yang ditolak
- **Array tetap berkapasitas global:** membutuhkan ≥228,9 MiB pada batas
  keras ADR 0004 dan tidak mengikuti `--limit` pengguna. **[S]**
- **Buffer daftar di arena `alir_cells`:** `daftar_dorong` ke daftar milik
  pemanggil dari callee akan menumbuhkan sel di frame callee; rewind callee
  dapat membebaskan/menggantungkan buffer pemanggil atau memaksa taint seluruh
  call graph. Menyimpan buffer di luar arena + `ndaftar` menghindari keduanya.
  **[I]**
- **Tanpa generation counter:** ABA saat frame rewind memakai ulang indeks;
  handle basi bisa menunjuk daftar baru. Ditolak. **[S]**
- **Overload `daftar_baru`/generic:** belum ada generics; varian `daftar_f_*`
  eksplisit dan mudah didiagnosis. **[I]**

## Rencana tes
- Unit/grid interpreter == C bit-demi-bit untuk `daftar_int`/`daftar_float`
  (nilai tepi float, `-0.0`, subnormal, `DBL_MAX`), `--no-opt`, `--no-unboxed`,
  `--no-frame-rewind`, `--poison-rewind`.
- Handle basi: `daftar_bebas` lalu `ambil/ubah/dorong/panjang/bebas` →
  panic `handle-basi` kode 9 keluar 70 di interp dan C; rewind frame dengan
  `--poison-rewind` tidak memicu sanitizer/UB; slot yang dibuat ulang
  mendapat generasi baru.
- Escape: daftar dikembalikan, disimpan ke global, lewat parameter →
  `--explain-memory` melaporkan rewind dimatikan; daftar lokal frame-aman
  dibebaskan/datar; daftar pemanggil yang didorong callee tetap hidup.
- Panic `indeks` untuk indeks negatif/di luar panjang (kode 4, keluar 70).
- `ALIR_MEM_LIMIT_BYTES`: pertumbuhan buffer melewati batas → panic `alokasi`
  kode 70 tanpa kerusakan/ASan; rewind membebaskan buffer dan memulihkan
  kuota; `--mem-stats` deterministik (slot/byte puncak, reclaimed).
- Benchmark 10^6 `daftar_dorong` int dan float (waktu, `--mem-stats`,
  pertumbuhan kapasitas) dicatat di `v3/bench/RESULTS-v3.7.0.md`.
- Program v3.6.0 yang valid tetap identik; mode `--kompat-v02` tetap memakai
  daftar v0.2.

## Konsekuensi
- `daftar_int`/`daftar_float` tersedia untuk program pengguna v3; compiler
  sendiri tetap memakai `daftar_int` v0.2 lewat `--kompat-v02`.
- `v3/tests/compat/` ditambah kasus v3.6.0; `MIGRATION.md` mencatat nama
  builtin baru yang dapat menabrak identifier pengguna.
