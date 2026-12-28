# Araña Cuadrúpeda ESP32 (12-DOF)

Modernización de la clásica araña cuadrúpeda impresa en 3D de **RegisHsu (12 servos SG90)** sustituyendo la electrónica original (Arduino Pro Mini + placa perforada soldada + Bluetooth HC-06) por **ESP32 + driver PCA9685 + control web por Wi-Fi desde el móvil**.

> **Nota sobre la ruta:** El repositorio y la carpeta local se llaman `arana-esp32` (sin `ñ`) para evitar errores de compilación con las herramientas de ESP32 / Arduino IDE / PlatformIO en Windows.

---

## Estructura del repositorio

```text
arana-esp32/
├── README.md                                  # Guía principal y cableado
├── ESTADO.md                                  # Diario compartido tío/sobrino y checklist
├── docs/
│   └── IDEAS_Y_REFERENCIAS.md                 # Qué han hecho otros con esta araña y cómo añadirlo
└── firmware/
    ├── 00_test_servo_sin_pca/                 # Prueba rápida HOY con 1-2 servos en ACEBOTT Shield
    ├── 01_calibracion_pca9685/                # Poner los 12 servos a 90° y probar uno a uno
    └── 02_arana_web_wifi/                     # Firmware completo: IK RegisHsu + Web Wi-Fi móvil
```

---

## Hardware necesario

| Componente | Cantidad | Estado | Notas |
| :--- | :---: | :---: | :--- |
| Chasis 3D RegisHsu + 12× SG90 | 1 | Pendiente de recoger | Proyecto original del instituto |
| Servos SG90 de repuesto | 6 | **Disponible** | Para sustituir dañados y pruebas en mesa |
| **ACEBOTT ESP32 Max** (o ESP32 DevKit) | 1 | **Disponible** | Ojo: si es Max V3.0, máx. **8,4 V** (no 12 V) |
| **Driver servos PCA9685 (16 ch I2C)** | 1 | **Por conseguir** | Conecta los 12 servos sin soldar nada |
| **Regulador Step-Down / UBEC 5 V 5 A** | 1 | **Por conseguir** | Evita reinicios (brownouts) del ESP32 |
| Condensador electrolítico 1000 µF 16 V | 1 | Recomendado | En el bus `V+` / `GND` de la PCA9685 |
| Interruptor basculante ≥ 5 A | 1 | Recomendado | En el cable positivo de la batería |
| Cables Dupont H-H + cable alimentación 18-20 AWG | Varios | Parcial | Alimentación gruesa para servos |
| Batería (12 V DC12300 original o LiPo 2S 7,4 V) | 1 | Por comprobar | Revisar estado y cargador |

---

## Esquema de conexiones (ESP32 + PCA9685)

### 1. Bus I2C (solo 4 cables entre ESP32 y PCA9685)
| ESP32 | PCA9685 | Función |
| :--- | :--- | :--- |
| `3.3V` | `VCC` | Alimentación lógica del chip PCA9685 |
| `GND` | `GND` | Masa común (obligatorio compartir GND con la fuente de 5 V) |
| `GPIO 21` | `SDA` | Datos I2C |
| `GPIO 22` | `SCL` | Reloj I2C |

### 2. Alimentación de potencia (los 12 servos)
1. **Batería** → **Interruptor (≥ 5 A)** → Entrada del **regulador Step-Down / UBEC (5 V / 5 A)**.
2. **Antes de conectar nada**, medir con el polímetro que la salida esté ajustada exactamente a **5,0 V – 5,2 V**.
3. Salida **5 V / GND** del regulador → **Borna de tornillo `V+` y `GND`** de la placa **PCA9685** (nunca alimentar los 12 servos desde el pin 5 V del ESP32).
4. Unir **GND** de la fuente de 5 V con **GND** del ESP32.

### 3. Mapa de canales en la PCA9685 (4 patas × 3 servos)
Orden por pata: **0 = Fémur (elevación/alpha)**, **1 = Tibia (rodilla/beta)**, **2 = Coxa (giro horizontal/gamma)** (mismo orden que el código clásico de RegisHsu).

| Pata | Posición | Canal Fémur (`alpha`) | Canal Tibia (`beta`) | Canal Coxa (`gamma`) |
| :--- | :--- | :---: | :---: | :---: |
| **Pata 1 (Leg 0)** | Delantera derecha | `CH 0` | `CH 1` | `CH 2` |
| **Pata 2 (Leg 1)** | Trasera derecha | `CH 3` | `CH 4` | `CH 5` |
| **Pata 3 (Leg 2)** | Delantera izquierda | `CH 6` | `CH 7` | `CH 8` |
| **Pata 4 (Leg 3)** | Trasera izquierda | `CH 9` | `CH 10` | `CH 11` |

*(Los canales `CH 12` a `CH 15` quedan libres para extras futuros, como un servo giratorio para un sensor ultrasónico).*

---

## Librerías necesarias en Arduino IDE
1. Soporte de placas **esp32** (Espressif Systems) en el Gestor de Tarjetas.
2. **Adafruit PWM Servo Driver Library** (para la PCA9685).
3. **ESP32Servo** (solo para el sketch `00_test_servo_sin_pca`).

---

## Flujo de trabajo compartido (tío y sobrino)
1. Antes de tocar nada: `git pull`
2. Al terminar una prueba o ajustar offsets de servos: anotar cambios en [`ESTADO.md`](ESTADO.md) y subir con `git add . && git commit -m "..." && git push`.
3. Ver [`docs/IDEAS_Y_REFERENCIAS.md`](docs/IDEAS_Y_REFERENCIAS.md) para mejoras que podemos ir sumando cuando la araña camine estable.
