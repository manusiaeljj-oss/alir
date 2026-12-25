# Format masukan `ukur` (tahap 2)

Masukan berupa teks UTF-8/ASCII per baris **atau** JSON, dari stdin, maksimum
65536 byte. Jika byte non-spasi pertama adalah `{` atau `[`, masukan dibaca
sebagai JSON (lihat bagian "Masukan JSON"); selain itu dibaca per baris.
Pemisah token adalah spasi/tab/CR. Baris kosong dan baris yang token
pertamanya diawali `#` diabaikan. Nomor baris dihitung mulai 1 (baris kosong
tetap dihitung).

## Perintah

| Perintah | Bentuk | Arti |
|---|---|---|
| kotak | `kotak <a> <b> <c>` | balok berukuran a×b×c cm, volume a·b·c |
| bola | `bola <r>` | bola jari-jari r cm, volume 4/3·π·r³ |
| silinder | `silinder <r> <t>` | silinder jari-jari r, tinggi t cm, volume π·r²·t |
| bahan | `bahan <kerapatan> [nama]` | ganti kerapatan (g/cm³) untuk benda berikutnya |
| bahan | `bahan kerapatan <kerapatan> [nama]` | bentuk eksplisit yang sama |
| bahan | `bahan <nama> <kerapatan>` | nama lebih dulu, angka kedua |
| bangun-stl | `bangun-stl <berkas.stl>` | bangun mesh seluruh benda dan tulis STL biner float32 |

- **Angka**: bulat (`10`), desimal (`2.5`, `.5`), atau eksponen (`1e1`,
  `2E-1`). Pemisah `_` di antara digit diterima untuk bentuk float.
  `NaN`, `Inf`, `0x...`, dan koma desimal ditolak.
- **Rentang**: dimensi/jari-jari/tinggi/kerapatan harus `> 0` dan `<= 1e50`.
- **Kerapatan awal**: 1.0 g/cm³ bila belum ada baris `bahan`.
- **Bahasa**: kerapatan berlaku untuk benda pada baris-baris berikutnya,
  bukan retroaktif. Jika ada beberapa `bahan`, setiap benda memakai bahan
  yang terakhir aktif.
- Satuan: panjang cm, kerapatan g/cm³, volume cm³, massa g.
- `bangun-stl <berkas>` boleh muncul di mana saja setelah/tanpa benda dan
  berlaku untuk seluruh benda dalam masukan. Jika `bangun-stl`/`bangun_stl`/
  `stl` tidak ada, keluaran JSON tidak berubah dari tahap 1.

## Masukan JSON

Akar boleh objek `{"benda":[...]}` (alias `"objek"`) atau array benda
langsung. Setiap benda adalah objek dengan `"jenis"` `"kotak"`, `"bola"`,
atau `"silinder"` dan field angka:

| Jenis | Field utama | Alias / array |
|---|---|---|
| `kotak` | `a`, `b`, `c` | `x`,`y`,`z` atau `"dimensi":[a,b,c]` |
| `bola` | `r` | `jari`, `jari_jari`, atau `"dimensi":[r]` |
| `silinder` | `r`, `t` | `r`: `jari`/`jari_jari`; `t`: `tinggi`; atau `"dimensi":[r,t]` |

Kerapatan dapat diberikan global di `"bahan"`/`"kerapatan"` (default 1.0)
atau per benda (menimpa global untuk benda itu). Untuk menulis STL, tambahkan
`"bangun_stl":"keluaran.stl"` (alias `"bangun-stl"`/`"stl"`). Argumen CLI
`ukur bangun-stl <berkas>` juga dapat dipakai untuk masukan baris maupun JSON.

Contoh:
```json
{"bahan":1.24,"benda":[
  {"jenis":"kotak","a":10,"b":20,"c":30},
  {"jenis":"bola","r":5},
  {"jenis":"silinder","r":4,"t":12}
],"bangun_stl":"keluaran.stl"}
```

Kesalahan JSON/skema menghasilkan `ok:false` dengan kode `json-tidak-valid`
atau `skema-tidak-valid` (baris 0), serta `jenis-tidak-dikenal` untuk jenis
benda asing. Nilai angka harus `> 0` dan `<= 1e50`.

## Mesh dan `bangun-stl`

Mesh dibentuk dari tessellasi tertutup: kotak 12 segitiga, bola 32×16
(960 segitiga), silinder 32 sisi (128 segitiga). Volume mesh dihitung dari
jumlah volume tetra bertanda; `tertutup` memeriksa setiap sisi tak berarah
muncul tepat dua kali dengan arah berlawanan. Berkas STL memakai format
biner standar: header 80 byte (`Alir ukur bangun-stl v3.7.0`), jumlah
segitiga uint32 little-endian, lalu 50 byte per segitiga (normal + 3 verteks
float32 little-endian + atribut 0). Bila STL diminta, keluaran JSON menambah:

```json
"mesh":{"berkas":"keluaran.stl","segitiga":140,"volume":6599.317469,"tertutup":true}
```

Kegagalan menulis berkas STL menghasilkan `ok:false` kode `tulis-gagal`.

## Keluaran

Satu baris JSON ringkas. Kunci benda:
- `jenis`: `"kotak"`, `"bola"`, `"silinder"`
- `volume`: cm³, 6 desimal
- `massa_g`: gram, 6 desimal
- `kotak_pembatas`: `{"x":..., "y":..., "z":...}` ukuran sisi cm (6 desimal)
- `total`: `{"volume":..., "massa_g":...}` jumlah seluruh benda

Semua angka dicetak dengan `tulis` fixed 6 digit sehingga mudah dibandingkan
dan tidak bergantung selisih ULP perangkat.

Contoh:
```text
bahan kerapatan 1.24 plastik
kotak 10 20 30
bola 5
```
keluaran:
```json
{"ok":true,"benda":[{"jenis":"kotak","volume":6000.000000,"massa_g":7440.000000,"kotak_pembatas":{"x":10.000000,"y":20.000000,"z":30.000000}},{"jenis":"bola","volume":523.598776,"massa_g":649.262482,"kotak_pembatas":{"x":10.000000,"y":10.000000,"z":10.000000}}],"total":{"volume":6523.598776,"massa_g":8089.262482}}
```
