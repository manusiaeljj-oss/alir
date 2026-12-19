# Pustaka Standar Alir (`stdlib`)

Cikal bakal pustaka standar untuk Alir v0.2, lahir dari fungsi pembantu yang dipakai saat membangun HTTP server dan parser teks.

## Modul Tersedia

### `stdlib/teks.alir`

Semua fungsi yang mengembalikan `teks` mengembalikan alokasi heap baru (dibangun lewat `teks_salin`, `teks_dari_arr`, atau `teks_gabung`), sehingga pemanggil wajib membebaskannya dengan `bebas_teks(...)`.

| Fungsi | Deskripsi |
|---|---|
| `int_ke_teks(n: int) -> teks` | Konversi `int` 64-bit (termasuk `0`, negatif, dan `INT64_MIN`) ke `teks` heap. |
| `teks_valid_int(s: teks) -> bool` | Memeriksa apakah `s` merupakan literal integer 64-bit bertanda yang valid tanpa overflow. |
| `teks_ke_int(s: teks) -> int` | Mengubah `s` ke `int` (mengembalikan `0` bila tidak valid; gunakan bersama `teks_valid_int`). |
| `teks_potong(s: teks, mulai: int, panjang_ambil: int) -> teks` | Mengambil potongan substring sebagai `teks` heap baru. |
| `teks_cari_byte(s: teks, target_byte: int, mulai: int) -> int` | Mencari indeks byte pertama sejak `mulai`, atau `-1`. |
| `teks_cari_sub(s: teks, sub: teks, mulai: int) -> int` | Mencari indeks substring sejak `mulai`, atau `-1`. |
| `teks_diawali(s: teks, awalan: teks) -> bool` | Mengecek apakah `s` diawali `awalan`. |
| `teks_mengandung(s: teks, sub: teks) -> bool` | Mengecek apakah `s` mengandung `sub`. |
| `teks_hitung_bagian(s: teks, pemisah: int) -> int` | Menghitung jumlah segmen yang dipisahkan byte `pemisah`. |
| `teks_pecah_bagian(s: teks, pemisah: int, indeks: int) -> teks` | Mengambil segmen ke-`indeks` (berbasis 0) yang dipisahkan `pemisah`. |
| `teks_trim(s: teks) -> teks` | Membuang whitespace ASCII di awal dan akhir string. |

### `stdlib/json.alir`

Pustaka builder dan parser objek JSON murni di atas `stdlib/teks.alir`. Fungsi pembangun mengambil alih kepemilikan `buf` (membebaskan buffer lama) dan mengembalikan string heap baru; `HasilJsonTeks.nilai` selalu berupa string heap yang harus dibebaskan pemanggil.

| Fungsi / Tipe | Deskripsi |
|---|---|
| `enum JenisTokenJson` | Token JSON (`KurungBuka`, `KurungTutup`, `SikuBuka`, `SikuTutup`, `TitikDua`, `Koma`, `Teks`, `Angka`, `Boolean`, `Null`, `TidakValid`, `Akhir`). |
| `struktur HasilJsonTeks` / `HasilJsonInt` | Hasil ekstraksi kunci dengan flag `ditemukan: bool`. |
| `json_escape(s)` | Meng-escape `\"`, `\\`, `\b`, `\f`, `\n`, `\r`, `\t`; byte kontrol lain menjadi `\u00XX` dan byte UTF-8/non-kontrol (`>= 32`) dipertahankan apa adanya. |
| `json_unescape_slice(json, awal, akhir)` | Mendekode isi string JSON pada rentang tertentu, termasuk `\uXXXX` menjadi UTF-8 (pasangan surrogate digabung; surrogate tunggal menjadi U+FFFD). |
| `json_objek_awal()` / `json_objek_tutup(buf)` | Membuka dan menutup objek JSON `{...}`. |
| `json_tambah_teks(buf, kunci, nilai)` | Menambah field string JSON ter-escape dan membebaskan `buf` lama. |
| `json_tambah_int(buf, kunci, nilai)` | Menambah field integer JSON dan membebaskan `buf` lama. |
| `json_tambah_bool(buf, kunci, nilai)` | Menambah field boolean JSON (`true`/`false`) dan membebaskan `buf` lama. |
| `json_ambil_teks(json, kunci)` | Memvalidasi objek JSON (melewati nested `{}`/`[]`) dan mengekstrak nilai `teks`. |
| `json_ambil_int(json, kunci)` | Memvalidasi objek JSON dan mengekstrak nilai `int` aman overflow (`INT64_MIN..INT64_MAX`). |

Catatan: `json_escape` dan `json_unescape_slice` mendukung roundtrip byte kontrol (termasuk NUL/`\u0000`), UTF-8 multibyte, dan escape `\uXXXX`. String Alir dapat menyimpan NUL tertanam; gunakan `teks_dari_arr`/`panjang` untuk membangun atau memeriksanya karena literal sumber Alir dibatasi ASCII cetak.

## Contoh Pemakaian

```alir
impor "stdlib/teks.alir";
impor "stdlib/json.alir";

state s: teks = int_ke_teks(-42);
cetak_teks(s);
bebas_teks(s);

state jb: teks = json_objek_awal();
jb = json_tambah_teks(jb, "status", "ok");
jb = json_tambah_int(jb, "total", 12);
jb = json_objek_tutup(jb);
cetak_teks(jb);
bebas_teks(jb);
```
