# CTRL-HL01 - Diseño de software

## 1. Propósito

Este documento describe la estructura del software, la lógica de control, las interfaces, las reglas de validación y la estrategia de pruebas de CTRL-HL01.

La arquitectura separa la lógica de control independiente de la plataforma de las implementaciones específicas de hardware.

El núcleo de control y el simulador nativo están implementados y probados en Linux. También se validó el flujo de integración de software con HomeLab utilizando el simulador nativo.

La integración con el hardware físico STM32 y ESP32-S3 permanece pendiente.

## 2. Arquitectura de software

La arquitectura del software está organizada en las siguientes áreas:

1. Thermostat Core compartido.
2. Interfaces compartidas de entrada y salida.
3. Controlador de aplicación.
4. Adaptadores de hardware o simulación.
5. Interfaces de comunicación.
6. Firmware específico de los microcontroladores.
7. Integración con HomeLab.

La lógica de control compartida está implementada en C estándar y puede compilarse independientemente de los microcontroladores de destino.

Estado actual:

| Componente | Estado |
|---|---|
| Thermostat Core compartido | Implementado y probado |
| Interfaces compartidas de E/S | Implementadas y probadas |
| Controlador de aplicación compartido | Implementado y probado en Linux |
| Adaptador simulado de sensor | Implementado y probado |
| Adaptador simulado de relé | Implementado y probado |
| Simulador térmico nativo | Implementado y probado |
| Consola tradicional | Implementada y probada |
| Protocolo JSONL v2 | Implementado y probado |
| Integración anterior con HomeLab | Validada con el contrato anterior |
| Migración de HomeLab a JSONL v2 | Pendiente |
| Firmware STM32 | Pendiente |
| Firmware ESP32-S3 | Pendiente |
| Comunicación UART física | Pendiente |
| Validación con hardware físico | Pendiente |

---

## 3. Thermostat Core

Ubicación:

```text
firmware/shared/thermostat/
├── include/
│   └── thermostat.h
└── src/
    └── thermostat.c
```

El Thermostat Core contiene la lógica de decisión del controlador.

No accede directamente a:

- GPIO.
- I2C.
- UART.
- Wi-Fi.
- MQTT.
- STM32 HAL.
- ESP-IDF.

Esto permite reutilizarlo en el simulador nativo y en futuros firmwares embebidos.

El núcleo recibe una configuración, mediciones de entrada y solicitudes de funcionamiento. Evalúa las condiciones actuales y produce una salida de control.

El simulador y los futuros adaptadores de hardware son responsables de adquirir las entradas y aplicar la salida resultante.

## 4. Tipos y estructuras del dominio

### thermostat_mode_t

Modos de funcionamiento:

- `THERMOSTAT_MODE_AUTO`.
- `THERMOSTAT_MODE_MANUAL`.

### thermostat_fault_t

Condiciones de falla:

- `THERMOSTAT_FAULT_NONE`.
- `THERMOSTAT_FAULT_SENSOR_INVALID`.
- `THERMOSTAT_FAULT_CONFIG_INVALID`.
- `THERMOSTAT_FAULT_MODE_INVALID`.

### thermostat_config_t

Configuración:

- `target_temperature_c`.
- `differential_c`.

### thermostat_input_t

Datos de entrada:

- `mode`.
- `manual_relay_on`.
- `sensor_valid`.
- `temperature_c`.

### thermostat_output_t

Resultado del control:

- `relay_on`.
- `fault`.

### thermostat_state_t

Estado persistente del control:

- `relay_on`.
- `manual_rearm_required`.

El estado persistente permite conservar el comportamiento de histéresis y aplicar un mecanismo de rearme seguro después de una falla del sensor.

## 5. Algoritmo del termostato

Configuración inicial:

| Parámetro | Valor |
|---|---:|
| Temperatura objetivo | 24 °C |
| Diferencial | 1 °C |
| Umbral superior | 25 °C |
| Umbral inferior | 23 °C |

Para el control de refrigeración:

```text
Si temperatura >= 25 °C:
    Relé ENCENDIDO

Si temperatura <= 23 °C:
    Relé APAGADO

Si 23 °C < temperatura < 25 °C:
    Conservar el estado anterior del relé
```

