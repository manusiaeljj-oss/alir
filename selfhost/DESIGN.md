# Desain Menuju Alir Self-Hosting

Dokumen ini merencanakan bagaimana Alir berhenti bergantung pada JavaScript dan C.
Target akhirnya: sebuah compiler Alir yang ditulis dalam Alir, yang bisa mengompilasi
source Alir (termasuk source dirinya sendiri) tanpa host JS/C.

Status singkat: **belum self-hosting**. Yang sudah ada adalah baseline pipeline
Alir v0.1 + compiler bootstrap C (`../bootstrap.c`) yang mencakup fitur demo.
Folder `selfhost/` ini memulai jalur berikutnya.

---

## 1. Definisi "self-hosting"

Self-hosting berarti rantai berikut berjalan tanpa JS dan tanpa C sebagai bahasa
implementasi compiler:

```
compiler Alir (ditulis dalam Alir)  --membaca-->  source .flow/.alir
                                    --menulis-->  C atau bytecode
```

C/GCC masih boleh dipakai sebagai *target* dan sebagai *stage-0 bootstrap*.
Yang harus hilang adalah ketergantungan pada JS/C sebagai **bahasa tempat logika
compiler ditulis**. Stage-0 (host sementara) selalu ada di proyek bahasa baru;
yang penting stage-1 dan seterusnya ditulis dalam Alir dan bisa membangun dirinya.

---

## 2. Kondisi baseline (Alir v0.1)

`../README.md` mendokumentasikan subset saat ini:

- pipeline data-flow: `10 -> tambah(5) -> kali(2) -> cetak`
- angka 64-bit, aritmetika, perbandingan, `pilih`
- teks literal + transformasi compile-time (`panjang`, `byte`, `gabung`, `potong`,
  `diawali`, `mengandung`, `huruf_kecil`, `huruf_besar`)
- daftar integer literal (`jumlah`, `panjang`, `byte(i)`)
- input byte (`baca_byte`) dan fold berbatas (`baca_lipat(n,awal) -> jumlahkan -> cetak`)
- `fungsi` tanpa parameter (di-inline), `ulang(n)` (unroll compile-time)
- dua implementasi: `../transpiler.js` (JS) dan `../bootstrap.c` (C)

Semua fitur di atas **dievaluasi/di-unroll saat compile-time** atau memakai
akumulator implisit. Tidak ada variabel, tidak ada state runtime umum.

---

## 3. Mengapa v0.1 belum bisa mengekspresikan compiler

Compiler butuh, minimal:

| Kebutuhan compiler | Tersedia di v0.1? |
|---|---|
| menyimpan posisi baca, buffer source, hasil parse | tidak (tanpa variabel) |
| membaca seluruh file source | tidak (`baca_lipat` hanya menjumlahkan byte) |
| bercabang per karakter/token | tidak (`pilih` hanya pilih dua konstanta) |
| mengulang selama kondisi | tidak (`ulang` hanya unroll konstanta) |
| fungsi berparameter + nilai balik | tidak (`fungsi` hanya transformasi tanpa parameter) |
| menulis teks C yang dibangun saat runtime | tidak (teks hanya literal statis) |
| mengindeks buffer dengan indeks runtime | tidak (indeks hanya compile-time) |

Karena itu, sebelum compiler-dalam-Alir masuk akal, Alir butuh **lapisan state
eksplisit yang tetap statis dan aman**. Itulah Alir v0.2 di bawah.

---

## 4. Alir v0.2 — fitur minimal dan usulan sintaks

Prinsip yang dipertahankan dari v0.1:

1. **Tanpa heap.** Semua state dan array berukuran tetap, dialokasikan statis.
2. **Tanpa bounds check runtime untuk data statis.** Ukuran array adalah konstanta;
   compiler menolak indeks yang tidak terbukti aman bila indeksnya konstanta.
   Untuk indeks runtime (perlu oleh compiler), akses dibatasi loop dengan kondisi
   yang bisa diperiksa; lihat §5.
3. **Data-flow tetap ada.** Pipeline v0.1 tetap valid; v0.2 hanya menambah bentuk
   imperatif yang diperlukan. Pipeline adalah gula untuk assignment/ekspresi.

### 4.1 Tipe dan memori

- Satu tipe nilai: `int` = integer bertanda 64-bit (`int64_t` di C).
- Array: `int[N]`, elemen `int`, ukuran `N` konstanta positif, statis.
- Teks: string literal ASCII, direpresentasikan sebagai pointer byte yang
  dipakai lewat builtin (`panjang`, `byte_teks`). Tidak ada string dinamis di heap.
- Tidak ada `malloc/free/realloc` di kode hasil generate.

### 4.2 State / variabel statis

