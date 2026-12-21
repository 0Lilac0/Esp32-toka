// =====================================================
//  Lila Uzay - ekranli toka animasyonu
//  ESP32 + ILI9341 (320x240, yatay: uzun kenar altta)
//
//  Lila bir bulutsuda halkali bir gezegen, etrafinda
//  dolanan bir ay, kayan yildizlar ve el sallayan
//  bir kedi astronot.
//
//  Nasil hizli calisiyor? Gokyuzu, gezegen ve kedinin
//  govdesi acilista bir kez cizilip saklanir. Sonra her
//  karede yalnizca hareket eden yerler yenilenir.
// =====================================================
#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ILI9341.h>

// ---- Ekran pinleri ----
#define TFT_CS   15
#define TFT_DC   2
#define TFT_RST  4

// ---- Ayarlar: bunlari degistirip deneyebilirsin ----
const float HIZ           = 1.0f;   // 0.5 yavas, 2.0 hizli
const int   KARE_MS       = 25;     // kareler arasi en az sure (25 = saniyede en cok 40 kare)
const int   YILDIZ_SAYISI = 70;     // gokyuzundeki yildizlar
const float KAYAN_ARALIK  = 5.0f;   // kac saniyede bir yildiz kaysin
const float GEZEGEN_X     = 212;    // gezegenin yeri
const float GEZEGEN_Y     = 112;
const float GEZEGEN_R     = 41;     // gezegenin boyu
const float KEDI_X        = 80;     // kedi astronotun yeri
const float KEDI_Y        = 126;

const int EKRAN_W = 320, EKRAN_H = 240;
const int PARCA_H = 8;                        // zemin 8 satirlik parcalarda saklanir (bellege daha kolay sigar)
const int TAMPON  = EKRAN_W * 40;             // bir seferde cizilebilecek piksel sayisi
const int KEDI_W = 68, KEDI_H = 118, KEDI_OX = 38, KEDI_OY = 59;   // kedi resminin boyu ve merkezi

// Yapilar ilk fonksiyondan once durmali, yoksa Arduino derleyemez.
struct Renk   { uint8_t r, g, b; };
struct Kutu   { int x, y, w, h; };
struct Yildiz { int x, y; bool buyuk; float faz; };

// ---- Renkler ----
const Renk BEYAZ     = {255, 252, 255};
const Renk KIYAFET   = {250, 246, 255};
const Renk KIYAFET_G = {168, 150, 206};
const Renk LILA      = {206, 162, 245};
const Renk LILA_G    = {128,  84, 184};
const Renk CANTA     = {158, 134, 200};
const Renk CANTA_G   = { 92,  70, 142};
const Renk VIZOR     = { 58,  36, 104};
const Renk VIZOR_G   = { 22,  12,  50};
const Renk GOZ       = {170, 255, 226};
const Renk GOZ_G     = { 86, 214, 190};
const Renk PEMBE     = {255, 158, 196};
const Renk PEMBE_G   = {226, 104, 160};

Adafruit_ILI9341 tft(TFT_CS, TFT_DC, TFT_RST);

// ---- Bellek ----
uint16_t *zemin[EKRAN_H / PARCA_H];           // hazir gokyuzu ve gezegen
uint16_t  tampon[TAMPON];                     // o an cizilen parca
uint16_t  kediRenk[KEDI_W * KEDI_H];          // hazir kedi govdesi
uint8_t   kediAlfa[KEDI_W * KEDI_H];          // govdenin saydamligi
Yildiz    yildiz[YILDIZ_SAYISI];
uint32_t  tohum = 20261221;

// ---- Cizim hedefi: boya() buraya, bu alanin icine cizer ----
uint16_t *hedef;
uint8_t  *hedefAlfa = NULL;
Kutu      alan;
bool      arkada = false;                     // true: gezegenin ve halkanin arkasinda kalir

// ---- Her karede degisenler ----
float zaman = 0;
int   kediX = 0, kediY = 0;
float kosKedi, sinKedi, kosHalka, sinHalka;
float salla = 0, bakis = 0, nabiz = 1;
bool  gozKapali = false;
float kuyrukX[10], kuyrukY[10];
float ayX = 0, ayY = 0, ayR = 6;
bool  ayOnde = true;
bool  kayanVar = false;
float kayanX = 0, kayanY = 0, kayanYon = 1, kayanParlak = 0;