Se conserva el estado anterior para implementar la histéresis.

### Modo AUTO

El controlador determina el estado del relé utilizando la temperatura actual y los umbrales configurados.

### Modo MANUAL

El controlador sigue la solicitud manual de encendido o apagado del relé, siempre que las condiciones de seguridad permitan la activación.

### Prioridad de seguridad

Las condiciones de seguridad tienen prioridad sobre el modo de funcionamiento.

Una falla del sensor fuerza el apagado del relé e impide su activación.

El control manual también incorpora un mecanismo de rearme seguro:

1. Una falla del sensor fuerza el apagado del relé.
2. El núcleo activa `manual_rearm_required`.
3. La recuperación del sensor no restaura una solicitud manual que hubiera quedado activa.
4. Una solicitud manual explícita de apagado elimina el requisito de rearme.
5. Una solicitud manual posterior de encendido puede activar el relé si las demás condiciones son válidas.

Este mecanismo evita que una salida se reactive automáticamente después de recuperar el sensor.

## 6. Reglas de validación

El núcleo valida:

- Punteros nulos.
- Parámetros de configuración.
- Modo de funcionamiento.
- Validez del sensor.
- Valores de temperatura finitos.
- Rango admitido de temperatura del sensor.

Rango de temperatura admitido:

```text
-40 °C a 125 °C
```

Restricciones de configuración:

- La temperatura objetivo debe encontrarse dentro del rango admitido.
- El diferencial debe ser mayor que cero.
- El diferencial no debe superar los 10 °C.
- Los umbrales superior e inferior calculados deben permanecer dentro del rango admitido.

Los valores NaN e infinitos son rechazados.

Un modo de funcionamiento inválido produce `THERMOSTAT_FAULT_MODE_INVALID` y fuerza el apagado del relé.

Las invocaciones inválidas de la API y las fallas detectadas durante el funcionamiento tienen semánticas de retorno y diagnóstico diferentes.

## 7. Gestión de fallas

### Sensor inválido

El controlador:

- Informa `THERMOSTAT_FAULT_SENSOR_INVALID`.
- Fuerza el apagado del relé.
- Activa el requisito de rearme manual.
- Impide la activación manual mientras el sensor permanezca inválido.
- Impide la restauración automática de una solicitud manual que hubiera quedado activa después de recuperar el sensor.

Un procesamiento ejecutado correctamente que informa una falla del sensor es diferente de una invocación inválida de la API.

### Configuración inválida

Una configuración inválida es rechazada.

Cuando una configuración inválida impide el funcionamiento confiable del controlador, la salida debe permanecer en un estado seguro.

### Modo de funcionamiento inválido

Un modo de funcionamiento inválido:

- Fuerza el apagado del relé.
- Informa `THERMOSTAT_FAULT_MODE_INVALID`.
- Devuelve un resultado de operación fallida.

### Parámetros inválidos de la API

Los argumentos obligatorios nulos y las invocaciones inválidas de la API producen un resultado de operación fallida.

La implementación intenta mantener la salida en un estado seguro siempre que disponga de una estructura de salida válida.

La semántica exacta de los valores de retorno está definida en la API pública y se verifica mediante las pruebas unitarias.

## 8. Simulador nativo

Ubicación:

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

El simulador nativo utiliza Thermostat Core y el controlador de aplicación compartidos.

Las implementaciones de sensor y relé son adaptadores simulados, no drivers físicos.

### Sensor simulado

Mantiene temperatura, humedad relativa, disponibilidad de comunicación y validez individual de ambas mediciones.

La comunicación puede fallar independientemente de los errores individuales de lectura.

Una falla de comunicación invalida ambas mediciones. Un error individual de temperatura no invalida automáticamente la humedad, y viceversa.

La simulación comienza con 22 °C y 45 % de humedad relativa. La humedad no varía automáticamente con el modelo térmico.

### Relé simulado

Implementa la interfaz de salida del controlador.

Permite verificar el estado solicitado, fallas de escritura, intentos de salida segura y rearme explícito del actuador.

### Responsabilidades de simulator.c

- Inicialización del simulador.
- Integración con el controlador de aplicación.
- Modelo térmico.
- Cambios de modo y temperatura.
- Configuración de potencia.
- Simulación de fallas y recuperación del sensor.
- Control de disponibilidad del relé.
- Simulación independiente de validez de mediciones.
- Cálculo de potencia y energía.
- Acceso al estado del simulador.

