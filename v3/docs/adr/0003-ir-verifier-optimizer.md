# ADR 0003 — IR, verifier, optimizer, dan justifikasi cek

- Status: diterima (diimplementasikan pada v3.0.0)
- Tanggal: 2026-12-20

## Keputusan

### Bentuk IR

IR tiga-alamat (nilai semu `%tN`, label, variabel lokal/global) yang
independen dari C. Pemeriksaan adalah instruksi eksplisit:

```
%t1 = chk_bounds %i, 10        ; panic 'indeks' bila %i < 0 atau >= 10
%t2 = load %arr, %t1
%t3 = chk_add %a, %b           ; panic 'overflow' bila tidak muat int64
%t4 = chk_sub %a, %b
%t5 = chk_mul %a, %b
%t6 = chk_div %a, %b           ; bagi-nol / overflow INT64_MIN/-1
%t7 = chk_mod %a, %b           ; modulo-nol / overflow INT64_MIN%-1
%t8 = wrap_add %a, %b          ; +% ; selalu terdefinisi
```

Lowering selalu mengeluarkan `chk_*`. Setiap instruksi membawa `Loc`
(berkas, baris, kolom) dan blok dasar.

### Verifier independen

`verify` dijalankan setelah lowering dan sebelum/ sesudah optimizer. Verifier
memeriksa bentuk IR, def-use, tipe, target label, dan setiap instruksi
`chk_*` yang ditandai `eliminated` harus punya bukti (`Proof`) yang valid.

**Format bukti:** interval `[lo, hi]` (batas `int64`) untuk setiap operand,
sumber bukti (konstanta, perbandingan cabang, atau induksi loop), dan
kesimpulan. Contoh: `proof bounds(i ∈ [0,4] ⊆ [0,9]) from loop induction
baris 5`. Bukti yang tidak lengkap/kedaluwarsa = kompilasi gagal (bug
optimizer), bukan cek yang diam-diam dihapus.

### Optimizer (fase 4)

1. Constant folding yang sadar overflow: lipat hanya bila hasil terdefinisi
   dan tidak akan panic. Operasi wrapping dilipat dengan aritmetika
   `uint64_t`. Operasi yang akan panic dibiarkan untuk runtime (deterministik
   di debug dan rilis).
2. Copy propagation.
3. Interval/range analysis per-blok dengan dataflow; fakta cabang hanya
   berlaku di blok yang didominasi cabang itu. Loop: hanya induksi yang
   terbukti (batas awal, langkah, arah) dan aman dari overflow/wrap.
4. Elisi `chk_*` hanya jika bukti memenuhi syarat:
   - `chk_bounds(i, N)`: `[lo,hi] ⊆ [0, N-1]`.
   - `chk_add/chk_sub/chk_mul(a,b)`: interval hasil ⊆ rentang `int64`.
   - `chk_div(a,b)`: `0 ∉ b` dan bukan (`INT64_MIN ∈ a` dan `-1 ∈ b`).
   - `chk_mod(a,b)`: `0 ∉ b` dan bukan (`INT64_MIN ∈ a` dan `-1 ∈ b`).
5. DCE, inlining, dan loop-invariant hoisting setelah bukti dan DCE dasar
   stabil; setiap transformasi wajib mempertahankan/menghapus bukti secara
   konsisten dan lolos verifier.
6. `--explain-checks` mencetak untuk setiap `chk_*`: id, lokasi, keputusan
   (dipertahankan/dieliminasi), dan bukti; ditambah daftar blok `unchecked`
   beserta alasannya.
7. Mode debug / `--no-opt` mempertahankan semua cek.

### `unchecked`

`unchecked "alasan" { ... }` melewati pemeriksaan untuk blok itu; alasan
wajib dan dicatat. Optimizer tidak menambah/menghapus cek di dalamnya dan
tidak memberi jaminan keamanan.

## Catatan implementasi (v3.0.0, 2026-12-21)

- Lowering selalu mengeluarkan `chk_*`; `unchecked "alasan"` mengubahnya ke
  opcode raw bertanda `F_UC` dan mencatat jumlah cek yang dilepas.
- Verifier independen memeriksa bentuk IR, def-use, tipe, target label,
  flag, serta keberadaan dan syarat interval setiap bukti `F_ELIM`.
- Optimizer menjalankan folding sadar-overflow, copy propagation per blok,
  dataflow interval dengan fakta cabang (`jika`, `selain`, `&&`, `||`, loop
  dengan widening), dan hanya mengeliminasi cek bila bukti memenuhi syarat
  ADR ini. `--no-opt` mempertahankan semua cek; `--explain-checks` mencetak
  keputusan, interval bukti, `pk`, sumber, dan daftar blok `unchecked`.
- Constant folding tidak menghapus instruksi `chk_bounds`/`chk_range`;
  instruksi cek tetap eksplisit sampai dibuktikan atau dipertahankan.
