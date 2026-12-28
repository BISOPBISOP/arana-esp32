/*
 * 01_calibracion_pca9685.ino
 * Herramienta de diagnóstico y calibración para los 12 servos SG90 con ESP32 + PCA9685.
 *
 * Conexiones I2C (ESP32 -> PCA9685):
 *   GPIO 21 -> SDA
 *   GPIO 22 -> SCL
 *   3.3V    -> VCC
 *   GND     -> GND
 *   Fuente externa 5V 5A -> Borna V+ y GND de la PCA9685
 *
 * Librería necesaria: "Adafruit PWM Servo Driver Library"
 *
 * Comandos por Monitor Serie (115200 baudios):
 *   all 90      -> Pone los 12 servos (CH 0..11) a 90° (ideal para montar brazos)
 *   s <ch> <ang> -> Mueve el canal <ch> (0..11) al ángulo <ang> (10..170)
 *   scan        -> Prueba suave uno a uno los canales 0..11 (90 -> 70 -> 110 -> 90)
 *   off         -> Apaga señal PWM de todos los servos (para mover patas a mano)
 */

#include <Wire.h>
#include <Adafruit_PWMServoDriver.h>

Adafruit_PWMServoDriver pca = Adafruit_PWMServoDriver(0x40);

// Rango de pulsos típico para SG90 (microsegundos)
const int SERVO_MIN_US = 500;
const int SERVO_MAX_US = 2400;
const int NUM_SERVOS   = 12;

void setServoAngle(int ch, int angle) {
  if (ch < 0 || ch >= 16) return;
  angle = constrain(angle, 10, 170);
  int us = map(angle, 0, 180, SERVO_MIN_US, SERVO_MAX_US);
  pca.writeMicroseconds(ch, us);
}

void setAllServos(int angle) {
  for (int ch = 0; ch < NUM_SERVOS; ch++) {
    setServoAngle(ch, angle);
    delay(60); // Escalonado para evitar pico de corriente simultáneo
  }
}

void releaseAllServos() {
  for (int ch = 0; ch < 16; ch++) {
    pca.setPWM(ch, 0, 0);
  }
}

void printHelp() {
  Serial.println("\n=== Calibrador PCA9685 (12 servos SG90) ===");
  Serial.println("Comandos:");
  Serial.println("  all <ang>     -> Todos los servos (0..11) a <ang> (ej: all 90)");
  Serial.println("  s <ch> <ang>  -> Mover canal <ch> a <ang> (ej: s 0 110)");
  Serial.println("  scan          -> Probar cada canal 0..11 uno a uno");
  Serial.println("  off           -> Liberar servos (sin fuerza)");
}

void setup() {
  Serial.begin(115200);
  delay(400);

  Wire.begin(21, 22); // SDA=21, SCL=22
  pca.begin();
  pca.setOscillatorFrequency(27000000);
  pca.setPWMFreq(50);
  delay(100);

  printHelp();
  Serial.println("Centrando todos los servos a 90 grados...");
  setAllServos(90);
  Serial.println("Listo. Puedes atornillar los brazos de las patas a 90°.");
}

void loop() {
  if (!Serial.available()) return;

  String line = Serial.readStringUntil('\n');
  line.trim();
  if (line.length() == 0) return;

  if (line.equalsIgnoreCase("off")) {
    releaseAllServos();
    Serial.println("Servos liberados (PWM OFF).");
  } else if (line.equalsIgnoreCase("scan")) {
    Serial.println("Iniciando escaneo canal por canal...");
    for (int ch = 0; ch < NUM_SERVOS; ch++) {
      Serial.printf("Probando CH %d...\n", ch);
      setServoAngle(ch, 90);  delay(250);
      setServoAngle(ch, 70);  delay(300);
      setServoAngle(ch, 110); delay(300);
      setServoAngle(ch, 90);  delay(250);
    }
    Serial.println("Escaneo finalizado.");
  } else if (line.startsWith("all ") || line.startsWith("ALL ")) {
    int ang = line.substring(4).toInt();
    Serial.printf("Moviendo CH 0..11 a %d grados...\n", ang);
    setAllServos(ang);
  } else if (line.startsWith("s ") || line.startsWith("S ")) {
    int sp1 = line.indexOf(' ');
    int sp2 = line.indexOf(' ', sp1 + 1);
    if (sp2 > 0) {
      int ch  = line.substring(sp1 + 1, sp2).toInt();
      int ang = line.substring(sp2 + 1).toInt();
      setServoAngle(ch, ang);
      Serial.printf("CH %d -> %d grados\n", ch, ang);
    } else {
      Serial.println("Formato: s <canal> <angulo> (ej: s 3 85)");
    }
  } else {
    printHelp();
  }
}
