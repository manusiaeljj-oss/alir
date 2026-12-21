# ADR 0005 — Representasi nilai agregat C di backend (v3.1)

- Status: diterima untuk v3.1.0
- Tanggal: 2026-12-21
- Konteks: v3.0.1 masih merepresentasikan semua `struktur`/array sebagai
  handle `int64_t` ke tabel global `alir_objs`/`alir_cells`. Agregat lokal
  dialokasikan ulang setiap pemanggilan dan tidak pernah dibebaskan; array
  `int[1000]` menempati 8.000 byte sel tabel per instance.

## Keputusan

Backend C **native v3** (tanpa `--kompat-v02`) merepresentasikan agregat kecil
sebagai **nilai C asli** di stack/statis. Mode `--kompat-v02` dan
`--no-unboxed` tetap memakai backend/representasi tabel lama. `alir-v3`
dengan `--emit-c` selalu memancarkan backend baru untuk mode native;
interpreter referensi tidak berubah.

### (a) Bukti satu-pemilik pada IR

Klaim: setiap agregat yang dapat diamati punya tepat satu pemilik mutable;
handle/pointer antar-variabel hanya muncul pada jalur read-only atau lvalue
internal compiler.

Bukti dari `v3/src/ir.flow`:

- Deklarasi lokal agregat selalu diawali `O_NEW` lalu inisialisasi menulis ke
  objek itu (`ir_lower_stmt`, kasus `N_DECL`).
- Assignment ke variabel/field/elemen agregat memakai `O_COPY_INTO`,
  `O_FLD_SET`, atau `O_IDX_SET` (`ir_lv_store`), bukan pemindahan handle.
- Argumen agregat ke fungsi di-clone `O_CLONE` (`ir_lower_expr`, kasus
  `N_CALL`), dan nilai balik agregat di-clone pada `N_RETURN`.
- `ir_prune_clones` hanya mengubah `O_CLONE` menjadi `O_MOV` bila register
  hasil dipakai sekali dan tidak pernah diteruskan ke fungsi yang menulis
  parameter (`mt[sf] == 0`); alias tidak pernah lolos ke dua pemilik mutable.
- `O_FLD_GET`/`O_IDX_GET` pada agregat menghasilkan alias subobjek untuk
  lvalue (`ir_agg_ref`); alias ini hanya dipakai compiler untuk menulis lewat
  `O_FLD_SET`/`O_IDX_SET`/`O_COPY_INTO` pada lvalue yang sama.
- `O_GLOAD` agregat mengembalikan alias ke global. IR hanya memakainya untuk
  inisialisasi/assignment lvalue global (`O_GLOAD` + `O_COPY_INTO`); ekspresi
  nilai selalu melewati clone/salin sebelum keluar dari ekspresi.
- Slice (`T[]`) hanya parameter, tidak dapat disimpan/dikembalikan
  (`sema_ann` `allow_slice=1` hanya parameter; `is_lvalue` menolak slice utuh).
  Slice adalah alias read-only ke array pemilik; `baca_file` yang menulis ke
  array melalui slice menulis ke pemilik yang sama, bukan membuat pemilik baru.
- Kesetaraan agregat tidak ada di permukaan bahasa (`sema_binary` menolak
  `==`/`!=` agregat), sehingga identitas handle tidak dapat diamati.

### (b) Inventaris op IR dan builtin yang menyentuh agregat

Op IR (`v3/src/ctx.flow`, `v3/src/ir.flow`):

| Op | Sentuhan agregat | Varian nilai C |
|---|---|---|
| `O_NEW` | alokasi objek tabel | `memset` penyimpanan `AlirVec<slot>` lokal |
| `O_CLONE` | salin objek baru | salin nilai `memcpy` semua slot |
| `O_COPY_INTO` | salin isi objek | salin `memcpy` ke `*ptr` tujuan |
| `O_MOV` | salin handle | salin nilai (aman untuk clone yang dipangkas) |
| `O_FLD_GET/SET` | slot tabel | offset field datar pada penyimpanan nilai |
| `O_IDX_GET/SET` | sel tabel | indeks datar `idx * slot_elemen` |
| `O_RAW_IDX_GET/SET` | sama, tanpa cek | indeks C langsung (unchecked) |
| `O_SLICE_MAKE` | objek slice tabel | `AlirSlice{ptr,len}` |
| `O_GLOAD/GSTORE` | alias/simpan global | pointer global statis / salin nilai |
| `O_CALL`, `O_RET` | handle argumen/balik | nilai C by value |
| `O_BUILTIN` | lihat bawah | helper penunjuk mentah |

