# CTRL-HL01
## Controlador ambiental inteligente IoT

CTRL-HL01 es un proyecto de sistemas embebidos orientado al desarrollo de un controlador ambiental inteligente con regulación térmica local, adquisición de sensores, control de actuadores y conectividad IoT.

El Thermostat Core, las interfaces compartidas de entrada y salida, el controlador de aplicación y los adaptadores simulados están implementados y validados en Linux. El simulador expone temperatura y humedad mediante el protocolo JSONL versión 2, con validez independiente para cada medición. La integración anterior con HomeLab fue validada utilizando el contrato previo. La adaptación del bridge, MQTT, backend, persistencia, API y frontend al nuevo contrato JSONL v2 es la siguiente etapa de desarrollo. La implementación y validación física con STM32 y ESP32-S3 también permanecen pendientes.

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

# 4. Thermostat Core y controlador compartido

El software de control está dividido en dos componentes: un núcleo de decisión portable y un controlador de aplicación que coordina la adquisición ambiental y la aplicación de las salidas.

## 4.1. Thermostat Core

El núcleo está implementado en C estándar y no depende de periféricos ni de una plataforma específica.

Ubicación:

    firmware/shared/thermostat/
    ├── include/
    │   └── thermostat.h
    └── src/
        └── thermostat.c

Se reutiliza desde el simulador nativo y será reutilizado por el futuro firmware STM32.

### Configuración inicial

| Parámetro | Valor |
|---|---:|
| Setpoint | 24 °C |
| Diferencial | 1 °C |
| Encendido | 25 °C |
| Apagado | 23 °C |

### Histéresis

| Temperatura | Estado del relé |
|---|---|
| Mayor o igual a 25 °C | ON |
| Entre 23 °C y 25 °C | Conserva estado anterior |
| Menor o igual a 23 °C | OFF |

### Seguridad

Una temperatura inválida fuerza el apagado del relé.

La recuperación del sensor no reactiva automáticamente una solicitud manual que hubiera quedado activa antes de la falla.

El núcleo rechaza temperaturas no finitas y valores fuera del rango de -40 °C a 125 °C.

## 4.2. Interfaces compartidas de entrada y salida

Ubicación:

    firmware/shared/controller/
    ├── include/
    │   ├── thermostat_io.h
    │   └── thermostat_controller.h
    └── src/
        └── thermostat_controller.c

`thermostat_io.h` define interfaces independientes de la plataforma para el sensor ambiental y el relé.

`thermostat_controller.c` implementa el controlador de aplicación que coordina esas interfaces con Thermostat Core.

### Muestra ambiental

El contrato representa temperatura y humedad relativa como mediciones independientes:

    typedef struct {
        float temperature_c;
        float relative_humidity_percent;
        bool temperature_valid;
        bool humidity_valid;
    } thermostat_environment_sample_t;

La interfaz `read_environment` distingue el resultado de la transacción de comunicación de la validez individual de las mediciones.

- Si la comunicación falla, ambas mediciones se consideran inválidas.
- Si la comunicación funciona, cada medición conserva su propio indicador de validez.
- Una temperatura válida permite continuar el control térmico aunque la humedad sea inválida.
- La humedad no se utiliza para decidir el encendido o apagado del termostato.

El controlador valida los siguientes rangos:

| Medición | Rango admitido |
|---|---:|
| Temperatura | -40 a 125 °C |
| Humedad relativa | 0 a 100 % |

Los valores no finitos también se rechazan.

### Controlador de aplicación

`thermostat_controller_t` mantiene la configuración, las entradas, la última muestra ambiental, el estado del núcleo, la salida de control y el estado de las interfaces.

También informa:

- Estado de comunicación con el sensor.
- Estado de validez de temperatura.
- Estado de validez de humedad.
- Diagnóstico del controlador.
- Fallas enclavadas del actuador.

Una falla al aplicar la salida segura del relé activa un bloqueo del actuador.

La recuperación de disponibilidad no elimina automáticamente ese bloqueo: se requiere una operación explícita de rearme.

La salida calculada por el controlador no representa necesariamente una confirmación física del contacto del relé. La interfaz informa el resultado de la operación solicitada, pero todavía no incorpora realimentación eléctrica del contacto.

### Límite de implementación

Las interfaces y el controlador de aplicación están implementados y probados con adaptadores simulados en Linux.

Todavía no existe una implementación STM32 HAL del SHT31 por I2C ni un driver físico del módulo de relé.

