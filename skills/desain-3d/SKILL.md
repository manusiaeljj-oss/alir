---
name: desain-3d
description: Mengukur benda 3D harian (volume, massa, kotak pembatas) memakai CLI ukur Alir berkeluaran JSON; panduan menulis masukan, membaca JSON, memperbaiki galat, dan memilih bahan.
---

# desain-3d — pengukuran benda harian

Skill ini mengajarkan alur kerja singkat dan dapat diverifikasi untuk
menghitung volume, massa (dari kerapatan bahan), dan kotak pembatas benda
sederhana: **kotak**, **bola**, dan **silinder**. Alat yang dipakai adalah
`examples/alir-desain/ukur` (dari repositori Alir v3.6.0), sebuah CLI kecil
yang membaca baris teks dari stdin dan menulis satu baris JSON ke stdout.

> Hanya perintah yang benar-benar ada di v3.6.0 yang didokumentasikan di
> sini. Tidak ada penulisan STL, parser JSON, atau pemanggilan LLM di alat
> ini.

## Alur kerja

1. **Tulis masukan** ke berkas sementara (atau langsung pipe), memakai format
   di `references/format-masukan.md`. Satuan panjang cm, kerapatan g/cm3,
   volume cm3, massa g. Contoh:
   ```text
   bahan kerapatan 1.24 plastik
   kotak 10 20 30
   bola 5
   silinder 4 12
   ```
2. **Jalankan alat** dari akar repositori Alir (atau pakai path absolut ke
   `examples/alir-desain/ukur`):
   ```sh
   examples/alir-desain/ukur < masukan.txt
   ```
   Tidak ada argumen CLI yang diperlukan; masukan selalu dari stdin.
3. **Baca JSON**. Jika `"ok":true`, ambil `benda[i].volume`,
   `benda[i].massa_g`, `benda[i].kotak_pembatas`, dan `total`. Jika
   `"ok":false`, baca `galat.kode`, `galat.pesan`, `galat.baris`, dan
   `galat.saran`; kode keluar bukan nol (biasanya 1).
4. **Perbaiki masukan** berdasarkan kode galat (lihat
   `references/kode-galat.md`) lalu ulangi langkah 2. Jangan menebak hasil;
   jalankan ulang sampai `"ok":true`.

## Aturan penting

- Setiap baris berisi satu perintah: `kotak <a> <b> <c>`,
  `bola <r>`, `silinder <r> <t>`, atau `bahan ...`. Baris kosong dan baris
  berawalan `#` diabaikan.
- Angka boleh bulat (`10`) atau desimal (`2.5`, `1e1`); harus terhingga.
  Dimensi/jari-jari/tinggi/kerapatan wajib `> 0` dan `<= 1e50`.
- `bahan` berlaku untuk benda-benda **sesudah** baris itu sampai diganti
  `bahan` berikutnya. Tanpa baris `bahan`, kerapatan awal 1.0 g/cm3.
- Bentuk `bahan` yang diterima: `bahan <kerapatan> [nama]`,
  `bahan kerapatan <kerapatan> [nama]`, atau `bahan <nama> <kerapatan>`.
  Contoh: `bahan kerapatan 1.24 plastik`.
- `massa_g = volume * kerapatan` memakai kerapatan yang berlaku saat benda
  dibaca. Total adalah jumlah seluruh benda.
- Jangan menulis JSON atau komentar di dalam angka; satu kesalahan format
  menghentikan seluruh perintah dan mengembalikan JSON `ok:false` dengan
  nomor baris.

## Verifikasi mandiri

Setelah menjalankan alat, periksa sendiri kewajaran hasil:
- Kotak `a×b×c`: volume harus `a*b*c`; kotak pembatas `{x:a,y:b,z:c}`.
- Bola jari-jari `r`: volume `≈ 4.188790 * r^3`; kotak pembatas
  `{x:2r,y:2r,z:2r}`.
- Silinder jari-jari `r`, tinggi `t`: volume `≈ 3.141593 * r^2 * t`; kotak
  pembatas `{x:2r,y:2r,z:t}`.
- Nilai dicetak dengan 6 angka di belakang koma. Bandingkan dengan
  perhitungan kasar Anda sebelum melaporkan hasil ke pengguna.

## Rujukan

- `references/format-masukan.md` — tata bahasa masukan dan contoh.
- `references/kode-galat.md` — daftar kode galat dan cara memperbaiki.
- `references/contoh-benda.md` — resep benda harian (kotak penyimpanan,
  silinder pena, bola, bahan umum).