Builtin/runtime yang menyentuh `alir_cells`:

- `alir_bi_tulis_arr` (baca array/slice `int`)
- `alir_bi_baca_file` (tulis sel array `int`)
- `alir_bi_teks_dari_arr` (baca array/slice `int`)
- `alir_bi_panjang` (panjang array/slice)
- Helper internal: `alir_obj_new`, `alir_slice_new`, `alir_copy_into`,
  `alir_clone`, `alir_slot_get/store`, `alir_idx_get/set`, `alir_chk_bounds`.

Varian penunjuk mentah yang ditambahkan di runtime C (bukan op IR baru):
`alir_chk_bounds_n`, `alir_chk_bounds_slice`, `alir_slice_len`,
`alir_slice_get_i64`, `alir_slice_set_i64`,
`alir_bi_tulis_arr_val`, `alir_bi_tulis_arr_slice`,
`alir_bi_teks_dari_arr_val`, `alir_bi_teks_dari_arr_slice`,
`alir_bi_baca_file_val`, `alir_bi_baca_file_slice`.
Semua operasi nilai C memakai offset slot datar; metadata tipe tetap di
`alir_mchild`/`alir_mcnt` (verifier/optimizer tidak tahu representasi C).

### (c) Slice `T[]`

Representasi C: `typedef struct { int64_t handle; int64_t len; int64_t *ptr; }
AlirSlice;`

- `handle == 0`: slice nilai menunjuk langsung ke slot array C pemilik
  (`ptr`, `len`); elemen agregat memakai stride `slots(elem)`.
- `handle > 0`: slice tabel lama (dibuat `alir_slice_new`), hanya bila elemen
  atau sumbernya memang jalur tabel.
- Slice dioper sebagai nilai deskriptor ke parameter; tidak dapat disimpan,
  dikembalikan, atau diubah utuh. Indeks tetap melewati `chk_bounds` IR.

### (d) Agregat global

Global agregat yang memenuhi ambang menjadi `static AlirVec<slot> alir_g<id>`
yang nol-inisialisasi oleh C (tanpa `alir_obj_new` di `main`). `O_GLOAD`
agregat mengembalikan penunjuk ke penyimpanan statis itu; inisialisasi
tingkat atas yang sudah di-lower menulis langsung ke sana. Global jalur tabel
tetap di `alir_globals[gid]` dan dialokasikan di `main` seperti v3.0.1.

### (e) Parameter, nilai balik, salinan, inisialisasi nol

- Tipe C nilai: `typedef struct { int64_t d[<slots>]; } AlirVec<slots>;`
  (satu typedef per jumlah slot yang dipakai; semua field/elem datar).
- Parameter agregat nilai C di ABI fungsi adalah `int64_t *`; prolog fungsi
  menyalin ke penyimpanan lokal `AlirVec<slot>` sehingga parameter tetap
  bernilai (mutasi parameter tidak membocor ke pemanggil). Pemanggil sudah
  melewati `O_CLONE`/`O_MOV` sesuai IR.
- Nilai balik agregat nilai C memakai `AlirVec<slot>` by value; `O_RET`
  menyalin ke `_rv` lalu `return _rv`.
- Penyalinan assignment/argumen/balik selalu `memcpy` semua slot; tidak ada
  berbagi mutable. `O_NEW` mengosongkan seluruh slot (`memset`), initializer
  posisional menulis slot yang disebut dan sisanya sudah nol.
- Register agregat nilai C memakai penyimpanan `V<reg>` dan penunjuk
  `P<reg>`; `O_FLD_GET`/`O_IDX_GET` mengarahkan `P` ke subslot pemilik
  (alias lvalue internal), `O_CLONE`/`O_MOV`/`O_CALL` menyalin ke `V`.

### (f) Teks di dalam agregat

`teks` tetap `int64_t` handle ke tabel string `alir_sbytes`/`alir_sinfo`;
tidak ada perubahan pada v3.0.1, termasuk append in-place `teks_gabung`.
Field/elem `teks` menempati satu slot `int64_t` di `AlirVec`.

### (g) Ambang