---

## 9. Modelo de simulación térmica

Valores predeterminados:

| Parámetro | Valor |
|---|---:|
| Temperatura ambiente inicial | 22,0 °C |
| Temperatura objetivo | 24,0 °C |
| Diferencial | 1,0 °C |
| Refrigeración por paso | 0,35 °C |
| Recuperación térmica por paso | 0,15 °C |
| Potencia nominal inicial | 1000 W |

En cada paso de simulación:

1. El controlador evalúa las entradas actuales.
2. Se actualiza el estado del relé.
3. La temperatura simulada cambia según el estado del relé.
4. La temperatura se mantiene dentro del rango admitido.

Cuando el relé está ENCENDIDO, la temperatura simulada disminuye 0,35 °C por paso.

Cuando el relé está APAGADO, la temperatura simulada aumenta 0,15 °C por paso.

El modelo es intencionalmente sencillo.

Se utiliza para validar el comportamiento del control, no para predecir la temperatura real de una habitación ni el rendimiento de un equipo.

## 10. Modelo de potencia y energía

El simulador incorpora un modelo simplificado de potencia y consumo energético.

### Potencia nominal

La potencia nominal representa el consumo simulado del equipo controlado.

El valor inicial es de 1000 W.

El simulador valida el valor configurado y permite modificarlo durante la ejecución.

### Potencia instantánea

La potencia instantánea se calcula a partir de la salida del controlador.

Cuando el relé está activo y no existe una falla que fuerce el apagado:

```text
instantaneous_power_watts = rated_power_watts
```

En cualquier otro caso:

```text
instantaneous_power_watts = 0
```

### Acumulación de energía

La energía se acumula independientemente de los pasos de simulación térmica.

La fórmula utilizada es:

```text
Energía (kWh) = Potencia (W) × Tiempo transcurrido (segundos) / 3.600.000
```

El simulador proporciona una operación explícita para avanzar el tiempo energético.

Esta separación permite avanzar la simulación térmica y el tiempo transcurrido para el cálculo energético de manera independiente.

### Restauración de energía

El simulador permite restaurar un valor de energía acumulada.

La operación valida que el valor sea finito y no negativo.

La restauración de energía no modifica directamente el estado del relé ni la potencia instantánea.

## 11. Interfaz de consola tradicional

La consola tradicional proporciona una interfaz interactiva para probar y diagnosticar el controlador.

Comandos disponibles:

| Comando | Función |
|---|---|
| `status` | Mostrar el estado actual |
| `temp VALUE` | Cambiar la temperatura ambiente simulada |
| `target VALUE` | Cambiar la temperatura objetivo |
| `rated WATTS` | Configurar la potencia nominal |
| `advance SECONDS` | Avanzar el reloj energético |
| `energy set KWH` | Restaurar la energía acumulada |
| `mode auto` | Seleccionar el modo automático |
| `mode manual` | Seleccionar el modo manual |
| `relay on` | Solicitar encendido manual |
| `relay off` | Solicitar apagado manual |
| `sensor ok` | Recuperar la validez del sensor |
| `sensor fault` | Simular una falla del sensor |
| `tick` | Avanzar un paso de simulación térmica |
| `tick N` | Avanzar N pasos de simulación térmica |
| `help` | Mostrar la ayuda |
| `quit` | Salir |

Los comandos del relé requieren que el controlador esté en modo MANUAL.

El interbloqueo de seguridad tiene prioridad sobre la activación manual.

El analizador de comandos rechaza:

- Parámetros faltantes.
- Parámetros adicionales.
- Comandos desconocidos.
- Valores numéricos inválidos.
- NaN e infinito.
- Temperaturas fuera de rango.
- Valores inválidos de potencia o energía.
- Cantidades de pasos fuera del rango admitido.
- Líneas de entrada demasiado largas.

La recepción de EOF debe finalizar el programa correctamente.

## 12. Interfaz de comunicación JSONL

La interfaz JSONL proporciona un canal de comunicación estructurado entre el simulador nativo y procesos externos.