---

# 5. Simulador nativo

El simulador permite desarrollar y validar el controlador en Linux antes de disponer del hardware físico.

Utiliza el mismo Thermostat Core y el mismo controlador de aplicación compartido. Las interfaces de sensor y relé se implementan mediante adaptadores simulados.

## Estructura

    firmware/shared/
    ├── controller/
    │   ├── include/
    │   │   ├── thermostat_io.h
    │   │   └── thermostat_controller.h
    │   └── src/
    │       └── thermostat_controller.c
    └── thermostat/
        ├── include/
        │   └── thermostat.h
        └── src/
            └── thermostat.c

    simulation/native-controller/
    ├── include/
    │   ├── simulated_sensor.h
    │   ├── simulated_relay.h
    │   └── simulator.h
    └── src/
        ├── simulated_sensor.c
        ├── simulated_relay.c
        ├── simulator.c
        ├── console.c
        ├── main.c
        ├── jsonl_console.c
        └── jsonl_main.c

## 5.1. Sensor ambiental simulado

El sensor simulado mantiene:

- Temperatura.
- Humedad relativa.
- Disponibilidad de comunicación.
- Validez de temperatura.
- Validez de humedad.

Los valores ambientales iniciales son 22 °C y 45 % de humedad relativa.

La comunicación y la validez de cada medición pueden modificarse independientemente.

Una falla de comunicación invalida ambas mediciones, mientras que una falla individual no invalida automáticamente la otra.

El modelo térmico modifica la temperatura según el estado del relé. La humedad permanece estable salvo que se modifique explícitamente mediante la interfaz del simulador.

## 5.2. Relé simulado

El adaptador simulado implementa la interfaz de salida del controlador.

Permite probar:

- Encendido y apagado.
- Fallas al aplicar órdenes.
- Intento de llevar la salida a estado seguro.
- Bloqueo del actuador.
- Recuperación y rearme explícito.

El estado aceptado por el adaptador se mantiene separado de la decisión calculada por el controlador.

## 5.3. Modelo térmico, potencia y energía

| Parámetro | Valor |
|---|---:|
| Temperatura inicial | 22 °C |
| Humedad inicial | 45 % |
| Setpoint inicial | 24 °C |
| Diferencial | 1 °C |
| Refrigeración por paso con relé ON | 0,35 °C |
| Recuperación térmica por paso con relé OFF | 0,15 °C |
| Pasos máximos por comando | 1000 |
| Potencia nominal inicial | 1000 W |

La potencia instantánea y la energía se calculan mediante modelos simplificados para pruebas de software.

No representan el consumo ni la dinámica térmica real de un equipo.

La energía acumulada se puede avanzar y restaurar independientemente de los pasos térmicos.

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

La interfaz JSONL permite la comunicación automatizada entre el simulador y procesos externos.

Es un protocolo de software que se ejecuta en Linux; no es el protocolo UART físico previsto para STM32 y ESP32-S3.

Iniciar:

    make simulator-jsonl

Compilar y ejecutar por separado:

    make build/native_controller_jsonl
    ./build/native_controller_jsonl

### Versión del contrato

Las instantáneas de estado utilizan `schemaVersion: 2`.

| Campo | Significado |
|---|---|
| `temperatureC` | Temperatura medida o `null` si es inválida |
| `temperatureValid` | Validez individual de temperatura |
| `relativeHumidityPercent` | Humedad relativa medida o `null` si es inválida |
| `humidityValid` | Validez individual de humedad |
| `communicationAvailable` | Resultado de la última transacción de comunicación |
| `sensorValid` | Campo conservado por compatibilidad; equivale a `temperatureValid` |
| `targetTemperatureC` | Temperatura objetivo |
| `mode` | Modo `AUTO` o `MANUAL` |
| `relayOn` | Estado aceptado por el adaptador del relé simulado |
| `actuatorFault` | Indica un bloqueo por falla del actuador |
| `fault` | Diagnóstico del Thermostat Core |
| `ratedPowerWatts` | Potencia nominal simulada |
| `instantaneousPowerWatts` | Potencia instantánea simulada |
| `energyConsumedKwh` | Energía acumulada |

La validez individual no debe deducirse del estado de comunicación.

Una transacción puede completarse correctamente y, aun así, una de las mediciones puede ser inválida.

### Comandos ambientales de simulación