- Satu agregat menjadi nilai C bila ukuran byte ≤ **4096 byte** (512 slot
  `int64_t`) dan seluruh elem/field-nya memenuhi syarat; tipe yang berada di
  dalam wadah besar ikut dipaksa jalur tabel untuk menjaga konsistensi
  representasi (kesamaan struktural tipe diperlakukan sama).
- Pengecualian implementasi v3.1: array skalar langsung (`int[N]`, `bool[N]`,
  `enum[N]`) boleh sampai **8192 byte** (1024 slot) agar benchmark
  `state a: int[1000]` (8000 byte) benar-benar memakai nilai C. Agregat yang
  mengandung agregat lain tetap memakai batas 4096 byte.
- Total penyimpanan nilai C per frame fungsi dibatasi **16384 byte**. Bila
  satu frame melewati total itu, modul turun ke jalur tabel lama agar ukuran
  frame tetap kecil dan ABI antar-fungsi tetap konsisten.
  `--explain-memory` melaporkan keputusan dan alasannya.
- Agregat di atas ambang (atau mode `--kompat-v02`/`--no-unboxed`) memakai
  `alir_objs`/`alir_cells` lama tanpa perubahan semantik.

### (h) Ukuran elemen skalar

Tahap awal v3.1 tetap menyimpan `int`/`bool`/`enum`/`teks` sebagai satu slot
`int64_t` di C. Tidak ada pengecilan tipe (mis. `int32_t`/`uint8_t`) dan tidak
ada perubahan tata letak/panjang teks.

### (i) Rekursi dalam dan frame besar

Pengukuran v3.0.1 pada perangkat referensi: fungsi rekursif dengan
`state a: int[64]` berhasil hingga kedalaman 100.000 (maxrss ~75 MiB, ~0,066
dtk) karena agregat hidup di tabel heap; stack C hanya menyimpan register
skalar/argumen. Setelah nilai C, setiap frame membawa `AlirVec` miliknya di
stack sehingga kedalaman maksimum turun menjadi sekitar ukuran stack dibagi
ukuran frame. Batas 16 KiB/frame mencegah frame raksasa, tetapi rekursi sangat
dalam dengan agregat nilai tetap dapat menghabiskan stack C (SIGSEGV).
Tidak ditambahkan panic baru untuk kedalaman rekursi; ini dicatat sebagai
batas implementasi dan diuji dengan kedalaman wajar.

### (j) Interaksi `unchecked`

Di luar `unchecked`, `chk_bounds` IR tetap dipertahankan/dibuktikan seperti
v3.0.1. Di dalam `unchecked`, `O_RAW_IDX_GET/SET` pada array nilai C menjadi
akses pointer C langsung tanpa pemeriksaan (sama dengan kontrak unchecked:
perilaku di luar jaminan keamanan); indeks liar kini dapat merusak stack C,
bukan hanya tabel objek. Ini dicatat di `spec.md`. Jalur tabel lama tetap
memakai helper runtime yang ada.

### (k) Split native vs kompat

- Native v3 (`--emit-c` tanpa `--kompat-v02`): nilai C untuk agregat yang
  memenuhi ambang; `--no-unboxed` memaksa representasi tabel lama untuk
  differential.
- `--kompat-v02`: tidak pernah memakai nilai C; seluruh agregat, `daftar_int`,
  dan compiler bootstrap memakai tabel lama. `v3/compiler.c` dibangun dengan
  `--kompat-v02` sehingga bootstrap seed tidak bergantung pada backend baru.
- Interpreter referensi tidak diubah; differential interpreter vs C harus 0
  mismatch untuk semua mode.

## Alternatif yang ditolak

- **Refcount per agregat/teks:** menambah word dan operasi atomik/inkremental
  pada setiap salinan; teks saja ditunda ke v3.2 dan belum ada kebutuhan
  terukur untuk agregat.
- **GC (mark/sweep atau generational):** butuh root set untuk stack/register
  C, biaya runtime dan kompleksitas besar, serta tidak deterministik waktu.
- **Free-list/allocator blok:** tetap membutuhkan free manual atau scope
  keluar; tidak menyelesaikan semantik nilai dan menambah risiko use-after-free.
- **Blok arena eksplisit per frame (region):** umur nilai bisa lolos dari
  frame (return/assignment), sehingga region perlu escape analysis yang lebih
  rumit dan tidak memberi kecepatan akses array C langsung.
- **Mengecilkan semua skalar ke tipe C lebih kecil:** mengubah tata letak dan
  semantik potensial; ditunda setelah v3.1 stabil.
