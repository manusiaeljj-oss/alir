# Format masukan `ukur`

Masukan berupa teks UTF-8/ASCII per baris dari stdin, maksimum 65536 byte.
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

- **Angka**: bulat (`10`), desimal (`2.5`, `.5`), atau eksponen (`1e1`,
  `2E-1`). Pemisah `_` di antara digit diterima untuk bentuk float.
  `NaN`, `Inf`, `0x...`, dan koma desimal ditolak.
- **Rentang**: dimensi/jari-jari/tinggi/kerapatan harus `> 0` dan `<= 1e50`.
- **Kerapatan awal**: 1.0 g/cm³ bila belum ada baris `bahan`.
- **Bahasa**: kerapatan berlaku untuk benda pada baris-baris berikutnya,
  bukan retroaktif. Jika ada beberapa `bahan`, setiap benda memakai bahan
  yang terakhir aktif.
- Satuan: panjang cm, kerapatan g/cm³, volume cm³, massa g.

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
