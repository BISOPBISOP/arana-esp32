/*
 * 02_arana_web_wifi.ino
 * Araña cuadrúpeda 12-DOF (geometría RegisHsu) portada a ESP32 + PCA9685
 * con servidor Web Wi-Fi integrado para control desde cualquier móvil.
 *
 * Conexión móvil:
 *   1. Conéctate a la red Wi-Fi: Arana-ESP32  (clave: 12345678)
 *   2. Abre el navegador en:     http://192.168.4.1
 *
 * Librerías necesarias:
 *   - Adafruit PWM Servo Driver Library
 *   - Core ESP32 (WiFi.h, WebServer.h, Wire.h vienen incluidos)
 */

#include <Arduino.h>
#include <Wire.h>
#include <WiFi.h>
#include <WebServer.h>
#include <Adafruit_PWMServoDriver.h>
#include <math.h>

// ===================== CONFIGURACIÓN WI-FI =====================
const char* AP_SSID = "Arana-ESP32";
const char* AP_PASS = "12345678";

WebServer server(80);
Adafruit_PWMServoDriver pca = Adafruit_PWMServoDriver(0x40);

// ===================== CONFIGURACIÓN SERVOS =====================
const int SERVO_MIN_US = 500;
const int SERVO_MAX_US = 2400;

// Canales PCA9685: [pata 0..3][0=femur/alpha, 1=tibia/beta, 2=coxa/gamma]
const int servo_channel[4][3] = {
  { 0,  1,  2 },  // Pata 1 (Leg 0 - Delantera derecha)
  { 3,  4,  5 },  // Pata 2 (Leg 1 - Trasera derecha)
  { 6,  7,  8 },  // Pata 3 (Leg 2 - Delantera izquierda)
  { 9, 10, 11 }   // Pata 4 (Leg 3 - Trasera izquierda)
};

// Offsets de calibración por servo (en grados, ajustar tras montar patas)
int servo_offset[4][3] = {
  { 0, 0, 0 },
  { 0, 0, 0 },
  { 0, 0, 0 },
  { 0, 0, 0 }
};

// ===================== GEOMETRÍA REGISHSU (mm) =====================
const float LENGTH_A    = 55.0f;  // Fémur
const float LENGTH_B    = 77.5f;  // Tibia
const float LENGTH_C    = 27.5f;  // Coxa
const float LENGTH_SIDE = 71.0f;  // Lado del cuerpo
const float Z_ABSOLUTE  = -28.0f;

const float Z_DEFAULT   = -50.0f;
const float Z_UP        = -30.0f;
const float Z_BOOT      = Z_ABSOLUTE;
const float X_DEFAULT   = 62.0f;
const float X_OFFSET    = 0.0f;
const float Y_START     = 0.0f;
const float Y_STEP      = 40.0f;

const float KEEP        = 255.0f;
const float PI_F        = 3.14159265f;

// Cálculos auxiliares para giro
const float TEMP_A      = sqrt(pow(2 * X_DEFAULT + LENGTH_SIDE, 2) + pow(Y_STEP, 2));
const float TEMP_B      = 2 * (Y_START + Y_STEP) + LENGTH_SIDE;
const float TEMP_C      = sqrt(pow(2 * X_DEFAULT + LENGTH_SIDE, 2) + pow(2 * Y_START + Y_STEP + LENGTH_SIDE, 2));
const float TEMP_ALPHA  = acos((pow(TEMP_A, 2) + pow(TEMP_B, 2) - pow(TEMP_C, 2)) / (2 * TEMP_A * TEMP_B));
const float TURN_X1     = (TEMP_A - LENGTH_SIDE) / 2.0f;
const float TURN_Y1     = Y_START + Y_STEP / 2.0f;
const float TURN_X0     = TURN_X1 - TEMP_B * cos(TEMP_ALPHA);
const float TURN_Y0     = TEMP_B * sin(TEMP_ALPHA) - TURN_Y1 - LENGTH_SIDE;

// ===================== ESTADO DE MOVIMIENTO =====================
volatile float site_now[4][3];
volatile float site_expect[4][3];
float temp_speed[4][3];
float move_speed        = 4.0f;
float speed_multiple    = 1.0f;

