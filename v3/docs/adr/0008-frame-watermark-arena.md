# ADR 0008 — Frame watermark arena

- Status: **diterima** (2026-12-22, revisi anggaran ADR 0004 v3.2)
- Tanggal: 2026-12-22
- Terkait: ADR 0004 (budget), ADR 0005 (representasi nilai C), ADR 0007 (dogfooding)

## Konteks

Arena runtime v3 bersifat append-only: `alir_sbytes`/`alir_sinfo` (teks) serta
`alir_objs`/`alir_cells` (agregat tabel) hanya tumbuh. Terukur di v3.2.0, 100.000
panggilan `f(i) -> teks` yang mengembalikan hasil gabungan memberi
`sbyte=600020 sinfo=200010`; dengan `ALIR_MEM_LIMIT_BYTES=1048576` program panic
`alokasi`. Proses yang berjalan lama (server) pasti menabrak batas.

Spec §14: batas runtime dihitung dari **kapasitas** tabel, bukan pemakaian,
sehingga growth 2x menurunkan batas efektif.

### Temuan representasi internal (dibaca dari `v3/src/ir.flow`, `v3/src/cgen.flow`, `v3/src/rt_text.flow`)

- Nilai `teks` di backend C adalah `int64_t` berupa indeks baris
  `alir_sinfo`: handle `h` memakai pasangan `alir_sinfo[2*h]` (offset awal di
  `alir_sbytes`) dan `alir_sinfo[2*h+1]` (panjang byte). Handle `0` adalah teks
  kosong; baris 0 diinisialisasi di `alir_rt_init`. Alokasi teks selalu
  menambah ekor `alir_nsbyte` dan `alir_nsinfo` (append-only).
- Literal teks memakai `alir_tokstr(tok, ...)` dengan cache global
  `alir_tokcache`; alokasi cache terjadi malas saat literal pertama kali
  dieksekusi. Ini adalah state global tersembunyi yang wajib dipanaskan
  sebelum watermark mana pun aktif, jika tidak handle cache dapat ikut
  di-rewind.
- `alir_str_concat` punya jalur cepat *in-place append*: bila `h1` adalah
  byte terakhir di arena (`sinfo[h1*2] + panjang(h1) == alir_nsbyte`), data
  `h2` ditambahkan di ekor dan baris `sinfo` baru dibuat menunjuk offset awal
  yang sama dengan panjang baru. Jalur ini harus dipertahankan agar pola
  `s = teks_gabung(s, x)` tetap linear.
- Agregat tabel memakai handle objek `1..alir_nobj`; `alir_objs[h-1]`
  menyimpan `ty`, `start`, `count`, dan selnya hidup di
  `alir_cells[start..start+count)`. Alokasi juga append-only. Agregat nilai C
  (`AlirVec<slot>`) hidup di stack/statis dan tidak menyentuh arena; `teks`
  di dalamnya tetap menunjuk `alir_sinfo`.
- Ctx/IR (`v3/src/ir.flow`): `O_RET` membawa satu register nilai balik;
  `O_RET_VOID` tanpa nilai; `O_GSTORE` menulis global; `O_CALL` membawa
  `aux = fidx` sema; `O_BUILTIN` dengan `aux = B_EXT_WRITE` adalah satu-satunya
  jalur `ekstern`; flag `F_UC` menandai instruksi dari blok `unchecked`.
  `O_NEW`/`O_CLONE`/`O_COPY_INTO`/`O_FLD_SET`/`O_IDX_SET` adalah sentuhan
  arena agregat tabel.
- `alir_mem_limit` dihitung dari kapasitas (`alir_mem_used` bertambah saat
  `realloc` kapasitas, tidak turun saat rewind). Rewind karena itu harus
  membuat pemakaian logis (jumlah objek/sel/byte/baris) datar terhadap N;
  kapasitas berhenti tumbuh setelah puncak satu frame.

## Keputusan

Fungsi tertentu memakai *watermark*: saat masuk menyimpan `AlirMark { nobj,
ncell, nsbyte, nsinfo }`, saat keluar mengembalikan keempat pointer ke mark
dan menyelamatkan nilai kembalian. Rewind **tidak universal**: hanya fungsi
yang lolos analisis frame-aman (di bawah) yang memakainya.

