#include <Wire.h>
#include <U8g2lib.h>
#include <math.h>

#define PIN_X 34
#define PIN_Y 35
#define PIN_SW 25

#define INV_X false
#define INV_Y false

#define MAX_SPD 220.0f
#define MAX_PF 14
#define DZ 340

U8G2_SSD1306_128X64_NONAME_1_HW_I2C u8g2(U8G2_R0, U8X8_PIN_NONE);

enum RdSt { R_DRY, R_WRN, R_WET };
enum SkSt { S_DAY, S_DSK, S_NGT };

struct Puff {
  float x, y, vx, vy;
  int8_t lf;
};

Puff pfs[MAX_PF];

int midX = 2048;
int midY = 2048;

float carX = 0.0f;
float spd = 0.0f;
float dst = 0.0f;
float crv = 0.0f;
float tCrv = 0.0f;
float ang = 0.0f;
float skyOff = 0.0f;
float tx = 0.0f;
float ty = 0.0f;

float nxtSeg = 180.0f;
float nxtRd = 420.0f;
float nxtSky = 600.0f;

RdSt rdSt = R_DRY;
SkSt skSt = S_DAY;

bool drf = false;
bool swP = false;
bool offRd = false;

unsigned long swT = 0;
unsigned long prevMs = 0;
unsigned long scr = 0;
unsigned long cmb = 0;
unsigned long frm = 0;

void clipPx(int x, int y) {
  if (x >= 0 && x <= 127 && y >= 0 && y <= 63) {
    u8g2.drawPixel(x, y);
  }
}

void clipH(int x, int y, int w) {
  if (y < 0 || y > 63 || w <= 0) return;
  int x2 = x + w - 1;
  if (x < 0) x = 0;
  if (x2 > 127) x2 = 127;
  if (x2 >= x) u8g2.drawHLine(x, y, x2 - x + 1);
}

void calStick() {
  long sx = 0, sy = 0;
  for (int i = 0; i < 24; i++) {
    sx += analogRead(PIN_X);
    sy += analogRead(PIN_Y);
    delay(8);
  }
  midX = (int)(sx / 24);
  midY = (int)(sy / 24);
}

float normAxis(int raw, int mid, bool inv) {
  int d = raw - mid;
  if (abs(d) < DZ) return 0.0f;
  float v = (d > 0) ? (float)(d - DZ) / fmaxf(1.0f, (float)(4095 - mid - DZ))
                    : (float)(d + DZ) / fmaxf(1.0f, (float)(mid - DZ));
  if (v > 1.0f) v = 1.0f;
  if (v < -1.0f) v = -1.0f;
  return inv ? -v : v;
}

void readInput(unsigned long now) {
  tx = normAxis(analogRead(PIN_X), midX, INV_X);
  ty = normAxis(analogRead(PIN_Y), midY, !INV_Y);

  bool b = (digitalRead(PIN_SW) == LOW);
  if (b && !swP && (now - swT > 180)) {
    drf = !drf;
    swT = now;
    if (!drf && cmb > 0) {
      scr += cmb;
      cmb = 0;
    }
  }
  swP = b;
}

void updateWorld(float dt) {
  if (dst >= nxtSeg) {
    int r = random(0, 5);
    if (r == 0) tCrv = 0.0f;
    else if (r == 1) tCrv = 0.48f;
    else if (r == 2) tCrv = -0.48f;
    else if (r == 3) tCrv = 0.92f;
    else tCrv = -0.92f;
    nxtSeg = dst + (float)random(150, 320);
  }

  if (dst >= nxtRd) {
    rdSt = (RdSt)((rdSt + 1) % 3);
    nxtRd = dst + 450.0f;
  }

  if (dst >= nxtSky) {
    skSt = (SkSt)((skSt + 1) % 3);
    nxtSky = dst + 620.0f;
  }

  crv += (tCrv - crv) * fminf(dt * 1.45f, 1.0f);
}

void spawnPuff(float x, float y, float vx, float vy) {
  for (int i = 0; i < MAX_PF; i++) {
    if (pfs[i].lf <= 0) {
      pfs[i].x = x;
      pfs[i].y = y;
      pfs[i].vx = vx;
      pfs[i].vy = vy;
      pfs[i].lf = 10;
      return;
    }
  }
}