Está diseñada para permitir la integración automatizada sin depender de los microcontroladores físicos.

### Entrada y salida

- La entrada estándar recibe comandos.
- La salida estándar emite mensajes JSON.
- La salida de error estándar recibe diagnósticos y mensajes de ayuda.
- Cada mensaje de salida del protocolo ocupa una línea.

La interfaz emite una instantánea inicial del estado y publica el estado actualizado después de ejecutar una operación.

### Versión 2 del contrato de telemetría

Las instantáneas utilizan `schemaVersion: 2`.

| Campo | Descripción |
|---|---|
| `temperatureC` | Temperatura medida o `null` si es inválida |
| `temperatureValid` | Validez de la medición de temperatura |
| `relativeHumidityPercent` | Humedad relativa o `null` si es inválida |
| `humidityValid` | Validez de la medición de humedad |
| `communicationAvailable` | Resultado de la última comunicación con el sensor |
| `sensorValid` | Campo de compatibilidad equivalente a `temperatureValid` |
| `targetTemperatureC` | Temperatura objetivo |
| `mode` | Modo de operación |
| `relayOn` | Estado aceptado por el adaptador de relé simulado |
| `actuatorFault` | Bloqueo por falla del actuador |
| `fault` | Diagnóstico del núcleo |
| `ratedPowerWatts` | Potencia nominal simulada |
| `instantaneousPowerWatts` | Potencia instantánea simulada |
| `energyConsumedKwh` | Energía acumulada |

La validez individual de las mediciones no debe inferirse a partir de `communicationAvailable`.

Una comunicación exitosa puede producir una muestra donde solo una de las dos mediciones sea válida.

### Comandos ambientales

| Comando | Resultado |
|---|---|
| `humidity 62.5` | Modifica la humedad relativa |
| `temperature-valid fault` | Invalida solamente temperatura |
| `temperature-valid ok` | Recupera temperatura |
| `humidity-valid fault` | Invalida solamente humedad |
| `humidity-valid ok` | Recupera humedad |
| `sensor fault` | Invalida la comunicación y ambas mediciones |
| `sensor ok` | Recupera la comunicación |

### Comandos remotos

Los comandos remotos utilizan el formato:

    command <uuid> <type> <value>

Tipos admitidos:

| Tipo | Valor esperado |
|---|---|
| `SET_TARGET_TEMPERATURE` | Temperatura objetivo numérica |
| `SET_THERMOSTAT_MODE` | `AUTO` o `MANUAL` |
| `SET_RELAY` | `ON` u `OFF` |

Los resultados se emiten como mensajes `command-result` separados de las instantáneas de estado.

La interfaz valida UUID, tipo de comando, valor, tamaño de entrada y argumentos.

JSONL es un protocolo de software ejecutado en Linux. No es el protocolo UART físico previsto para la comunicación entre STM32 y ESP32-S3.

La adaptación del bridge y HomeLab al contrato JSONL v2 todavía está pendiente.

---

## 13. Interfaces compartidas y abstracción del hardware

La separación entre lógica de control e interfaces de entrada/salida ya está implementada en la capa compartida.

Estructura:

    firmware/shared/controller/
    ├── include/
    │   ├── thermostat_io.h
    │   └── thermostat_controller.h
    └── src/
        └── thermostat_controller.c

### Contrato de sensor

El callback `read_environment` entrega una muestra con temperatura y humedad relativa.

El retorno booleano representa el resultado de la transacción de comunicación. Los campos `temperature_valid` y `humidity_valid` informan de manera independiente la validez de cada medición.

El controlador aplica validaciones de finitud y rango. Si la comunicación falla, ambas mediciones quedan invalidadas.

### Contrato de relé

La interfaz `write_relay` recibe el estado solicitado.

Su retorno indica el resultado de la operación de escritura. No representa realimentación física del contacto.

Una falla en la escritura de la salida segura activa el bloqueo del actuador. La recuperación de disponibilidad requiere rearme explícito.

### Controlador de aplicación

La aplicación compartida:

1. Adquiere la muestra ambiental mediante la interfaz de sensor.
2. Conserva el estado de comunicación.
3. Valida independientemente temperatura y humedad.
4. Entrega al Thermostat Core la entrada térmica correspondiente.
5. Aplica la salida por medio de la interfaz de relé.
6. Informa estados y fallas.

