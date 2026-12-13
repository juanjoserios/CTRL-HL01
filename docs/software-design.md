# CTRL-HL01 - Diseño de software

## 1. Propósito

Este documento describe la implementación del controlador térmico, sus contratos, drivers, aplicación FreeRTOS, simulador y pruebas.

La primera plataforma física es ESP32-S3 con ESP-IDF 6.1.1.

## 2. Organización

```text
firmware/
├── shared/
│   ├── thermostat/
│   ├── controller/
│   ├── sensor_status_ui/
│   └── sht31_protocol/
└── esp32-controller/
    ├── components/
    │   ├── button_manager/
    │   ├── lcd1602/
    │   ├── led_manager/
    │   ├── relay_manager/
    │   ├── sht31_i2c/
    │   └── sht31_sensor_adapter/
    └── main/
        └── app_main.c
```

## 3. Thermostat Core

Ruta: `firmware/shared/thermostat/`.

Es el núcleo portable de control.

Responsabilidades:

- Mantener el modo.
- Aplicar histéresis.
- Evaluar las entradas.
- Calcular la salida.
- Mantener el estado de rearme manual.
- Forzar la salida segura ante entradas inválidas.

No depende de ESP-IDF, FreeRTOS ni periféricos.

Configuración inicial:

| Parámetro | Valor |
|---|---:|
| Setpoint | 24 °C |
| Diferencial | 1 °C |
| Umbral ON | 25 °C |
| Umbral OFF | 23 °C |

## 4. Interfaces compartidas

Ruta: `firmware/shared/controller/`.

`thermostat_io.h` define los contratos de sensor y relé.

La muestra ambiental contiene:

- Temperatura.
- Humedad relativa.
- Validez de temperatura.
- Validez de humedad.

La comunicación y la validez de cada medición se evalúan por separado.

El callback del relé informa el resultado de la operación de escritura, no la posición física confirmada del contacto.

## 5. Thermostat Controller

Responsabilidades:

1. Solicitar mediciones.
2. Evaluar disponibilidad de comunicación.
3. Validar valores y rangos.
4. Actualizar el estado del sensor.
5. Ejecutar Thermostat Core.
6. Aplicar la salida del relé.
7. Detectar errores del actuador.
8. Publicar estado y eventos.

Rangos:

| Variable | Rango |
|---|---:|
| Temperatura | -40 a 125 °C |
| Humedad | 0 a 100 % |

Si la comunicación falla, las mediciones no están disponibles.

Si la temperatura es inválida, el relé se apaga.

Si la humedad es inválida pero la temperatura es válida, el control térmico continúa.

## 6. Seguridad MANUAL

Una falla de comunicación o temperatura inválida:

- Fuerza el relé a OFF.
- Elimina la solicitud manual activa.
- Exige un nuevo rearme.

La recuperación del sensor no restaura la solicitud anterior.

Para activar nuevamente en MANUAL:

1. Debe existir una temperatura válida.
2. El usuario debe liberar SET.
3. El usuario debe presionar SET nuevamente.

La interfaz no puede anular estas restricciones.

## 7. Protocolo SHT31

Ruta: `firmware/shared/sht31_protocol/`.

Implementa:

- Conversión de temperatura.
- Conversión de humedad.
- CRC-8.
- Validación independiente.

Parámetros CRC:

- Polinomio: `0x31`.
- Valor inicial: `0xFF`.

Cada palabra de medición tiene su propio CRC. La validez de temperatura no debe confundirse con la validez de humedad.

## 8. Driver I2C

Ruta: `firmware/esp32-controller/components/sht31_i2c/`.

Configuración:

| Parámetro | Valor |
|---|---|
| Bus | I2C_NUM_0 |
| SDA | GPIO 8 |
| SCL | GPIO 9 |
| Frecuencia | 100 kHz |
| Dirección | 0x44 |
| Pull-ups internos | Desactivados |
| Comando | 0x2400 |
| Espera conversión | 20 ms |
| Timeout | 100 ms |

El comando `0x2400` solicita medición de alta repetibilidad sin clock stretching.

El driver transmite el comando, espera la conversión y recibe seis bytes.

La inicialización del bus no demuestra que el sensor esté conectado. La presencia se confirma mediante una transacción posterior.

## 9. Adaptador SHT31

Ruta: `firmware/esp32-controller/components/sht31_sensor_adapter/`.

Adapta el driver I2C a la interfaz compartida.