void updateCar(float dt) {
  if (ty > 0.0f) {
    spd += ty * 88.0f * dt;
  } else if (ty < 0.0f) {
    spd += ty * 140.0f * dt;
  } else {
    spd -= 7.0f * dt;
  }

  if (offRd && spd > 85.0f) {
    spd -= 45.0f * dt;
  }

  if (spd < 0.0f) spd = 0.0f;
  if (spd > MAX_SPD) spd = MAX_SPD;

  float sr = spd / MAX_SPD;
  float grip = (rdSt == R_WET) ? 1.28f : 1.0f;
  float steer = drf ? (1.42f * grip) : 1.05f;

  carX += tx * steer * (0.28f + sr * 0.92f) * dt;
  carX -= crv * sr * (drf ? 1.15f : 0.72f) * grip * dt;

  if (carX > 1.32f) carX = 1.32f;
  if (carX < -1.32f) carX = -1.32f;
  offRd = (fabsf(carX) > 1.02f);

  float tAng = 0.0f;
  if (spd > 15.0f) {
    tAng = drf ? (tx * 1.1f - crv * 0.35f) : (tx * 0.32f);
    if (tAng > 1.0f) tAng = 1.0f;
    if (tAng < -1.0f) tAng = -1.0f;
  }
  ang += (tAng - ang) * fminf(dt * (drf ? 7.5f : 10.0f), 1.0f);

  dst += spd * 0.28f * dt;
  skyOff += crv * spd * 0.16f * dt;

  if (drf && spd > 35.0f && fabsf(ang) > 0.28f && !offRd) {
    cmb += (unsigned long)((spd * 0.22f + fabsf(ang) * 28.0f) * dt);
  } else {
    if (cmb > 0) {
      scr += cmb;
      cmb = 0;
    }
    if (spd > 20.0f && !offRd) {
      scr += (unsigned long)(spd * 0.08f * dt);
    }
  }

  int cx = 64 + (int)(carX * 15.0f);
  if (((drf && spd > 28.0f && fabsf(ang) > 0.25f) || (offRd && spd > 18.0f)) && (frm & 1) == 0) {
    spawnPuff((float)(cx - 9), 58.0f, -ang * 14.0f - 6.0f, -10.0f - (float)random(0, 8));
    spawnPuff((float)(cx + 9), 58.0f, -ang * 14.0f + 6.0f, -10.0f - (float)random(0, 8));
  }

  for (int i = 0; i < MAX_PF; i++) {
    if (pfs[i].lf > 0) {
      pfs[i].x += pfs[i].vx * dt;
      pfs[i].y += pfs[i].vy * dt;
      pfs[i].lf--;
    }
  }
}

void drawSky() {
  static const uint8_t mh[8] = {2, 6, 3, 7, 2, 5, 4, 6};
  int so = ((int)skyOff % 128 + 128) % 128;

  for (int x = 0; x < 128; x++) {
    int wp = (x + so) & 127;
    int i0 = wp >> 4;
    int i1 = (i0 + 1) & 7;
    int t = wp & 15;
    int h = mh[i0] + ((mh[i1] - mh[i0]) * t) / 16;
    u8g2.drawPixel(x, 16 - h);
  }

  int sx = 96 - (int)(crv * 14.0f);
  if (skSt == S_NGT) {
    u8g2.drawDisc(sx, 10, 3);
    u8g2.setDrawColor(0);
    u8g2.drawDisc(sx + 2, 9, 3);
    u8g2.setDrawColor(1);
    for (int i = 0; i < 6; i++) {
      int stx = ((i * 23 + (so >> 1)) % 120) + 4;
      int sty = 3 + ((i * 5) % 6);
      if (((frm + i * 7) % 17) != 0) u8g2.drawPixel(stx, sty);
    }
  } else if (skSt == S_DSK) {
    u8g2.drawDisc(sx, 11, 3);
    clipH(sx - 6, 11, 2);
    clipH(sx + 5, 11, 2);
    clipH((20 - (so >> 1) + 128) % 120, 9, 10);
  } else {
    u8g2.drawCircle(sx, 10, 2);
    int c1 = (12 - (so >> 1) + 128) % 116;
    int c2 = (58 - (so >> 1) + 128) % 116;
    clipH(c1, 8, 9);
    clipH(c1 + 2, 7, 5);
    clipH(c2, 9, 11);
    clipH(c2 + 3, 8, 5);
  }

  if (rdSt == R_WET) {
    for (int i = 0; i < 10; i++) {
      int rx = (i * 19 + (int)(frm * 3)) & 127;
      int ry = (i * 7 + (int)(frm * 2)) % 15;
      clipPx(rx, ry);
      clipPx(rx - 1, ry + 1);
    }
  }

  u8g2.drawHLine(0, 16, 128);
}

void drawRoad() {
  for (int y = 17; y < 64; y++) {
    float p = (float)(y - 16) / 47.0f;
    float inv = 1.0f - p;
    float c = 64.0f - carX * (p * 26.0f + 2.0f) + crv * inv * inv * 42.0f;
    float rw = 4.0f + p * 54.0f;
    int lx = (int)(c - rw);
    int rx = (int)(c + rw);
    float z = 16.0f / (p + 0.08f) + dst;
    int b = ((int)(z * 0.45f)) & 1;

    int cw = 1 + (int)(p * 2.5f);
    if (b) {
      clipH(lx - cw, y, cw + 1);
      clipH(rx, y, cw + 1);
      if ((y & 3) == 0) {
        clipPx(lx - cw - 6, y);
        clipPx(rx + cw + 6, y);
      }
    } else {
      clipPx(lx, y);
      clipPx(rx, y);
      int mw = 1 + (int)(p * 1.5f);
      clipH((int)c - mw / 2, y, mw);
    }

    if (rdSt == R_WRN) {
      if (((y * 13 + (int)(z * 3.0f)) % 37) == 0) {
        int ox = lx + 3 + ((y * 11) % max(4, rx - lx - 6));
        clipPx(ox, y);
      }
    } else if (rdSt == R_WET) {
      if (((y * 17 + (int)(z * 2.0f)) % 31) == 0) {
        int ox = lx + 3 + ((y * 7) % max(4, rx - lx - 10));
        clipH(ox, y, 2 + (int)(p * 3));
      }
    }
  }
}