| Comando | Función |
|---|---|
| `humidity 62.5` | Cambiar humedad relativa |
| `temperature-valid fault` | Invalidar solamente temperatura |
| `temperature-valid ok` | Recuperar validez de temperatura |
| `humidity-valid fault` | Invalidar solamente humedad |
| `humidity-valid ok` | Recuperar validez de humedad |
| `sensor fault` | Simular una falla de comunicación |
| `sensor ok` | Recuperar la comunicación |

Los comandos `humidity` validan el rango de 0 a 100 %.

### Comandos remotos

Formato:

    command <uuid> <tipo> <valor>

Tipos admitidos:

| Tipo | Valor esperado |
|---|---|
| `SET_TARGET_TEMPERATURE` | Temperatura objetivo |
| `SET_THERMOSTAT_MODE` | `AUTO` o `MANUAL` |
| `SET_RELAY` | `ON` u `OFF` |

Los resultados de los comandos y las instantáneas de estado son mensajes JSON independientes.

El identificador UUID permite correlacionar el resultado de cada comando.

La migración de HomeLab al contrato JSONL v2 todavía está pendiente. La integración anterior con HomeLab se validó mediante el simulador utilizando el contrato previo.

---

# 7. Pruebas automatizadas

El proyecto combina pruebas unitarias en C y pruebas de integración en Python utilizando la biblioteca estándar.

## Estructura

    tests/
    ├── unit/
    │   ├── thermostat/
    │   │   └── test_thermostat.c
    │   ├── controller/
    │   │   └── test_controller.c
    │   └── simulator/
    │       └── test_simulator.c
    └── integration/
        ├── test_jsonl_protocol.py
        └── test_native_console.py

## Ejecutar todas las pruebas

    make clean && make test

Compilar todos los ejecutables y ejecutar todas las pruebas:

    make clean && make all

## Ejecutar suites individuales

    make test-thermostat
    make test-controller
    make test-simulator
    make test-jsonl
    make test-console

## Compilar los ejecutables

    make build/native_controller
    make build/native_controller_jsonl

## Resultado validado

Última ejecución integral nativa registrada:

| Suite | Checks / casos | Fallos |
|---|---:|---:|
| Thermostat Core | 98 | 0 |
| Thermostat Controller | 190 | 0 |
| Simulator | 270 | 0 |
| Integración JSONL v2 | 6 | 0 |
| Consola tradicional | 3 | 0 |
| **Total** | **567** | **0** |

Compilación C realizada con:

    -std=c11
    -Wall
    -Wextra
    -Werror
    -Wpedantic

Las pruebas cubren:

- Histéresis y modos de funcionamiento.
- Validación de configuración y temperatura.
- Validez independiente de temperatura y humedad.
- Fallas de comunicación y recuperación.
- Interbloqueo y rearme seguro.
- Fallas de escritura del relé y bloqueo del actuador.
- Control térmico y simulación de potencia.
- Integración y restauración de energía.
- Contrato JSONL v2 y sus comandos ambientales.
- Validación de comandos y entradas inválidas.
- Límites del parser, EOF y líneas demasiado largas.

Los resultados corresponden al entorno nativo Linux. No representan todavía pruebas de adquisición I2C, salidas GPIO ni comportamiento eléctrico con hardware físico.

---

# 8. Estructura del proyecto

    CTRL-HL01/
    ├── docs/
    │   ├── architecture.md
    │   ├── development-roadmap.md
    │   ├── hardware-design.md
    │   └── software-design.md
    ├── firmware/
    │   └── shared/
    │       ├── controller/
    │       │   ├── include/
    │       │   │   ├── thermostat_io.h
    │       │   │   └── thermostat_controller.h
    │       │   └── src/
    │       │       └── thermostat_controller.c
    │       └── thermostat/
    │           ├── include/
    │           │   └── thermostat.h
    │           └── src/
    │               └── thermostat.c
    ├── simulation/
    │   └── native-controller/
    │       ├── include/
    │       │   ├── simulated_sensor.h
    │       │   ├── simulated_relay.h
    │       │   └── simulator.h
    │       └── src/
    │           ├── simulated_sensor.c
    │           ├── simulated_relay.c
    │           ├── simulator.c
    │           ├── console.c
    │           ├── main.c
    │           ├── jsonl_console.c
    │           └── jsonl_main.c
    ├── tests/
    │   ├── unit/
    │   │   ├── thermostat/
    │   │   │   └── test_thermostat.c
    │   │   ├── controller/
    │   │   │   └── test_controller.c
    │   │   └── simulator/
    │   │       └── test_simulator.c
    │   └── integration/
    │       ├── test_jsonl_protocol.py
    │       └── test_native_console.py
    ├── .gitignore
    ├── Makefile
    └── README.md

