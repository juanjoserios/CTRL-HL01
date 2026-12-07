# CTRL-HL01
## Controlador ambiental inteligente IoT

CTRL-HL01 es un proyecto de sistemas embebidos orientado al desarrollo de un controlador ambiental inteligente con regulación térmica local, adquisición de sensores, control de actuadores y conectividad IoT.

El flujo de software ya fue integrado y validado con HomeLab utilizando el simulador nativo como fuente de telemetría y control. La integración con los microcontroladores físicos STM32/ESP32-S3 permanece pendiente.

---

# 1. Objetivos

- Implementar un termostato con control AUTO y MANUAL.
- Adquirir temperatura y humedad mediante un sensor digital.
- Controlar un módulo de relés.
- Mantener el funcionamiento local independientemente de la conectividad.
- Incorporar comunicación entre microcontroladores.
- Integrar el dispositivo con HomeLab mediante MQTT.
- Diseñar una arquitectura reutilizable para futuros dispositivos IoT.

# 2. Arquitectura general

La arquitectura objetivo utiliza dos microcontroladores con responsabilidades independientes.

```text
                  HOME LAB V2
                       |
                  MQTT / Backend
                       |
                 MOSQUITTO BROKER
                       |
                  ESP32-S3 GATEWAY
                       |
                   UART BIDIRECCIONAL
                       |
                STM32 CONTROLLER
                  /          \
               I2C            GPIO
                |               |
              SHT31          MODULO RELE
```

El diagrama representa la arquitectura física objetivo. La validación actual de extremo a extremo utiliza el simulador nativo y el protocolo JSONL como fuente de datos, conectados mediante el bridge de software, MQTT y el backend de HomeLab. Esto no reemplaza la futura validación con los microcontroladores físicos.

## Controlador STM32

Será el controlador principal del dispositivo.

Responsabilidades:

- Adquisición de temperatura y humedad.
- Validación de mediciones.
- Ejecución del algoritmo de termostato.
- Gestión de modos AUTO y MANUAL.
- Control de las salidas físicas.
- Gestión de fallos.
- Funcionamiento autónomo sin conectividad.

## Pasarela ESP32-S3

Será responsable de la conectividad.

Responsabilidades:

- Conexión Wi-Fi.
- Comunicación UART con STM32.
- Publicación de telemetría MQTT.
- Recepción de comandos.
- Gestión de reconexiones.
- Comunicación con el broker Mosquitto.

El ESP32 no ejecutará el algoritmo térmico ni reemplazará al STM32 como controlador local.

## HomeLab

El backend de HomeLab será el intermediario entre MQTT y la aplicación.

La integración reutilizará el modelo existente:

- Devices.
- Capabilities.
- Measurements.
- Commands.
- Command Events.

El frontend no se conectará directamente al broker MQTT.

---

# 3. Hardware

## Componentes disponibles

- STM32 Nucleo-F446RE.
- ESP32-S3-DevKitC-1-N8R8.
- Módulo de relés de 8 canales, 5 V.
- Módulo de relé de un canal, 5 V.
- Protoboard.
- Cables de conexión.
- Multímetro.
- Soldador.
- Fuentes de alimentación disponibles.

## Sensor previsto

SHT31:

- Medición de temperatura.
- Medición de humedad relativa.
- Comunicación I2C.
- Alimentación lógica de 3,3 V en la configuración prevista.

## Consideraciones eléctricas

Los GPIO de STM32 y ESP32 trabajan con niveles lógicos de 3,3 V.

El módulo de relés seleccionado utiliza entradas de activación de 5 V según las especificaciones indicadas para el módulo.

No se conectarán directamente las salidas GPIO a entradas de 5 V sin verificar previamente la compatibilidad eléctrica.

Se deberá verificar:

- Topología del módulo.
- Corriente requerida por las entradas.
- Adaptación de niveles lógicos.
- Referencia común de GND cuando corresponda.
- Estado de las salidas durante reset.
- Comportamiento ante pérdida de alimentación.

Las primeras pruebas físicas utilizarán exclusivamente cargas de baja tensión DC.

No se utilizará tensión de red en protoboard.

---

# 4. Thermostat Core

El núcleo de control está implementado en C estándar y no depende de periféricos ni de una plataforma específica.

Ubicación:

```text
firmware/shared/thermostat/
├── include/
│   └── thermostat.h
└── src/
    └── thermostat.c
```

Esta separación permite reutilizar exactamente la misma lógica en:

- Simulador nativo Linux.
- Firmware STM32.
- Futuras plataformas compatibles.

## Configuración inicial

| Parámetro | Valor |
|---|---:|
| Setpoint | 24 °C |
| Diferencial | 1 °C |
| Encendido | 25 °C |
| Apagado | 23 °C |

## Histéresis

El funcionamiento automático es el siguiente:

