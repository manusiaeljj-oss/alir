# ADR 0006 — Sistem modul native (namespace, publik, source map)

- Status: diterima untuk v3.2.0
- Tanggal: 2026-12-22

## Konteks

v3.1 mengekspansi `impor` secara tekstual sebelum lexer dan berbagi satu
namespace. Akibatnya dua modul tidak boleh punya nama yang sama, `publik`
tidak ditegakkan, dan lokasi diagnostik menunjuk berkas utama hasil ekspansi
alih-alih berkas asli.

## Keputusan

### 1. Namespace per berkas

Mode native (bukan `--kompat-v02`) memberi namespace per modul. Modul impor
mendapat prefix stabil `m<indeks>_` pada nama deklarasi tingkat atasnya
(`fungsi`, `struktur`, `enum`, varian enum, `state` global) dan semua
rujukan internalnya. Berkas utama (root) tidak di-prefix agar program
satu-berkas tidak berubah dan kolom diagnostiknya tetap sama. Nama field
struktur, parameter/lokal, dan nama builtin tidak di-mangle.

### 2. `publik` ditegakkan

Hanya deklarasi `publik` yang boleh dirujuk lintas modul. Akses `A.nama`
atau impor tanpa alias ke nama non-publik menghasilkan `E4001` di lokasi
pemakaian dengan saran `tambahkan publik di <berkas>:<baris>`. Akses ke nama
yang tidak ada di modul target menghasilkan `E4003`.

### 3. Alias dan impor tanpa alias

- `impor "x.alir" sebagai A;` hanya membuka akses `A.nama` (ke publik).
  `A.nama` ditulis ulang ke nama ter-mangle modul target.
- `impor "x.alir";` tanpa alias memasukkan nama-nama **publik** modul target
  ke ruang nama tak-terkualifikasi pengimpor. Tabrakan dengan deklarasi lokal
  atau dengan impor tanpa alias lain dilaporkan di titik impor sebagai
  `E4002`, menyebut lokasi kedua. Alias atau kualifikasi `A.nama`
  menyelesaikannya.

### 4. Source map

Mekanisme ekspansi pra-lexer dipertahankan, tetapi setiap baris keluaran
ekspansi dipetakan ke `(berkas asli, baris asli)`. Peta dipakai oleh:

- `diag_loc`/`diag_tok` (galat lexer/parser/sema) → path, baris, snippet;
- panic runtime interpreter dan backend C → berkas, baris, dan kolom asli
  (`cg_emit_tail`/`O_PANIC` memetakan line ke indeks berkas+baris, runtime C
  mendekode lewat tabel `alir_srcfiles`; interpreter `ip_panic` mencetak
  `berkas <path>, baris <N>, kolom <M>` untuk modul non-root);
- `--explain-checks` → path dan baris asli untuk tiap cek dan `unchecked`.

Kolom dipertahankan untuk baris yang tidak ditulis ulang; baris dengan
penggantian alias dapat bergeser kolomnya (lokasi berkas/baris tetap benar).

### 5. Siklus, dedup, impor bersarang, batas

- Path relatif terhadap pengimpor; dedup berdasarkan path; siklus ditolak
  (`siklus impor terdeteksi`).
- Impor hanya sah di tingkat atas; `impor` di dalam blok ditolak parser
  (`E2008`, sama seperti v3.1).
- Batas `modul`, `input-bytes`, dan `total-sumber-bytes` tetap berlaku;
  `modul` dihitung per path unik.

### 6. Migrasi dan split kompatibilitas

- **Native default** menegakkan namespace/publik/alias/source map di atas.
  Ini perubahan perilaku yang disengaja; lihat `MIGRATION.md`.
- **`--kompat-modul`** (usang, dihapus di v3.3) mengembalikan ekspansi teks
  lama di mode native.
- **`--kompat-v02`** tidak berubah: ekspansi teks lama, namespace bersama,
  alias ditulis ulang sederhana, `daftar_int`/builtin v0.2 tetap tersedia.
- Stdlib v3 (`v3/stdlib/teks.alir`, `json.alir`) menandai API publik dengan
  `publik`; `json.alir` tetap mengimpor `teks.alir` dan API publiknya tidak
  berubah.

## Alternatif yang ditolak

- **Tabel simbol per-modul di parser/sema tanpa ekspansi teks:** memerlukan
  perubahan besar pada lexer/parser/codegen (token multi-berkas, resolusi
  lintas modul di semua pass) dan mengubah bootstrap seed. Ekspansi dengan
  mapping tetap kompatibel dengan seed beku.
- **Mangle semua identifier (termasuk lokal/field):** menambah kompleksitas
  dan mempersulit pesan diagnostik; yang dibutuhkan hanya namespace
  deklarasi tingkat atas.
- **Nama publik masuk tak-terkualifikasi selalu ditolak (wajib alias):**
  akan mematahkan pola stdlib dan tes lama dan membuat migrasi lebih berat;
  aturan saat ini menerima impor tanpa alias selama tidak bertabrakan.
- **Membuang `publik` dan hanya mengandalkan alias:** tidak memenuhi
  permintaan visibilitas eksplisit; akses privat kini error.

## Konsekuensi

- Dua modul boleh memiliki `helper` masing-masing.
- Program yang mengandalkan akses non-publik atau tabrakan nama modul harus
  menambah `publik`, memakai alias, atau sementara memakai `--kompat-modul`.
- `v3/compiler.alir` masih dibangun dengan `--kompat-v02` (bukan modul native)
  karena memakai `daftar_int`; hal ini dicatat di ADR 0002/0007.
