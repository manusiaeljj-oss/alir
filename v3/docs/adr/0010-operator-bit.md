# ADR 0010 — Operator bit

- Status: **diterima** (2026-12-24; diimplementasikan di v3.5.0)
- Tanggal: 2026-12-24
- Terkait: ADR 0003 (IR/verifier/optimizer), ADR 0005 (nilai C), ADR 0008
  (frame watermark)

## Konteks

Spesifikasi v3.3/v3.4 §4 hanya memiliki operator aritmetika terperiksa
(`+ - * / %`), wrapping (`+% -% *% -%x`), dan logika `bool` (`&& || !`).
Tidak ada operator bit, sehingga program pengguna (mis. tokenizer BPE) tidak
dapat memakai XOR/AND/OR atau geser bit. Laporan `Prior art fitur bahasa
Alir.md` mencatat kebutuhan ini. Kode compiler yang dibaca:
`v3/src/lexer.flow` (tokenisasi dua karakter), `parser.flow` (presedensi
recursive descent), `sema.flow` (operator biner/unary), `ir.flow` (lowering
dan `chk_*`), `verify.flow`, `opt.flow` (folding + interval + bukti),
`interp.flow`, `cgen.flow`, `rt_text.flow` (runtime helper).

## Keputusan yang diusulkan

### Operator dan tipe
- Token baru: `&`, `|`, `^`, `~` (unary), `<<`, `>>`, `>>>`.
  Aturan token terpanjang mempertahankan `&&`, `||`; `>>` vs `>>>`; `<<`
  tidak bertabrakan dengan `<`.
- Hanya untuk `int`; hasil `int`. Tidak ada konversi implisit.
- `& | ^` bekerja pada representasi dua komplemen 64-bit. `~a` didefinisikan
  sebagai komplemen bit, bukan `-a-1` secara naif (menghindari overflow
  `-INT64_MIN`). **[S+I]**
- `<<`, `>>` (aritmetik, membulat ke -∞), `>>>` (logis) memakai cacah
  `0..63`; cacah di luar itu panic `rentang`. Tidak ada penyamaran cacah
  gaya Java/x86 dalam mode terperiksa; Rust/Go/Carbon/Zig memilih panic atau
  perilaku terdefinisi dan alasan LLVM menyebut geser ≥ lebar sebagai poison.
  **[S+I]**
- `<<` yang kehilangan bit atau membalik tanda **tidak panic**; hanya cacah
  yang diperiksa. Geser adalah operasi bit, bukan perkalian terperiksa;
  gunakan `*` untuk perkalian terperiksa. **[S+I]**
- Di dalam `unchecked`, pemeriksaan cacah dimatikan dan hasil didefinisikan
  memakai `n & 63` sehingga C yang dihasilkan tetap bebas UB. **[I]**

### Presedensi dan aturan kurung
Urutan longgar → ketat:
`||`, `&&`, `== !=`, `< <= > >=`, `|`, `^`, `&`, `<< >> >>>`, `+ - +% -%`,
`* / % *%`, unary `- ! -% ~`, postfix.
- `& | ^` lebih ketat dari `== !=` dan relasional; jadi `a & b == c` dibaca
  `(a & b) == c`, bukan seperti C. **[S+I]**
- Mencampur operator bitwise berbeda (`&`, `|`, `^`) tanpa kurung adalah
  galat kompilasi; merantai operator geser (`1 << 2 << 3`) juga galat
  kompilasi. Gagasan "wajib kurung" mengacu Zig. **[I]**
- Mengurutkan geser di antara bitwise dan `+`/`*` dipilih agar
  `a << b + c` berarti `a << (b + c)` dan `(a & b) << c` tersedia lewat
  kurung; diuji dengan golden parse-tree. **[I]**

### Emisi C dan interpreter
Semua operasi dihitung di `uint64_t`; satu pembandingan tak bertanda
`(uint64_t)n > 63` (plus `n < 0`) untuk cacah. Rumus:
- `& | ^`: `(int64_t)((uint64_t)a OP (uint64_t)b)`.
- `~a`: `(int64_t)(~(uint64_t)a)`.
- `>>`: `a >= 0 ? (int64_t)(ux >> n) : (int64_t)~((~ux) >> n)`.
- `>>>`: `(int64_t)(ux >> nun)`; `<<`: `(int64_t)(ux << nun)`.
Konversi `uint64_t` → `int64_t` di luar rentang ditentukan implementasi
menurut C11, tetapi dua komplemen di GCC dan Clang; spec mencatat hal ini
dan grid tes mengujinya. Interpreter memakai rumus bit-identik (helper
`m_*` di `ctx.flow`, tanpa operator bit di sumber compiler yang dibangun
seed). **[I]**

