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

## Contoh Pemakaian

```alir
impor "stdlib/teks.alir";

state s: teks = int_ke_teks(-42);
cetak_teks(s);
bebas_teks(s);
```