```
state n: int;
state i: int;
state src: int[16384];
state digit: int[32];
```

- `state` di top-level menjadi variabel global statis.
- `state` di dalam blok/fungsi menjadi variabel lokal (stack), tetap berukuran tetap.
- Inisialisasi opsional: `state x: int = 0;`

Ini satu-satunya penambahan "state" dan sengaja eksplisit: tidak ada state diam
yang tersembunyi. Pipeline v0.1 tidak berubah.

### 4.3 Ekspresi dan operator

```
+  -  *  /  %        aritmetika integer (pembagian memotong ke nol)
<  >  <=  >=  ==  != perbandingan, hasil 1/0
&&  ||  !            logika, hasil 1/0 (short-circuit seperti C)
( )                  pengelompokan
```

Literal: desimal `123`, string `"teks"` dengan escape `\\ \" \n \r \t`.
Indeks array: `nama[ekspresi]`.

### 4.4 Kendali

```
jika kondisi {
    ...
} selain jika kondisi_lain {
    ...
} selain {
    ...
}

selama kondisi {
    ...
}

kembali ekspresi;
```

`selain jika` adalah gula untuk `selain { jika ... }`.
Tidak ada `break`/`continue` di v0.2 (bisa ditambahkan nanti); compiler bisa
memakai flag loop.

### 4.5 Fungsi berparameter dan nilai balik

```
fungsi tambah(a, b) {
    kembali a + b;
}

fungsi tulis_int(x) {
    ...
    kembali 0;
}
```

- Parameter dan nilai balik bertipe `int`.
- Fungsi boleh memakai `state` global; `state` lokal juga boleh.
- Tanpa parameter: `fungsi utama() { ... }`.
- Rekursi didukung secara semantik (C mendukungnya); kedalaman tetap dibatasi
  stack host, jadi pemakaian rekursi harus dijaga.

### 4.6 Output teks / string builder

Compiler harus bisa menulis C. v0.2 menyediakan output byte langsung:

- `tulis_teks(s)` — tulis string ke stdout tanpa newline.
- `tulis_byte(n)` — tulis satu byte.
- `cetak(n)` — tulis integer + newline (debug).
- `cetak_teks(s)` — tulis string + newline.
- `tulis_galat(s)` — tulis ke stderr.
- `tulis_arr(arr, mulai, panjang)` — tulis byte dari array.

"String builder" dilakukan dengan menulis potongan literal + `tulis_int` yang
didefinisikan di Alir (lihat `compiler.alir`). Ini cukup untuk membangun C.

### 4.7 I/O byte dan file

- `baca_file(path, arr, kapasitas)` — baca file ke array, kembalikan jumlah byte,
  atau `-1` bila gagal/terlalu besar. Tidak ada alokasi dinamis.
- `argc()` — jumlah argumen command line.
- `arg(n)` — argumen ke-n sebagai string.
- `keluar(kode)` — keluar proses.

Dengan ini compiler bisa membaca source dan menulis hasil.

### 4.8 Array

```
state buf: int[4096];
buf[0] = 65;
state x: int = buf[0] + 1;
```

Indeks konstanta diperiksa saat kompilasi. Indeks runtime diperbolehkan hanya
di dalam loop berbatas yang bisa dibuktikan; untuk v0.2, compiler stage-0
meneruskan ke C dan mengandalkan batas loop yang ditulis programmer. Ini titik
yang harus diperketat sebelum klaim "100% memory safe" (lihat §5).

### 4.9 Ringkasan builtin

| Builtin | Arti |
|---|---|
| `cetak(n)` | integer + newline |
| `cetak_teks(s)` | string + newline |
| `tulis_teks(s)` | string tanpa newline |
| `tulis_galat(s)` | string ke stderr |
| `tulis_byte(n)` | satu byte ke stdout |
| `tulis_arr(a,m,p)` | byte dari array |
| `panjang(s)` | panjang string |
| `byte_teks(s,i)` | byte ke-i string |
| `baca_file(p,a,k)` | baca file ke array |
| `argc()` / `arg(n)` | argumen proses |
| `keluar(k)` | keluar |

Nama-nama ini dicadangkan; fungsi pengguna tidak boleh memakainya.

---

## 5. Model keamanan dan batas statis

- Tidak ada heap di kode hasil generate. Array global = `.bss`/`.data`; array
  lokal = stack.
- Ukuran array wajib konstanta. Compiler menolak ukuran <= 0.
- Indeks konstanta divalidasi saat kompilasi.
- Indeks runtime: stage-0 belum membuktikan batas; ini **utang keamanan** yang
  harus ditutup dengan analisis rentang (seperti v0.1) sebelum bahasa disebut
  memory-safe. Rencana: anotasi `state buf: int[N]` + loop `selama i < N` dan
  pemeriksaan bahwa semua akses `buf[i]` berada di dalam loop berbatas.