### IR, optimizer, verifier
- Opcode IR: `O_BAND`, `O_BOR`, `O_BXOR`, `O_BNOT`, `O_SHL`, `O_SHR`,
  `O_USHR`, dan `O_CHK_SHIFT` (dest menerima cacah tervalidasi). Mode
  `unchecked` tidak memancarkan `chk_shift` dan menandai instruksi geser
  dengan flag `F_UC`.
- `--explain-checks` mengenali `chk_shift`. Verifier memeriksa tipe dan
  bukti elisi.
- Optimizer: `O_BAND` dengan operand non-negatif memberi rentang `[0, hi]`
  (mis. `x & 255` → `[0,255]`; `x & m` dengan `m >= 0` ⊆ `[0,m]`);
  `O_USHR` dengan `k >= 1` non-negatif; `O_SHR` menyusutkan rentang dengan
  memetakan endpoint; `O_BNOT` memetakan `[lo,hi]` ke `[-hi-1,-lo-1]`
  secara dua komplemen; `O_SHL` hanya menyempit jika tanpa-bungkus
  terbukti, selain itu rentang penuh. `O_CHK_SHIFT` dielisi dengan bukti
  rentang `0..63`, dan bukti muncul di `--explain-checks`. **[I]**

### Mode kompatibilitas
`--kompat-v02` tidak berubah: token baru hanya dikenali pada lexer yang
sama, tetapi program v0.2 yang valid tidak memakai karakter tersebut dalam
konteks yang dulu diterima. Parser tetap menolak campuran tanpa kurung.

## Tabel semantik tepi

| Ekspresi | Nilai/Perilaku |
|---|---|
| `x << 64`, `x >> -1`, `x >>> 64` | panic `rentang` (kode 5), keluar 70 |
| `unchecked "u" { x << 64 }` | setara `x << (64 & 63) = x << 0` |
| `INT64_MIN >> 1` | `-4611686018427387904` (membulat ke -∞) |
| `INT64_MIN >>> 1` | `4611686018427387904` |
| `-1 >>> 63` | `1` |
| `~INT64_MIN` | `INT64_MAX` |
| `1 << 63` | `INT64_MIN` (tanpa panic; bit tanda berubah) |
| `a & b == c` | `(a & b) == c` |
| `a & b | c`, `1 << 2 << 3` | galat kompilasi wajib kurung |

## Alternatif yang ditolak

- Penyamaran cacah diam-diam (`n & 63`) di mode terperiksa: menyembunyikan
  bug dan berbeda dari janji panic terstruktur. Ditolak; hanya di
  `unchecked`.
- `~a` sebagai `-a-1` di C: `-INT64_MIN` adalah UB. Ditolak; gunakan
  uint64.
- Presedensi gaya C (`&` lebih longgar dari `==`): sumber bug klasik
  `a & b == c`. Ditolak.
- Operator hanya untuk `bool` atau konversi implisit: melanggar aturan
  tanpa konversi implisit spec §3. Ditolak.

## Rencana tes

1. Grid `{INT64_MIN, -1, 0, 1, INT64_MAX, 0xAAAA...}` × cacah
   `{-1,0,1,31,32,62,63,64,besar}` × optimizer hidup/mati; nilai dan
   keputusan panic harus identik interpreter vs C.
2. Kompilasi C hasil generate dengan `-fsanitize=undefined,shift` bersih.
3. Fuzz differential `fuzz_diff.py` diperluas dengan operator bit.
4. Golden parse-tree presedensi, galat kurung wajib, round-trip `alir fmt`.
5. Optimizer: `buf[i & 255]` pada `int[256]` menghapus `chk_indeks`
   (`--explain-checks` menunjukkan bukti interval `[0,255]`); `chk_shift`
   dielisi dengan bukti `0..63`.
