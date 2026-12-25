# lib/json — pustaka JSON Alir v3.7.0

Modul `lib/json/json.alir` dibangun di atas `perakit` (emit) dan `daftar_int`
(tokenizer datar). Tidak memakai `teks_gabung` berulang.

## Emit

- `json_pb_escape(pb, s)`, `json_escape(s)`
- `json_pb_teks(pb, s)`, `json_teks(s)`, `json_pb_kunci(pb, k)`
- `json_pb_int(pb, n)`, `json_pb_float(pb, f, digit)` (NaN/Inf -> `null`),
  `json_pb_bool(pb, b)`, `json_pb_null(pb)`
- `json_pb_objek_awal/tutup`, `json_pb_array_awal/tutup`, `json_pb_koma`,
  `json_pb_titik_dua`
- Pembungkus kompatibilitas: `json_objek_awal`, `json_objek_tutup`,
  `json_tambah_awalan/teks/int/bool`, `json_escape`.

## Parse dan akses

- `json_token(s) -> daftar_int`: token datar stride 3 `(jenis, awal, akhir)`;
  jenis 0..12 lihat `json_kind_*`.
- `json_token_count(toks)`, `json_tok_kind/awal/akhir(toks, idx)`
- `json_valid(s)`, `json_valid_objek(s)`
- `json_cari_kunci(s, toks, idx, kunci) -> int` (indeks token nilai atau -1)
- `json_array_panjang(toks, idx)`, `json_array_ke(toks, idx, ke)`
- `json_token_teks(s, toks, idx)`, `json_unescape_slice(s, awal, akhir)`
- `json_token_salin`, `json_token_float`, `json_token_int`, `json_token_bool`,
  `json_token_null`
- `json_ambil_field_teks/int/float(s, toks, idx, kunci)`
- Kompatibilitas field tingkat atas: `HasilJsonTeks`, `HasilJsonInt`,
  `json_ambil_teks(json, kunci)`, `json_ambil_int(json, kunci)`.

Contoh:

```alir
impor "../../lib/json/json.alir";
state pb: perakit = pb_baru();
json_pb_objek_awal(pb);
json_pb_kunci(pb, "nilai");
json_pb_int(pb, 42);
json_pb_objek_tutup(pb);
state s: teks = pb_ke_teks(pb);
state toks: daftar_int = json_token(s);
cetak(json_ambil_field_int(s, toks, 0, "nilai"));
```

Uji: `lib/json/test.sh` (dijalankan juga oleh harness `v3/tests/run.sh`).
