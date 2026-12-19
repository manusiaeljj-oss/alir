# HTTP Server Dasar dengan Alir v0.2.8

Implementasi bertahap HTTP/1.1 server nyata di Linux memakai **Alir v0.2.8**, FFI C (`sertakan` + `ekstern fungsi`), `enum`, `struktur`, `daftar_int`, `baca_file`, manajemen memori heap (`alokasi_teks`/`teks_salin`/`teks_gabung`/`teks_dari_arr`/`bebas_teks`), dan `stdlib/teks.alir`.

## Struktur File

- [`net_helper.h`](net_helper.h) — wrapper C tipis untuk syscall socket Linux (`socket`, `bind`, `listen`, `accept`, `read`, `write`, `close`).
- [`tahap1_echo.alir`](tahap1_echo.alir) — **Tahap 1**: TCP Echo Server di `127.0.0.1:8080`.
- [`http_server.alir`](http_server.alir) — **Tahap 2–4**: Parser HTTP/1.1 (`enum MetodeHttp`, `struktur PermintaanHttp`), Static File Server (`baca_file` + proteksi path traversal `..`), dan REST API in-memory (`GET /api/stats`, `POST /api/tambah` mendukung JSON `{"nilai": 42}` maupun format angka biasa memakai `stdlib/json.alir` dan `daftar_int`).
- [`public/index.html`](public/index.html) — file statis uji untuk `GET /` dan `GET /index.html`.
- [`stress_test.sh`](stress_test.sh) — **Tahap 5**: uji fungsional lengkap (termasuk penolakan `Content-Length` ganda), uji batas waktu total per koneksi (slowloris), + 1.000 request beruntun di bawah sanitizer dan perbandingan mode default vs `--fast`.

## Cara Build & Jalankan

Pastikan compiler standalone sudah dibangun (`make selfhost` dari root repo):

```bash
# Tahap 1 — TCP Echo Server
./selfhost/build/alir-standalone examples/http-server/tahap1_echo.alir > /tmp/echo.c
gcc -std=c11 -O2 -Wall -Wextra -Werror -Iexamples/http-server /tmp/echo.c -o /tmp/echo
/tmp/echo 8080

# Tahap 2–4 — HTTP/1.1 Server (mode default checked)
./selfhost/build/alir-standalone examples/http-server/http_server.alir > /tmp/http.c
gcc -std=c11 -O2 -Wall -Wextra -Werror -Iexamples/http-server /tmp/http.c -o /tmp/http
/tmp/http 8080 0 examples/http-server/public 5000
# arg(4) = batas waktu total per koneksi dalam milidetik (default 5000)

# Mode --fast
./selfhost/build/alir-standalone --fast examples/http-server/http_server.alir > /tmp/http_fast.c
gcc -std=c11 -O3 -Wall -Wextra -Werror -Iexamples/http-server /tmp/http_fast.c -o /tmp/http_fast
```

Uji cepat dengan `curl`:

```bash
curl -i http://127.0.0.1:8080/index.html
curl -i --path-as-is http://127.0.0.1:8080/../README.md
curl -i -X POST -H "Content-Type: application/json" -d '{"nilai":42}' http://127.0.0.1:8080/api/tambah
curl -i http://127.0.0.1:8080/api/stats
```

## Menjalankan Uji & Stress Test (Tahap 5)

```bash
chmod +x stdlib/test_teks.sh stdlib/test_json.sh examples/http-server/stress_test.sh
./stdlib/test_teks.sh
./stdlib/test_json.sh
./examples/http-server/stress_test.sh
```

## Batas Waktu dan Kontrak Multi-thread

Setiap koneksi memakai deadline absolut `CLOCK_MONOTONIC` yang berlaku untuk
read maupun write; `arg(4)` mengatur timeout total per koneksi dalam milidetik
(default 5000, dibatasi 1..600000) dan `Content-Length` ganda ditolak 400.
State deadline di `net_helper.h` bersifat `_Thread_local`: aman bila tiap worker
menerima dan melayani koneksinya sendiri. Bila server diubah menjadi thread pool
yang memindahkan fd yang sudah di-`accept` ke thread lain, worker penerima harus
memanggil `net_set_deadline(fd, timeout_ms)` pada thread tersebut sebelum
`net_read`/`net_write`, karena deadline tidak berpindah thread; menutup socket
dari thread lain juga tidak membersihkan entri deadline thread asal.
