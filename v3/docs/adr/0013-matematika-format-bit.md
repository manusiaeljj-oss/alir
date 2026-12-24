# ADR 0013 — Matematika, cetak/parse float, dan konversi bit

- Status: **diterima** (2026-12-24; diimplementasikan di v3.6.0)
- Tanggal: 2026-12-24
- Terkait: ADR 0012 (`float`), ADR 0010 (operator bit), ADR 0005 (nilai C)

## Konteks

v3.6.0 membutuhkan fungsi matematika, cetak/parse desimal yang deterministik,
dan konversi bit untuk STL biner (float32 little-endian). Semua builtin
menerima/mengembalikan nilai float yang direpresentasikan sebagai pola bit
`int64` (ADR 0012) dan harus berperilaku sama di interpreter dan backend C.
Runtime tidak boleh menambah kebutuhan `-lm`: gate `cc -std=c11 -O2 -Wall
-Wextra -Werror v3/compiler.c` tidak menyertakan `-lm`, dan proyek contoh
memakai `alir run`/`alir build` tanpa `-lm`. **[S]**

## Keputusan

### Daftar builtin baru

| Builtin | Tipe | Perilaku terperiksa | Di `unchecked` |
|---|---|---|---|
| `ke_float(i)` | `int -> float` | pembulatan terdekat-even, tidak panic | sama |
| `ke_int(f)` | `float -> int` | potong ke nol; di luar `[-2^63,2^63)` panic `rentang` | jepit `INT64_MIN/MAX` |
| `float_bit(f)` | `float -> int` | pola bit 64-bit apa adanya | sama |
| `float_dari_bit(i)` | `int -> float` | pola NaN/Inf ditolak, panic `argumen` | pola apa adanya |
| `f32_bit(f)` | `float -> int` | konversi ke binary32 (round-to-nearest-even); di luar rentang hingga binary32 panic `overflow` | ±Inf `0x7f800000`/`0xff800000` |
| `f32_dari_bit(i)` | `int -> float` | 32 bit rendah; NaN/Inf panic `argumen` | pola float32 apa adanya (NaN/Inf → NaN/Inf binary64) |
| `akar(f)` | `float -> float` | sqrt; `f < 0` panic `argumen` | NaN |
| `mutlak(f)` | `float -> float` | nilai mutlak (hapus bit tanda) | sama |
| `lantai(f)` | `float -> float` | floor | sama |
| `langit(f)` | `float -> float` | ceil | sama |
| `potong(f)` | `float -> float` | trunc | sama |
| `min_f(a,b)` | `(float,float)->float` | `a < b ? a : b` (NaN hanya mungkin di `unchecked`) | IEEE minNum sederhana; jika salah satu NaN kembalikan non-NaN |
| `maks_f(a,b)` | `(float,float)->float` | `a > b ? a : b` | IEEE maxNum sederhana |
| `sisa(a,b)` | `(float,float)->float` | `fmod(a,b)`; `b==0` panic `bagi-nol` | NaN untuk `b==0` |
| `sin(f)`, `cos(f)` | `float -> float` | radian, hasil hingga | NaN/Inf → NaN |
| `atan2(y,x)` | `(float,float)->float` | kuadran IEEE | sesuai implementasi |
| `eksp(f)` | `float -> float` | `e^f`; luapan panic `overflow` | ±Inf/0 |
| `log(f)` | `float -> float` | `f <= 0` panic `argumen`; luapan tidak | −Inf untuk 0, NaN untuk negatif |
| `pangkat(a,b)` | `(float,float)->float` | `a^b`; domain/hasil non-hingga panic `argumen`/`overflow` | IEEE pow |
| `float_cetak(f)` | `float -> teks` | desimal terpendek yang round-trip | sama (input bisa NaN/Inf → `"NaN"`/`"Inf"`/`"-Inf"`) |
| `float_cetak_tetap(f,digit)` | `(float,int)->teks` | `digit` 0..17, tanpa eksponen; di luar itu panic `argumen` | sama |
| `float_valid(s)` | `teks -> bool` | grammar di bawah; tidak panic | sama |
| `float_dari_teks(s)` | `teks -> float` | tidak valid/Inf/luapan panic `argumen` | tidak valid tetap panic `argumen`; hanya luapan → ±Inf |

Catatan: `float_dari_teks` tetap memvalidasi dan panic `argumen` bila teks
tidak valid bahkan di `unchecked` (kontrak parse); di `unchecked` hasil
luapan menjadi ±Inf/sesuai IEEE. `float_valid` tidak memanggil `strtod`
pada input tidak valid.

