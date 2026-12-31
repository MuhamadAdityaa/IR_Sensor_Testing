# Robot line follower ESP32

Firmware PlatformIO untuk mengikuti garis hitam pada dasar putih dengan lima TCRT5000 digital, dua motor TT 1:48 dan satu L298N. Robot bisa dijalankan hanya dengan tombol BOOT. Saat ESP32 menyala atau di-reset, firmware menunggu perintah dengan PWM kedua roda nol.

## Periksa daya sebelum menyalakan motor

**Jangan hubungkan baterai 4S langsung ke suplai motor L298N untuk motor TT 3–6 V ini.** Empat sel 3,7 V seri menghasilkan 14,8 V nominal dan mencapai 16,8 V jika setiap sel penuh pada 4,2 V. PWM mengatur durasi pulsa. Tegangan puncak tetap bergantung pada suplai dan jatuh tegangan driver. [Tegangan sel Li-ion](https://learn.adafruit.com/adabox001/lithium-polymer-battery) dan [lembar data L298](https://www.st.com/resource/en/datasheet/l298.pdf) menjelaskan karakteristik tersebut.

| Jalur | Sambungan yang disarankan |
| --- | --- |
| Daya motor | Dari 4S melalui step-down khusus yang mendukung masukan baterai penuh. Setel dan ukur **6 V** sebelum menyambungkannya ke VS L298N, sering bertanda `12V`. Pilih kapasitas arus berdasarkan arus macet kedua motor dan periksa batas arus driver. |
| Logika L298N | Pada modul dengan regulator 78M05 dan jumper `5V-EN`, lepas jumper regulator saat memakai 5 V eksternal untuk logika. Sambungkan 5 V teregulasi ke terminal logika sesuai panduan modul. Jangan satukan keluaran dua regulator. |
| Kecepatan | Lepas kedua jumper **ENA dan ENB** yang menghubungkan enable ke 5 V sebelum memasang kabel PWM ESP32. Gunakan pull-down pada kedua enable agar driver tetap nonaktif selama reset. |
| ESP32 | Step-down 5 V ke pin catu 5V/VIN yang sesuai pada papan pengembangan. Jangan masukkan 5 V ke pin 3V3 atau GPIO. Gunakan satu sumber catu papan saat upload melalui USB. |
| Sensor | VCC kelima TCRT5000 ke 3,3 V, DO ke GPIO, AO tidak dipakai. Pastikan level DO sesuai dengan logika 3,3 V. |
| Ground | Satukan GND sensor, ESP32, driver dan keluaran step-down sebagai referensi sinyal. |

Periksa posisi jumper berdasarkan tipe modul yang dimiliki. Lihat [modul L298N dan fungsi jumper](https://docs.sunfounder.com/projects/sf-components/en/latest/component_l298n_module.html), [batas GPIO Espressif](https://docs.espressif.com/projects/esp-faq/en/latest/hardware-related/hardware-design.html) dan [pilihan catu DevKitC](https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32/esp32-devkitc/user_guide.html). Sebagai contoh, [motor TT 1:48 Adafruit](https://www.adafruit.com/product/3777) mencapai 1,5 A per motor saat macet pada 6 V. Arus motor milikmu perlu dicek pada spesifikasinya sendiri.

## Pemetaan pin

Arah kiri dan kanan dilihat dari belakang robot saat menghadap maju. Pasang baris sensor di depan poros roda.

| Perangkat | GPIO ESP32 | Keterangan |
| --- | --- | --- |
| DO IR1 | 15 | Paling kiri |
| DO IR2 | 2 | Kiri |
| DO IR3 | 4 | Tengah |
| DO IR4 | 16 | Kanan |
| DO IR5 | 17 | Paling kanan |
| IN1, IN2, ENA | 21, 19, 23 | Motor 1, roda **kanan** |
| IN3, IN4, ENB | 18, 5, 22 | Motor 2, roda **kiri** |
| BOOT | 0 | Tombol bawaan DevKit, aktif LOW |

`IN1` sampai `IN4` adalah masukan logika dari ESP32. Sambungkan kabel motor 1 ke OUT1/OUT2 dan motor 2 ke OUT3/OUT4. Firmware mengartikan `IN$` di daftar kabel sebagai IN4.

GPIO 2, 5 dan 15 termasuk [pin strapping ESP32](https://docs.espressif.com/projects/esp-idf/en/v5.3/esp32/api-reference/peripherals/gpio.html). Jika gagal upload, matikan daya dan lepaskan sementara DO IR2 dari GPIO 2. Pin ini harus LOW atau mengambang saat masuk [bootloader serial](https://docs.espressif.com/projects/esptool/en/latest/esp32/advanced-topics/boot-mode-selection.html). Pastikan GPIO 16 dan 17 tersedia pada varian ESP32 yang dipakai. Beberapa modul memakai keduanya untuk PSRAM.

## Build dan kalibrasi

1. Matikan daya motor. Gunakan USB untuk memprogram ESP32. Buka folder ini di VS Code dengan PlatformIO atau gunakan terminal berikut. Di komputer ini perintah `pio` tersedia di `~/.platformio/penv/bin/pio`.

   ```bash
   ~/.platformio/penv/bin/pio device list
   ~/.platformio/penv/bin/pio run
   ~/.platformio/penv/bin/pio run -t upload
   ~/.platformio/penv/bin/pio device monitor
   ```

   [platformio.ini](platformio.ini) menggunakan profil `esp32dev`, Arduino, port `/dev/ttyUSB0` dan 115200 baud. Jika port berbeda, sesuaikan `upload_port` dan `monitor_port`. Tutup monitor sebelum upload ulang.

2. **Uji kelima sensor tanpa daya motor.** Baca `DO` dan `GARIS` setiap 100 ms. `DO` menunjukkan level mentah IR1 sampai IR5. Pada `GARIS`, angka 1 berarti hitam setelah penyaringan. Contoh ketika robot diam tepat di tengah jalur.

   ```text
   DO=00100 GARIS=00100 MODE=SIAP PWM_KI=0 PWM_KA=0 SILANG=0
   ```

   Letakkan semua sensor di permukaan putih. Targetnya `GARIS=00000`. Geser garis hitam dari kiri ke kanan. Bit aktif harus berpindah dari kiri ke kanan. Jika seluruh modul menghasilkan LOW di hitam dan HIGH di putih, ubah `kBlackIsHigh` menjadi `false` di [config.h](include/config.h), lalu upload ulang. Jika satu modul tidak berubah, atur potensiometernya pada tinggi kerja dan pencahayaan lintasan, lalu periksa kabelnya. Cek sambungan lembar trek yang mengilap.

3. **Uji roda terangkat** hanya setelah suplai motor dan jumper sesuai. Dari Serial Monitor kirim satu huruf kapital. `L` harus menggerakkan roda kiri ke depan selama 350 ms. `R` harus menggerakkan roda kanan ke depan. Jika roda mundur, ubah nilai terakhir pada `kLeftMotor` atau `kRightMotor` dari `false` ke `true`. Jika sisi tertukar, cek ENA/ENB dan kabel keluaran driver. Putuskan daya sebelum mengubah kabel.

4. **Mulai satu putaran.** Setelah reset, lepaskan BOOT. Tempatkan baris sensor tepat **sesudah** garis melintang START, menghadap searah panah ke kiri pada foto asli. Posisikan IR3 di atas jalur, IR1 dan IR5 di atas putih. Setelah ESP32 selesai menyala, tahan BOOT minimal 1 detik lalu lepas, atau kirim `G`. Robot menunggu 1 detik. Jika posisi belum stabil selama 150 ms terakhir, mode menjadi `BELUM_TENGAH`. Atur ulang posisi lalu mulai lagi.

5. **Berhenti** dengan menekan BOOT saat aktif atau mengirim `X`. Perintah ini juga membatalkan hitung mundur dan tes roda. Siapkan pemutus daya motor yang mudah dijangkau. PWM nol membuat roda meluncur bebas sehingga robot masih dapat bergerak sedikit. Setelah berhenti robot perlu perintah mulai baru.

## Cara kerja program

[main.cpp](src/main.cpp) mengatur GPIO, PWM LEDC 2 kHz 8 bit, tombol dan serial. Setiap 5 ms program membaca lima DO lalu menjalankan [pengendali](src/line_follower.cpp). Kelas dan jenis status ada di [line_follower.h](include/line_follower.h). Semua parameter yang biasa disetel ada di [config.h](include/config.h).

| Pola GARIS | Keputusan |
| --- | --- |
| `00100` atau `01110` | Posisi tengah. Kedua roda mendapat PWM dasar yang sama setelah koreksi mereda. |
| `01000` atau `01100` | Garis ke kiri. Roda kiri diperlambat dan roda kanan dipercepat. |
| `00010` atau `00110` | Garis ke kanan. Roda kanan diperlambat dan roda kiri dipercepat. |
| `10000` atau `00001` | Koreksi tajam untuk tikungan U. Roda bagian dalam dapat berhenti. |
| `10101` | Jika sebelumnya di tengah, pilih kelompok tengah agar tanda samping tidak membelokkan robot. |
| `11110`, `01111`, `11111` | Mode `SIMPANG`. Lurus dengan PWM 130, ditahan 35 ms setelah pola lebar hilang. |
| `00000` | Mode `CARI`. Pertahankan arah sebentar, lalu gunakan arah belok terakhir bila masih relevan. |

Setiap sensor mengambil suara mayoritas dari tiga sampel terakhir. Program mengelompokkan bit hitam yang berdekatan, lalu memilih pusat kelompok terdekat dengan posisi sebelumnya. Bobot posisi dari kiri ke kanan adalah −2, −1, 0, +1, +2. Contohnya `00110` memiliki posisi +0,5.

Kontrol **PD** memakai posisi saat ini untuk koreksi P dan perubahan posisi yang dihaluskan untuk D. Perubahan yang cepat mendapat koreksi tambahan. Robot melambat saat posisi makin jauh dari tengah. Untuk posisi +1 yang stabil, PWM dasar menjadi 125, koreksi 52, roda kiri 177 dan kanan 73. PWM setiap roda dibatasi 0–195. Nilai ini mengatur kecepatan dan tidak melindungi motor dari kelebihan tegangan.

- Setelah garis menghilang, robot menjaga arah maksimal 200 ms saat lurus atau 45 ms saat membelok. Jika ada arah belok dalam 250 ms terakhir, roda luar bergerak untuk mencari garis. Jika tidak ada arah yang dapat dipakai atau garis hilang selama 400 ms, robot berhenti dengan status `HILANG`.
- Pola lebar yang bertahan 500 ms menghentikan robot dengan status `TERLALU_LEBAR`. Periksa polaritas dan tinggi sensor.
- Pada foto ada enam titik silang. Jika selalu lurus di persilangan, robot melalui masing-masing dua kali. Hanya `11111` yang bertahan setidaknya 25 ms dihitung. Penghitung diaktifkan lagi setelah pola lebar berakhir setidaknya 100 ms dan garis normal terbaca kembali. Pembacaan ke-13 diasumsikan FINISH. Nilai `SILANG` kembali ke nol pada start baru.

**Kalibrasi finis penting.** Kelima DO tidak dapat membedakan garis finis dari persilangan yang identik. Jika hitungan terlewat atau berlebih, robot bisa berhenti terlalu lambat atau terlalu awal. Untuk latihan, setel `kFinishCrossing = 0` lalu hentikan manual. Cek jumlah pembacaan satu putaran sebelum mengaktifkan finis otomatis lagi.

## Penyetelan di lapangan

Ubah satu parameter per percobaan, lalu build dan upload ulang.

| Gejala | Yang diperiksa |
| --- | --- |
| Zig-zag di jalur lurus | Turunkan `kCruisePwm` 10 angka dulu. Jika masih berosilasi, kurangi `kKp` sedikit. |
| Terlambat mengikuti tikungan U | Cek IR1/IR5. Naikkan `kCurveReduction` atau naikkan `kKp` sedikit. |
| Koreksi menyentak saat pindah sensor | Turunkan `kKd`. Jika mengubah periode kontrol, setel ulang D. |
| Satu roda selalu lebih lambat | Uji mekanik dan catu, kemudian tambah `kLeftTrim` atau `kRightTrim` beberapa angka pada sisi yang lambat. |
| Motor diam atau mendengung | Segera hentikan. Cek tegangan saat dibebani, jumper, arah, gesekan dan arus. L298N mempunyai jatuh tegangan. Jangan menaikkan tegangan melampaui rating motor. |
| Simpang tidak terhitung | Pastikan kelima sensor sempat hitam bersamaan. Kurangi kecepatan dan periksa `kWideConfirmMs` bila perlu. |

## Pengujian di komputer

Tes berikut memakai kode pengendali yang sama dengan ESP32. Tidak diperlukan koneksi robot.

```bash
g++ -std=c++14 -Wall -Wextra -Werror -Iinclude src/line_follower.cpp test/host/controller_test.cpp -o /tmp/ir-controller-test
/tmp/ir-controller-test
```

Untuk simulasi foto, gunakan Python 3, Pillow dan g++ di Linux. Berikan lokasi foto asli **3024 × 4032** tanpa rotasi. Foto tidak disalin ke repositori.

```bash
python3 test/host/simulate_track.py /lokasi/image-1.jpeg
python3 test/host/simulate_track.py /lokasi/image-1.jpeg --grid
```

Simulasi memproyeksikan posisi kelima sensor ke piksel foto. Pengendali menerima lima bit dan hasil PWM menggerakkan model dua roda. Pengujian memeriksa urutan 12 persilangan dan posisi berhenti ke-13. Acuannya adalah foto yang diberikan, dengan perkiraan bidang 2,3 × 2,6 m, jarak roda 125 mm, kecepatan maksimum 450 mm/s dan respons motor 50 ms. Opsi `--grid` mencoba empat jarak antarsensor, dua jarak ke poros, empat ambang kecerahan dan dua rasio kecepatan roda. Model ini tidak mengukur pantulan IR, selip, torsi, arus atau jarak berhenti fisik.

## Berkas lama

[Contoh Blink](examples/blink/blink.ino) menyimpan program LED lama di luar `src`. GPIO 2 sekarang dipakai IR2. Jangan menjalankan contoh Blink dengan DO IR2 masih tersambung. `gui.py`, `requirements.txt`, `foto.jpg` dan `image.png` berasal dari demo detektor objek. GUI lama mengharapkan `DETECTED` dan `CLEAR`. Untuk firmware robot gunakan Serial Monitor atau tombol BOOT.