Esta estructura corresponde al software actualmente presente.

Los drivers STM32, el firmware ESP32-S3 y el protocolo UART físico se incorporarán en sus respectivas etapas.

---

# 9. Hoja de ruta

## Etapa 1 - Estructura del proyecto

Completada.

- Estructura inicial.
- Repositorio Git.
- Makefile y entorno nativo.

## Etapa 2 - Thermostat Core

Implementada y probada.

- Control AUTO y MANUAL.
- Histéresis.
- Validación de configuración y temperatura.
- Gestión de fallas y estado seguro.
- Rearme manual después de una falla del sensor.

## Etapa 3 - Simulador nativo y JSONL v2

Implementada y probada.

- Modelo térmico, potencia y energía.
- Adaptadores simulados de sensor y relé.
- Consola tradicional.
- Protocolo JSONL versión 2.
- Mediciones ambientales con validez independiente.
- Pruebas unitarias y de integración.

## Etapa 4 - Documentación y primera versión

En revisión.

- Documentación técnica actualizada.
- Auditoría de consistencia.
- Validación integral.
- Preparación de la primera versión local.

## Etapa 5 - Interfaces compartidas y controlador de aplicación

Implementada y probada en Linux.

- Contrato ambiental independiente de la plataforma.
- Interfaz de lectura de temperatura y humedad.
- Interfaz de escritura del relé.
- Controlador de aplicación compartido.
- Gestión de fallas de sensor y actuador.
- Rearme explícito del actuador.
- Adaptadores simulados.

Esta etapa no equivale a disponer de drivers STM32 ni de hardware físico validado.

## Etapa 6 - Adaptación de HomeLab al contrato JSONL v2

Pendiente. Es la siguiente etapa de desarrollo.

- Actualizar el bridge para reconocer `schemaVersion: 2`.
- Transportar temperatura y humedad con validez independiente.
- Mantener separado el estado de comunicación.
- Adaptar capacidades y mediciones.
- Actualizar mensajes MQTT y sus consumidores.
- Adaptar validaciones y persistencia del backend.
- Verificar representación y consulta mediante la API.
- Incorporar los datos ambientales al frontend.
- Actualizar las pruebas de integración de extremo a extremo.

La integración anterior con el simulador ya había sido validada con el contrato previo. Esta etapa migra ese flujo al nuevo contrato.

## Etapa 7 - Firmware STM32

Pendiente.

- Configurar STM32 Nucleo-F446RE.
- Implementar el adaptador I2C del SHT31.
- Implementar el adaptador GPIO del relé.
- Integrar el controlador de aplicación y Thermostat Core sin duplicar su lógica.
- Configurar la ejecución periódica.
- Validar arranque seguro, fallas y rearme.
- Probar inicialmente con cargas de baja tensión DC.

## Etapa 8 - Gateway ESP32-S3

Pendiente.

- Configurar Wi-Fi y UART.
- Definir e implementar el protocolo físico STM32-ESP32-S3.
- Implementar cliente MQTT.
- Gestionar reconexión y diagnóstico.
- Reenviar comandos y telemetría sin asumir autoridad sobre el control térmico.

## Etapa 9 - Integración MQTT física

Pendiente.

- Conectar el gateway físico al broker.
- Validar publicación y recepción de telemetría.
- Validar el reenvío de comandos.
- Verificar recuperación ante desconexiones.
- Mantener la autonomía del controlador local.

## Etapa 10 - Integración física con HomeLab

Pendiente.

- Incorporar el STM32 como fuente física de telemetría.
- Incorporar el ESP32-S3 como gateway.
- Integrar el protocolo UART con el gateway.
- Validar los contratos MQTT físicos.
- Verificar el ciclo de comandos y confirmaciones.
- Comprobar permisos y autorización desde HomeLab.

## Etapa 11 - Validación integral física

Pendiente.

- Verificar sensor, actuador, UART y MQTT.
- Probar pérdida y recuperación de alimentación.
- Probar fallas de red y reinicios.
- Confirmar autonomía local.
- Validar estados seguros y estabilidad prolongada.

La simulación nativa no sustituye las pruebas eléctricas y funcionales del hardware.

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
