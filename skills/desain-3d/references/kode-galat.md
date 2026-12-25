# Kode galat `ukur`

Jika masukan tidak sah, `ukur` menulis satu baris JSON
`{"ok":false,"galat":{"kode":"...","pesan":"...","baris":N,"saran":"..."}}`
dan keluar dengan kode bukan nol (0 bila sukses, 1 untuk galat masukan).
`baris` adalah nomor baris 1-based; nilai 0 berarti galat tingkat masukan
(tanpa baris tertentu).

| Kode | Penyebab | Cara memperbaiki |
|---|---|---|
| `masukan-terlalu-besar` | stdin lebih dari 65536 byte | kirim masukan lebih pendek; pecah pekerjaan |
| `tanpa-benda` | tidak ada baris kotak/bola/silinder | tambahkan minimal satu benda |
| `jenis-tidak-dikenal` | perintah bukan kotak/bola/silinder/bahan | periksa ejaan; huruf kecil semua |
| `argumen-jumlah` | jumlah argumen salah (kurang/lebih) | kotak = 3 angka, bola = 1, silinder = 2 |
| `angka-tidak-valid` | token angka tidak dapat diparse | gunakan `10`, `2.5`, `1e1`; bukan `abc`, `1,5`, `NaN` |
| `nilai-tidak-valid` | dimensi/jari-jari/tinggi/kerapatan `<= 0` atau `> 1e50` | gunakan nilai positif wajar dalam cm atau g/cm³ |
| `bahan-tidak-valid` | baris `bahan` tanpa kerapatan valid | tulis `bahan 1.24`, `bahan kerapatan 1.24`, atau `bahan plastik 1.24` |
| `json-tidak-valid` | sintaks JSON rusak/ekor berlebih | perbaiki koma/kutip/kurung; atau pakai masukan baris teks |
| `skema-tidak-valid` | akar/field JSON salah tipe atau `benda` bukan array | tulis `{"benda":[...]}` atau array benda; `jenis`/`bangun_stl` harus teks |
| `tulis-gagal` | berkas STL tidak dapat dibuka/ditulis | periksa jalur keluaran dan izin tulis |

## Alur perbaikan

1. Baca `galat.kode` dan `galat.baris`.
2. Perbaiki **hanya** baris tersebut.
3. Jalankan ulang `ukur` dengan masukan yang sudah benar.
4. Jangan menganggap keluaran parsial: saat `ok:false`, tidak ada data benda
   yang dikeluarkan; seluruh keluaran adalah objek galat.

Contoh galat:
```json
{"ok":false,"galat":{"kode":"nilai-tidak-valid","pesan":"jari-jari harus > 0 dan <= 1e50","baris":2,"saran":"perbaiki jari-jari bola"}}
```
