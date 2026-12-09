# Alir demo

Alir adalah prototipe bahasa pipeline yang ditranspilasi menjadi C. Jalur demo
utama memakai compiler bootstrap C dan GCC; Node.js hanya diperlukan untuk
menjalankan transpiler lama dan tes.

## Coba

```bash
make demo
```

Jalur ini tidak menjalankan Node.js. Untuk menjalankan seluruh tes regresi
(memerlukan Node.js dan GCC):

```bash
make test
```

Tes integrasi mengompilasi beberapa hasil C dengan GCC dan flags peringatan
ketat, jadi Node.js dan GCC harus tersedia.

## Jalur bootstrap C

`bootstrap.c` adalah compiler bootstrap tahap awal yang ditulis dalam C. Ia
bisa menerjemahkan fitur demo tanpa menjalankan transpiler JavaScript:

```bash
gcc -std=c11 -O2 -Wall -Wextra -Werror bootstrap.c -o alir-bootstrap
./alir-bootstrap bootstrap.flow bootstrap-generated.c
gcc -std=c11 -O3 -Wall -Wextra -Werror bootstrap-generated.c -o bootstrap-program
printf 'AAB' | ./bootstrap-program
```

Subset bootstrap saat ini menerima literal integer 64-bit, operasi aritmetika,
perbandingan, `pilih`, `baca_byte`, teks ASCII literal dan transformasi statis,
daftar integer literal, fungsi transformasi yang didefinisikan sebelumnya, dan
pengulangan compile-time `ulang(n)`. Fold byte berbatas memakai sintaks
`baca_lipat(jumlah_byte, nilai_awal) -> jumlahkan -> cetak`; jumlah byte harus
konstanta compile-time antara 0 dan 4096. Byte dibaca ke buffer statis 4096
byte, lalu dijumlahkan dengan satu akumulator implisit. Compiler membuktikan
batas atas jumlah sebelum mengeluarkan C; input yang berakhir terlalu cepat
menghasilkan error eksplisit. Akses buffer berada dalam loop dengan batas
konstanta yang sudah divalidasi, tanpa pemeriksaan indeks runtime.

Pemeriksaan rentang dan indeks lainnya dilakukan sebelum kode C ditulis. Batas
sumber per baris adalah 4095 byte, teks 4095 karakter, daftar 256 item, jumlah
stage/transform/fungsi dibatasi, dan program hasil unroll dibatasi 10.000
pipeline. Escape teks yang didukung: `\\`, `\"`, `\n`, `\r`, dan `\t`; escape
lain ditolak. File sumber boleh diawali penanda BOM UTF-8, yang diabaikan.

## Sintaks demo

- Angka 64-bit: `10 -> tambah(5) -> kali(2) -> cetak`
- Operasi: `tambah(n)`, `kurang(n)`, `kali(n)`, `bagi(n)`
- Perbandingan: `lebih_dari(n)`, `kurang_dari(n)`, `sama_dengan(n)`,
  `beda_dengan(n)`; hasilnya `1` atau `0`
- Pilihan: `pilih(nilai_benar,nilai_salah)`
- Fungsi transformasi tanpa argumen: `fungsi kali_dua = kali(2)`, kemudian
  `10 -> kali_dua -> cetak`
- Pengulangan compile-time: `ulang(2) 7 -> tambah(1) -> cetak`
- Teks ASCII literal: `"...teks..." -> cetak`, `panjang`, `byte(indeks)`,
  `gabung("...")`, `huruf_kecil`, `huruf_besar`, `potong(mulai,panjang)`,
  `diawali("...")`, dan `mengandung("...")`
- Daftar integer literal: `[10,20,30] -> panjang -> cetak`,
  `byte(indeks)`, atau `jumlah`
- Satu byte input: `baca_byte -> tambah(1) -> cetak`
- Fold input berbatas: `baca_lipat(3,5) -> jumlahkan -> cetak`
- Baris kosong dan komentar yang dimulai dengan `#` diabaikan.

Indeks statis, overflow aritmetika yang dapat dibuktikan, pembagian nol, dan
jumlah daftar yang overflow ditolak saat transpile. Pengulangan dibatasi sampai
10.000 ekspansi. Teks dibatasi ke ASCII printable serta newline, carriage
return, dan tab.

## Self-hosting Alir v0.2 (M5)

`selfhost/` berisi compiler Alir v0.2 yang ditulis dalam Alir
(`compiler.alir`) dan artefak C bootstrap yang dihasilkan dirinya sendiri
(`compiler.c`). Build standalone hanya butuh GCC — tanpa `stage0.c` dan tanpa
Node.js:

```bash
make selfhost        # gcc selfhost/compiler.c -> selfhost/build/alir-standalone
make selfhost-test   # build dari tree tanpa stage0.c/JS + jalankan korpus v0.2
```

`selfhost/standalone.sh` membuktikan fixpoint: binary standalone mengompilasi
`compiler.alir` menjadi C yang byte-identik dengan `compiler.c` yang di-commit.

## Batasan dan keamanan

Demo pipeline v0.1 di atas masih memakai `bootstrap.c`/`transpiler.js` dan
bukan compiler umum. Compiler self-hosting ada di `selfhost/`, tetapi targetnya
masih C: GCC tetap diperlukan untuk membangun hasil generate. `stage0.c`
dipertahankan sebagai jalur pengembangan/bootstrap awal, bukan syarat build
normal. Tidak ada backend selain C.