// =====================================================
//  Yardimcilar
// =====================================================
uint32_t rasgele() {
  tohum ^= tohum << 13;
  tohum ^= tohum >> 17;
  tohum ^= tohum << 5;
  return tohum;
}

float rasgeleF() { return (rasgele() & 0xFFFF) / 65535.0f; }

float sinirla(float v, float a, float b) { return v < a ? a : (v > b ? b : v); }

uint16_t rgb565(Renk c) { return ((c.r & 0xF8) << 8) | ((c.g & 0xFC) << 3) | (c.b >> 3); }

Renk karisim(Renk a, Renk b, float k) {
  int m = k * 64;
  Renk c;
  c.r = a.r + ((b.r - a.r) * m) / 64;
  c.g = a.g + ((b.g - a.g) * m) / 64;
  c.b = a.b + ((b.b - a.b) * m) / 64;
  return c;
}

// Iki ekran rengini karistirir. k: 0 (hep alt) .. 32 (hep ust)
uint16_t harman(uint16_t alt, uint16_t ust, uint32_t k) {
  uint32_t a = (alt | ((uint32_t)alt << 16)) & 0x07E0F81F;
  uint32_t u = (ust | ((uint32_t)ust << 16)) & 0x07E0F81F;
  a = (a + (((u - a) * k) >> 5)) & 0x07E0F81F;
  return a | (a >> 16);
}

// Bu nokta gezegenin ya da halkasinin arkasinda mi kaliyor?
bool gezegenOrter(float x, float y) {
  float dx = x - GEZEGEN_X, dy = y - GEZEGEN_Y;
  if (dx * dx + dy * dy < GEZEGEN_R * GEZEGEN_R) return true;
  float u = dx * kosHalka + dy * sinHalka;
  float w = (-dx * sinHalka + dy * kosHalka) * (1 / 0.30f);
  float m = (u * u + w * w) * (1 / (GEZEGEN_R * GEZEGEN_R));
  return m > 1.32f * 1.32f && m < 2.10f * 2.10f;
}

// Bir pikseli arkadaki renkle karistirarak boyar (alfa 0..1).
void boya(int x, int y, Renk c, float alfa) {
  int px = x - alan.x, py = y - alan.y;
  if (px < 0 || px >= alan.w || py < 0 || py >= alan.h || alfa <= 0.02f) return;
  if (arkada && gezegenOrter(x, y)) return;
  int i = py * alan.w + px;
  if (hedefAlfa) {                            // saydam resme ciziyorsak saydamligi da isle
    float eski = hedefAlfa[i] / 255.0f, yeni = alfa + eski * (1 - alfa);
    hedefAlfa[i] = yeni * 255;
    alfa /= yeni;
  }
  hedef[i] = alfa > 0.97f ? rgb565(c) : harman(hedef[i], rgb565(c), alfa * 32);
}

// Kenarlari yumusak, hafif kabarik gorunen kapsul. Iki ucu ayni yerdeyse daire olur.
void kapsul(float ax, float ay, float bx, float by, float r, Renk isik, Renk golge, float alfa) {
  int x0 = (ax < bx ? ax : bx) - r - 1, x1 = (ax > bx ? ax : bx) + r + 2;
  int y0 = (ay < by ? ay : by) - r - 1, y1 = (ay > by ? ay : by) + r + 2;
  if (x0 < alan.x) x0 = alan.x;
  if (y0 < alan.y) y0 = alan.y;
  if (x1 >= alan.x + alan.w) x1 = alan.x + alan.w - 1;
  if (y1 >= alan.y + alan.h) y1 = alan.y + alan.h - 1;
  if (x0 > x1 || y0 > y1) return;

  float dx = bx - ax, dy = by - ay, boy = dx * dx + dy * dy;
  float ters = boy > 0.0001f ? 1.0f / boy : 0;
  float dis = (r + 0.5f) * (r + 0.5f), ic = r > 0.5f ? (r - 0.5f) * (r - 0.5f) : 0;
  float g = 0.75f / r;
  for (int y = y0; y <= y1; y++) {
    float px = x0 - ax, py = y - ay;
    for (int x = x0; x <= x1; x++, px += 1) {
      float h = (px * dx + py * dy) * ters;
      if (h < 0) h = 0;
      if (h > 1) h = 1;
      float ex = px - dx * h, ey = py - dy * h, d2 = ex * ex + ey * ey;
      if (d2 >= dis) continue;
      float a = d2 < ic ? alfa : alfa * sinirla(r + 0.5f - sqrtf(d2), 0, 1);
      float k = sinirla(0.28f + (ex * 0.55f + ey * 0.83f) * g, 0, 1);
      boya(x, y, karisim(isik, golge, k), a);
    }
  }
}