const float SPOT_TURN_SPEED = 4.0f;
const float LEG_MOVE_SPEED  = 8.0f;
const float BODY_MOVE_SPEED = 3.0f;
const float STAND_SEAT_SPEED = 1.5f;

String pendingAction    = "";
bool   calibrationMode  = false;

// ===================== CONTROL DE SERVOS & IK =====================
void writeServoDeg(int leg, int joint, float deg) {
  int ch = servo_channel[leg][joint];
  float adjusted = constrain(deg + servo_offset[leg][joint], 10.0f, 170.0f);
  int us = (int)(SERVO_MIN_US + (adjusted / 180.0f) * (SERVO_MAX_US - SERVO_MIN_US));
  pca.writeMicroseconds(ch, us);
}

void cartesian_to_polar(volatile float &alpha, volatile float &beta, volatile float &gamma,
                        volatile float x, volatile float y, volatile float z) {
  float w = (x >= 0 ? 1.0f : -1.0f) * sqrt(x * x + y * y);
  float v = w - LENGTH_C;
  float dist = sqrt(v * v + z * z);
  if (dist < 1.0f) dist = 1.0f;

  float cosAlpha = constrain((LENGTH_A * LENGTH_A - LENGTH_B * LENGTH_B + v * v + z * z) / (2.0f * LENGTH_A * dist), -1.0f, 1.0f);
  float cosBeta  = constrain((LENGTH_A * LENGTH_A + LENGTH_B * LENGTH_B - v * v - z * z) / (2.0f * LENGTH_A * LENGTH_B), -1.0f, 1.0f);

  alpha = (atan2(z, v) + acos(cosAlpha)) * 180.0f / PI_F;
  beta  = acos(cosBeta) * 180.0f / PI_F;
  gamma = ((w >= 0) ? atan2(y, x) : atan2(-y, -x)) * 180.0f / PI_F;
}

void polar_to_servo(int leg, float alpha, float beta, float gamma) {
  if (leg == 0 || leg == 3) {
    alpha = 90.0f - alpha;
    gamma = gamma + 90.0f;
  } else {
    alpha = alpha + 90.0f;
    beta  = 180.0f - beta;
    gamma = 90.0f - gamma;
  }
  writeServoDeg(leg, 0, alpha);
  writeServoDeg(leg, 1, beta);
  writeServoDeg(leg, 2, gamma);
}

void set_site(int leg, float x, float y, float z) {
  float lx = (x != KEEP) ? (x - site_now[leg][0]) : 0.0f;
  float ly = (y != KEEP) ? (y - site_now[leg][1]) : 0.0f;
  float lz = (z != KEEP) ? (z - site_now[leg][2]) : 0.0f;

  float length = sqrt(lx * lx + ly * ly + lz * lz);
  if (length < 0.001f) length = 0.001f;

  temp_speed[leg][0] = lx / length * move_speed * speed_multiple;
  temp_speed[leg][1] = ly / length * move_speed * speed_multiple;
  temp_speed[leg][2] = lz / length * move_speed * speed_multiple;

  if (x != KEEP) site_expect[leg][0] = x;
  if (y != KEEP) site_expect[leg][1] = y;
  if (z != KEEP) site_expect[leg][2] = z;
}

void wait_reach(int leg) {
  while (true) {
    if (fabs(site_now[leg][0] - site_expect[leg][0]) < 0.1f &&
        fabs(site_now[leg][1] - site_expect[leg][1]) < 0.1f &&
        fabs(site_now[leg][2] - site_expect[leg][2]) < 0.1f) {
      break;
    }
    server.handleClient();
    vTaskDelay(pdMS_TO_TICKS(5));
  }
}

void wait_all_reach() {
  for (int i = 0; i < 4; i++) wait_reach(i);
}

