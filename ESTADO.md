# Estado del Proyecto — Araña ESP32

**Fecha objetivo de entrega:** 8 de enero de 2027  
**Equipo:** Tío + Sobrino

---

## Inventario actual (28/12/2026)
- [x] Placa controladora **ACEBOTT ESP32 Max** *(pendiente confirmar si es V1.0 o V3.0)*
- [x] Shield de expansión **ACEBOTT Easy-Plug / Easy Module Shield**
- [x] **6× servos SG90** extra para pruebas y repuesto
- [ ] Chasis 3D + 12 servos + batería del instituto *(pendiente de recoger)*
- [ ] **PCA9685** (16 canales I2C)
- [ ] **Regulador 5 V / 5 A** (UBEC o Step-Down XL4015)

---

## Hoja de ruta (Checklist)

### Fase 1 — Banco de pruebas (mientras llega la araña)
- [ ] Confirmar versión de la placa ACEBOTT ESP32 Max (V1.0 vs V3.0)
- [ ] Compilar y subir `firmware/00_test_servo_sin_pca` y mover 1–2 servos en mesa
- [ ] Conseguir/pedir **PCA9685** + **DC-DC 5 V 5 A**

### Fase 2 — Diagnóstico y montaje electrónico
- [ ] Recoger araña 3D del instituto y revisar estado mecánico
- [ ] Medir batería del kit con polímetro y comprobar si carga bien
- [ ] Probar los 12 servos uno a uno con `firmware/01_calibracion_pca9685`
- [ ] Sustituir cualquier servo quemado o con engranajes rotos
- [ ] Poner todos los servos a **90°** antes de atornillar los brazos

### Fase 3 — Marcha y control Wi-Fi desde el móvil
- [ ] Subir `firmware/02_arana_web_wifi`
- [ ] Conectar móvil a la red Wi-Fi `Arana-ESP32` (`192.168.4.1`)
- [ ] Ajustar `servo_offset[4][3]` para que las 4 patas apoyen simétricas
- [ ] Verificar estabilidad en marcha: levantarse, avanzar, retroceder, girar, saludar, bailar

### Fase 4 — Acabado y extras (si sobra tiempo)
- [ ] Ordenar cables con bridas y fijar ESP32 + PCA9685 al chasis
- [ ] Prueba de autonomía real con batería
- [ ] Extra opcional: ojos OLED SSD1306 (`RoboEyes`), ultrasónico HC-SR04 o mando PS4/PS5 (`Bluepad32`)

---

## Tabla de calibración de servos (rellenar en Fase 2/3)

| Pata | Canal Fémur / Offset | Canal Tibia / Offset | Canal Coxa / Offset | Estado |
| :--- | :--- | :--- | :--- | :--- |
| Pata 1 (Leg 0) | CH 0 (`0°`) | CH 1 (`0°`) | CH 2 (`0°`) | Pendiente |
| Pata 2 (Leg 1) | CH 3 (`0°`) | CH 4 (`0°`) | CH 5 (`0°`) | Pendiente |
| Pata 3 (Leg 2) | CH 6 (`0°`) | CH 7 (`0°`) | CH 8 (`0°`) | Pendiente |
| Pata 4 (Leg 3) | CH 9 (`0°`) | CH 10 (`0°`) | CH 11 (`0°`) | Pendiente |

---

## Registro de sesiones
- **28/12/2026:** Creado repositorio `arana-esp32` con documentación, referentes de la comunidad y firmware base listo para pruebas.
