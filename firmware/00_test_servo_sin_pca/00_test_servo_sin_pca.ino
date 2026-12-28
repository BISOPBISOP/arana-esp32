/*
 * 00_test_servo_sin_pca.ino
 * Prueba rápida en mesa con 1 servo SG90 conectado directo al ESP32 / ACEBOTT Shield
 * (mientras llega la placa PCA9685).
 *
 * IMPORTANTE:
 * - Conectar SOLO 1 o 2 servos sin carga si alimentas por USB.
 * - Librería necesaria: "ESP32Servo" (Kevin Harrington) desde el Gestor de Librerías.
 */

#include <ESP32Servo.h>

// Cambia este pin al pin donde conectes el servo en tu ACEBOTT ESP32 Max / Shield
const int SERVO_PIN = 18;

Servo testServo;

void setup() {
  Serial.begin(115200);
  delay(500);
  Serial.println("\n=== Test rapido de servo SG90 (sin PCA9685) ===");
  Serial.println("Envia un angulo por Monitor Serie (0 a 180) o 't' para barrido.");

  testServo.setPeriodHertz(50);
  testServo.attach(SERVO_PIN, 500, 2400);
  testServo.write(90); // Posicion central segura
  Serial.println("Servo posicionado a 90 grados.");
}

void loop() {
  if (Serial.available()) {
    String cmd = Serial.readStringUntil('\n');
    cmd.trim();

    if (cmd.equalsIgnoreCase("t")) {
      Serial.println("Barrido: 90 -> 45 -> 135 -> 90");
      testServo.write(45);
      delay(600);
      testServo.write(135);
      delay(600);
      testServo.write(90);
      delay(600);
      Serial.println("Fin de barrido.");
    } else {
      int ang = cmd.toInt();
      if (ang >= 0 && ang <= 180) {
        testServo.write(ang);
        Serial.printf("Servo -> %d grados\n", ang);
      } else {
        Serial.println("Introduce un numero entre 0 y 180, o 't'.");
      }
    }
  }
}
