# alir-token — BPE byte-level (uji penerimaan v3.5.0)

Pelatih, encoder, dan decoder BPE byte-level yang mengikuti
`minbpe.BasicTokenizer` (Karpathy, MIT) tanpa regex/special token. Program
ditulis dalam Alir v3.5 dan memakai fitur rilis ini: operator bit
(`& | ^ ~ << >> >>>`) dan I/O mentah (`baca_stdin`, `tulis_file`), dengan
array tetap (tanpa `daftar_int` native).

## Pemakaian

```bash
# dari root repositori; build compiler dulu: make -C v3 compiler
v3/build/alir-v3 examples/alir-token/main.alir -- \
    train examples/alir-token/fixtures/corpus.txt 300 /tmp/corpus.model
v3/build/alir-v3 examples/alir-token/main.alir -- \
    encode /tmp/corpus.model examples/alir-token/fixtures/holdout.txt
v3/build/alir-v3 examples/alir-token/main.alir -- \
    decode /tmp/corpus.model /tmp/holdout.ids /tmp/holdout.out

# lewat tooling (dogfooding C):
v3/alir run examples/alir-token/main.alir -- train examples/alir-token/fixtures/corpus.txt 300 /tmp/m.model
# interpreter referensi:
v3/alir run --interp examples/alir-token/main.alir -- train examples/alir-token/fixtures/corpus.txt 300 /tmp/m2.model
```

- `train <korpus> <vocab> <model>`: ukuran vocab `256..384` (hingga 128 merge),
  menulis model format `minbpe v1` (header versi, pola kosong, 0 special
  token, lalu baris `pasangan0 pasangan1`).
- `encode <model> <masukan>`: mencetak id token dipisah spasi + newline ke
  stdout (`encode` pada masukan kosong mencetak satu newline).
- `decode <model> <ids> <keluaran>`: menulis byte mentah hasil decode.

Batas array tetap `main.alir`: masukan/keluaran ≤ 1.200.000 byte, vocab
≤ 384, 128 merge. `bench10.alir` adalah varian benchmark 10 MB (memuat dua
berkas 5 MB, `work` kecil, batas 10.000.000 byte) dan hanya untuk jalur
`train2`; lihat `v3/bench/RESULTS-v3.5.0.md`.

## Algoritma dan kesetaraan minbpe

- Token awal `0..255` adalah byte; merge ke-`i` menghasilkan token `256+i`.
- Pelatihan menghitung frekuensi pasangan berurutan; memilih pasangan dengan
  hitungan tertinggi, seri diputus oleh kemunculan pertama dalam urutan
  token saat itu (sama dengan urutan sisipan dict Python
  `max(stats, key=stats.get)`); lalu semua kemunculan pasangan diganti
  dengan token baru secara in-place.
- Pasangan disimpan pada indeks rapat `kiri * vocab + kanan` di array
  `stat[...]` (tanpa hash map); `vocab` adalah ukuran vocab final.
- Encode memilih pasangan dengan indeks merge terendah (token id terkecil)
  pada setiap iterasi dan menggabungkan semua kemunculannya, lalu berhenti
  bila tidak ada pasangan yang terdaftar (sama dengan `BasicTokenizer.encode`).
- Decode mengekspansi pohon merge secara rekursif menjadi byte asli.

## Fixture dan acuan

`fixtures/` berisi korpus kecil buatan sendiri (`corpus.txt`), `holdout.txt`,
serta keluaran acuan `corpus.model`, `corpus.ids`, `holdout.ids` yang
dihasilkan `reference/gen_reference.py`. Skrip memakai `minbpe` asli bila
`MINBPE_DIR` disediakan; bila tidak, memakai fallback algoritma yang identik.
CI tidak memerlukan Python/minbpe; `tests` hanya membandingkan fixture.

Jalankan uji lokal:

```bash
v3/build/alir-v3 --emit-c examples/alir-token/main.alir > /tmp/tok.c
cc -std=c11 -O2 -Wall -Wextra -Werror /tmp/tok.c -o /tmp/tok
examples/alir-token/test.sh v3/build/alir-v3
```
