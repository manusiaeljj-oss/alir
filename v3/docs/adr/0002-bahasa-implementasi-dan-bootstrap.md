# ADR 0002 — Bahasa implementasi compiler dan bootstrap

- Status: diterima (amandemen fixpoint kanonik diterapkan pada v3.0.0)
- Tanggal: 2026-12-20

## Konteks

Compiler v0.2 sudah self-hosting: `selfhost/compiler.alir` ditulis dalam Alir
v0.2 dan `selfhost/compiler.c` adalah artefak fixpoint-nya, dibangun hanya
dengan compiler C. Rencana v3 menuntut compiler ditulis dalam Alir, bukan
ditulis ulang dalam C.

## Keputusan

1. **Compiler v3 ditulis dalam Alir v0.x** (dialek yang dipahami seed
   `selfhost/compiler.c`), bukan dalam C. Source compiler berada di
   `v3/compiler.alir` (tahap 1+) dan dibangun oleh seed:

   ```
   gcc selfhost/compiler.c -o seed
   ./seed v3/compiler.alir > v3/compiler.c
   gcc v3/compiler.c -o alir-v3
   ```

2. **Seed dibekukan, tidak dihapus.** `legacy/stage0/stage0.c`, `selfhost/compiler.c`,
   dan `selfhost/compiler.alir` v0.2 tidak diubah selama transisi. Seed baru
   dipensiunkan setelah **interpreter referensi lulus** korpus v0.2 dan
   differential test terhadap backend C (fase 2–3).
3. **Jalur inkremental v0.2 → v0.3 → v0.4 → v3.0.** v0.3 menambah namespace
   dan tabel benchmark; v0.4 menambah slice dan arena di compiler v0.x supaya
   compiler v3 dapat ditulis tanpa array global raksasa. Compiler v3 ditulis
   dalam Alir v0.4.
4. **Fixpoint CI:** `compiler.c == v3(compiler.alir)` byte-identik. Sampai
   stage 1 ada, CI hanya menjaga fixpoint seed v0.2 (`compiler.c ==
   v0.2(compiler.alir)`) dan korpus regresi. Definisi operasional dan
   amandemen v3 tercantum di bawah.
5. **Oracle Rust dipertahankan** (`selfhost/rust-oracle/`); oracle utama v3
   adalah interpreter referensi atas IR yang sama.
6. **Korpus v0.2 menjadi suite regresi.** Setiap versi v3 harus menjalankan
   korpus `selfhost/examples/v02` (mode kompatibilitas bila perlu) dengan
   stdout/exit yang sama.

## Konsekuensi

- Fase 0–1 tidak boleh menambah fitur ke compiler v0.2 kecuali yang
  dibutuhkan jalur v0.3/v0.4.
- Batas kemampuan Alir v0.x memengaruhi desain internal compiler v3: tabel
  arena/vektor disimpan sebagai `daftar_int`/arena sampai v0.4 menyediakan
  abstraksi yang lebih baik.
- Stage0 C ditulis tangan tidak dibuat untuk v3; satu-satunya bootstrap adalah
  seed v0.x yang sudah ada.

## Amandemen v3 (2026-12-21): definisi seed dan fixpoint kanonik

Ada dua artefak C yang berbeda peran dan tidak boleh dicampur:

1. **Seed v0.2 beku**: `selfhost/compiler.c` (dibangun dari
   `selfhost/compiler.alir`). Tidak diubah; dipakai hanya untuk bootstrap
   stage-1 dan oracle regresi v0.2.
2. **C kanonik v3**: `v3/compiler.c` adalah **hasil v3 compiler
   mengompilasi `v3/compiler.alir`** (stage-2 pada diagram di bawah).
   Artefak ini di-track di repo dan menjadi definisi `compiler.c` untuk v3.

Alur bootstrap dan fixpoint yang diuji CI (`v3/tests/run.sh`, target
`make -C v3 check`):

```
cc selfhost/compiler.c                    -> build/seed (seed v0.2)
build/seed v3/compiler.alir               -> build/compiler.c (stage-1 C)
cc build/compiler.c                       -> build/alir-v3 (stage-1)
build/alir-v3 --kompat-v02 --emit-c v3/compiler.alir
                                          -> stage2.c
syarat 1: stage2.c == v3/compiler.c       (kanonik, byte-identik)
cc v3/compiler.c                          -> alir-canonical (stage-2)
alir-canonical --kompat-v02 --emit-c v3/compiler.alir
                                          -> stage3.c
syarat 2: stage3.c == v3/compiler.c       (fixpoint byte-identik)
```

CI juga memeriksa bahwa compiler kanonik menerima `--typecheck` atas
sumbernya sendiri dan menjalankan program uji. Fixpoint seed v0.2
(`selfhost/compiler.c == seed(selfhost/compiler.alir)`) tetap dipertahankan
sebagai oracle terpisah. Kegagalan syarat 1/2 = CI merah.