| Temperatura | Estado del relé |
|---|---|
| Mayor o igual a 25 °C | ON |
| Entre 23 °C y 25 °C | Conserva estado anterior |
| Menor o igual a 23 °C | OFF |

La histéresis evita conmutaciones constantes cuando la temperatura se encuentra cerca del setpoint.

## Modos de funcionamiento

### AUTO

El algoritmo controla automáticamente el relé utilizando la temperatura y los umbrales configurados.

### MANUAL

Permite solicitar el encendido o apagado del relé.

### Seguridad ante fallos

La seguridad tiene prioridad sobre el modo de funcionamiento.

Ante un sensor inválido:

- El relé se apaga.
- Se informa el fallo.
- No se permite activar la salida mientras persista el error.
- Después de una falla, una solicitud manual que haya quedado activa no provoca un reencendido automático.
- Se requiere un rearme manual explícito.

Se rechazan:

- NaN.
- Valores infinitos.
- Temperaturas inferiores a -40 °C.
- Temperaturas superiores a 125 °C.

Las configuraciones inválidas también producen una salida segura.

## Diagnósticos del Thermostat Core

Los estados de falla implementados son:

- `THERMOSTAT_FAULT_NONE`.
- `THERMOSTAT_FAULT_SENSOR_INVALID`.
- `THERMOSTAT_FAULT_CONFIG_INVALID`.
- `THERMOSTAT_FAULT_MODE_INVALID`.

La detección de una falla y el resultado de la ejecución de una operación son conceptos diferentes. El núcleo puede procesar correctamente una entrada e informar que existe una condición de sensor inválido.

---

# 5. Simulador nativo

El simulador permite desarrollar, ejecutar y validar el Thermostat Core en Linux antes de disponer del hardware físico.

Se mantienen dos interfaces sobre el mismo núcleo y modelo de simulación:

- Consola interactiva tradicional para operación y diagnóstico.
- Protocolo JSONL para comunicación automatizada con procesos externos.

## Estructura

```text
simulation/native-controller/
├── include/
│   └── simulator.h
└── src/
    ├── main.c
    ├── console.c
    ├── jsonl_console.c
    ├── jsonl_main.c
    └── simulator.c
```

## Responsabilidades

### simulator.c

Implementa el modelo térmico y utiliza el Thermostat Core.

Permite:

- Inicializar el controlador y sus parámetros.
- Cambiar temperatura y setpoint.
- Configurar la potencia nominal.
- Ejecutar pasos de simulación térmica.
- Simular fallos y recuperación del sensor.
- Calcular potencia instantánea.
- Acumular y restaurar energía consumida.

### console.c y main.c

Implementan la interfaz interactiva tradicional:

- Entrada y validación de comandos.
- Visualización del estado.
- Mensajes de ayuda.
- Rechazo de entradas inválidas.
- Manejo de líneas demasiado largas.
- Finalización del programa.

### jsonl_console.c y jsonl_main.c

Implementan la interfaz de comunicación por líneas JSON.

- Cada mensaje de salida del protocolo ocupa una línea JSON.
- La salida estándar se reserva para los mensajes del protocolo.
- Los diagnósticos y la ayuda se envían por stderr.
- Los comandos remotos se correlacionan mediante UUID.
- Los resultados de los comandos y las instantáneas de estado se publican como mensajes JSON.

## Parámetros del modelo térmico

| Parámetro | Valor |
|---|---:|
| Temperatura ambiente inicial | 22 °C |
| Setpoint inicial | 24 °C |
| Diferencial | 1 °C |
| Refrigeración por paso con relé ON | 0,35 °C |
| Recuperación térmica por paso con relé OFF | 0,15 °C |
| Pasos máximos por comando | 1000 |
| Potencia nominal inicial | 1000 W |

El modelo es una simplificación para pruebas de software. No representa la dinámica térmica real de una habitación ni de un equipo de climatización.

## Potencia y energía

La potencia instantánea simulada corresponde a la potencia nominal cuando la salida está activa y no existe un fallo que fuerce el apagado.

La energía se acumula mediante un reloj independiente de los pasos térmicos:

```text
Energía (kWh) = Potencia (W) × Tiempo (s) / 3.600.000
```

La separación permite avanzar la simulación térmica y el tiempo energético de manera independiente.

La energía acumulada también puede restaurarse mediante el comando correspondiente, validando que el valor sea finito y no negativo.

---

# 6. Interfaces y comandos del simulador

## Consola tradicional

Iniciar directamente:

```bash
make simulator
```

También se puede compilar y ejecutar por separado:

```bash
make build/native_controller
./build/native_controller
```

### Comandos disponibles