void daire(float x, float y, float r, Renk isik, Renk golge, float alfa) {
  kapsul(x, y, x, y, r, isik, golge, alfa);
}

// Kedinin kendi koordinatlarini (hafif egik) ekrana cevirir.
float yerX(float u, float v) { return kediX + u * kosKedi - v * sinKedi; }
float yerY(float u, float v) { return kediY + u * sinKedi + v * kosKedi; }

void uzuv(float u1, float v1, float u2, float v2, float r, Renk isik, Renk golge, float alfa) {
  kapsul(yerX(u1, v1), yerY(u1, v1), yerX(u2, v2), yerY(u2, v2), r, isik, golge, alfa);
}

// Koseleri yuvarlatilmis ucgen (kulaklar ve burun), koseler saat yonunde verilir.
void ucgen(float u1, float v1, float u2, float v2, float u3, float v3, float yumusak, Renk c) {
  float X[3] = {yerX(u1, v1), yerX(u2, v2), yerX(u3, v3)};
  float Y[3] = {yerY(u1, v1), yerY(u2, v2), yerY(u3, v3)};
  int x0 = fminf(X[0], fminf(X[1], X[2])) - yumusak - 1, x1 = fmaxf(X[0], fmaxf(X[1], X[2])) + yumusak + 2;
  int y0 = fminf(Y[0], fminf(Y[1], Y[2])) - yumusak - 1, y1 = fmaxf(Y[0], fmaxf(Y[1], Y[2])) + yumusak + 2;
  for (int y = y0; y <= y1; y++) {
    for (int x = x0; x <= x1; x++) {
      float enUzak = -1000, kose = 1e9f;
      for (int i = 0; i < 3; i++) {
        int j = (i + 1) % 3;
        float ex = X[j] - X[i], ey = Y[j] - Y[i], px = x - X[i], py = y - Y[i];
        float boy = sqrtf(ex * ex + ey * ey);
        float d = (ey * px - ex * py) / boy;                 // disarida arti
        if (d > enUzak) enUzak = d;
        float h = sinirla((px * ex + py * ey) / (boy * boy), 0, 1);
        float qx = px - ex * h, qy = py - ey * h, m = qx * qx + qy * qy;
        if (m < kose) kose = m;
      }
      float uzaklik = enUzak <= 0 ? enUzak : sqrtf(kose);
      boya(x, y, c, sinirla(yumusak + 0.5f - uzaklik, 0, 1));
    }
  }
}