// Tarea FreeRTOS a 50 Hz (sustituye a FlexiTimer2 del Arduino original)
void servoUpdateTask(void* param) {
  while (true) {
    if (!calibrationMode) {
      volatile float alpha, beta, gamma;
      for (int i = 0; i < 4; i++) {
        for (int j = 0; j < 3; j++) {
          if (fabs(site_now[i][j] - site_expect[i][j]) >= fabs(temp_speed[i][j])) {
            site_now[i][j] += temp_speed[i][j];
          } else {
            site_now[i][j] = site_expect[i][j];
          }
        }
        cartesian_to_polar(alpha, beta, gamma, site_now[i][0], site_now[i][1], site_now[i][2]);
        polar_to_servo(i, alpha, beta, gamma);
      }
    }
    vTaskDelay(pdMS_TO_TICKS(20));
  }
}

// ===================== MOVIMIENTOS Y GESTOS =====================
void sit() {
  calibrationMode = false;
  move_speed = STAND_SEAT_SPEED;
  for (int leg = 0; leg < 4; leg++) set_site(leg, KEEP, KEEP, Z_BOOT);
  wait_all_reach();
}

void stand() {
  calibrationMode = false;
  move_speed = STAND_SEAT_SPEED;
  for (int leg = 0; leg < 4; leg++) set_site(leg, KEEP, KEEP, Z_DEFAULT);
  wait_all_reach();
}

void step_forward(unsigned int steps) {
  calibrationMode = false;
  move_speed = LEG_MOVE_SPEED;
  while (steps-- > 0) {
    if (site_now[2][1] == Y_START) {
      set_site(2, X_DEFAULT + X_OFFSET, Y_START, Z_UP);               wait_all_reach();
      set_site(2, X_DEFAULT + X_OFFSET, Y_START + 2 * Y_STEP, Z_UP);  wait_all_reach();
      set_site(2, X_DEFAULT + X_OFFSET, Y_START + 2 * Y_STEP, Z_DEFAULT); wait_all_reach();

      move_speed = BODY_MOVE_SPEED;
      set_site(0, X_DEFAULT + X_OFFSET, Y_START, Z_DEFAULT);
      set_site(1, X_DEFAULT + X_OFFSET, Y_START + 2 * Y_STEP, Z_DEFAULT);
      set_site(2, X_DEFAULT - X_OFFSET, Y_START + Y_STEP, Z_DEFAULT);
      set_site(3, X_DEFAULT - X_OFFSET, Y_START + Y_STEP, Z_DEFAULT);
      wait_all_reach();

      move_speed = LEG_MOVE_SPEED;
      set_site(1, X_DEFAULT + X_OFFSET, Y_START + 2 * Y_STEP, Z_UP);  wait_all_reach();
      set_site(1, X_DEFAULT + X_OFFSET, Y_START, Z_UP);               wait_all_reach();
      set_site(1, X_DEFAULT + X_OFFSET, Y_START, Z_DEFAULT);          wait_all_reach();
    } else {
      set_site(0, X_DEFAULT + X_OFFSET, Y_START, Z_UP);               wait_all_reach();
      set_site(0, X_DEFAULT + X_OFFSET, Y_START + 2 * Y_STEP, Z_UP);  wait_all_reach();
      set_site(0, X_DEFAULT + X_OFFSET, Y_START + 2 * Y_STEP, Z_DEFAULT); wait_all_reach();

      move_speed = BODY_MOVE_SPEED;
      set_site(0, X_DEFAULT - X_OFFSET, Y_START + Y_STEP, Z_DEFAULT);
      set_site(1, X_DEFAULT - X_OFFSET, Y_START + Y_STEP, Z_DEFAULT);
      set_site(2, X_DEFAULT + X_OFFSET, Y_START, Z_DEFAULT);
      set_site(3, X_DEFAULT + X_OFFSET, Y_START + 2 * Y_STEP, Z_DEFAULT);
      wait_all_reach();

      move_speed = LEG_MOVE_SPEED;
      set_site(3, X_DEFAULT + X_OFFSET, Y_START + 2 * Y_STEP, Z_UP);  wait_all_reach();
      set_site(3, X_DEFAULT + X_OFFSET, Y_START, Z_UP);               wait_all_reach();
      set_site(3, X_DEFAULT + X_OFFSET, Y_START, Z_DEFAULT);          wait_all_reach();
    }
  }
}