| Comando | Descripción |
|---|---|
| `status` | Consultar estado del controlador |
| `temp 26` | Establecer temperatura ambiente |
| `target 20` | Cambiar temperatura objetivo |
| `rated 1000` | Configurar potencia nominal en watts |
| `advance 60` | Avanzar el reloj energético 60 segundos |
| `energy set 12.5` | Restaurar energía acumulada en kWh |
| `mode auto` | Activar modo automático |
| `mode manual` | Activar modo manual |
| `relay on` | Solicitar encendido manual |
| `relay off` | Solicitar apagado manual |
| `sensor ok` | Simular recuperación del sensor |
| `sensor fault` | Simular fallo del sensor |
| `tick` | Avanzar un paso térmico |
| `tick 9` | Avanzar nueve pasos térmicos |
| `help` | Mostrar ayuda |
| `quit` | Finalizar el simulador |

El control manual del relé requiere que el controlador esté en modo MANUAL. Las condiciones de seguridad del sensor tienen prioridad sobre la solicitud de activación.

Después de una falla de sensor, una solicitud manual que había quedado activa no provoca un reencendido automático: se requiere un rearme explícito.

## Protocolo JSONL

Iniciar:

```bash
make simulator-jsonl
```

Compilar y ejecutar por separado:

```bash
make build/native_controller_jsonl
./build/native_controller_jsonl
```

La interfaz admite los comandos locales del simulador y comandos remotos con el siguiente formato:

```text
command <uuid> <tipo> <valor>
```

Tipos de comandos remotos implementados:

| Tipo | Valor esperado |
|---|---|
| `SET_TARGET_TEMPERATURE` | Temperatura objetivo |
| `SET_THERMOSTAT_MODE` | `AUTO` o `MANUAL` |
| `SET_RELAY` | `ON` u `OFF` |

Ejemplo:

```text
command 550e8400-e29b-41d4-a716-446655440000 SET_TARGET_TEMPERATURE 20
```

El protocolo valida UUID, tipo de comando, valor, tamaño de entrada y argumentos. Los comandos no soportados o rechazados producen un resultado de error sin ejecutar una modificación inválida del controlador.

---

# 7. Pruebas automatizadas

El proyecto combina pruebas unitarias en C y pruebas de integración en Python utilizando la biblioteca estándar.

## Estructura

```text
tests/
├── unit/
│   ├── thermostat/
│   │   └── test_thermostat.c
│   └── simulator/
│       └── test_simulator.c
└── integration/
    ├── test_jsonl_protocol.py
    └── test_native_console.py
```

## Ejecutar todas las pruebas

```bash
make clean
make test
```

## Ejecutar por separado

```bash
make test-thermostat
make test-simulator
make test-jsonl
make test-console
```

## Compilar los ejecutables

```bash
make build/native_controller
make build/native_controller_jsonl
```

## Compilar y probar todo

```bash
make all
```

## Resultado validado

| Suite | Checks / casos | Fallos |
|---|---:|---:|
| Thermostat Core | 98 | 0 |
| Simulator | 168 | 0 |
| Protocolo JSONL | 5 | 0 |
| Consola tradicional | 3 | 0 |
| **Total** | **274** | **0** |

Compilación C realizada con:

```text
-std=c11
-Wall
-Wextra
-Werror
-Wpedantic
```

Las pruebas cubren, entre otros aspectos:

- Histéresis y modos de funcionamiento.
- Validación de configuración y sensores.
- Estado seguro ante fallos.
- Rearme manual después de una falla de sensor.
- Control térmico y simulación de potencia.
- Integración y restauración de energía.
- Validación de comandos y entradas inválidas.
- Protocolo JSONL, correlación de comandos y límites del parser.
- Cierre correcto de las interfaces.

Las pruebas corresponden al entorno nativo Linux. No representan todavía pruebas sobre hardware físico.

---

# 8. Estructura del proyecto

```text
CTRL-HL01/
├── docs/
│   ├── architecture.md
│   ├── development-roadmap.md
│   ├── hardware-design.md
│   └── software-design.md
├── firmware/
│   └── shared/
│       └── thermostat/
│           ├── include/
│           │   └── thermostat.h
│           └── src/
│               └── thermostat.c
├── simulation/
│   └── native-controller/
│       ├── include/
│       │   └── simulator.h
│       └── src/
│           ├── main.c
│           ├── console.c
│           ├── jsonl_console.c
│           ├── jsonl_main.c
│           └── simulator.c
├── tests/
│   ├── unit/
│   │   ├── thermostat/
│   │   │   └── test_thermostat.c
│   │   └── simulator/
│   │       └── test_simulator.c
│   └── integration/
│       ├── test_jsonl_protocol.py
│       └── test_native_console.py
├── .gitignore
├── Makefile
└── README.md
```

La estructura describe los componentes actualmente implementados. El firmware específico de cada microcontrolador y las pruebas físicas se incorporarán en sus respectivas etapas.

---

# 9. Hoja de ruta

## Etapa 1 - Estructura del proyecto

