# CTRL-HL01 - Diseño de hardware

## 1. Alcance

La primera versión física utiliza una ESP32-S3-DevKitC-1-N8R8.

El STM32 Nucleo-F446RE queda reservado para una posible expansión futura.

Las pruebas iniciales se realizan sin cargas de potencia ni conexión a red eléctrica.

## 2. Inventario

- ESP32-S3-DevKitC-1-N8R8.
- Módulo GY-SHT31-D.
- LCD 1602A paralelo.
- Relé de un canal de 5 V.
- Módulo de ocho relés de 5 V.
- Botones.
- LED.
- Protoboard.
- Cables.
- Multímetro.
- Soldador.

## 3. Asignación GPIO

| Función | GPIO |
|---|---:|
| Relé | 4 |
| LCD RS | 5 |
| LCD Enable | 6 |
| LCD D4 | 7 |
| SHT31 SDA | 8 |
| SHT31 SCL | 9 |
| LCD D5 | 10 |
| LCD D6 | 11 |
| LCD D7 | 12 |
| SET | 15 |
| UP | 16 |
| DOWN | 17 |
| LED diagnóstico | 18 |

## 4. LCD 1602A

Conexión paralela de 4 bits:

| Pin LCD | Conexión |
|---|---|
| RS | GPIO 5 |
| E | GPIO 6 |
| D4 | GPIO 7 |
| D5 | GPIO 10 |
| D6 | GPIO 11 |
| D7 | GPIO 12 |
| RW | GND |
| VSS | GND |
| VDD | 5 V |
| VO | Potenciómetro de contraste |
| A | 5 V mediante 220 Ω |
| K | GND |

### Incidencia conocida

El LCD funciona, pero presenta inestabilidad intermitente y corrupción ocasional de caracteres.

La causa no está confirmada. Se consideran posibles problemas de contacto, cableado, alimentación, contraste o interferencia.

La investigación se pospone hasta el final de la etapa actual. No se debe interrumpir el desarrollo por esta incidencia.

## 5. Botones

Los tres botones son activos en LOW y utilizan pull-ups internos.

| Botón | GPIO | Función |
|---|---:|---|
| SET | 15 | Solicitud manual mientras se mantiene presionado |
| UP | 16 | Alternar AUTO/MANUAL |
| DOWN | 17 | LED de diagnóstico |

Debounce configurado: 35 ms.

## 6. LED

LED de diagnóstico externo en GPIO 18 con resistencia serie de 1 kΩ.

El LED sirve para comprobar la interfaz de salida y no representa el estado real del contacto del relé.

## 7. Sensor GY-SHT31-D

Conexión prevista:

| Pin | ESP32-S3 |
|---|---|
| VIN | 3V3 |
| GND | GND |
| SDA | GPIO 8 |
| SCL | GPIO 9 |
| ADR | Sin conectar |
| RST | Sin conectar |
| ALR | Sin conectar |

Dirección I2C prevista: 0x44.

Frecuencia: 100 kHz.

El módulo adquirido declara resistencias pull-up de 10 kΩ hacia VIN. Al alimentarlo a 3,3 V, las señales quedan referenciadas al nivel lógico de la ESP32-S3.

El driver mantiene desactivados los pull-ups internos.

Antes de conectar el módulo se debe comprobar la serigrafía y las conexiones reales.

## 8. Módulo de relé

GPIO de control: 4.

Configuración del gestor:

- HIGH: solicitud ON.
- LOW: solicitud OFF.

La polaridad física debe verificarse.

Todavía no está confirmada la compatibilidad eléctrica entre la salida GPIO de 3,3 V y la entrada del módulo de relé alimentado a 5 V.

No conectar 5 V a ningún GPIO.

No conectar cargas hasta comprobar:

- Umbral lógico de entrada.
- Corriente de activación.
- Polaridad.
- Alimentación.
- Estado seguro de reposo.
- Aislamiento y topología del módulo.

El firmware no dispone de realimentación física del contacto.

## 9. Alimentación

Configuración prevista:

- ESP32-S3 mediante USB.
- LCD a 5 V.
- Relé a 5 V.
- SHT31 a 3,3 V.
- Masa común para las señales que corresponda.

Se deben comprobar capacidad de corriente, estabilidad de alimentación y retornos de masa.

## 10. Seguridad

- Desconectar USB y fuentes auxiliares antes de modificar conexiones.
- No conectar 5 V a GPIO.
- No utilizar tensión de red en protoboard.
- No conectar cargas durante las primeras pruebas.
- Verificar el estado OFF antes de conectar una carga.
- Mantener las señales del sensor separadas del cableado del actuador.
- No asumir aislamiento eléctrico sin verificar el circuito.

La primera prueba de carga, cuando corresponda, será con una carga apropiada de baja tensión DC.

## 11. Secuencia de validación física

### 11.1 Sensor

1. Inspeccionar el módulo recibido.
2. Verificar serigrafía y soldaduras.
3. Comprobar ausencia de cortocircuitos.
4. Conectar alimentación y bus I2C.
5. Detectar dirección 0x44.
6. Verificar lecturas de temperatura y humedad.
7. Validar CRC.
8. Desconectar el sensor y comprobar OFFLINE.
9. Reconectar y verificar recuperación.
10. Confirmar que el relé no se reactiva automáticamente.

### 11.2 Relé

1. Identificar el circuito del módulo.
2. Verificar compatibilidad lógica.
3. Confirmar estado OFF.
4. Probar sin carga.
5. Verificar apagado ante pérdida del sensor.
6. Validar AUTO con temperatura válida.
7. Validar MANUAL con temperatura válida.
8. Validar bloqueo MANUAL con sensor OFFLINE.

### 11.3 Estabilidad

Registrar comportamiento prolongado y revisar alimentación, conexiones y temperatura de los componentes.

## 12. Estado físico

| Elemento | Estado |
|---|---|
| ESP32-S3 | Validada |
| ESP-IDF | Validado |
| LED | Probado |
| Botones | Pruebas parciales |
| LCD | Funcional con incidencia intermitente |
| SHT31 | Pendiente de validación física |
| Driver I2C | Probado con mocks |
| Relé | Pendiente de validación eléctrica |
| Carga | No conectada |

Las pruebas nativas no se presentan como pruebas del hardware físico.