void step_back(unsigned int steps) {
  calibrationMode = false;
  move_speed = LEG_MOVE_SPEED;
  while (steps-- > 0) {
    if (site_now[3][1] == Y_START) {
      set_site(3, X_DEFAULT + X_OFFSET, Y_START, Z_UP);               wait_all_reach();
      set_site(3, X_DEFAULT + X_OFFSET, Y_START + 2 * Y_STEP, Z_UP);  wait_all_reach();
      set_site(3, X_DEFAULT + X_OFFSET, Y_START + 2 * Y_STEP, Z_DEFAULT); wait_all_reach();

      move_speed = BODY_MOVE_SPEED;
      set_site(0, X_DEFAULT + X_OFFSET, Y_START + 2 * Y_STEP, Z_DEFAULT);
      set_site(1, X_DEFAULT + X_OFFSET, Y_START, Z_DEFAULT);
      set_site(2, X_DEFAULT - X_OFFSET, Y_START + Y_STEP, Z_DEFAULT);
      set_site(3, X_DEFAULT - X_OFFSET, Y_START + Y_STEP, Z_DEFAULT);
      wait_all_reach();

      move_speed = LEG_MOVE_SPEED;
      set_site(0, X_DEFAULT + X_OFFSET, Y_START + 2 * Y_STEP, Z_UP);  wait_all_reach();
      set_site(0, X_DEFAULT + X_OFFSET, Y_START, Z_UP);               wait_all_reach();
      set_site(0, X_DEFAULT + X_OFFSET, Y_START, Z_DEFAULT);          wait_all_reach();
    } else {
      set_site(1, X_DEFAULT + X_OFFSET, Y_START, Z_UP);               wait_all_reach();
      set_site(1, X_DEFAULT + X_OFFSET, Y_START + 2 * Y_STEP, Z_UP);  wait_all_reach();
      set_site(1, X_DEFAULT + X_OFFSET, Y_START + 2 * Y_STEP, Z_DEFAULT); wait_all_reach();

      move_speed = BODY_MOVE_SPEED;
      set_site(0, X_DEFAULT - X_OFFSET, Y_START + Y_STEP, Z_DEFAULT);
      set_site(1, X_DEFAULT - X_OFFSET, Y_START + Y_STEP, Z_DEFAULT);
      set_site(2, X_DEFAULT + X_OFFSET, Y_START + 2 * Y_STEP, Z_DEFAULT);
      set_site(3, X_DEFAULT + X_OFFSET, Y_START, Z_DEFAULT);
      wait_all_reach();

      move_speed = LEG_MOVE_SPEED;
      set_site(2, X_DEFAULT + X_OFFSET, Y_START + 2 * Y_STEP, Z_UP);  wait_all_reach();
      set_site(2, X_DEFAULT + X_OFFSET, Y_START, Z_UP);               wait_all_reach();
      set_site(2, X_DEFAULT + X_OFFSET, Y_START, Z_DEFAULT);          wait_all_reach();
    }
  }
}

