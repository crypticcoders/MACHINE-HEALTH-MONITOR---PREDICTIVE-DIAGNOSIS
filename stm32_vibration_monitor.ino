#include <Wire.h>
#include <IWatchdog.h>

#define MPU_ADDR 0x68
#define LED_PIN PB14
#define ENA PA8
#define IN1 PB12
#define IN2 PB13

const float SCALE_4G = 8192.0;

float stop_thr = 0.03;
float mod_thr = 0.21;
float sev_thr = 0.38;

void led_set(bool on) {
  digitalWrite(LED_PIN, on ? HIGH : LOW);
}

void delay_wdg(int ms) {
  while (ms > 0) {
    IWatchdog.reload();
    delay(10);
    ms -= 10;
  }
}

void blink_led(int count, int ms) {
  for (int i = 0; i < count; i++) {
    led_set(true);
    delay_wdg(ms);
    led_set(false);
    delay_wdg(ms);
  }
}

void mpu_write(uint8_t reg, uint8_t val) {
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(reg);
  Wire.write(val);
  Wire.endTransmission();
}

void mpu_init() {
  mpu_write(0x6B, 0x00); // wake up mpu6050
  mpu_write(0x1C, 0x08); // +-4g range
  mpu_write(0x1A, 0x00);
  mpu_write(0x19, 0x00);
}

bool read_accel(float &ax, float &ay, float &az) {
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(0x3B);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom(MPU_ADDR, 6) != 6) return false;

  int16_t rx = (Wire.read() << 8) | Wire.read();
  int16_t ry = (Wire.read() << 8) | Wire.read();
  int16_t rz = (Wire.read() << 8) | Wire.read();

  ax = rx / SCALE_4G;
  ay = ry / SCALE_4G;
  az = rz / SCALE_4G;
  return true;
}

float get_rms(int samples) {
  float sx = 0, sy = 0, sz = 0;
  float qx = 0, qy = 0, qz = 0;
  int ok = 0;

  for (int i = 0; i < samples; i++) {
    IWatchdog.reload();
    float ax, ay, az;
    if (read_accel(ax, ay, az)) {
      sx += ax; sy += ay; sz += az;
      qx += ax * ax; qy += ay * ay; qz += az * az;
      ok++;
    }
    delay(2);
  }

  if (ok < samples / 2) return -1;

  // subtract mean squared to remove gravity offset
  float vx = (qx / ok) - (sx / ok) * (sx / ok);
  float vy = (qy / ok) - (sy / ok) * (sy / ok);
  float vz = (qz / ok) - (sz / ok) * (sz / ok);

  if (vx < 0) vx = 0;
  if (vy < 0) vy = 0;
  if (vz < 0) vz = 0;

  return sqrt(vx + vy + vz);
}

void setup() {
  Serial.begin(115200);
  pinMode(LED_PIN, OUTPUT);
  pinMode(ENA, OUTPUT);
  pinMode(IN1, OUTPUT);
  pinMode(IN2, OUTPUT);

  led_set(false);
  digitalWrite(ENA, LOW);
  digitalWrite(IN1, LOW);
  digitalWrite(IN2, LOW);

  IWatchdog.begin(4000000);
  blink_led(3, 250);

  Wire.begin();
  Wire.setClock(100000);
  mpu_init();
  delay_wdg(1000);

  // turn motor on for initial calibration
  digitalWrite(IN1, HIGH);
  digitalWrite(IN2, LOW);
  digitalWrite(ENA, HIGH);
  delay_wdg(3000);

  float sum = 0;
  int cnt = 0;
  for (int i = 0; i < 12; i++) {
    float r = get_rms(64);
    if (r >= 0) {
      sum += r;
      cnt++;
    }
  }
  delay_wdg(1000);

  if (cnt == 0) {
    Serial.println("MPU read failed");
    blink_led(4, 1000);
  } else {
    float ref = sum / cnt;
    stop_thr = ref * 0.35;
    mod_thr  = ref * 1.40;
    sev_thr  = ref * 2.20;

    Serial.print("Baseline RMS: ");
    Serial.println(ref, 4);
    Serial.print("Mod thr: ");
    Serial.print(mod_thr, 4);
    Serial.print(" | Sev thr: ");
    Serial.println(sev_thr, 4);

    int blinks = (int)(ref * 100.0 + 0.5);
    if (blinks < 1) blinks = 1;
    if (blinks > 30) blinks = 30;
    blink_led(blinks, 150);
  }

  delay_wdg(1500);
}

void loop() {
  static float avg_rms = 0;
  static int cnt = 0;
  static bool state = false;

  float r = get_rms(64);
  if (r < 0) {
    Serial.println("I2C error, resetting bus");
    blink_led(2, 100);
    Wire.end();
    Wire.begin();
    Wire.setClock(100000);
    mpu_init();
    return;
  }

  avg_rms = 0.5 * avg_rms + 0.5 * r;

  Serial.print("RMS: ");
  Serial.print(avg_rms, 4);

  if (avg_rms < stop_thr) {
    Serial.println(" | STOPPED");
    led_set(++cnt >= 13);
    if (cnt >= 14) cnt = 0;
  } else if (avg_rms >= sev_thr) {
    Serial.println(" | SEVERE");
    led_set(true);
  } else if (avg_rms >= mod_thr) {
    Serial.println(" | MODERATE");
    state = !state;
    led_set(state);
  } else {
    Serial.println(" | HEALTHY");
    if (++cnt >= 3) {
      cnt = 0;
      state = !state;
      led_set(state);
    }
  }
}
