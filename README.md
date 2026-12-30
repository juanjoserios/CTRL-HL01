# CTRL-HL01
## Controlador térmico embebido basado en ESP32-S3

CTRL-HL01 es un proyecto de sistemas embebidos desarrollado en C para implementar un controlador térmico autónomo, con adquisición de variables ambientales, control de actuadores, diagnóstico de fallas y futura integración IoT.

La primera versión física utiliza exclusivamente una **ESP32-S3-DevKitC-1-N8R8**, ESP-IDF 6.1.1 y FreeRTOS.

El control térmico funciona localmente y no depende de Wi-Fi, MQTT,
un backend ni servicios externos para tomar decisiones sobre el actuador.

La infraestructura MQTT remota y el backend de HomeLab fueron validados
con un cliente MQTT externo simulado. Esa prueba confirma el transporte
y la persistencia del lado de HomeLab, pero todavía no representa una
integración MQTT ejecutándose en el firmware físico ESP32-S3.

El STM32 Nucleo-F446RE queda reservado para una posible expansión futura.

---

## 1. Objetivos del proyecto

- Implementar un controlador térmico portable en C.
- Separar la lógica de control de los drivers de hardware.
- Implementar modos de funcionamiento AUTO y MANUAL.
- Adquirir temperatura y humedad mediante un sensor SHT31.
- Controlar un relé con estados seguros ante fallas.
- Incorporar una interfaz local con LCD y botones.
- Ejecutar el firmware sobre ESP32-S3 y FreeRTOS.
- Disponer de simulación nativa en Linux.
- Validar los componentes mediante pruebas automatizadas.
- Integrar progresivamente Wi-Fi y MQTT con HomeLab, preservando la autonomía del control térmico local.

## 2. Arquitectura de hardware

La primera versión física utiliza:

- ESP32-S3-DevKitC-1-N8R8.
- Sensor GY-SHT31-D.
- LCD 1602A paralelo de 4 bits.
- Módulo de relé de 5 V.
- Tres pulsadores.
- LED de diagnóstico.

La ESP32-S3 realiza adquisición, control, gestión de entradas y salidas e interfaz local.

El STM32 no participa de esta primera versión.

## 3. Arquitectura de software

```text
firmware/
├── shared/
│   ├── thermostat/
│   ├── controller/
│   ├── sensor_status_ui/
│   └── sht31_protocol/
│
└── esp32-controller/
    ├── components/
    │   ├── button_manager/
    │   ├── lcd1602/
    │   ├── led_manager/
    │   ├── relay_manager/
    │   ├── sht31_i2c/
    │   └── sht31_sensor_adapter/
    │
    └── main/
        └── app_main.c
```

Los componentes compartidos contienen la lógica independiente de la plataforma. Los componentes ESP-IDF implementan la interacción con el hardware.

## 4. Modos de funcionamiento

Configuración inicial:

| Parámetro | Valor |
|---|---:|
| Setpoint | 24 °C |
| Diferencial | 1 °C |
| Activación AUTO | 25 °C |
| Desactivación AUTO | 23 °C |

### AUTO

El controlador utiliza histéresis:

- Temperatura igual o superior a 25 °C: relé ON.
- Temperatura igual o inferior a 23 °C: relé OFF.
- Dentro de la banda: conserva el estado anterior.

### MANUAL

El botón UP alterna entre AUTO y MANUAL.

En MANUAL:

- Mantener SET solicita encender el relé.
- Liberar SET solicita apagar el relé.
- DOWN controla el LED de diagnóstico.

MANUAL no permite eludir las protecciones de seguridad.

## 5. Política de seguridad

La pérdida de comunicación o de una medición de temperatura válida obliga a desactivar el relé en ambos modos.

- Sensor ausente: OFFLINE y relé OFF.
- Temperatura inválida: ERROR y relé OFF.
- Temperatura válida y humedad inválida: el control térmico puede continuar.
- Recuperación del sensor: no se restaura una solicitud manual anterior.
- Para volver a activar en MANUAL, se debe liberar SET y presionarlo nuevamente después de recuperar una temperatura válida.

