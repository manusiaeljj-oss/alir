---
name: desain-3d
description: Mengukur benda 3D harian (volume, massa, kotak pembatas, mesh STL) memakai CLI ukur Alir berkeluaran JSON; panduan masukan baris/JSON, bangun-stl, membaca JSON, memperbaiki galat, dan memilih bahan.
---

# desain-3d — pengukuran benda harian

Skill ini mengajarkan alur kerja singkat dan dapat diverifikasi untuk
menghitung volume, massa (dari kerapatan bahan), dan kotak pembatas benda
sederhana: **kotak**, **bola**, dan **silinder**, serta membangun mesh dan
menulis STL biner lewat `bangun-stl`. Alat yang dipakai adalah
`examples/alir-desain/ukur` (repositori Alir v3.7.1), sebuah CLI kecil yang
membaca baris teks atau JSON dari stdin dan menulis satu baris JSON ke stdout.

> Hanya perintah yang benar-benar ada di v3.7.1 yang didokumentasikan di
> sini: `kotak`, `bola`, `silinder`, `bahan`, dan `bangun-stl`, masukan JSON,
> serta keluaran `mesh`. Tidak ada pemanggilan LLM atau `jalankan` proses
> eksternal di alat ini.

## Alur kerja

1. **Tulis masukan** ke berkas sementara (atau langsung pipe), memakai format
   baris atau JSON di `references/format-masukan.md`. Satuan panjang cm,
   kerapatan g/cm3, volume cm3, massa g. Contoh baris:
   ```text
   bahan kerapatan 1.24 plastik
   kotak 10 20 30
   bola 5
   silinder 4 12
   ```
   Contoh JSON dengan STL:
   ```json
   {"bahan":1.24,"benda":[{"jenis":"kotak","a":10,"b":20,"c":30}],
    "bangun_stl":"keluaran.stl"}
   ```
2. **Jalankan alat** dari akar repositori Alir (atau pakai path absolut ke
   `examples/alir-desain/ukur`):
   ```sh
   examples/alir-desain/ukur < masukan.txt
   ```
   Tidak ada argumen CLI yang diperlukan; masukan selalu dari stdin.
3. **Baca JSON**. Jika `"ok":true`, ambil `benda[i].volume`,
   `benda[i].massa_g`, `benda[i].kotak_pembatas`, dan `total`; bila meminta
   STL, ambil `mesh` (`berkas`, `segitiga`, `volume`, `tertutup`) dan periksa
   berkasnya. Jika `"ok":false`, baca `galat.kode`, `galat.pesan`,
   `galat.baris`, dan `galat.saran`; kode keluar bukan nol (biasanya 1).
4. **Perbaiki masukan** berdasarkan kode galat (lihat
   `references/kode-galat.md`) lalu ulangi langkah 2. Jangan menebak hasil;
   jalankan ulang sampai `"ok":true`.

## Aturan penting

- Masukan baris: setiap baris berisi satu perintah `kotak <a> <b> <c>`,
  `bola <r>`, `silinder <r> <t>`, `bahan ...`, atau
  `bangun-stl <berkas.stl>`. Baris kosong dan baris berawalan `#` diabaikan.
- Masukan JSON: akar `{"benda":[...]}` atau array benda; field dimensi boleh
  alias `x/y/z`, `dimensi`, `jari_jari`, `tinggi`; `bangun_stl`/`stl` memicu
  penulisan STL. Lihat `references/format-masukan.md`.
- `bangun-stl` menulis STL biner float32 dan menambahkan `mesh` pada JSON;
  `tertutup` harus `true` dan volume mesh mendekati volume analitik.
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

- `references/format-masukan.md` — tata bahasa masukan baris/JSON, mesh/STL, dan contoh.
- `references/kode-galat.md` — daftar kode galat dan cara memperbaiki.
- `references/contoh-benda.md` — resep benda harian (kotak penyimpanan,
  silinder pena, bola, bahan umum).