### Aturan frame-aman (statik, fixpoint di call graph)
Fungsi F frame-aman bila:
1. tidak menugaskan `teks`/agregat-tabel (atau agregat berisi `teks`) ke
   `state` tingkat-atas atau bagiannya;
2. tidak menulis nilai tersebut lewat parameter slice/rujukan;
3. semua callee frame-aman (propagasi "tercemar" ke pemanggil, termasuk
   rekursi);
4. tidak memuat `unchecked` atau panggilan `ekstern`;
5. tipe kembalian ∈ {skalar, tanpa nilai, `teks`, struct nilai-C datar tanpa
   `teks`}.

Fungsi `init` tingkat-atas tidak pernah di-rewind. Mode `--kompat-v02`
berjalan seperti v3.2.0 (tanpa rewind) karena menjadi jalur bootstrap dan legacy
compiler; `--explain-memory` menyebutkan alasan ini. Fungsi native yang gagal
salah satu syarat juga berjalan seperti v3.2.0 (tanpa rewind) dan
`--explain-memory` menyebut alasannya.

### Nilai kembalian
- Skalar: reset ke mark.
- `teks` yang dialokasikan setelah mark: salin ke buffer sementara → rewind →
  alokasi ulang di frame pemanggil. Biaya O(panjang hasil); reset pointer itu
  sendiri O(1).
- `teks` yang dialokasikan sebelum mark (param/literal/global): tidak disalin.
- Agregat tabel dan struct berisi `teks`: tidak di-rewind pada rilis ini
  (konservatif).

### Pengamatan dan kebenaran
- Rewind tidak boleh teramati program yang lolos aturan; karena itu
  **interpreter referensi tidak diubah** dan tetap jadi pembanding.
- Mode `--poison-rewind`: memori dibebaskan diisi pola dan entri handle
  ditandai tidak valid, sehingga handle basi → panic deterministik.
- `--no-frame-rewind` mematikan fitur. Differential tiga arah: interpreter,
  C tanpa rewind, C dengan rewind + poison.
- Telemetri: `--mem-stats` menambah `rewind=` dan `reclaimed_bytes=`.

## Konsekuensi
- Menang: fungsi pengembali skalar yang dipanggil dari top-level kini datar
  terhadap jumlah panggilan; fungsi bersarang yang menghasilkan `teks`
  sementara juga datar bila pemanggil terluarnya frame-aman.
- **Batas yang diterima:** nilai `teks` yang ditugaskan ke variabel di frame
  yang tidak di-rewind (mis. `s = f(i)` di top-level) tetap menumpuk. Pola
  server: loop top-level hanya memanggil handler yang mengembalikan skalar.
- Biaya: satu analisis call graph, mark/rewind per panggilan (empat
  load/store), kode salin untuk kembalian `teks`. Target ≤ 450 LOC bersih
  (anggaran ADR 0004 ≤ 13.000 LOC).
- Program v3.2.0 yang valid tidak berubah perilakunya; yang menulis `teks` ke
  global tetap benar tetapi tanpa reklamasi.

## Alternatif yang ditolak
- **Rewind universal tanpa analisis** (draf awal v3.3.0): merusak program
  valid yang menyimpan `teks` ke global atau menambah elemen ke koleksi milik
  pemanggil → handle menggantung.
- **Handle indeks + rewind tanpa generation counter:** indeks dipakai ulang =
  masalah ABA; klaim "bebas use-after-free" tidak berlaku.
- **Memindahkan teks ke heap berpemilik:** menghapus jaminan "arena tanpa
  free manual" dan menambah permukaan bug.

## Pertanyaan terbuka
- Apakah optimizer meng-inline fungsi sehingga frame hilang? Tes harus
  mencakup pengaruhnya pada mark/rewind.
- Perlu tidaknya reklamasi per-iterasi untuk loop top-level (kandidat ADR
  0010); butuh keputusan sintaks atau analisis loop-carried escape.
- Nasib agregat tabel yang dikembalikan (kompaksi dengan perbaikan offset
  handle anak) — ditunda sampai ada kebutuhan terukur.
