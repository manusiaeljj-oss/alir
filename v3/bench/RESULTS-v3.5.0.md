# Hasil benchmark Alir v3.5.0

Dicatat 2026-12-24 pada perangkat pengembangan Termux aarch64 (Android),
`cc` = clang 21.1.8, `-std=c11 -O2 -Wall -Wextra -Werror`. Angka absolut
bergantung perangkat/beban; pembanding utama adalah angka relatif dan
`--mem-stats` deterministik.

## Ringkasan fitur v3.5.0

- Operator bit `& | ^ ~ << >> >>>` (ADR 0010): grid nilai tepi × cacah
  `-1,0,1,31,32,62,63,64,1000000` lulus interpreter == C (optimizer hidup dan
  mati), panic `rentang` identik, C bersih di bawah
  `-fsanitize=undefined,shift`, fuzz differential diperluas.
- Builtin `baca_stdin`/`tulis_file` (ADR 0011): harness `v3/tests/io/`
  membandingkan interpreter vs C (`_val`, `_slice`, `--no-unboxed`), meliputi
  stdin kosong/tepat/kapasitas+1, pipa vs berkas vs `<&-`, jalur tidak
  ada/direktori, jalur >8192/NUL, `panjang=0`, irisan tak sah tanpa efek
  samping, dan byte berkas keluaran.
- `examples/alir-token`: model, id encode korpus/holdout, dan decoded byte
  identik dengan fixture `minbpe.BasicTokenizer`; interpreter == C; round-trip
  `decode(encode(x)) == x`; `alir run` dan `alir run --interp` lulus.

## Benchmark pelatihan `alir-token` (BPE byte-level)

Korpus: pengulangan deterministik `examples/alir-token/fixtures/corpus.txt`.
Berkas 1 MB (1.000.000 byte) dan 10 MB (10.000.000 byte) dibuat dengan
mengulang korpus hingga tepat ukuran tersebut. Vocab 384 = 256 byte dasar +
**128 merge**. Waktu adalah wall-clock proses (termasuk startup dan alokasi
array); `--mem-stats` dicetak runtime saat keluar.

| Korpus | Program | Waktu | `--mem-stats` |
|---|---:|---:|---|
| 1 MB | `examples/alir-token/main.alir` (`train`) | **3.129,8 ms** (median 3 run: 3129,8 / 3130,4 / 3128,8) | `obj=3 cell=2547456 sbyte=652 sinfo=62 rewind=261 reclaimed_bytes=18139` |
| 10 MB | `examples/alir-token/bench10.alir` (`train2`, dua berkas 5 MB) | **31.152,5 ms** (1 run) | `obj=4 cell=15155648 sbyte=788 sinfo=74 rewind=261 reclaimed_bytes=18139` |

Catatan batas array (tetap, tanpa `daftar_int` native):

| Program | `ids` | `tmp` | `work` | `stat` | merge | vocab |
|---|---:|---:|---:|---:|---:|---:|
| `main.alir` | 1.200.000 | — | 1.200.000 | 147.456 | 128 | 256..384 |
| `bench10.alir` | 10.000.000 | 5.000.000 | 8.192 | 147.456 | 128 | 256..384 |

`cell` adalah jumlah sel `int64` puncak yang dilaporkan runtime (8 byte per
sel); 1 MB memakai 2.547.456 sel (≈19,4 MiB) karena dua array besar `ids` +
`work` plus `stat`; 10 MB memakai 15.155.648 sel (≈115,6 MiB) karena `ids`
10 juta + `tmp` 5 juta + `stat` + `work` kecil. `bench10.alir` memuat dua
berkas 5 MB (`baca_file`) lalu menyalinnya ke `ids`; batas `baca_file`/I/O
mentah 8 MiB per panggilan dan `main.alir` 1,2 juta byte adalah alasan
varian benchmark dipisahkan.

Kompleksitas pelatihan naif adalah `O(T × M)` pemindaian pasangan (dua kali
per merge: hitung frekuensi dan cari maksimum) ditambah `O(V² × M)` untuk
mengosongkan tabel frekuensi rapat; dengan `T=10.000.000`, `M=128`,
`V=384`, itu sekitar 2,56 miliar kunjungan pasangan dan terukur ~31 detik
pada perangkat ini. Untuk korpus/merge jauh lebih besar, dedup chunk atau
penghitung pasangan inkremental diperlukan; belum diimplementasikan karena
bukan kebutuhan uji penerimaan v3.5.0 (dicatat sebagai pekerjaan v3.6+).

## Cara reproduksi

```bash
cd v3
make all compiler
./build/alir-v3 --emit-c --mem-stats ../examples/alir-token/main.alir > /tmp/tokm.c
cc -std=c11 -O2 -Wall -Wextra -Werror /tmp/tokm.c -o /tmp/tokm
python3 - <<'PY'
from pathlib import Path
base = Path('../examples/alir-token/fixtures/corpus.txt').read_bytes()
out = bytearray()
while len(out) < 1_000_000: out += base
Path('/tmp/corpus1mb.txt').write_bytes(bytes(out[:1_000_000]))
PY
/tmp/tokm train /tmp/corpus1mb.txt 384 /tmp/m1.model

./build/alir-v3 --emit-c --mem-stats ../examples/alir-token/bench10.alir > /tmp/b10.c
cc -std=c11 -O2 -Wall -Wextra -Werror /tmp/b10.c -o /tmp/b10
# pisahkan korpus 10 MB menjadi dua berkas 5 MB: c10a.txt, c10b.txt
/tmp/b10 train2 /tmp/c10a.txt /tmp/c10b.txt 384 /tmp/m10.model
```

## Verifikasi rilis

- `make -C v3 all check test test-sanitize test-fuzz` hijau;
  `make -C v3 test` = 202 cek harness, lexer-native 113 berkas identik.
- `alir-token/test.sh` lulus; `make release-check` dan
  `make -C v3 docs-check` hijau.
- Metrics final (perangkat ini): LOC efektif 12.324, `v3/compiler.c`
  1.470.467 B, stage-1 stripped 654.608 B (batas keras ≤640 KiB), bootstrap
  seed ~165 ms, self-host ~488 ms. Stage-1 mendekati batas keras; string
  runtime C dipadatkan (indentasi dihapus) untuk menjaga batas.