void turn_left(unsigned int steps) {
  calibrationMode = false;
  move_speed = SPOT_TURN_SPEED;
  while (steps-- > 0) {
    if (site_now[3][1] == Y_START) {
      set_site(3, X_DEFAULT + X_OFFSET, Y_START, Z_UP); wait_all_reach();
      set_site(0, TURN_X1 - X_OFFSET, TURN_Y1, Z_DEFAULT);
      set_site(1, TURN_X0 - X_OFFSET, TURN_Y0, Z_DEFAULT);
      set_site(2, TURN_X1 + X_OFFSET, TURN_Y1, Z_DEFAULT);
      set_site(3, TURN_X0 + X_OFFSET, TURN_Y0, Z_UP);   wait_all_reach();
      set_site(3, TURN_X0 + X_OFFSET, TURN_Y0, Z_DEFAULT); wait_all_reach();

      set_site(0, TURN_X1 + X_OFFSET, TURN_Y1, Z_DEFAULT);
      set_site(1, TURN_X0 + X_OFFSET, TURN_Y0, Z_DEFAULT);
      set_site(2, TURN_X1 - X_OFFSET, TURN_Y1, Z_DEFAULT);
      set_site(3, TURN_X0 - X_OFFSET, TURN_Y0, Z_DEFAULT); wait_all_reach();

      set_site(1, TURN_X0 + X_OFFSET, TURN_Y0, Z_UP);   wait_all_reach();
      set_site(0, X_DEFAULT + X_OFFSET, Y_START, Z_DEFAULT);
      set_site(1, X_DEFAULT + X_OFFSET, Y_START, Z_UP);
      set_site(2, X_DEFAULT - X_OFFSET, Y_START + Y_STEP, Z_DEFAULT);
      set_site(3, X_DEFAULT - X_OFFSET, Y_START + Y_STEP, Z_DEFAULT); wait_all_reach();
      set_site(1, X_DEFAULT + X_OFFSET, Y_START, Z_DEFAULT); wait_all_reach();
    } else {
      set_site(0, X_DEFAULT + X_OFFSET, Y_START, Z_UP); wait_all_reach();
      set_site(0, TURN_X0 + X_OFFSET, TURN_Y0, Z_UP);
      set_site(1, TURN_X1 + X_OFFSET, TURN_Y1, Z_DEFAULT);
      set_site(2, TURN_X0 - X_OFFSET, TURN_Y0, Z_DEFAULT);
      set_site(3, TURN_X1 - X_OFFSET, TURN_Y1, Z_DEFAULT); wait_all_reach();
      set_site(0, TURN_X0 + X_OFFSET, TURN_Y0, Z_DEFAULT); wait_all_reach();

      set_site(0, TURN_X0 - X_OFFSET, TURN_Y0, Z_DEFAULT);
      set_site(1, TURN_X1 - X_OFFSET, TURN_Y1, Z_DEFAULT);
      set_site(2, TURN_X0 + X_OFFSET, TURN_Y0, Z_DEFAULT);
      set_site(3, TURN_X1 + X_OFFSET, TURN_Y1, Z_DEFAULT); wait_all_reach();

      set_site(2, TURN_X0 + X_OFFSET, TURN_Y0, Z_UP);   wait_all_reach();
      set_site(0, X_DEFAULT - X_OFFSET, Y_START + Y_STEP, Z_DEFAULT);
      set_site(1, X_DEFAULT - X_OFFSET, Y_START + Y_STEP, Z_DEFAULT);
      set_site(2, X_DEFAULT + X_OFFSET, Y_START, Z_UP);
      set_site(3, X_DEFAULT + X_OFFSET, Y_START, Z_DEFAULT); wait_all_reach();
      set_site(2, X_DEFAULT + X_OFFSET, Y_START, Z_DEFAULT); wait_all_reach();
    }
  }
}