La seguridad del actuador tiene prioridad sobre las solicitudes de la interfaz.

## 6. Asignación GPIO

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
| Botón SET | 15 |
| Botón UP | 16 |
| Botón DOWN | 17 |
| LED diagnóstico | 18 |

### Conexión prevista del SHT31

| Pin | Conexión |
|---|---|
| VIN | 3V3 |
| GND | GND |
| SDA | GPIO 8 |
| SCL | GPIO 9 |
| ADR | Sin conectar, dirección 0x44 |
| RST | Sin conectar |
| ALR | Sin conectar |

El módulo adquirido declara resistencias pull-up de 10 kΩ en SDA y SCL. Se verificará físicamente el módulo antes de conectarlo.

## 7. Simulador nativo

El simulador ejecuta en Linux el mismo núcleo térmico y el controlador compartido, utilizando adaptadores simulados.

Permite validar:

- Histéresis.
- Modos AUTO y MANUAL.
- Fallas de temperatura y humedad.
- Pérdida de comunicación.
- Recuperación del sensor.
- Bloqueo y rearme manual.
- Estado del relé.
- Potencia y energía.
- Protocolo JSONL v2.

La simulación no sustituye las pruebas eléctricas del prototipo.

## 8. Resultados de pruebas

Última suite nativa integral registrada:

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

- JSONL: 9 casos aprobados.
- Consola nativa: 3 casos aprobados.

Total: 12 casos Python aprobados.

## 9. Firmware ESP32-S3

Entorno:

- ESP-IDF 6.1.1.
- ESP32-S3-DevKitC-1-N8R8.
- Flash de 16 MB.

El firmware compiló correctamente. El binario registrado tras la integración AUTO/MANUAL fue de `0x32780` bytes, con aproximadamente un 80 % libre en la partición APP.

Se ejecutó el firmware en la placa y se observaron:

- Arranque correcto.
- Inicialización del bus I2C.
- Timeout con el sensor ausente.
- Transición INITIALIZING → OFFLINE.
- Cambio AUTO/MANUAL mediante UP.
- Funcionamiento del LED mediante DOWN.

La validación física del SHT31 y del relé sigue pendiente.

## 10. Estado del hardware

| Elemento | Estado |
|---|---|
| ESP32-S3 | Validada |
| ESP-IDF 6.1.1 | Validado |
| LED de diagnóstico | Probado en placa |
| Botones | Pruebas parciales en placa |
| LCD 1602A | Funciona con inestabilidad intermitente |
| SHT31 | Driver implementado; sensor físico pendiente |
| Relé | Control implementado; validación eléctrica pendiente |
| Carga de potencia | No conectada |

La incidencia del LCD se investigará al final de la etapa actual. No se interrumpe el desarrollo por este problema.

## 11. Próximos pasos

1. Inspeccionar el GY-SHT31-D y completar las verificaciones físicas pendientes.
2. Validar comunicación I2C y mediciones reales.
3. Comprobar CRC y estados de error.
4. Probar pérdida y recuperación del sensor.
5. Registrar la prueba MANUAL con sensor OFFLINE.
6. Verificar eléctricamente el módulo de relé.
7. Completar las pruebas físicas de AUTO y MANUAL.
8. Resolver la incidencia del LCD.
9. Integrar Wi-Fi y MQTT en el firmware ESP32-S3, incluyendo TLS,
   identidad y credenciales del dispositivo.
10. Adaptar el firmware a los topics y payloads de HomeLab y validar
    telemetría, recepción de comandos y resultados con la placa física.

## 12. Construcción y pruebas

Pruebas nativas:

```bash
make test
```

Construcción del firmware:

```bash
cd firmware/esp32-controller
idf.py build
```

## 13. Documentación

- [Arquitectura](docs/architecture.md)
- [Diseño de hardware](docs/hardware-design.md)
- [Diseño de software](docs/software-design.md)
- [Hoja de ruta](docs/development-roadmap.md)

## 14. Licencia

Pendiente de definir.
