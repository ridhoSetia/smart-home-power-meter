# Smart Home Power Meter & TinyML Predictor

> **Sistem Pemantauan, Prediksi, dan Rekomendasi Konsumsi Listrik Rumah Tangga 1.300 VA Berbasis AIoT dan LLM**

Proyek ini menghadirkan purwarupa alat ukur daya pintar terintegrasi (*smart energy meter*) yang dirancang khusus bagi pelanggan listrik prabayar 1.300 VA di Indonesia. Sistem menggabungkan metrologi kelistrikan berpresisi tinggi (*True-RMS*), inferensi cerdas langsung di perangkat (*On-Device TinyML*), peladen *backend* asinkron berbasis MQTT & WebSocket, serta panduan efisiensi energi bahasa alami menggunakan *Large Language Model* (LLM).

---

## Daftar Isi
- [Arsitektur Sistem](#arsitektur-sistem)
- [Fitur Utama](#fitur-utama)
- [Struktur Repositori](#struktur-repositori)
- [Spesifikasi Perangkat Keras & Pinout](#spesifikasi-perangkat-keras--pinout)
- [Modul Pelatihan TinyML](#modul-pelatihan-tinyml)
- [Panduan Instalasi & Menjalankan Sistem](#panduan-instalasi--menjalankan-sistem)
  - [1. Setup & Flashing Firmware ESP32](#1-setup--flashing-firmware-esp32)
  - [2. Menjalankan Backend FastAPI & Web Dashboard](#2-menjalankan-backend-fastapi--web-dashboard)
- [Tata Cara Pengoperasian Alat](#tata-cara-pengoperasian-alat)
- [Evaluasi & Performa Model](#evaluasi--performa-model)
- [Kredit & Pengembang](#kredit--pengembang)

---

## Arsitektur Sistem

Sistem beroperasi dalam skema terpadu tiga lapisan (*three-tier architecture*):

![Diagram Arsitektur Sistem](Diagram_Alur_Pembuatan_dan_Arsitektur_Sistem.png)

1. **Lapisan Tepi (*Edge IoT & TinyML*)**: Mikrokontroler ESP32 membaca sensor tegangan analog ZMPT101B dan sensor arus non-invasif SCT-013-000, menghitung parameter *True-RMS* per 1 detik, mencatat log saldo ke kartu MicroSD, dan mengeksekusi inferensi model TinyML AR-MLP secara mandiri tiap 15 menit.
2. **Lapisan Komunikasi & Backend**: Pengiriman data telemetri JSON via Wi-Fi ke broker MQTT **HiveMQ Cloud private (TLS, port 8883)** dengan skema *hybrid 24/7* (interval rutin **5 detik** atau **instan** saat perubahan daya `≥ 15 W`, perubahan relay, atau top-up/reset saldo). Peladen *backend* FastAPI berlangganan (*subscribe*) ke topik telemetri, mengirim perintah kontrol relay & saldo melalui MQTT, menyimpan riwayat konsumsi ke basis data SQLite, menjalankan sistem pendukung keputusan (DSS) berbasis aturan proteksi, notifikasi WhatsApp (WAHA), dan memanggil Groq API (`openai/gpt-oss-20b`).
3. **Lapisan Antarmuka (*Frontend Dashboard*)**: Antarmuka web **Vue 3 + TypeScript + Vite (PWA)** dengan *Tailwind CSS* dan *Apache ECharts* menyajikan data seketika melalui WebSocket, visualisasi kurva beban aktif vs semu, grafik proyeksi multi-horizon dinamis, riwayat konsumsi, pengaturan notifikasi WhatsApp, serta kartu rekomendasi LLM berbasis analitik historis.

---

## Fitur Utama

- **Metrologi True-RMS & Power Factor**: Mengukur tegangan ($V_{\text{RMS}}$), arus ($I_{\text{RMS}}$), daya aktif ($P$ Watt), daya semu ($S$ VA), dan faktor daya ($\cos\phi$) secara simultan dengan kalibrasi pergeseran fase sampling.
- **Penyimpanan Mandiri MicroSD 100%**: Saldo token, konfigurasi buffer 96 slot, dan log audit telemetri tersimpan sepenuhnya pada media penyimpanan lepas (*MicroSD Card*) dengan fitur pemulihan otomatis (*auto-recovery*) saat terjadi gangguan kartu.
- **Manajemen Saldo Token & Kontrol Relay via Web**: Keypad fisik telah dihapus dan digantikan oleh modal **Manajemen Saldo Token** (`TOPUP:<nilai>`, `DEDUCT:<nilai>` dengan preset cepat `5/10/20/50 kWh`, serta `RESET_SALDO` dengan konfirmasi) dan **Kontrol Relay** langsung dari dasbor web melalui MQTT private TLS (`jairu/powermeter/control` & `jairu/powermeter/relay/control`).
- **Optimasi 24/7, OTA & Remote Log**: Firmware mendukung CPU clock 160 MHz, *Wi-Fi modem sleep*, daya pancar 15 dBm, pengiriman MQTT *hybrid* (5 detik + *event-driven*), **ArduinoOTA** yang diperkuat (pause WDT & Wi-Fi sleep saat update), serta **Telnet remote serial log** di port `23`.
- **On-Device TinyML Multi-Horizon**: Model jaringan saraf tiruan *Autoregressive Multilayer Perceptron* (AR-MLP $8 \to 24 \to 12 \to 4$) berukuran 8,1 KB mengeksekusi prediksi konsumsi energi 24 jam ke depan ($Q_1–Q_4$) tanpa ketergantungan internet.
- **Sistem Pendukung Keputusan (DSS) & Notifikasi WhatsApp (WAHA)**: Aturan lokal mendeteksi beban berlebih, mitigasi risiko pemadaman fajar (pukul 21.00–05.59), dan peringatan saldo kritis. Alert WhatsApp mencakup **Beban Kritis (`> 90%`, hysteresis reset `< 70%`)**, **Runway `< 12 Jam` & `< 6 Jam`**, **Risiko Padam Sebelum Fajar**, serta **Laporan Ringkasan Harian AI** (alert cut-off & konfirmasi top-up telah dihapus; kunci anti-spam runway tetap di-reset otomatis saat saldo bertambah `≥ 0,5 kWh`).
- **Rekomendasi Cerdas LLM Berbasis Analitik SQLite**: Modul bersama `energy_analytics.py` mengolah perbandingan konsumsi 24 jam vs kemarin & rata-rata 7 hari, pola 4 blok jam (*Time-of-Use*), beban dasar (*standby*), kejadian hampir trip MCB (`> 90%`), faktor daya, dan perkiraan tanggal/jam saldo habis. Saran AI diperbarui otomatis pada pukul **`08:00`, `14:00`, dan `20:00`** (slot `02:00` dilewati untuk hemat token API), saat transisi darurat (`WARNING`/`DANGER`), atau manual melalui tombol di dasbor.
- **Dasbor Web PWA Interaktif**: Dibangun dengan Vue 3 + Vite + ECharts (mendukung instalasi PWA), dilengkapi grafik *area chart* beban real-time, grafik batang proyeksi horizon dinamis, highlight **Temuan Utama** dari AI, penyaring riwayat, dan ekspor CSV.

---

## Struktur Repositori

```text
.
├── Diagram_Alur_Pembuatan_dan_Arsitektur_Sistem.png  # Diagram blok alur dan arsitektur terpadu
├── skematik.png                                      # Skematik perkabelan rangkaian Fritzing
├── README.md                                         # Dokumentasi teknis utama repositori
│
├── pelatihan/                                        # Pipeline pelatihan model machine learning
│   ├── pre-training.ipynb                            # Jupyter Notebook pelatihan TinyML AR-MLP
│   ├── tinyml_energy_features.csv                   # Dataset fitur hasil prapemrosesan kontinu
│   ├── feature_mean.npy / feature_std.npy            # Parameter Z-Score normalisasi fitur
│   ├── target_mean.npy / target_std.npy              # Parameter Z-Score denormalisasi target
│   ├── pretrained_energy_model.keras                 # Bobot model terlatih format Keras
│   ├── pretrained_weights.weights.h5                 # Checkpoint bobot optimal pelatihan
│   └── tinyml_model.h                                # Parameter model diekspor ke header C++
│
├── power-meter/                                      # Kode sumber firmware mikrokontroler ESP32 (modular)
│   ├── power-meter.ino                               # Sketsa utama Arduino C++ (setup & loop 24/7)
│   ├── config.h                                      # Konstanta pin, topik MQTT, dan deklarasi global
│   ├── secrets.h.example                             # Template kredensial Wi-Fi & HiveMQ Cloud private
│   ├── network.h                                     # Auto-reconnect Wi-Fi, MQTT TLS, & callback saldo/relay
│   ├── sensor.h                                      # Sampling True-RMS AC & kalibrasi fase
│   ├── relay.h                                       # Kontrol relay & persistensi status ke MicroSD
│   ├── storage.h                                     # Penyimpanan atomik saldo, buffer ML, & log MicroSD
│   ├── display.h                                     # Antarmuka LCD 16×2 I2C multi-halaman
│   ├── ml_helper.h                                   # Rekayasa 8 fitur & warmup TinyML
│   ├── tinyml_inference.h                            # Mesin inferensi on-device C++ mandiri
│   ├── tinyml_model.h                                # Bobot dan parameter jaringan saraf tiruan
│   ├── ota_update.h                                  # ArduinoOTA dengan proteksi WDT & Wi-Fi sleep
│   ├── wdt_helper.h                                  # Watchdog Timer ESP32 (Core v3.x)
│   └── telnet_log.h                                  # Remote serial log via TCP port 23
│
└── website/                                          # Server backend FastAPI & Web Dashboard Vue 3 (Docker)
    ├── docker-compose.yml                            # Orkestrasi layanan Web, WAHA, & opsional Mosquitto
    ├── docker-compose.dev.yml                        # Override mode pengembangan (hot-reload)
    ├── Dockerfile                                    # Multi-stage build (Node/Vite + Python/FastAPI)
    ├── README.md                                     # Panduan instalasi dan deployment web
    ├── .env.example                                  # Template variabel lingkungan backend
    ├── backend/
    │   ├── main.py                                   # FastAPI, MQTT TLS, REST API, SPA & WebSocket
    │   ├── energy_analytics.py                       # Analitik historis SQLite (dipakai AI & WA Digest)
    │   ├── recommender_engine.py                     # Penasihat LLM (jadwal 08:00, 14:00, 20:00)
    │   ├── whatsapp_notifier.py                      # Gateway WAHA, alert (>90% MCB), & Daily Digest
    │   └── requirements.txt                          # Dependensi Python backend
    └── frontend/                                     # SPA Vue 3 + TypeScript + Vite + PWA + ECharts
        └── src/
            ├── views/
            │   ├── DashboardView.vue                 # Dasbor real-time, relay, & Saran AI (Temuan Utama)
            │   ├── HistoryView.vue                   # Riwayat audit data & ekspor CSV
            │   └── NotificationsView.vue             # Pengaturan alert, QR WAHA, & install PWA
            ├── components/
            │   └── SaldoModal.vue                    # Modal Tambah, Kurangi, & Reset Saldo Token
            └── stores/
                └── meter.ts                          # State WebSocket & aksi API relay/saldo

```

---

## Spesifikasi Perangkat Keras & Pinout

Rangkaian dibangun menggunakan mikrokontroler ESP32 WROOM-32 (38-pin) dengan konfigurasi sambungan berikut:

| Komponen / Modul | Antarmuka / Jalur | Pin ESP32 (GPIO) | Keterangan |
| --- | --- | --- | --- |
| **Sensor Tegangan ZMPT101B** | Analog (ADC1) | **GPIO 35** | Pembacaan gelombang sinus AC tegangan |
| **Sensor Arus SCT-013-000 + Modul** | Analog (ADC1) | **GPIO 34** | CT sensor arus non-invasif kabel fasa |
| **Layar LCD 16×2 I2C** | I2C (SDA) | **GPIO 21** | Komunikasi data layar LCD (`0x27`) |
|  | I2C (SCL) | **GPIO 22** | Sinyal clock layar LCD |
| **Modul Relay** | Digital Output | **GPIO 4** | Pemutus beban listrik (Active LOW) |
| **Modul MicroSD Card** | SPI (CS) | **GPIO 5** | Chip Select bus SPI |
|  | SPI (MOSI) | **GPIO 23** | Master Out Slave In |
|  | SPI (MISO) | **GPIO 19** | Master In Slave Out |
|  | SPI (SCK) | **GPIO 18** | Serial Clock bus SPI |
| **Catu Daya Adaptor** | DC Jack | **5V / 2A** | Terhubung ke pin VIN ESP32 & modul |

---

## Modul Pelatihan TinyML

Pelatihan model deret waktu dijalankan menggunakan dataset konsumsi daya rumah tangga *UCI Individual Household Electric Power Consumption*:

1. **Prapemrosesan Kontinu**: Data 1-menitan diagregasi ke blok 15 menit ($kW \times 0{,}25 = kWh$), diskalakan ke profil daya 1.300 VA ($\text{rasio } 1300 / 6000$), dan celah kosong diinterpolasi linear maksimal 3 jam.
2. **Rekayasa 8 Fitur Masukan**:
* $x_0 - x_3$: 4 lag konsumsi energi 1 jam terakhir ($t_0, t_{-1}, t_{-2}, t_{-3}$).
* $x_4$: Rata-rata konsumsi 6 jam terakhir (24 blok 15-menitan).
* $x_5$: Konsumsi pada jam yang sama 24 jam sebelumnya (lag 96 blok).
* $x_6 - x_7$: Siklus sirkadian waktu $(\sin, \cos)$ jam desimal 24 jam.


3. **Target Multi-Horizon 24 Jam**:
* $Q_1$ (0–6 jam), $Q_2$ (6–12 jam), $Q_3$ (12–18 jam), dan $Q_4$ (18–24 jam).


4. **Pencegahan Data Leakage**:
* Fitur dan target dibentuk pada runtun waktu kontinu penuh sebelum difilter untuk musim hangat/tropis (Mei–September) guna mencegah lompatan baris 7 bulan.
* Diterapkan **Purge Gap sebesar 96 sampel (24 jam)** di antara batas data latih, validasi, dan uji agar horizon target masa depan tidak melintasi batas pemisahan set data.


5. **Arsitektur Jaringan**:
* Model *Autoregressive Multilayer Perceptron* (AR-MLP) berkonfigurasi $8 \to 24 \to 12 \to 4$ dengan aktivasi *LeakyReLU* (slope 0,01) dan fungsi galat *Huber Loss* ($\delta = 1{,}0$).



---

## Evaluasi & Performa Model

Pengujian pada data uji independen menghasilkan metrik performa berikut:

| Metrik Evaluasi | Model TinyML (AR-MLP) | Baseline Rata-rata Latih | Baseline Persisten (6 Jam) | Peningkatan Akurasi |
| --- | --- | --- | --- | --- |
| **MAE Keseluruhan** | **0,3402 kWh** | 0,4359 kWh | 0,4429 kWh | **+22,0%** vs Rata-rata, **+23,2%** vs Persisten |
| **RMSE Keseluruhan** | **0,4566 kWh** | — | — | — |
| **Horizon Q1 (0–6 Jam)** | **0,3454 kWh** (MAPE 45,44%) | — | 0,4962 kWh | **+30,4%** lebih akurat |
| **Horizon Q2 (6–12 Jam)** | **0,3370 kWh** (MAPE 40,46%) | — | 0,4254 kWh | **+20,8%** lebih akurat |
| **Horizon Q3 (12–18 Jam)** | **0,3621 kWh** (MAPE 48,23%) | — | 0,5163 kWh | **+29,9%** lebih akurat |
| **Horizon Q4 (18–24 Jam)** | **0,3163 kWh** (MAPE 37,20%) | — | 0,3337 kWh | **+5,2%** lebih akurat |

*Model terbukti stabil di seluruh horizon prediksi dan mampu mengatasi pergeseran fase beban puncak harian tanpa mengalami lag fase seperti baseline persisten.*

---

## Panduan Instalasi & Menjalankan Sistem

### 1. Setup & Flashing Firmware ESP32

1. Pasang pustaka pendukung berikut melalui **Arduino Library Manager**:
   * `PubSubClient` by Nick O'Leary
   * `LiquidCrystal_I2C`
2. Salin `power-meter/secrets.h.example` menjadi `power-meter/secrets.h`, lalu isi kredensial Wi-Fi dan **HiveMQ Cloud private** Anda:
   ```cpp
   #define WIFI_SSID_DEFAULT "NAMA_WIFI_ANDA"
   #define WIFI_PASSWORD_DEFAULT "PASSWORD_WIFI_ANDA"

   #define MQTT_HOST_DEFAULT "cluster-anda.s1.eu.hivemq.cloud"
   #define MQTT_PORT_DEFAULT 8883
   #define MQTT_USER_DEFAULT "USERNAME_MQTT"
   #define MQTT_PASS_DEFAULT "PASSWORD_MQTT"
   ```
3. Buka berkas `power-meter/power-meter.ino` pada Arduino IDE.
4. Pilih board **DOIT ESP32 DEVKIT V1**, **Partition Scheme: Minimal SPIFFS (1.9MB APP with OTA/190KB SPIFFS)**, sambungkan kabel data micro-USB (upload pertama), dan tekan **Upload**. Update berikutnya dapat dilakukan lewat **ArduinoOTA**.

### 2. Menjalankan Backend FastAPI & Web Dashboard (Docker)

1. Masuk ke direktori `website/`:
   ```bash
   cd website
   ```
2. Salin template konfigurasi lingkungan:
   ```bash
   cp .env.example .env
   ```
   Sesuaikan isi `.env` (kredensial HiveMQ Cloud private harus sama dengan `power-meter/secrets.h`, beserta API key LLM dan WAHA):
   ```env
   MQTT_HOST="cluster-anda.s1.eu.hivemq.cloud"
   MQTT_PORT=8883
   MQTT_USERNAME="USERNAME_MQTT"
   MQTT_PASSWORD="PASSWORD_MQTT"
   MQTT_USE_TLS=true
   MQTT_TOPIC=jairu/powermeter/telemetry
   MQTT_RELAY_TOPIC=jairu/powermeter/relay/control
   MQTT_CONTROL_TOPIC=jairu/powermeter/control

   KONTRAK_DAYA_VA=1300.0
   TARIF_PER_KWH=1444.70
   MAX_GAP_SECONDS=300

   LLM_PROVIDER=openai
   LLM_API_KEY=gsk_xxxxxxxxxxxxxxxxxxxxxxx
   LLM_MODEL=
   LLM_BASE_URL=

   WAHA_BASE_URL=http://localhost:3000
   WAHA_SESSION=default
   WAHA_PORT=3000
   ```
3. Jalankan layanan Web Platform (`smart_powermeter_web`) dan Gateway WhatsApp (`smart_powermeter_waha`) dengan Docker Compose:
   ```bash
   docker compose up -d --build
   ```
   - **Mode pengembangan (hot-reload tanpa rebuild):**
     ```bash
     docker compose -f docker-compose.yml -f docker-compose.dev.yml up
     ```
   - **Opsional (broker MQTT lokal Mosquitto tanpa internet/HiveMQ):**
     ```bash
     docker compose --profile with-broker up -d
     ```
4. Pantau log container (pastikan muncul `Terhubung ke MQTT Broker ... dengan status kode: 0`):
   ```bash
   docker compose logs -f web
   ```
5. Buka peramban (*browser*) dan akses dasbor pada port `7080`:
   - `http://localhost:7080/` — Dasbor Real-Time, Kontrol Relay, & Manajemen Saldo
   - `http://localhost:7080/history` — Riwayat Audit Data & Ekspor CSV
   - `http://localhost:7080/notifications` — Pengaturan Notifikasi & QR WhatsApp

---

## Tata Cara Pengoperasian Alat

1. **Pemasangan Sensor**: Kaitkan sensor arus SCT-013-000 pada salah satu kabel fasa instalasi rumah tanpa memotong kabel (*non-invasive*), serta hubungkan soket sensor tegangan ZMPT101B ke stopkontak AC.
2. **Penyalaan Alat**: Hubungkan adaptor 5V/2A ke terminal DC jack ESP32. Perangkat akan membaca saldo token dari kartu MicroSD dan menghubungkan diri ke jaringan Wi-Fi rumah.
3. **Pengelolaan Saldo Token (via Website)**:
   * Buka dasbor web (`/`), lalu buka modal **Manajemen Saldo Token**.
   * Masukkan nominal kWh (atau klik preset cepat `5`, `10`, `20`, `50 kWh`), lalu pilih:
     * **Tambah Saldo** (`TOPUP:<nilai>` ke `jairu/powermeter/control`), atau
     * **Kurangi Saldo** (`DEDUCT:<nilai>` ke `jairu/powermeter/control`; relay otomatis mati jika saldo mencapai `0`).
   * Untuk mengosongkan saldo ke `0 kWh`, klik **Reset** (`RESET_SALDO`) lalu konfirmasi.
4. **Kontrol Relay & Remote Log**:
   * Gunakan kontrol **Relay** di dasbor untuk menyalakan/mematikan beban via MQTT (`jairu/powermeter/relay/control`).
   * Pantau log serial ESP32 tanpa kabel USB melalui Telnet: `nc <IP_ESP32> 23`.
5. **Pemantauan, Analitik AI & Notifikasi WA**: Pantau daya aktif (W), daya semu (VA), proyeksi multi-horizon $Q_1–Q_4$, **Saran AI** otomatis (`08:00`, `14:00`, `20:00` atau tombol manual), serta atur alert WhatsApp (`> 90%` beban kritis, runway `< 12/6 jam`, risiko fajar, dan ringkasan harian berbasis analitik historis) di halaman `/notifications`.