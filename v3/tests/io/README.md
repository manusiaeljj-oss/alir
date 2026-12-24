# Harness I/O v3.5.0

Setiap `nama.alir` dijalankan oleh interpreter referensi dan backend C di
direktori sementara baru (terpisah), dengan `nama.in` sebagai stdin (atau
`/dev/null`). `nama.expected` adalah stdout acuan. `nama.outfiles` (opsional)
mendaftar berkas keluaran relatif yang wajib ada dan byte-nya dibandingkan
dengan `tests/io/<nama-berkas>.expected`; `protect` adalah fixture yang tidak
boleh berubah. `tests/io.sh` juga menguji pipa vs berkas vs `<&-` serta
varian slice dan tabel (`--no-unboxed`).