- String literal dibatasi ASCII printable + `\n \r \t`.
- Tidak ada evaluasi `system()`/`exec` di runtime hasil generate.

---

## 6. Rencana bootstrap bertahap

### Stage 0 — host sementara (sekarang)

`stage0.c` (C) menerjemahkan Alir v0.2 ke C. Ini *bukan* bagian akhir; ia hanya
membuat bahasa bisa dijalankan untuk menulis stage-1.

```
compiler.alir (Alir v0.2) --stage0--> compiler.c --gcc--> alir-compiler
```

### Stage 1 — compiler Alir ditulis dalam Alir

`compiler.alir` (sudah ada di folder ini) adalah awal stage-1: ia mengompilasi
subset Alir v0.1 (pipeline integer) menjadi C. Ia **ditulis dalam Alir v0.2**
dan dijalankan sebagai binary native setelah dibangun oleh stage-0.

Target stage-1: compiler ini diperluas sampai bisa mengompilasi **Alir v0.2**
(termasuk dirinya sendiri).

### Stage 2 — self-host penuh

Ketika `compiler.alir` bisa mengompilasi `compiler.alir` menjadi C, dan hasilnya
identik perilakunya, kita punya self-hosting:

```
compiler.c (dari compiler.alir) --gcc--> alir-compiler-1
alir-compiler-1 compiler.alir -> compiler2.c
gcc compiler2.c -> alir-compiler-2
# alir-compiler-1 dan alir-compiler-2 harus setara
```

Setelah itu JS dan stage0.c tidak lagi diperlukan untuk build normal.

### Stage 3 — lepas C sebagai target (opsional)

Menulis backend bytecode/ELF sendiri. Ini jauh di luar cakupan sekarang; C tetap
target yang wajar untuk sementara.

---

## 7. Milestone dan kriteria lulus

| Milestone | Kriteria |
|---|---|
| M0 (selesai) | baseline v0.1 hijau, 12/12 tes |
| M1 (sekarang) | DESIGN.md + `compiler.alir` subset integer berjalan via stage0 |
| M2 | `compiler.alir` mengompilasi seluruh v0.2 (state, if, while, fungsi) |
| M3 | `compiler.alir` mengompilasi dirinya sendiri; output stage-1 == stage-2 |
| M4 | analisis rentang indeks runtime; tidak ada akses di luar batas |
| M5 | `make` self-host tanpa JS dan tanpa stage0.c |

---

## 8. Yang sudah diimplementasikan di folder ini

- `DESIGN.md` — dokumen ini.
- `stage0.c` — bootstrap C untuk Alir v0.2 (parser + codegen ke C).
- `compiler.alir` — **compiler yang ditulis dalam Alir v0.2**. Mengompilasi
  subset Alir v0.1: pipeline integer dengan `tambah/kurang/kali/bagi` menjadi C.
- `examples/program.flow` + `examples/program.expected` — input/keluaran uji.
- `examples/bad.flow` — input invalid untuk uji penolakan.
- `build.sh`, `test.sh` — perintah build/uji.

Alur:

```
stage0.c --gcc--> stage0
compiler.alir --stage0--> compiler.c --gcc--> alir-compiler
contoh.flow --alir-compiler--> hasil.c --gcc--> program
```

---

## 9. Yang masih terblokir

1. **compiler.alir belum mengompilasi Alir v0.2.** Ia baru menangani pipeline
   integer v0.1. Untuk self-host, ia harus mem-parse seluruh v0.2.
2. **Belum ada analisis rentang indeks runtime.** Stage-0 meneruskan akses array
   ke C. Klaim memory-safe belum boleh dibuat.
3. **Belum ada backend selain C.** "Bebas dari C" baru tercapai di Stage 3;
   sekarang C masih target dan stage-0.
4. **`compiler.alir` masih constant-folding** subset integer (menghasilkan
   ekspresi C tetap), belum melakukan parsing token umum.

---

## 10. Langkah berikutnya (urut)

1. Perluas `compiler.alir` agar mem-parse `state`, `jika/selain`, `selama`,
   `fungsi` berparameter, dan `kembali` (grammar di §4).
2. Tambah emitter C untuk konstruksi v0.2 di `compiler.alir`.
3. Uji: `compiler.alir` mengompilasi program v0.2 contoh; bandingkan dengan
   hasil `stage0`.
4. Jadikan `compiler.alir` mengompilasi dirinya sendiri (stage-2).
5. Tambah analisis rentang indeks dan tolak akses yang tidak terbukti.
6. Ganti `stage0.c` dengan binary hasil self-host di `build.sh`.