El Thermostat Core continúa siendo independiente de STM32 HAL y ESP-IDF.

### Estado de implementación

Las interfaces compartidas, el controlador de aplicación y los adaptadores simulados están implementados y probados en Linux.

Todavía están pendientes:

- Driver físico I2C del SHT31.
- Inicialización y gestión del periférico I2C.
- Driver físico GPIO del relé.
- Adaptación eléctrica de niveles.
- Aplicación STM32.
- Validación de las condiciones de arranque, reinicio y salida segura sobre hardware real.

Por lo tanto, la abstracción lógica y sus contratos están implementados, pero la HAL física STM32 todavía no está terminada.

---

## 14. Software del gateway ESP32

El futuro firmware ESP32 gestionará:

- Wi-Fi.
- Cliente MQTT.
- Comunicación UART.
- Serialización y análisis de mensajes.
- Reconexión.
- Diagnóstico del gateway.
- Reenvío de comandos.

No debe modificar de manera independiente el estado físico del relé.

Los comandos recibidos mediante MQTT deberán reenviarse al STM32 y ser confirmados de acuerdo con la respuesta del controlador.

La integración de software nativa ya permite validar la comunicación entre el simulador, el bridge y MQTT.

Esto no reemplaza la futura implementación del firmware ESP32.

## 15. Protocolos de comunicación

Es necesario distinguir dos interfaces de comunicación diferentes.

### Interfaz JSONL nativa

Implementada y probada.

Permite que el simulador nativo intercambie comandos e instantáneas de estado con procesos externos.

El contrato actual es la versión 2 e incorpora:

- Temperatura y validez independiente.
- Humedad relativa y validez independiente.
- Disponibilidad de comunicación con el sensor.
- Compatibilidad mediante el campo `sensorValid`.
- Información del controlador y del actuador.

Se utiliza como interfaz entre el simulador nativo y procesos externos. La adaptación del bridge al contrato v2 todavía está pendiente.

### Protocolo UART físico

Pendiente de implementación.

Antes de implementarlo se deberán definir:

- Encuadre de mensajes.
- Tipos de mensajes.
- Versión del protocolo.
- Identificadores de secuencia.
- Estructura de los datos.
- Representación numérica.
- Informe de errores.
- Comportamiento ante tiempos de espera agotados.
- Tratamiento de mensajes inválidos.
- Tratamiento de comandos duplicados.

El protocolo deberá distinguir:

- Telemetría ambiental.
- Validez individual de mediciones.
- Estado de comunicación del sensor.
- Estado del controlador.
- Modo de funcionamiento.
- Solicitudes de comandos remotos.
- Confirmaciones de comandos.
- Informes de fallas.
- Diagnósticos del gateway.

El protocolo UART físico deberá preservar las reglas de seguridad del controlador y no permitirá que el gateway omita el Thermostat Core.

---

## 16. Contrato MQTT e integración con HomeLab

La integración anterior permitió validar la comunicación entre el simulador nativo, el bridge de software, el broker MQTT y el backend de HomeLab.

El flujo anterior es:

    Simulador nativo
          |
         JSONL
          |
     Software Bridge
          |
         MQTT
          |
     Backend HomeLab
          |
      PostgreSQL
          |
         API
          |
     Dashboard React

La integración utiliza las entidades existentes de HomeLab:

- Device.
- Capability.
- Measurement.
- Command.
- Command Event.

### Estado de la integración

Se validaron utilizando el simulador y el contrato anterior:

- Publicación y consumo de telemetría mediante MQTT.
- Persistencia de mediciones.
- Acceso mediante la API a información persistida.
- Visualización en el dashboard.
- Continuidad de la energía simulada.
- Comunicación de comandos entre bridge y simulador.

El nuevo contrato JSONL v2 incorpora temperatura y humedad con validez independiente y estado explícito de comunicación.

La adaptación del bridge, mensajes MQTT, backend, persistencia, API y frontend al nuevo contrato está pendiente.

La implementación física de MQTT mediante ESP32-S3 también permanece pendiente.

---

## 17. Estrategia de pruebas

El proyecto combina pruebas unitarias en C y pruebas de integración en Python utilizando la biblioteca estándar.