// =====================================================
//  Bir kez cizilenler: gokyuzu, gezegen, kedi govdesi
// =====================================================
// Ust uste uc katman yumusak gurultuden lila bir bulutsu
void bulutsu() {
  static float   kafes[3][17][21];
  static uint8_t bulut[31][41];
  static uint16_t palet[66];
  const uint8_t BAYER[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
  const int     yer[6]  = {0, 16, 30, 44, 56, 65};
  const Renk    renk[6] = {{12, 7, 34}, {34, 17, 78}, {76, 44, 136}, {138, 94, 196}, {200, 160, 236}, {246, 214, 250}};
  const float   agirlik[3] = {0.55f, 0.30f, 0.15f};
  static bool   hazir = false;

  if (!hazir) {
    hazir = true;
    for (int s = 0; s < 5; s++)
      for (int i = yer[s]; i <= yer[s + 1]; i++)
        palet[i] = rgb565(karisim(renk[s], renk[s + 1], (float)(i - yer[s]) / (yer[s + 1] - yer[s])));
    for (int o = 0; o < 3; o++)
      for (int j = 0; j < 17; j++)
        for (int i = 0; i < 21; i++) kafes[o][j][i] = rasgeleF();
    for (int j = 0; j <= 30; j++) {
      for (int i = 0; i <= 40; i++) {
        float n = 0;
        for (int o = 0; o < 3; o++) {
          float x = i * (5 << o) / 40.01f, y = j * (4 << o) / 30.01f;
          int xi = x, yi = y;
          float fx = x - xi, fy = y - yi;
          fx = fx * fx * (3 - 2 * fx);
          fy = fy * fy * (3 - 2 * fy);
          float ust = kafes[o][yi][xi] + (kafes[o][yi][xi + 1] - kafes[o][yi][xi]) * fx;
          float alt = kafes[o][yi + 1][xi] + (kafes[o][yi + 1][xi + 1] - kafes[o][yi + 1][xi]) * fx;
          n += (ust + (alt - ust) * fy) * agirlik[o];
        }
        float u = (j * 8 - 128 - 42 * sinf(i * 0.157f + 0.6f)) / 66.0f;
        float kusak = expf(-u * u);
        bulut[j][i] = 255 * sinirla(0.05f + kusak * (0.10f + 0.72f * sinirla((n - 0.28f) * 2.1f, 0, 1)), 0, 1);
      }
    }
  }

  for (int s = 0; s < alan.h; s++) {
    int y = alan.y + s, j = y >> 3, fy = y & 7;
    for (int x = 0; x < EKRAN_W; x++) {
      int i = x >> 3, fx = x & 7;
      int a = bulut[j][i] * (8 - fx) + bulut[j][i + 1] * fx;
      int c = bulut[j + 1][i] * (8 - fx) + bulut[j + 1][i + 1] * fx;
      int v = (a * (8 - fy) + c * fy) >> 4;                  // 0..1020
      hedef[s * EKRAN_W + x] = palet[(v + BAYER[y & 3][x & 3]) >> 4];
    }
  }
}

// Halkanin arka yarisi gezegenden once, on yarisi sonra cizilir.
void halka(bool on) {
  const float IC = GEZEGEN_R * 1.32f, DIS = GEZEGEN_R * 2.10f, BASIK = 0.30f;
  const Renk krem = {255, 230, 206}, gul = {240, 176, 214}, koyu = {60, 34, 100};
  for (int y = alan.y; y < alan.y + alan.h; y++) {
    for (int x = GEZEGEN_X - DIS - 1; x <= GEZEGEN_X + DIS + 1; x++) {
      float dx = x - GEZEGEN_X, dy = y - GEZEGEN_Y;
      float u = dx * kosHalka + dy * sinHalka;
      float v = -dx * sinHalka + dy * kosHalka;
      if ((v >= 0) != on) continue;
      float w = v / BASIK, m2 = u * u + w * w;
      if (m2 < (IC - 5) * (IC - 5) || m2 > (DIS + 5) * (DIS + 5)) continue;
      float m = sqrtf(m2);
      float egim = sqrtf(u * u + w * w / (BASIK * BASIK)) / m;   // kenar yumusatma icin
      float a = sinirla((m - IC) / egim + 0.5f, 0, 1) * sinirla((DIS - m) / egim + 0.5f, 0, 1);
      float k = sinirla((m - IC) / (DIS - IC), 0, 1);        // 0 ic, 1 dis
      float bosluk = fabsf(k - 0.58f);
      float yogun = 0.62f + 0.22f * sinf(k * 34);
      if (bosluk < 0.06f) yogun *= 0.15f + bosluk * 8;
      Renk c = karisim(krem, gul, k);
      if (!on && u * 0.75f - w * 0.66f > 0) {                // gezegenin halkadaki golgesi
        float yan = fabsf(u * 0.66f + w * 0.75f);
        c = karisim(c, koyu, 0.85f * sinirla((GEZEGEN_R - yan) / 6, 0, 1));
      }
      boya(x, y, c, a * yogun);
    }
  }
}

void gezegen() {
  const Renk acik = {255, 208, 214}, orta = {246, 150, 190}, koyu = {204, 104, 176}, gece = {48, 20, 86};
  const float R = GEZEGEN_R, PARILTI = 11;
  int kenar = R + PARILTI;
  for (int y = alan.y; y < alan.y + alan.h; y++) {
    for (int x = GEZEGEN_X - kenar; x <= GEZEGEN_X + kenar; x++) {
      float dx = x - GEZEGEN_X, dy = y - GEZEGEN_Y, d2 = dx * dx + dy * dy;
      if (d2 > kenar * kenar) continue;
      float d = sqrtf(d2);
      float aydinlik = -(dx * 0.62f + dy * 0.55f) / R;       // isik sol ustten gelir
      if (d > R - 1) {                                       // atmosfer pariltisi
        float p = 1 - sinirla((d - R) / PARILTI, 0, 1);
        boya(x, y, acik, p * p * 0.42f * sinirla(0.45f + aydinlik * 0.7f, 0, 1));
      }
      if (d > R + 0.5f) continue;
      float nz = sqrtf(sinirla(1 - d2 / (R * R), 0, 1));
      float u = (dx * kosHalka + dy * sinHalka) / R;
      float v = (-dx * sinHalka + dy * kosHalka) / R;
      float dalga = sinf(u * 3.2f / (0.45f + nz) + 1.4f + v * 5);   // bulut kusaklari
      float serpinti = sinf(v * 11 + dalga * 0.55f);
      Renk c = serpinti > 0 ? karisim(orta, acik, serpinti) : karisim(orta, koyu, -serpinti);
      float isik = 0.10f + 0.95f * sinirla(aydinlik + nz * 0.56f, 0, 1);
      float hv = v - 0.396f * sqrtf(sinirla(1 - u * u * 0.57f, 0, 1)) + 0.13f;
      if (fabsf(hv) < 0.10f && v > -0.2f) isik *= 0.62f + fabsf(hv) * 3.8f;   // halkanin golgesi
      boya(x, y, karisim(gece, c, sinirla(isik, 0, 1)), sinirla(R + 0.5f - d, 0, 1));
    }
  }
}

void zeminHazirla() {
  for (int p = 0; p < EKRAN_H / PARCA_H; p++) {
    zemin[p] = (uint16_t *)malloc(EKRAN_W * PARCA_H * 2);
    if (!zemin[p]) {
      Serial.println("Bellek yetmedi: bu kartta zemin saklanamiyor.");
      while (true) delay(1000);
    }
    hedef = zemin[p];
    alan = {0, p * PARCA_H, EKRAN_W, PARCA_H};
    bulutsu();
    halka(false);
    gezegen();
    halka(true);
  }
}

// Kedinin hareket etmeyen parcalari saydam bir resme cizilir.
void kediHazirla() {
  hedef = kediRenk;
  hedefAlfa = kediAlfa;
  alan = {0, 0, KEDI_W, KEDI_H};
  kediX = KEDI_OX;
  kediY = KEDI_OY;

  // Sirt cantasi, bacaklar, botlar, sol kol ve govde
  uzuv(-9, 4, -9, 22, 13, CANTA, CANTA_G, 1);
  uzuv(9, 4, 9, 22, 13, CANTA, CANTA_G, 1);
  uzuv(-8, 27, -11, 42, 7.5f, KIYAFET, KIYAFET_G, 1);
  uzuv(8, 27, 11, 40, 7.5f, KIYAFET, KIYAFET_G, 1);
  uzuv(-13, 49, -10, 49, 7, LILA, LILA_G, 1);
  uzuv(10, 47, 13, 47, 7, LILA, LILA_G, 1);
  uzuv(-14, 10, -27, 21, 6.5f, KIYAFET, KIYAFET_G, 1);
  uzuv(-28, 22, -29, 23, 6.8f, LILA, LILA_G, 1);
  uzuv(0, 12, 0, 21, 16.5f, KIYAFET, KIYAFET_G, 1);

  // Kulakli kask ve vizor
  ucgen(-23, -28, -20, -52, -4, -41, 2.2f, KIYAFET);
  ucgen(4, -41, 20, -52, 23, -28, 2.2f, KIYAFET);
  ucgen(-19, -34, -18, -46, -10, -40, 1.0f, PEMBE);
  ucgen(10, -40, 18, -46, 19, -34, 1.0f, PEMBE);
  uzuv(0, -19, 0, -19, 26, KIYAFET, KIYAFET_G, 1);
  uzuv(-7, -17, 7, -17, 15.8f, LILA, LILA_G, 1);
  uzuv(-7, -17, 7, -17, 13.8f, VIZOR, VIZOR_G, 1);

  // Yanaklar, agiz, burun ve cam yansimasi
  for (int s = -1; s <= 1; s += 2) {
    uzuv(s * 14.5f, -11.8f, s * 15.5f, -11.8f, 1.8f, PEMBE, PEMBE, 0.55f);
    uzuv(0, -10.6f, s * 2.4f, -9.0f, 0.7f, LILA, LILA, 1);
    uzuv(s * 2.4f, -9.0f, s * 4.4f, -10.4f, 0.7f, LILA, LILA, 1);
  }
  ucgen(-1.7f, -13.4f, 1.7f, -13.4f, 0, -11.6f, 0.6f, PEMBE);
  uzuv(-14, -25, -8, -28, 1.5f, BEYAZ, BEYAZ, 0.75f);
  uzuv(-3.5f, -28.6f, -2.5f, -28.7f, 1.4f, BEYAZ, BEYAZ, 0.6f);
  hedefAlfa = NULL;
}

// =====================================================
//  Her karede cizilenler
// =====================================================
bool degiyor(int x0, int y0, int x1, int y1) {
  return x0 < alan.x + alan.w && x1 >= alan.x && y0 < alan.y + alan.h && y1 >= alan.y;
}

void yildizlariCiz() {
  for (int i = 0; i < YILDIZ_SAYISI; i++) {
    int x = yildiz[i].x, y = yildiz[i].y;
    if (!degiyor(x - 3, y - 3, x + 3, y + 3)) continue;
    float p = 0.5f + 0.5f * sinf(zaman * 2 + yildiz[i].faz);
    boya(x, y, BEYAZ, 0.25f + 0.75f * p);
    if (!yildiz[i].buyuk) continue;
    for (int d = 1; d <= 3; d++) {                           // buyuk yildizlar isildar
      float a = p * (0.80f - d * 0.2f);
      boya(x + d, y, BEYAZ, a);
      boya(x - d, y, BEYAZ, a);
      boya(x, y + d, BEYAZ, a);
      boya(x, y - d, BEYAZ, a);
    }
  }
}

void kayanYildiziCiz() {
  if (!kayanVar) return;
  arkada = true;
  for (int i = 40; i >= 0; i--) {                            // kuyruktan basa dogru
    float k = 1 - i / 41.0f;
    daire(kayanX - kayanYon * i * 1.3f, kayanY - i * 0.5f, 0.5f + 1.2f * k, BEYAZ, BEYAZ, kayanParlak * k * k * 0.7f);
  }
  arkada = false;
}

void ayiCiz() {
  if (!degiyor(ayX - 9, ayY - 9, ayX + 9, ayY + 9)) return;
  const Renk acik = {244, 236, 255}, koyu = {104, 80, 156};
  arkada = !ayOnde;
  daire(ayX, ayY, ayR, acik, koyu, 1);
  daire(ayX - ayR * 0.25f, ayY + ayR * 0.2f, ayR * 0.24f, koyu, acik, 0.45f);
  daire(ayX + ayR * 0.35f, ayY - ayR * 0.2f, ayR * 0.17f, koyu, acik, 0.40f);
  arkada = false;
}

void kediyiCiz() {
  if (!degiyor(kediX - 38, kediY - 60, kediX + 54, kediY + 59)) return;

  // Kuyruk govdenin arkasinda kalir
  for (int i = 0; i < 9; i++) {
    bool uc = i > 6;
    kapsul(kuyrukX[i], kuyrukY[i], kuyrukX[i + 1], kuyrukY[i + 1], 4.4f, uc ? LILA : KIYAFET, uc ? LILA_G : KIYAFET_G, 1);
  }

  // Hazir govde resmi
  for (int j = 0; j < KEDI_H; j++) {
    int py = kediY - KEDI_OY + j - alan.y;
    if (py < 0 || py >= alan.h) continue;
    for (int i = 0; i < KEDI_W; i++) {
      int a = kediAlfa[j * KEDI_W + i], px = kediX - KEDI_OX + i - alan.x;
      if (!a || px < 0 || px >= alan.w) continue;
      uint16_t *p = &hedef[py * alan.w + px];
      *p = a > 247 ? kediRenk[j * KEDI_W + i] : harman(*p, kediRenk[j * KEDI_W + i], a >> 3);
    }
  }

  // El sallayan kol
  float elU = 34 + 6 * salla, elV = -10 - 2 * fabsf(salla);
  uzuv(17, 12, 28, 5, 6.3f, KIYAFET, KIYAFET_G, 1);
  uzuv(28, 5, elU, elV + 5, 6.2f, KIYAFET, KIYAFET_G, 1);
  uzuv(elU, elV, elU, elV, 6.8f, LILA, LILA_G, 1);

  // Atan kalp
  uzuv(-2.8f * nabiz, 16, 0, 20 + nabiz, 3.3f * nabiz, PEMBE, PEMBE_G, 1);
  uzuv(2.8f * nabiz, 16, 0, 20 + nabiz, 3.3f * nabiz, PEMBE, PEMBE_G, 1);

  // Gozler
  for (int s = -1; s <= 1; s += 2) {
    float gu = s * 8.6f;
    if (gozKapali) {
      uzuv(gu - 3.6f, -18, gu, -16.8f, 1.0f, GOZ, GOZ_G, 1);
      uzuv(gu, -16.8f, gu + 3.6f, -18, 1.0f, GOZ, GOZ_G, 1);
    } else {
      uzuv(gu, -18.6f, gu, -17.4f, 4.7f, GOZ, GOZ_G, 1);
      uzuv(gu + bakis, -20, gu + bakis, -16, 1.5f, VIZOR_G, VIZOR_G, 1);
      uzuv(gu + bakis - 1.7f, -20.4f, gu + bakis - 1.7f, -20.4f, 1.1f, BEYAZ, BEYAZ, 1);
    }
  }
}

// Ekranin bir bolgesini bastan kurup gonderir. Buyukse parca parca yapar.
void ciz(Kutu k) {
  if (k.x < 0) { k.w += k.x; k.x = 0; }
  if (k.y < 0) { k.h += k.y; k.y = 0; }
  if (k.x + k.w > EKRAN_W) k.w = EKRAN_W - k.x;
  if (k.y + k.h > EKRAN_H) k.h = EKRAN_H - k.y;
  if (k.w <= 0) return;
  while (k.h > 0) {
    int h = TAMPON / k.w;
    if (h > k.h) h = k.h;
    alan = {k.x, k.y, k.w, h};
    hedef = tampon;
    for (int j = 0; j < h; j++) {
      int y = k.y + j;
      memcpy(&tampon[j * k.w], &zemin[y / PARCA_H][(y % PARCA_H) * EKRAN_W + k.x], k.w * 2);
    }
    yildizlariCiz();
    kayanYildiziCiz();
    ayiCiz();
    kediyiCiz();
    tft.drawRGBBitmap(k.x, k.y, tampon, k.w, h);
    k.y += h;
    k.h -= h;
  }
}

Kutu birlestir(Kutu a, Kutu b) {
  int x0 = a.x < b.x ? a.x : b.x, y0 = a.y < b.y ? a.y : b.y;
  int x1 = a.x + a.w > b.x + b.w ? a.x + a.w : b.x + b.w;
  int y1 = a.y + a.h > b.y + b.h ? a.y + a.h : b.y + b.h;
  return {x0, y0, x1 - x0, y1 - y0};
}

// Her seyin o anki yerini hesaplar.
void guncelle(float t) {
  zaman = t;

  // Kedi suzulur, arada bir el sallar, goz kirpar
  kediX = KEDI_X + 5 * sinf(t * 0.5f) + 0.5f;
  kediY = KEDI_Y + 7 * sinf(t * 0.9f) + 0.5f;
  salla = sinf(t * 5.2f) * sinirla(sinf(t * 0.8f) * 2 + 1, 0, 1);
  bakis = 1.3f * sinf(t * 0.7f);
  nabiz = 1 + 0.14f * fmaxf(0, sinf(t * 4.2f));
  float kirp = fmodf(t, 3.7f);
  gozKapali = kirp < 0.18f || (kirp > 0.36f && kirp < 0.50f);
  for (int i = 0; i < 10; i++) {
    float k = i / 9.0f;
    float u = 11 + 34 * k, v = 30 + 8 * k - 24 * k * k + 6 * sinf(t * 2.1f - k * 3.2f) * k;
    kuyrukX[i] = yerX(u, v);
    kuyrukY[i] = yerY(u, v);
  }

  // Ay halkanin disinda dolanir
  float derin = sinf(t * 0.55f), u = cosf(t * 0.55f) * GEZEGEN_R * 2.5f, v = derin * GEZEGEN_R * 0.75f;
  ayX = GEZEGEN_X + u * kosHalka - v * sinHalka;
  ayY = GEZEGEN_Y + u * sinHalka + v * kosHalka;
  ayR = 6 + derin * 1.3f;
  ayOnde = derin >= 0;

  // Kayan yildiz
  int n = t / KAYAN_ARALIK;
  float g = (t - n * KAYAN_ARALIK) / 1.1f;                   // 0..1 arasi gorunur
  kayanVar = g < 1;
  uint32_t h = (n + 1) * 2654435761u;
  kayanYon = (h >> 28) & 1 ? 1 : -1;
  kayanX = 30 + (h >> 8) % 180 + (kayanYon < 0 ? 80 : 0) + kayanYon * 150 * g;
  kayanY = 6 + (h >> 18) % 26 + 58 * g;
  kayanParlak = sinf(g * 3.14159f);
}

Kutu kediKutusu()  { return {kediX - 38, kediY - 60, 93, 120}; }
Kutu ayKutusu()    { return {(int)ayX - 9, (int)ayY - 9, 20, 20}; }
Kutu kayanKutusu() { return {(int)(kayanX - (kayanYon > 0 ? 55 : 3)), (int)kayanY - 23, 59, 27}; }

void setup() {
  Serial.begin(115200);
  tft.begin();
  tft.setRotation(1);                                        // yatay: uzun kenar altta
  tft.fillScreen(0);
  kosHalka = cosf(-0.32f);                                   // halkanin egimi
  sinHalka = sinf(-0.32f);
  kosKedi = cosf(-0.08f);                                    // kedinin egimi
  sinKedi = sinf(-0.08f);
  zeminHazirla();
  kediHazirla();
  for (int i = 0; i < YILDIZ_SAYISI; i++) {
    do {
      yildiz[i].x = rasgeleF() * (EKRAN_W - 1);
      yildiz[i].y = rasgeleF() * (EKRAN_H - 1);
    } while (gezegenOrter(yildiz[i].x, yildiz[i].y));
    yildiz[i].buyuk = i % 7 == 0;
    yildiz[i].faz = rasgeleF() * 6.28f;
  }
  guncelle(millis() * 0.001f * HIZ);
  ciz({0, 0, EKRAN_W, EKRAN_H});
}

void loop() {
  static Kutu eskiKedi = kediKutusu(), eskiAy = ayKutusu(), eskiKayan = kayanKutusu();
  static bool kayanVardi = true;
  static int  sira = 0;
  uint32_t bas = millis();
  guncelle(bas * 0.001f * HIZ);

  ciz(birlestir(eskiKedi, kediKutusu()));
  ciz(birlestir(eskiAy, ayKutusu()));
  if (kayanVar) ciz(kayanVardi ? birlestir(eskiKayan, kayanKutusu()) : kayanKutusu());
  else if (kayanVardi) ciz(eskiKayan);
  for (int i = 0; i < 6; i++) {                              // yildizlar sirayla parlar
    Yildiz &y = yildiz[sira];
    int p = y.buyuk ? 3 : 0;
    ciz({y.x - p, y.y - p, 2 * p + 1, 2 * p + 1});
    sira = (sira + 1) % YILDIZ_SAYISI;
  }

  eskiKedi = kediKutusu();
  eskiAy = ayKutusu();
  eskiKayan = kayanKutusu();
  kayanVardi = kayanVar;
  int kalan = KARE_MS - (int)(millis() - bas);
  if (kalan > 0) delay(kalan);
}
