# Kebijakan keamanan

## Melaporkan celah

Laporkan secara **privat** lewat GitHub: tab *Security* → *Report a vulnerability*
(private vulnerability reporting). Jangan membuka issue publik untuk celah yang
belum diperbaiki. Sertakan program `.flow`/`.alir` minimal yang memicunya, versi
Alir (`VERSION` + commit), dan hasil yang diharapkan vs yang terjadi.

## Yang dianggap celah

Alir menjanjikan bahwa program yang lolos kompilasi tidak mengakses memori di
luar batas dan tidak mengalami overflow bilangan bulat diam-diam. Maka ini
dianggap celah keamanan:

- cek batas array atau cek overflow **dihilangkan** padahal tidak terbukti aman
  (analisis interval / elisi cek);
- program yang seharusnya gagal dicek di runtime malah menulis atau membaca di
  luar batas (terlihat di bawah ASan/UBSan);
- compiler crash, hang, atau melanggar memori (ASan/UBSan) pada input yang
  tidak tepercaya;
- output C yang dihasilkan tidak valid atau menimpa nama internal runtime.

Bukan celah: program valid yang lambat, pesan error yang kurang jelas, atau
batas buatan yang memang didokumentasikan di README (bagian *Batasan*).

## Versi yang didukung

Perbaikan keamanan hanya dirilis untuk **rilis terbaru**. Cek `VERSION`.

## Apa yang sudah dilakukan, dan batasnya

- Tes regresi (`make test-all`), sanitizer (`make test-sanitize`), dan
  oracle Rust (`make rust-oracle`) dijalankan di CI.
- `make fuzz` membandingkan compiler dengan oracle yang tidak pernah
  menghilangkan cek, pada program acak. Fuzz hanya **mencari** bug; "tidak
  ketemu selisih" bukan bukti bahwa bug tidak ada.
- Action CI di-pin ke SHA commit, dan workflow berjalan dengan izin
  `contents: read`.
- Belum ada verifikasi formal atas analisis interval.
