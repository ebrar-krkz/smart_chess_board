# ♟️ Smart Chess Board (Akıllı Satranç Tahtası)

## 📖 Proje Tanıtımı

Smart Chess Board, ESP32 tabanlı olarak geliştirilen ve fiziksel satranç taşlarının hareketlerini gerçek zamanlı algılayabilen akıllı bir satranç tahtası sistemidir.

Sistem, Hall Effect sensörleri aracılığıyla taşların konumlarını takip eder, satranç kurallarını dahili olarak işler ve oyunculara LED aydınlatmaları, OLED ekran bildirimleri, sesli uyarılar ve mobil uygulama entegrasyonu ile geri bildirim sağlar.

Bu proje, gömülü sistemler, sensör teknolojileri, gerçek zamanlı veri işleme, kablosuz haberleşme ve satranç motoru mantığını bir araya getiren kapsamlı bir mühendislik çalışmasıdır.

---

# 🚀 Özellikler

## ♟️ Oyun Yönetimi

* Tam satranç kuralları desteği
* Geçerli hamle doğrulama
* Şah kontrolü
* Şah Mat kontrolü
* Rok (Castling) desteği
* En Passant desteği
* Piyon terfi sistemi
* Oyuncu sırası takibi
* Oyun sonu algılama

---

## 🎯 Taş Algılama Sistemi

* 64 kare bağımsız izleme
* Hall Effect sensörleri ile taş tespiti
* Debounce filtreleme sistemi
* Gerçek zamanlı konum güncelleme
* Hatalı taş yerleşimi algılama

---

## 💡 RGB LED Sistemi

WS2812B adreslenebilir RGB LED kullanılarak:

| Durum            | Gösterim |
| ---------------- | -------- |
| Seçilen Taş      | Mavi     |
| Geçerli Hamleler | Beyaz    |
| Başarılı Hamle   | Yeşil    |
| Hatalı Hamle     | Kırmızı  |
| Şah Durumu       | Sarı     |
| Şah Mat          | Kırmızı  |
| Saldıran Taş     | Mor      |

görsel olarak oyuncuya aktarılır.

---

## 📟 OLED Bilgilendirme Sistemi

OLED ekran üzerinde:

* Oyuncu sırası
* Şah uyarıları
* Şah Mat bildirimi
* Rok işlemleri
* En Passant işlemleri
* Sistem durumu
* Wi-Fi bağlantı bilgileri

görüntülenmektedir.

---

## 🔊 Sesli Uyarı Sistemi

Piezo buzzer kullanılarak:

* Başarılı hamle bildirimi
* Hatalı hamle uyarısı
* Şah bildirimi
* Şah Mat bildirimi
* Sistem başlangıç sesleri

oluşturulmaktadır.

---

# 📱 Mobil Uygulama Entegrasyonu

Sistem ESP32 üzerinde çalışan WebSocket sunucusu ile mobil cihazlara bağlanabilmektedir.

Gönderilen bilgiler:

* Yapılan hamle
* Taş türü
* Oyuncu sırası
* Oyun durumu
* Şah / Şah Mat
* Sistem bildirimleri

WebSocket Portu:

81

---

# 🌐 Kablosuz Haberleşme

* Wi-Fi bağlantısı
* WebSocket sunucusu
* Gerçek zamanlı veri aktarımı
* Mobil uygulama entegrasyonu
* Uzaktan oyun takibi

---

# 🛠 Kullanılan Donanımlar

## Mikrodenetleyici

* ESP32 DevKit V1

## Sensörler

* 64x A3144 Hall Effect Sensörü

## Multiplexer

* 4x CD74HC4067
* Toplam 64 sensör girişi

## Görüntüleme

* SSD1306 OLED Ekran
* 128x64 çözünürlük

## Aydınlatma

* WS2812B RGB LED

## Ses Sistemi

* Piezo Buzzer

## Diğer

* Neodyum mıknatıslar
* 5V güç kaynağı
* Pleksi satranç tahtası

---

# 🔌 Pin Bağlantıları

## Multiplexer Adres Pinleri

| Pin | ESP32  |
| --- | ------ |
| S0  | GPIO16 |
| S1  | GPIO17 |
| S2  | GPIO18 |
| S3  | GPIO19 |

## Multiplexer Veri Pinleri

| Multiplexer | ESP32  |
| ----------- | ------ |
| MUX 1       | GPIO25 |
| MUX 2       | GPIO26 |
| MUX 3       | GPIO27 |
| MUX 4       | GPIO14 |

## Diğer Donanımlar

| Bileşen  | GPIO   |
| -------- | ------ |
| WS2812B  | GPIO5  |
| Buzzer   | GPIO23 |
| OLED SDA | I2C    |
| OLED SCL | I2C    |

---

# ⚙️ Sistem Çalışma Akışı

1. Sistem açılır.
2. Başlangıç taş dizilimi kontrol edilir.
3. Wi-Fi bağlantısı kurulur.
4. WebSocket sunucusu başlatılır.
5. Oyuncu taşı kaldırır.
6. Geçerli hamleler LED ile gösterilir.
7. Oyuncu taşı hedef kareye bırakır.
8. Hamle doğrulanır.
9. Oyun durumu güncellenir.
10. Mobil uygulamaya veri gönderilir.
11. Sıra diğer oyuncuya geçer.

---

# 📂 Proje Yapısı

```text
SmartChessBoard
│
├── src
│   └── main.cpp
│
├── docs
│   ├── images
│   ├── circuit
│   └── screenshots
│
├── README.md
├── LICENSE
└── .gitignore
```

---

# 🎓 Kazanımlar

Bu proje kapsamında aşağıdaki mühendislik alanları uygulanmıştır:

* Gömülü Sistemler
* Mikrodenetleyici Programlama
* Sensör Teknolojileri
* Kablosuz Haberleşme
* Veri Yapıları
* Algoritmalar
* Gerçek Zamanlı Sistemler
* Nesne Yönelimli Programlama
* Satranç Motoru Mantığı
* IoT Teknolojileri

---

# 🔮 Gelecek Çalışmalar

* Stockfish entegrasyonu
* Yapay zekâ destekli analiz
* Bluetooth desteği
* Mobil uygulama geliştirmesi
* Oyun kayıt sistemi
* PGN dışa aktarma
* Online maç desteği
* Sesli komut sistemi

---

# 👩‍💻 Geliştirici

Ebrar İkbal Karakuzu

Yazılım Mühendisliği Öğrencisi

📧 [ebrar.krkz@gmail.com](mailto:ebrar.krkz@gmail.com)

🔗 LinkedIn:
https://www.linkedin.com/in/ebrar-ikbal-karakuzu-91a937299

---

# ⭐ Destek

Projeyi beğendiyseniz yıldız vermeyi unutmayın.

Bu proje eğitim, araştırma ve geliştirme amacıyla hazırlanmıştır.