- Inicializa el driver.
- Proporciona el callback de lectura.
- Inicializa la muestra antes de cada transacción.
- Propaga disponibilidad de comunicación.
- Propaga validez independiente de temperatura y humedad.

## 10. Sensor Status UI

Ruta: `firmware/shared/sensor_status_ui/`.

Presenta eventos de estado del sensor sin bloquear el ciclo principal.

Mensajes:

- SENSOR OFFLINE.
- SENSOR ERROR.
- SENSOR ONLINE.

Los avisos OFFLINE y ERROR se presentan durante aproximadamente 1,5 segundos cada 5 segundos.

La recuperación ONLINE se informa al producirse la transición.

## 11. Aplicación ESP32-S3

Ruta: `firmware/esp32-controller/main/app_main.c`.

La aplicación separa el control y la interfaz mediante tareas FreeRTOS.

### 11.1 Control

- Inicializa el sensor.
- Inicializa el controlador.
- Recibe comandos.
- Ejecuta ciclos de control.
- Publica snapshots.

La espera de comandos es de hasta 500 ms.

### 11.2 Interfaz

- Procesa botones.
- Actualiza LCD.
- Actualiza LED.
- Publica solicitudes.
- Consulta snapshots.

El ciclo de interfaz es de aproximadamente 10 ms.

### 11.3 Colas

**Command Queue:**
- Modo solicitado.
- Solicitud manual del relé.

**State Queue:**
- Estado del sensor.
- Estado del controlador.
- Mediciones.
- Modo.
- Estado de salida.

Ambas colas tienen longitud uno.

## 12. Interfaz de botones

| Botón | Comportamiento |
|---|---|
| UP | Alterna AUTO/MANUAL |
| SET en AUTO | No solicita encendido |
| SET en MANUAL | Solicita encendido mientras se mantiene |
| Liberar SET | Solicita apagado |
| DOWN | Controla LED de diagnóstico |

El controlador conserva la autoridad sobre el estado seguro.

## 13. Simulador nativo

El simulador utiliza Thermostat Core y Thermostat Controller compartidos.

Incluye:

- Sensor simulado.
- Relé simulado.
- Modelo térmico.
- Modelo de potencia y energía.
- Consola.
- JSONL v2.

La simulación permite probar escenarios sin conectar hardware.

## 14. JSONL v2

El contrato incluye:

- `temperatureC`
- `temperatureValid`
- `relativeHumidityPercent`
- `humidityValid`
- `communicationAvailable`

El campo de compatibilidad `sensorValid` equivale a `temperatureValid`.

La migración completa de bridge y consumidores HomeLab a este contrato todavía está pendiente.

## 15. Pruebas

Ejecutar la suite:

```bash
make test
```

Resultados registrados:

| Suite | Checks | Fallos |
|---|---:|---:|
| Thermostat Core | 98 | 0 |
| Thermostat Controller | 225 | 0 |
| Sensor Status UI | 33 | 0 |
| SHT31 Protocol | 33 | 0 |
| SHT31 I2C Driver | 147 | 0 |
| SHT31 Sensor Adapter | 118 | 0 |
| SHT31 Controller Integration | 117 | 0 |
| Simulator | 286 | 0 |
| **Total C** | **1.057** | **0** |

Pruebas Python:

- 9 pruebas JSONL.
- 3 pruebas de consola.

Total: 12 pruebas Python aprobadas.

Los tests de I2C utilizan mocks. No representan la validación eléctrica del sensor real.

## 16. Compilación ESP-IDF

Entorno:

- ESP-IDF 6.1.1.
- ESP32-S3.

Comando:

```bash
cd firmware/esp32-controller
idf.py build
```

Última compilación registrada:

- Resultado exitoso.
- Binario: `0x32780` bytes.
- Aproximadamente 80 % libre en la partición APP.

## 17. Estado de validación

### 17.1 Linux

Las suites nativas registradas aprobaron todos sus checks.

### 17.2 ESP32-S3

Se comprobó:

- Arranque.
- Inicialización del bus.
- Timeout con sensor ausente.
- Transición a OFFLINE.
- Cambio AUTO/MANUAL.
- Control del LED.

### 17.3 Pendiente

- Validación física SHT31.
- CRC con mediciones reales.
- Recuperación del sensor.
- Prueba específica SET en MANUAL.
- Validación eléctrica del relé.
- Estabilidad prolongada.
- Integración Wi-Fi/MQTT.
- Migración HomeLab v2.

La aplicación física todavía no debe considerarse completamente validada.