void turn_right(unsigned int steps) {
  calibrationMode = false;
  move_speed = SPOT_TURN_SPEED;
  while (steps-- > 0) {
    if (site_now[2][1] == Y_START) {
      set_site(2, X_DEFAULT + X_OFFSET, Y_START, Z_UP); wait_all_reach();
      set_site(0, TURN_X0 - X_OFFSET, TURN_Y0, Z_DEFAULT);
      set_site(1, TURN_X1 - X_OFFSET, TURN_Y1, Z_DEFAULT);
      set_site(2, TURN_X0 + X_OFFSET, TURN_Y0, Z_UP);
      set_site(3, TURN_X1 + X_OFFSET, TURN_Y1, Z_DEFAULT); wait_all_reach();
      set_site(2, TURN_X0 + X_OFFSET, TURN_Y0, Z_DEFAULT); wait_all_reach();

      set_site(0, TURN_X0 + X_OFFSET, TURN_Y0, Z_DEFAULT);
      set_site(1, TURN_X1 + X_OFFSET, TURN_Y1, Z_DEFAULT);
      set_site(2, TURN_X0 - X_OFFSET, TURN_Y0, Z_DEFAULT);
      set_site(3, TURN_X1 - X_OFFSET, TURN_Y1, Z_DEFAULT); wait_all_reach();

      set_site(0, TURN_X0 + X_OFFSET, TURN_Y0, Z_UP);   wait_all_reach();
      set_site(0, X_DEFAULT + X_OFFSET, Y_START, Z_UP);
      set_site(1, X_DEFAULT + X_OFFSET, Y_START, Z_DEFAULT);
      set_site(2, X_DEFAULT - X_OFFSET, Y_START + Y_STEP, Z_DEFAULT);
      set_site(3, X_DEFAULT - X_OFFSET, Y_START + Y_STEP, Z_DEFAULT); wait_all_reach();
      set_site(0, X_DEFAULT + X_OFFSET, Y_START, Z_DEFAULT); wait_all_reach();
    } else {
      set_site(1, X_DEFAULT + X_OFFSET, Y_START, Z_UP); wait_all_reach();
      set_site(0, TURN_X1 + X_OFFSET, TURN_Y1, Z_DEFAULT);
      set_site(1, TURN_X0 + X_OFFSET, TURN_Y0, Z_UP);
      set_site(2, TURN_X1 - X_OFFSET, TURN_Y1, Z_DEFAULT);
      set_site(3, TURN_X0 - X_OFFSET, TURN_Y0, Z_DEFAULT); wait_all_reach();
      set_site(1, TURN_X0 + X_OFFSET, TURN_Y0, Z_DEFAULT); wait_all_reach();

      set_site(0, TURN_X1 - X_OFFSET, TURN_Y1, Z_DEFAULT);
      set_site(1, TURN_X0 - X_OFFSET, TURN_Y0, Z_DEFAULT);
      set_site(2, TURN_X1 + X_OFFSET, TURN_Y1, Z_DEFAULT);
      set_site(3, TURN_X0 + X_OFFSET, TURN_Y0, Z_DEFAULT); wait_all_reach();

      set_site(3, TURN_X0 + X_OFFSET, TURN_Y0, Z_UP);   wait_all_reach();
      set_site(0, X_DEFAULT - X_OFFSET, Y_START + Y_STEP, Z_DEFAULT);
      set_site(1, X_DEFAULT - X_OFFSET, Y_START + Y_STEP, Z_DEFAULT);
      set_site(2, X_DEFAULT + X_OFFSET, Y_START, Z_DEFAULT);
      set_site(3, X_DEFAULT + X_OFFSET, Y_START, Z_UP); wait_all_reach();
      set_site(3, X_DEFAULT + X_OFFSET, Y_START, Z_DEFAULT); wait_all_reach();
    }
  }
}

void hand_wave(int cycles) {
  calibrationMode = false;
  stand();
  float x0 = site_now[0][0], y0 = site_now[0][1], z0 = site_now[0][2];
  move_speed = 4.0f;
  for (int i = 0; i < cycles; i++) {
    set_site(0, TURN_X1, TURN_Y1, 45.0f);  wait_all_reach();
    set_site(0, TURN_X0, TURN_Y0, 45.0f);  wait_all_reach();
  }
  set_site(0, x0, y0, z0);
  wait_all_reach();
}

void pushups(int cycles) {
  calibrationMode = false;
  move_speed = 2.5f;
  for (int i = 0; i < cycles; i++) {
    for (int l = 0; l < 4; l++) set_site(l, KEEP, KEEP, -25.0f);
    wait_all_reach();
    for (int l = 0; l < 4; l++) set_site(l, KEEP, KEEP, -62.0f);
    wait_all_reach();
  }
  stand();
}

void center_all_90() {
  calibrationMode = true;
  for (int l = 0; l < 4; l++) {
    for (int j = 0; j < 3; j++) {
      writeServoDeg(l, j, 90.0f);
      delay(40);
    }
  }
}