void drawCar() {
  int cx = 64 + (int)(carX * 15.0f);
  int cy = 58;
  int tl = (int)(ang * 5.0f);
  int jolt = (offRd && spd > 10.0f && (frm & 1)) ? -1 : 0;
  cy += jolt;

  if (drf && spd > 22.0f && fabsf(ang) > 0.22f) {
    for (int k = 1; k <= 4; k++) {
      int sy = cy + k;
      if (sy <= 63 && (((int)dst + k) & 1)) {
        clipH(cx - 10 - (int)(ang * k * 1.3f), sy, 2);
        clipH(cx + 8 - (int)(ang * k * 1.3f), sy, 2);
      }
    }
  }

  for (int i = 0; i < MAX_PF; i++) {
    if (pfs[i].lf > 0) {
      int px = (int)pfs[i].x;
      int py = (int)pfs[i].y;
      int r = (pfs[i].lf < 5) ? 2 : 1;
      if (px > r && px < 127 - r && py > 18 + r && py < 63 - r) {
        u8g2.drawCircle(px, py, r);
      }
    }
  }

  u8g2.setDrawColor(0);
  u8g2.drawBox(cx - 10, cy - 4, 20, 6);
  u8g2.drawBox(cx - 7 + tl / 2, cy - 9, 14, 5);
  u8g2.setDrawColor(1);

  u8g2.drawBox(cx - 11, cy - 1, 3, 4);
  u8g2.drawBox(cx + 8, cy - 1, 3, 4);
  u8g2.drawFrame(cx - 10, cy - 4, 20, 6);

  u8g2.drawLine(cx - 9, cy - 4, cx - 6 + tl, cy - 9);
  u8g2.drawLine(cx + 9, cy - 4, cx + 6 + tl, cy - 9);
  u8g2.drawHLine(cx - 6 + tl, cy - 9, 13);

  u8g2.drawHLine(cx - 11 + tl / 2, cy - 6, 23);

  int bh = (ty < -0.2f) ? 3 : 2;
  u8g2.drawBox(cx - 9, cy - 3, 4, bh);
  u8g2.drawBox(cx + 5, cy - 3, 4, bh);

  u8g2.drawPixel(cx - 2, cy + 1);
  u8g2.drawPixel(cx + 2, cy + 1);
}

void drawHud() {
  u8g2.setFont(u8g2_font_4x6_tr);

  u8g2.setCursor(1, 6);
  u8g2.print((int)spd);
  u8g2.print("K");

  if (drf) {
    u8g2.drawBox(36, 0, 15, 7);
    u8g2.setDrawColor(0);
    u8g2.setCursor(38, 6);
    u8g2.print("DRF");
    u8g2.setDrawColor(1);
  } else {
    u8g2.setCursor(38, 6);
    u8g2.print(rdSt == R_WET ? "WET" : (rdSt == R_WRN ? "WRN" : "DRY"));
  }

  if (cmb > 0) {
    u8g2.setCursor(58, 6);
    u8g2.print("+");
    u8g2.print(cmb);
  }

  u8g2.setCursor(92, 6);
  u8g2.print(scr);
}

void setup() {
  pinMode(PIN_SW, INPUT_PULLUP);
  u8g2.setBusClock(400000);
  u8g2.begin();
  calStick();
  randomSeed((uint32_t)analogRead(PIN_X) + millis());

  u8g2.firstPage();
  do {
    u8g2.setFont(u8g2_font_6x10_tr);
    u8g2.drawStr(36, 28, "DRIFT 32");
    u8g2.setFont(u8g2_font_4x6_tr);
    u8g2.drawStr(28, 42, "PUSH FWD TO DRIVE");
    u8g2.drawStr(28, 52, "CLICK FOR DRIFT");
  } while (u8g2.nextPage());

  delay(1200);
  prevMs = millis();
}

void loop() {
  unsigned long now = millis();
  float dt = (float)(now - prevMs) * 0.001f;
  prevMs = now;
  if (dt > 0.08f) dt = 0.08f;

  readInput(now);
  updateWorld(dt);
  updateCar(dt);

  u8g2.firstPage();
  do {
    drawSky();
    drawRoad();
    drawCar();
    drawHud();
  } while (u8g2.nextPage());

  frm++;
}