### Pruebas unitarias

    tests/unit/
    ├── thermostat/
    │   └── test_thermostat.c
    ├── controller/
    │   └── test_controller.c
    └── simulator/
        └── test_simulator.c

La suite del Thermostat Core valida:

- Funcionamiento AUTO y MANUAL.
- Histéresis.
- Validación de configuración.
- Validación térmica.
- Gestión de fallas.
- Comportamiento seguro.
- Rearme manual.

La suite del controlador valida:

- Inicialización.
- Contratos de sensor y relé.
- Comunicación disponible y no disponible.
- Temperatura y humedad con validez independiente.
- Valores no finitos y fuera de rango.
- Interbloqueo térmico.
- Fallas de escritura del relé.
- Bloqueo del actuador.
- Rearme explícito.
- Getters y estados del controlador.

La suite del simulador valida:

- Inicialización.
- Modelo térmico.
- Integración con el controlador.
- Lectura ambiental.
- Modificación de humedad.
- Validez independiente de las mediciones.
- Fallas de comunicación y recuperación.
- Potencia y energía.
- Validación de entradas.

### Pruebas de integración

    tests/integration/
    ├── test_jsonl_protocol.py
    └── test_native_console.py

Las pruebas JSONL cubren:

- Refrigeración automática y comandos de temperatura objetivo.
- Integración y restauración de energía.
- Instantáneas del contrato ambiental versión 2.
- Validez independiente de temperatura y humedad.
- Fallas de comunicación y recuperación.
- Entradas inválidas y comandos no soportados.
- Interbloqueo del sensor y rearme seguro.

Las pruebas de consola tradicional cubren:

- Refrigeración, energía y recuperación segura.
- Ayuda y comandos energéticos.
- Rechazo de comandos y límites del analizador.

### Pruebas físicas pendientes

- Sensor SHT31 con el controlador.
- Controlador con interfaz física del relé.
- STM32 con ESP32 mediante UART.
- ESP32 con broker MQTT.
- Dispositivo físico con backend HomeLab.
- Verificación de salidas durante arranque y reinicio.
- Autonomía local ante fallas de red.

Las pruebas nativas no constituyen evidencia de funcionamiento eléctrico o físico.

---

## 18. Entorno de compilación

El proyecto utiliza:

- GCC.
- GNU Make.
- Python 3.
- C estándar C11.
- Entorno de ejecución nativo Linux.

Opciones del compilador:

```text
-std=c11
-Wall
-Wextra
-Werror
-Wpedantic
```

Las advertencias se tratan como errores.

## 19. Comandos de compilación y ejecución

Ejecutar todas las pruebas:

```bash
make clean
make test
```

Compilar todos los objetivos y ejecutar las pruebas:

```bash
make all
```

Compilar el simulador tradicional:

```bash
make build/native_controller
```

Ejecutar el simulador tradicional:

```bash
make simulator
```

Compilar el simulador JSONL:

```bash
make build/native_controller_jsonl
```

Ejecutar el simulador JSONL:

```bash
make simulator-jsonl
```

Ejecutar suites individuales:

```bash
make test-thermostat
make test-simulator
make test-jsonl
make test-console
```

## 20. Resultados actuales de validación

Últimos resultados integrales validados en Linux:

| Suite | Checks / casos | Fallos |
|---|---:|---:|
| Thermostat Core | 98 | 0 |
| Thermostat Controller | 190 | 0 |
| Simulador | 270 | 0 |
| Integración JSONL v2 | 6 | 0 |
| Integración consola tradicional | 3 | 0 |
| **Total** | **567** | **0** |

Los ejecutables C se compilan utilizando:

    -std=c11
    -Wall
    -Wextra
    -Werror
    -Wpedantic

Las cinco suites finalizaron correctamente en la última ejecución integral.

Estos resultados representan la validación del software en Linux nativo.

No representan una validación del hardware físico, del driver I2C del SHT31, de las salidas eléctricas del relé ni de la comunicación UART entre microcontroladores.

---

## 21. Documentación relacionada

- [Arquitectura](architecture.md)
- [Diseño de hardware](hardware-design.md)
- [Hoja de ruta de desarrollo](development-roadmap.md)
- [README del proyecto](../README.md)