// ===================== INTERFAZ WEB MÓVIL =====================
const char HTML_PAGE[] PROGMEM = R"rawliteral(
<!DOCTYPE html><html lang="es"><head>
<meta charset="UTF-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Araña ESP32</title>
<style>
  body{font-family:system-ui,sans-serif;background:#111827;color:#f9fafb;text-align:center;margin:0;padding:18px}
  h1{font-size:1.5rem;margin-bottom:6px}
  p{color:#9ca3af;margin-top:0;font-size:.9rem}
  .grid{display:grid;grid-template-columns:repeat(3,1fr);gap:10px;max-width:340px;margin:18px auto}
  .extras{display:grid;grid-template-columns:repeat(2,1fr);gap:10px;max-width:340px;margin:16px auto}
  button{padding:16px 10px;font-size:1rem;font-weight:600;border:none;border-radius:12px;background:#2563eb;color:#fff;cursor:pointer;touch-action:manipulation}
  button:active{transform:scale(.96);background:#1d4ed8}
  .alt{background:#059669}.warn{background:#d97706}.ghost{visibility:hidden}
  #st{margin-top:12px;color:#34d399;font-size:.95rem;min-height:1.4em}
</style></head><body>
<h1>Araña Cuadrúpeda ESP32</h1>
<p>Control Wi-Fi directo (PCA9685 · 12 servos)</p>
<div class="grid">
  <button class="ghost"></button>
  <button onclick="cmd('fwd')">▲ Avanzar</button>
  <button class="ghost"></button>
  <button onclick="cmd('left')">◀ Izquierda</button>
  <button class="alt" onclick="cmd('stand')">● Pie</button>
  <button onclick="cmd('right')">Derecha ▶</button>
  <button class="ghost"></button>
  <button onclick="cmd('back')">▼ Atrás</button>
  <button class="ghost"></button>
</div>
<div class="extras">
  <button class="alt" onclick="cmd('sit')">Sentarse</button>
  <button class="alt" onclick="cmd('wave')">Saludar</button>
  <button class="alt" onclick="cmd('pushup')">Flexiones</button>
  <button class="warn" onclick="cmd('cal90')">Calibrar 90°</button>
</div>
<div id="st">Listo</div>
<script>
async function cmd(a){
  document.getElementById('st').textContent='Ejecutando: '+a+'...';
  try{
    const r=await fetch('/cmd?a='+a);
    document.getElementById('st').textContent=await r.text();
  }catch(e){document.getElementById('st').textContent='Error de conexión';}
}
</script></body></html>
)rawliteral";

void handleRoot() { server.send_P(200, "text/html", HTML_PAGE); }

void handleCmd() {
  if (!server.hasArg("a")) {
    server.send(400, "text/plain", "Falta parametro 'a'");
    return;
  }
  pendingAction = server.arg("a");
  server.send(200, "text/plain", "OK: " + pendingAction);
}

// ===================== SETUP & LOOP =====================
void setup() {
  Serial.begin(115200);
  delay(400);
  Serial.println("\n=== Arranque Arana ESP32 + PCA9685 ===");

  Wire.begin(21, 22);
  pca.begin();
  pca.setOscillatorFrequency(27000000);
  pca.setPWMFreq(50);

  // Posición inicial segura (sentada)
  set_site(0, X_DEFAULT - X_OFFSET, Y_START + Y_STEP, Z_BOOT);
  set_site(1, X_DEFAULT - X_OFFSET, Y_START + Y_STEP, Z_BOOT);
  set_site(2, X_DEFAULT + X_OFFSET, Y_START, Z_BOOT);
  set_site(3, X_DEFAULT + X_OFFSET, Y_START, Z_BOOT);
  for (int i = 0; i < 4; i++) {
    for (int j = 0; j < 3; j++) site_now[i][j] = site_expect[i][j];
  }

  // Tarea FreeRTOS para interpolación suave de servos a 50 Hz
  xTaskCreatePinnedToCore(servoUpdateTask, "ServoIK", 4096, NULL, 2, NULL, 1);

  // Punto de acceso Wi-Fi
  WiFi.softAP(AP_SSID, AP_PASS);
  Serial.print("Wi-Fi AP activo. IP: ");
  Serial.println(WiFi.softAPIP());

  server.on("/", handleRoot);
  server.on("/cmd", handleCmd);
  server.begin();
  Serial.println("Servidor web iniciado en http://192.168.4.1");

  delay(800);
  stand();
}

void loop() {
  server.handleClient();

  if (pendingAction.length() > 0) {
    String act = pendingAction;
    pendingAction = "";
    Serial.println("Accion: " + act);

    if      (act == "fwd")    step_forward(2);
    else if (act == "back")   step_back(2);
    else if (act == "left")   turn_left(2);
    else if (act == "right")  turn_right(2);
    else if (act == "stand")  stand();
    else if (act == "sit")    sit();
    else if (act == "wave")   hand_wave(3);
    else if (act == "pushup") pushups(3);
    else if (act == "cal90")  center_all_90();
  }
  delay(10);
}
