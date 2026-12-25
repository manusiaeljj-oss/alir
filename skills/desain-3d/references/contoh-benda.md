# Resep benda harian

Semua contoh adalah isi stdin untuk `examples/alir-desain/ukur`. Jalankan
dan periksa JSON `ok:true`.

## 1. Kotak penyimpanan plastik
```text
bahan kerapatan 1.05 plastik
kotak 24 16 12
```
Volume 4608 cm³, massa 4838.4 g, pembatas 24×16×12 cm.

## 2. Silinder pena aluminium
```text
bahan kerapatan 2.70 aluminium
silinder 0.5 14
```
Volume ≈ 10.995575 cm³, massa ≈ 29.688051 g, pembatas 1×1×14 cm.

## 3. Bola karet/plastik
```text
bahan 1.24 plastik
bola 5
```
Volume ≈ 523.598776 cm³, massa ≈ 649.262482 g, pembatas 10×10×10 cm.

## 4. Beberapa benda dan bahan berganti
```text
bahan 1.05 plastik
kotak 24 16 12
bahan kerapatan 2.70 aluminium
silinder 0.5 14
bahan aluminium 2.70
bola 2.5
bahan kerapatan 0.80 kayu
kotak 8 8 4
```
Perhatikan setiap `bahan` hanya memengaruhi benda sesudahnya.

## 5. Kerapatan umum (g/cm³)
| Bahan | Kerapatan perkiraan |
|---|---:|
| kayu | 0.6–0.9 |
| plastik | 0.9–1.4 |
| kaca | 2.4–2.8 |
| aluminium | 2.70 |
| baja | 7.85 |
| air | 1.00 |

Nilai di atas adalah perkiraan untuk latihan; masukkan kerapatan yang Anda
ingin pakai secara eksplisit di baris `bahan`.


## 6. JSON + STL biner
Masukan JSON dengan `bangun_stl` menulis mesh dan menambahkan field `mesh`:
```json
{"bahan":1.24,"benda":[
  {"jenis":"kotak","a":10,"b":20,"c":30},
  {"jenis":"silinder","r":4,"t":12}
],"bangun_stl":"keluaran.stl"}
```
Atau dengan masukan baris:
```text
kotak 10 20 30
silinder 4 12
bangun-stl keluaran.stl
```
Keduanya menghasilkan `mesh` dengan `segitiga: 140`, `volume` ≈ 6599.317469
(galat ≈ 0,059% dari volume analitik), `tertutup: true`, dan berkas STL
biner 7.084 byte.