`min_f`/`maks_f` memakai `min_f`/`maks_f` (bukan `min`/`maks`) agar tidak
bentrok dengan nama umum pengguna; identifier pengguna yang kebetulan sama
dengan nama builtin baru kini ditolak seperti builtin lain (dicatat di
`MIGRATION.md`).

### Implementasi matematika: sendiri, bukan libm
Usulan awal adalah memakai libm dengan catatan non-determinisme. Keputusan
v3.6.0 diubah menjadi **implementasi sendiri di runtime C** karena:
1. `-lm` tidak tersedia di perintah tautan gate/proyek (tanpa `-lm`, simbol
   `sin`/`cos`/... gagal ditautkan). **[S]**
2. Implementasi sendiri membuat hasil bit-identik lintas libc/versi untuk
   operasi yang sama. **[I]**
3. Semua fungsi hanya memakai aritmetika `double` C11 (tanpa asm kecuali
   `akar` hardware opsional) dan konstanta tetap.

Algoritma (semua di `v3/src/alir_float_rt.h`, ditanam juga di prelude):
- `akar`: instruksi hardware `fsqrt`/`sqrtsd` lewat asm inline pada aarch64
  dan x86-64 (pembulatan benar IEEE, tanpa `libm`); fallback Newton beberapa
  iterasi untuk target lain (didokumentasikan tidak wajib bit-identik).
- `mutlak`: hapus bit tanda; `lantai`/`langit`/`potong`: untuk `|x| >= 2^52`
  identitas; selain itu konversi aman ke `int64` lalu sesuaikan; `-0.0`
  dipertahankan sesuai definisi (potong(-0.0) = -0.0).
- `sisa`: fmod eksak berbasis penskalaan eksponen dan pengurangan biner
  (tanpa pembagian floating yang bisa meluap).
- `sin`/`cos`: reduksi argumen ke `[-pi/4, pi/4]` memakai konstanta pi
  terbelah dua (Cody-Waite) untuk |x| wajar (< 2^20); polinomial Taylor
  derajat 15/16; hasil dibulatkan ke double terdekat (bukan jaminan
  correctly-rounded). Input sangat besar: reduksi sederhana dapat kehilangan
  akurasi; didokumentasikan.
- `eksp`: reduksi `x = k*ln2 + r`, `|r| <= ln2/2`, polinomial derajat 13,
  penskalaan `2^k` lewat bit eksponen; luapan § atas panic.
- `log`: ekstraksi eksponen/mantisa, atanh series untuk mantisa
  `[sqrt(2)/2, sqrt(2)]` (derajat 15).
- `pangkat`: kasus khusus `b==0`, `a==1`, `a==0`, bilangan bulat `b`
  (eksponen negatif memakai pembagian), selain itu `exp(b*log(a))` dengan
  pemeriksaan domain `a > 0` atau `b` bulat.
- `atan2`: kasus sumbu/tanda nol, lalu `atan(|y/x|)` dengan polinomial
  minimax/Taylor derajat 21, kuadran dipulihkan; `pi` konstanta terbelah.

Akurasi terukur: galat relatif ≤ 1e-12 untuk domain uji wajar (sin/cos
|arg|<=1000, exp |x|<=700, log x di [1e-8, 1e300], pow pecahan); tes memakai
toleransi 1e-12 relatif/absolut (1e-11 untuk sin/cos |arg|=1000) dan vektor
emas bit untuk kasus tepat (`akar`, `mutlak`, `lantai`, `langit`, `potong`,
`sisa`, `min_f`, `maks_f`, `pangkat` bilangan bulat kecil). Tidak ada klaim
correctly-rounded untuk fungsi transendental; `float_cetak` round-trip
tetap dijamin karena memakai `strtod` libc, bukan aproksimasi.

### Format cetak
- Buffer lokal 512 byte; nilai finite.
- `float_cetak(f)`: untuk presisi `p = 1..17`, buat `snprintf("%.*g", p, v)`
  (nilai asli tidak diubah; hasil parse dibandingkan bitnya); terima pertama
  yang bila diparse `strtod` menghasilkan bit yang sama (termasuk tanda nol);
  jika hasil tidak memuat `.`/`e`/`E`, tambahkan `.0`; `-0.0` khusus dicetak
  `-0.0`. Bentuk eksponen mengikuti `%g` C
  (`1e+21`, `5e-324`, `1.7976931348623157e+308`; exponent minimal dua
  digit). Tidak ada keluaran `-0` tanpa `.0`.