Estado: completada.

- Estructura inicial.
- Repositorio Git.
- Makefile.
- Entorno de compilación nativo.

## Etapa 2 - Thermostat Core

Estado: implementada y probada.

- Control AUTO.
- Control MANUAL.
- Histéresis.
- Validación de configuración y sensores.
- Gestión de fallos.
- Salida segura ante errores.
- Rearme manual después de una falla de sensor.
- Pruebas unitarias.

## Etapa 3 - Simulador nativo y protocolo JSONL

Estado: implementados y probados.

- Modelo térmico.
- Consola interactiva.
- Protocolo JSONL.
- Validación de comandos.
- Manejo de entradas largas.
- Control de potencia y energía.
- Restauración de energía acumulada.
- Interlock de seguridad y rearme manual.
- Pruebas unitarias y de integración.

## Etapa 4 - Documentación y primera versión

Estado: en preparación.

- Actualización de documentación técnica.
- Auditoría del repositorio.
- Validación integral.
- Preparación de la primera versión.
- Revisión previa al primer commit de esta etapa.

## Etapa 5 - Abstracción de hardware

Pendiente.

- Definir interfaces HAL propias.
- Separar lógica de periféricos.
- Definir adquisición de sensores.
- Definir interfaz de salida del relé.
- Definir estados seguros durante inicialización y reset.

## Etapa 6 - Firmware STM32

Pendiente.

- Configuración del proyecto STM32.
- Integración del Thermostat Core.
- Configuración GPIO.
- Comunicación I2C.
- Lectura del SHT31.
- Control del relé.
- Gestión de errores.
- Watchdog.
- Pruebas de firmware.

## Etapa 7 - Gateway ESP32-S3

Pendiente para hardware físico.

- Configuración del ESP32-S3.
- UART bidireccional con STM32.
- Protocolo de comunicación física.
- Wi-Fi.
- Reconexión.
- Cliente MQTT en el gateway físico.
- Diagnóstico de comunicaciones.

El protocolo JSONL y el bridge de software ya permiten probar la integración sin depender del gateway físico.

## Etapa 8 - Infraestructura MQTT

Estado: infraestructura de software validada; integración física pendiente.

- Broker Mosquitto utilizado en la integración de prueba.
- Comunicación MQTT desde el bridge de software.
- Publicación y recepción de mensajes.
- Integración con el consumidor MQTT del backend.
- Pruebas de continuidad y reconexión dentro del entorno simulado.

Pendiente para la integración física:

- Conexión del ESP32-S3 al broker.
- Definición y validación del contrato UART/MQTT físico.
- Autenticación y configuración de despliegue.
- Pruebas de desconexión y recuperación del gateway físico.

## Etapa 9 - Integración HomeLab

Estado: integración de software validada con fuente simulada.

Flujo validado:

```text
CTRL-HL01 Native Simulator
          |
         JSONL
          |
    Software Bridge
          |
         MQTT
          |
    HomeLab Backend
          |
      PostgreSQL
          |
         API
          |
    React Dashboard
```

Validaciones realizadas en el entorno de prueba:

- Comunicación del simulador con el bridge.
- Publicación y consumo de telemetría mediante MQTT.
- Persistencia de mediciones.
- Consulta de datos mediante la API.
- Visualización de telemetría en el dashboard.
- Continuidad de la información energética simulada.

Pendiente:

- Sustituir el simulador por el STM32 físico.
- Incorporar el ESP32-S3 como gateway físico.
- Validar las comunicaciones UART.
- Validar sensores y actuadores reales.
- Verificar la integración completa con el dispositivo físico.

## Etapa 10 - Validación integral física

Pendiente.

- Pruebas de sensores físicos.
- Pruebas de actuadores.
- Pruebas de pérdida de Wi-Fi.
- Pruebas de caída del broker.
- Pruebas de reinicio del gateway.
- Pruebas de reinicio del STM32.
- Verificación de autonomía local.
- Verificación de estados seguros.
- Integración completa con HomeLab utilizando hardware real.

---

# 10. Criterios de aceptación

Cada etapa deberá contar con:

1. Implementación identificable.
2. Pruebas reproducibles.
3. Compilación sin errores.
4. Documentación actualizada.
5. Evidencia de validación.
6. Revisión antes de avanzar.

No se considerará validada una integración física únicamente porque compile el firmware o funcione el simulador.

---

# 11. Seguridad y límites del prototipo

El relé de prueba representa un actuador de baja tensión y no una instalación de climatización real.

Antes de conectar hardware se verificarán las características eléctricas de cada interfaz.

No se utilizará tensión de red en protoboard.

La autonomía local del controlador es un requisito arquitectónico: una pérdida de Wi-Fi, MQTT o backend no debe impedir la regulación térmica local.

---

# 12. Licencia

Pendiente de definir.
