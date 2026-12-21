# Ekranlı toka animasyonları

ESP32 ile çalışan ekranlı saç tokaları için animasyonlar. Hepsi yatay ekrana göre hazırlandı: tokanın uzun kenarı altta durur.

## Lila Uzay

![Lila Uzay önizlemesi](onizleme.gif)

Lila bir bulutsuda halkalı bir gezegen, etrafında dolanan bir ay, kayan yıldızlar ve el sallayan bir kedi astronot.

### Wokwi'de deneme

1. [wokwi.com/projects/new/esp32](https://wokwi.com/projects/new/esp32) adresini aç.
2. `sketch.ino` sekmesini silip [`lila-uzay.ino`](lila-uzay.ino) içeriğini yapıştır.
3. `diagram.json` sekmesini silip [`diagram.json`](diagram.json) içeriğini yapıştır.
4. **Library Manager** sekmesinden **Adafruit ILI9341** kütüphanesini ekle.
5. ▶ düğmesine bas. Sahne birkaç saniyede hazırlanır, sonra animasyon başlar.

### Bağlantılar

| Ekran (ILI9341) | ESP32 |
| --- | --- |
| VCC, LED | 3V3 |
| GND | GND |
| CS | 15 |
| RST | 4 |
| D/C | 2 |
| MOSI | 23 |
| SCK | 18 |
| MISO | 19 |

### Değiştirebileceğin ayarlar

Hepsi `lila-uzay.ino` dosyasının başında.

| Ayar | Ne yapar |
| --- | --- |
| `HIZ` | Animasyonun hızı. 0.5 yavaş, 2.0 hızlı |
| `KARE_MS` | Kareler arası en az süre. Büyütürsen pil daha uzun dayanır |
| `YILDIZ_SAYISI` | Gökyüzündeki yıldız sayısı |
| `KAYAN_ARALIK` | Kaç saniyede bir yıldız kayacağı |
| `GEZEGEN_X`, `GEZEGEN_Y`, `GEZEGEN_R` | Gezegenin yeri ve boyu |
| `KEDI_X`, `KEDI_Y` | Kedinin yeri |

Renkler de aynı dosyada, `Renkler` başlığının altında.

### Bilinmesi gerekenler

- Wokwi'de denendi, gerçek kartta henüz denenmedi.
- Wokwi'nin kendi saatiyle saniyede yaklaşık 7 kare çiziyor. Wokwi yavaşladığında animasyon da yavaşlar.
- Hazır gökyüzü yaklaşık 150 KB bellek kullanıyor. Belleği daha küçük kartlarda yetmeyebilir.
- Başka bir ekrana geçerken ekran kütüphanesi, pinler ve `EKRAN_W` ile `EKRAN_H` değişmeli.