- `float_cetak_tetap(f, digit)`: `snprintf("%.*f", digit, v)`, `digit`
  0..17; `-0.0` mempertahankan tanda (`-0`, `-0.00`); `digit` di luar itu
  panic `argumen`.
- `NaN`/`Inf`/`-Inf` hanya dapat terjadi di `unchecked`; format mengikuti
  teks C (`NaN`, `Inf`, `-Inf`) agar total.
- Locale: runtime tidak pernah memanggil `setlocale`; locale C default
  dipakai sehingga `LC_ALL=de_DE.UTF-8` tidak mengubah hasil, dan parse
  menolak koma desimal.

### Parse
Grammar diterima `float_valid` / `float_dari_teks` (ASCII):
```
angka := [+-]? (digit+ ('.' digit+)? | '.' digit+) (('e'|'E') [+-]? digit+)?
```
Dengan syarat ada titik **atau** eksponen (bukan integer polos), tidak ada
spasi di awal/akhir, panjang ≤ 4096 byte, `_` di antara digit dibuang
sebelum `strtod` (sama dengan literal bahasa). `NaN`/`Inf`/`infinity`/hex
ditolak. Overflow (`strtod` menghasilkan non-hingga) → `float_dari_teks`
panic `argumen`; `float_valid` mengembalikan `salah`. Underflow ke
subnormal/nol diterima.

### Konversi bit
- `float_bit(f)` = pola `uint64_t`; `float_dari_bit(i)` menolak pola
  eksponen semua-1 (NaN/Inf) dengan panic `argumen` secara terperiksa.
- `f32_bit(f)`: gabungkan ke `float` C32 (dengan pemeriksaan
  `|v| <= FLT_MAX` lebih dulu agar tidak ada konversi di luar rentang),
  ambil 32 bit rendah `uint32_t`; NaN/Inf input non-hingga di `unchecked`
  menghasilkan 0x7fc00000/0x7f800000 sesuai tanda.
- `f32_dari_bit(i)`: ambil `uint32_t` rendah, tolak NaN/Inf (`argumen`),
  kembalikan bit binary64 eksak dari nilai float32 tersebut.

### Batasan keluaran teks
Spec saat ini tidak punya string builder efisien; merangkai JSON/keluaran
besar dengan `teks_gabung` berbiaya O(n²) dan menambah LOC bila dipaksa ke
runtime v3.6.0. Tidak ada string builder di rilis ini; `float_cetak*`
mengembalikan `teks` arena. String builder (`daftar_int`/`daftar_float`
native) dijadwalkan v3.7 bersama ADR 0009.

## Alternatif yang ditolak
- Libm (`-lm`): melanggar perintah tautan gate/alat tanpa `-lm`; hasil bisa
  beda antar versi. **[S+I]**
- Meneruskan double melalui ABI `ekstern` seed: tidak mungkin (ADR 0012).
- String builder ad-hoc di v3.6.0: menambah LOC dan menunda fokus float;
  dicatat untuk v3.7. **[I]**
- Format `%a` heksa: tidak ramah pengguna/JSON dan tidak diminta; parse
  heksa tidak didukung.

## Rencana tes
- Vektor emas cetak untuk `0.0`, `-0.0`, `0.1`, `0.30000000000000004`,
  `1e21`, `5e-324`, `1.7976931348623157e308`, `123456789.125`, nilai
  `float_cetak_tetap` digit 0/2/6/17, `digit` tidak valid panic.
- Round-trip `float_dari_teks(float_cetak(x)) == x` bit-demi-bit untuk 10⁵
  nilai acak dengan seed tetap + nilai tepi.
- `float_valid` valid/tidak valid (spasi, koma, NaN, Inf, hex, `_`, overflow,
  panjang > 4096); `float_dari_teks` panic `argumen` untuk tidak valid.
- `f32_bit`/`f32_dari_bit` dibandingkan C `float` untuk nilai normal,
  subnormal, batas `FLT_MAX`, overflow, `-0.0`; NaN/Inf ditolak.
- Semua builtin diuji interpreter vs C (bit-demi-bit bila eksak, toleransi
  1e-12 untuk transendental), optimizer hidup/mati, `--no-unboxed`, dan
  `unchecked`; tidak menyentuh array sehingga varian `_val`/`_slice` tidak
  relevan (didokumentasikan).
- `LC_ALL=de_DE.UTF-8` (bila tersedia) tidak mengubah keluaran.
