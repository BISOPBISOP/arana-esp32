# Qué han hecho otros con esta araña (RegisHsu) y cómo añadirlo a la nuestra

El chasis 3D de nuestro PDF es el diseño de **Regis Hsu** (*Thingiverse 1009659* / *Instructables DIY Spider Robot*), uno de los cuadrúpedos DIY más populares del mundo. Muchísima gente ya lo ha modernizado con **ESP32 + PCA9685**, añadiendo mejoras muy vistosas.

---

## 1. Proyectos de referencia en GitHub

| Proyecto | Qué usa | Qué podemos aprovechar para nuestra araña |
| :--- | :--- | :--- |
| **[9veedz/4leggedspiderbot](https://github.com/9veedz/4leggedspiderbot)** | ESP32 + 12 servos + WebSockets | Interfaz web móvil en tiempo real, ajuste de postura (altura, inclinación *roll/pitch*) y calibración desde el navegador sin tocar código. |
| **[hpsaturn/quadpod](https://github.com/hpsaturn/quadpod)** | ESP32 único + FreeRTOS + BT/Wi-Fi | Migración limpia del código original de RegisHsu a tareas de FreeRTOS en ESP32 (sin `FlexiTimer2` de AVR). |
| **[aq1018/spidy](https://github.com/aq1018/spidy)** | Chasis RegisHsu + ESP32 + SG90 | Control inalámbrico con mando de consola (PS4/PS5) por Bluetooth nativo del ESP32 + configuración Wi-Fi. |
| **[anoochit/arduino-quadruped-robot](https://github.com/anoochit/arduino-quadruped-robot)** | Derivado directo de RegisHsu | Mejoras mecánicas 3D y añadido de sensor ultrasónico para evitar obstáculos. |
| **[thinking0things/spider_bot](https://github.com/thinking0things/spider_bot)** | ESP32 + PCA9685 + HC-SR04 | Ejemplo claro de arquitectura ESP32 + PCA9685 + evitación automática de obstáculos por ultrasonidos. |
| **[devinzhang91/esp32_quadruped](https://github.com/devinzhang91/esp32_quadruped)** | ESP32 + PCA9685 + MPU6050 + OLED | Uso compartido del mismo bus I2C (`GPIO 21/22`) para PCA9685 (`0x40`), OLED (`0x3C`) y giroscopio MPU6050 (`0x68`). |
| **[OriginalGoodUsername/hybrid-quadruped-robot](https://github.com/Hybrid-quadruped-robot)** | ESP32 + PCA9685 + ESP-NOW | Referencia de cómo portar el bucle de cinemática inversa de RegisHsu a FreeRTOS + PCA9685. |

---

## 2. Mejoras que podemos añadir (de más fácil/rápida a más avanzada)

### Nivel 1 — 0 € de hardware extra (ideal ANTES del día 8)
1. **Panel Web móvil embebido en el ESP32 *(ya incluido en `firmware/02_arana_web_wifi`)***
   - El ESP32 crea su propio Wi-Fi (`Arana-ESP32`). Cualquier móvil abre `http://192.168.4.1` y la controla al instante sin instalar ninguna app.
2. **Coreografías y gestos "efecto WOW" *(ya incluidos y ampliables)***
   - **Saludar con la pata delantera (`hand_wave`)**, **hacer flexiones**, **sentarse/agacharse**, **bailar balanceando el cuerpo** y **modo "alerta/araña enfadada"**.
   - En una presentación de instituto, que la araña camine, salude a la profesora y haga una reverencia suma muchísimos puntos sin gastar un euro.
3. **Calibración web de offsets guardada en memoria NVS (`Preferences`)**
   - Guardar los ajustes finos de cada uno de los 12 servos en la flash del ESP32 desde el navegador para no tener que recompilar cada vez que cambiamos una pata.
4. **Control con mando de PS4 / PS5 / Xbox por Bluetooth (`Bluepad32`)**
   - Librería: [ricardoquesada/bluepad32](https://github.com/ricardoquesada/bluepad32). Si tenéis un mando en casa, se empareja directo con el ESP32 sin hardware extra. *(Nota: requiere usar el core `esp32-bluepad32` en Arduino IDE).*

### Nivel 2 — Menos de 5 € y 2 cables (muy vistoso si sobran 2 días)
5. **Ojos animados en pantalla OLED 0,96" (`SSD1306`) con `RoboEyes`**
   - Librería: [FluxGarage/RoboEyes](https://github.com/FluxGarage/RoboEyes).
   - **Ventaja brutal:** va conectada en paralelo a los **mismos 4 cables I2C** que la PCA9685 (`SDA=21, SCL=22, 3.3V, GND`) porque usa la dirección `0x3C` (la PCA9685 usa `0x40`).
   - Parpadea sola, mira hacia donde gira la araña, pone ojos contentos al saludar o enfadados si detecta un obstáculo.
6. **Sensor ultrasónico `HC-SR04` (evitación de obstáculos / modo mascota)**
   - Cuesta ~2 € y usa solo 2 pines digitales (ej. `TRIG=GPIO 18`, `ECHO=GPIO 19` con divisor resistivo en ECHO si es el HC-SR04 de 5 V, o usar versión `HC-SR04P` de 3,3 V).
   - Permite un botón **"Modo Autónomo"** en la web: la araña camina sola, frena si hay un muro/mano delante, gira y sigue.

### Nivel 3 — Versión PRO (para después de entregar)
7. **Auto-equilibrado con giroscopio `MPU6050`**
   - También va en el mismo bus I2C (`0x68`). Si inclinas la mesa donde está la araña, ajusta la altura `z` de cada pata para mantener el cuerpo horizontal.
8. **Lectura de nivel de batería en la web**
   - Un simple divisor resistivo (2 resistencias) a un pin ADC1 (ej. `GPIO 34`) para ver en el móvil el voltaje de la batería en tiempo real y avisar antes de descargarla de más.
9. **ESP32-CAM en la cabeza**
   - Transmisión de vídeo en directo en la misma página web de control. *(Requiere cuidar bien el peso sobre los SG90).*

---

## 3. Regla de oro para llegar al 8 de enero
1. **Primero:** que los 12 servos respondan bien, calibrados a 90°, sin reinicios de alimentación.
2. **Segundo:** que camine estable y obedezca al panel web Wi-Fi (Nivel 1).
3. **Solo cuando eso esté 100 % sólido:** añadir ojos OLED (`RoboEyes`) y/o ultrasónico (`HC-SR04`).
