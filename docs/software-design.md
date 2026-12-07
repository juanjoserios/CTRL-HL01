# CTRL-HL01 - Diseño de software

## 1. Propósito

Este documento describe la estructura del software, la lógica de control, las interfaces, las reglas de validación y la estrategia de pruebas de CTRL-HL01.

La arquitectura separa la lógica de control independiente de la plataforma de las implementaciones específicas de hardware.

El núcleo de control y el simulador nativo están implementados y probados en Linux. También se validó el flujo de integración de software con HomeLab utilizando el simulador nativo.

La integración con el hardware físico STM32 y ESP32-S3 permanece pendiente.

## 2. Arquitectura de software

La arquitectura del software está organizada en cuatro áreas principales:

1. Lógica de control compartida.
2. Firmware del controlador STM32.
3. Firmware del gateway ESP32.
4. Simulación nativa en Linux e interfaces de comunicación.

La lógica de control compartida está implementada en C estándar y puede compilarse independientemente de los microcontroladores de destino.

Estado actual de implementación:

| Componente | Estado |
|---|---|
| Thermostat Core compartido | Implementado y probado |
| Simulador térmico nativo | Implementado y probado |
| Consola interactiva tradicional | Implementada y probada |
| Interfaz de comunicación JSONL | Implementada y probada |
| Bridge de software e integración MQTT | Validados con el simulador |
| Integración con backend y dashboard HomeLab | Validada con el simulador |
| Firmware STM32 | Pendiente |
| Firmware ESP32-S3 | Pendiente |
| Comunicación UART física | Pendiente |
| Validación con hardware físico | Pendiente |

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

El simulador nativo utiliza el Thermostat Core compartido y proporciona dos interfaces:

- Consola interactiva tradicional.
- Interfaz de comunicación JSONL.

### main.c

Punto de entrada del programa de consola tradicional.

Responsable de inicializar y ejecutar la interfaz interactiva.

### console.c

Responsable de:

- Leer comandos.
- Analizar argumentos.
- Validar entradas.
- Mostrar el estado.
- Mostrar la ayuda.
- Gestionar EOF.
- Rechazar entradas demasiado largas.
- Informar operaciones inválidas.

### jsonl_main.c

Punto de entrada de la interfaz JSONL.

Inicializa el simulador y ejecuta el ciclo de procesamiento de mensajes JSONL.

### jsonl_console.c

Responsable de:

- Procesar comandos de entrada compatibles con JSONL.
- Validar identificadores de comandos remotos.
- Validar tipos y valores de comandos.
- Ejecutar operaciones remotas admitidas.
- Publicar resultados de comandos.
- Publicar instantáneas del estado del controlador.
- Separar la salida del protocolo de los mensajes de diagnóstico.

La salida estándar se reserva para los mensajes JSON. Los diagnósticos y la ayuda se escriben en la salida de error estándar.

### simulator.c

Responsable de:

- Inicialización del simulador.
- Modelo térmico.
- Ejecución del controlador.
- Cambios de modo.
- Solicitudes manuales del relé.
- Simulación de fallas del sensor.
- Actualizaciones de temperatura.
- Configuración de potencia nominal.
- Cálculo de potencia instantánea.
- Acumulación de energía.
- Restauración de energía.
- Funciones de acceso al estado.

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

La interfaz JSONL proporciona un canal de comunicación estructurado entre el simulador nativo y los procesos externos.

Está diseñada para permitir la integración automatizada sin depender de los microcontroladores físicos.

### Entrada y salida

La interfaz utiliza mensajes organizados por líneas.

- La entrada estándar recibe comandos.
- La salida estándar emite mensajes JSON.
- La salida de error estándar recibe diagnósticos y mensajes de ayuda.
- Cada mensaje de salida del protocolo ocupa una línea.

La interfaz emite una instantánea inicial del estado y publica el estado actualizado después de ejecutar un comando remoto.

### Formato de los comandos remotos

Los comandos remotos utilizan la siguiente estructura:

```text
command <uuid> <type> <value>
```

Tipos de comandos admitidos:

| Tipo de comando | Valor esperado |
|---|---|
| `SET_TARGET_TEMPERATURE` | Temperatura objetivo numérica |
| `SET_THERMOSTAT_MODE` | `AUTO` o `MANUAL` |
| `SET_RELAY` | `ON` u `OFF` |

Ejemplo:

```text
command 550e8400-e29b-41d4-a716-446655440000 SET_TARGET_TEMPERATURE 20
```

### Procesamiento de comandos

La interfaz:

1. Analiza la línea del comando.
2. Valida el UUID.
3. Valida el tipo de comando.
4. Valida el valor.
5. Verifica los argumentos.
6. Ejecuta la operación admitida del simulador.
7. Emite el resultado del comando.
8. Emite una instantánea actualizada del estado.

Los valores inválidos y las operaciones no admitidas son rechazados.

La interfaz también valida el tamaño de entrada y los límites del analizador.

JSONL es un protocolo de software que se ejecuta en el equipo anfitrión. No es el protocolo UART físico previsto para la comunicación entre STM32 y ESP32-S3.

## 13. Estrategia de abstracción de hardware

El futuro firmware STM32 no debe mezclar las decisiones del controlador con el acceso directo al hardware.

La separación prevista es:

```text
Aplicación STM32
       |
       +---- Interfaz de sensores
       |
       +---- Thermostat Core
       |
       +---- Interfaz de salida del relé
       |
       +---- Interfaz de comunicación UART
```

La aplicación deberá:

1. Adquirir los datos del sensor.
2. Validar el resultado de la adquisición.
3. Construir las entradas del Thermostat Core.
4. Ejecutar el núcleo.
5. Aplicar la salida resultante mediante la interfaz de hardware.
6. Informar el estado y las fallas.

La interfaz de hardware se implementará utilizando las bibliotecas de la plataforma STM32.

El Thermostat Core compartido seguirá siendo independiente de dichas bibliotecas.

La capa de abstracción de hardware y el firmware STM32 todavía no están implementados.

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

Es necesario distinguir dos interfaces de comunicación.

### Interfaz JSONL nativa

Implementada.

Permite que el simulador nativo intercambie comandos y mensajes de estado con procesos externos.

Actualmente se utiliza como interfaz entre el simulador nativo y el bridge de software.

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

- Telemetría de sensores.
- Estado del controlador.
- Modo de funcionamiento.
- Solicitudes de comandos remotos.
- Confirmaciones de comandos.
- Informes de fallas.
- Diagnósticos del gateway.

El protocolo UART físico deberá preservar las reglas de seguridad del controlador y no permitirá que el gateway omita el Thermostat Core.

## 16. Contrato MQTT e integración con HomeLab

La integración de software nativa permitió validar la comunicación entre el simulador, el bridge de software, el broker MQTT y el backend de HomeLab.

El flujo de software probado es:

```text
Simulador nativo
       |
      JSONL
       |
 Bridge de software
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
```

La integración utiliza el modelo de dominio existente en HomeLab:

- Device.
- Capability.
- Measurement.
- Command.
- Command Event.

El backend sigue siendo responsable de la persistencia de la aplicación y de la exposición de la API.

La integración de software permitió validar:

- Publicación y consumo de telemetría mediante MQTT.
- Persistencia de mediciones.
- Acceso mediante la API a la información persistida.
- Visualización en el dashboard.
- Continuidad de la energía simulada.

El bridge de comandos de software también gestiona el reenvío de comandos remotos y la correlación de sus resultados.

La implementación física de MQTT mediante el ESP32-S3 permanece pendiente.

La configuración definitiva de despliegue, la autenticación del gateway y la integración UART-MQTT física deberán completarse y validarse durante las etapas de integración de hardware.

## 17. Estrategia de pruebas

El proyecto combina pruebas unitarias en C y pruebas de integración en Python utilizando la biblioteca estándar.

### Pruebas unitarias

Permiten probar los componentes individuales de la lógica de manera independiente.

Suites actuales:

```text
tests/unit/
├── thermostat/
│   └── test_thermostat.c
└── simulator/
    └── test_simulator.c
```

La suite del Thermostat Core valida:

- Funcionamiento AUTO.
- Funcionamiento MANUAL.
- Histéresis.
- Validación de configuración.
- Validación del sensor.
- Gestión de fallas.
- Comportamiento seguro de las salidas.
- Rearme manual después de una falla del sensor.

La suite del simulador valida:

- Inicialización.
- Modelo térmico.
- Integración con el controlador.
- Gestión de fallas del sensor.
- Cálculo de potencia.
- Acumulación de energía.
- Restauración de energía.
- Validación de entradas.

### Pruebas de integración

Pruebas de integración actuales:

```text
tests/integration/
├── test_jsonl_protocol.py
└── test_native_console.py
```

Las pruebas JSONL cubren:

- Refrigeración automática y comandos de temperatura objetivo.
- Integración y restauración de energía.
- Entradas inválidas del analizador y EOF.
- Valores inválidos y comandos no soportados.
- Interbloqueo del sensor en modo manual y rearme seguro.

Las pruebas de la consola tradicional cubren:

- Refrigeración, energía y recuperación segura del sensor.
- Ayuda y documentación de los comandos energéticos.
- Rechazo de comandos y límites del analizador.

### Pruebas de integración con hardware

Pendientes:

- Interfaz del sensor con el controlador.
- Controlador con interfaz del relé.
- STM32 con ESP32 mediante UART.
- ESP32 con broker MQTT.
- Dispositivo físico con backend HomeLab.

### Pruebas de aceptación física

Pendientes:

- Activación automática utilizando mediciones de sensores físicos.
- Desactivación automática.
- Comportamiento de histéresis.
- Activación y desactivación manual.
- Sensor inválido.
- Recuperación del sensor.
- Desconexión Wi-Fi.
- Desconexión del broker.
- Reinicio del gateway.
- Reinicio del STM32.
- Confirmación de comandos de HomeLab.
- Autonomía local durante fallas de red.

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

Últimos resultados validados en el entorno nativo:

| Suite | Checks / casos | Fallos |
|---|---:|---:|
| Thermostat Core | 98 | 0 |
| Simulador | 168 | 0 |
| Integración JSONL | 5 | 0 |
| Integración consola tradicional | 3 | 0 |
| **Total** | **274** | **0** |

Los ejecutables C se compilan utilizando opciones estrictas de C11 y las advertencias se tratan como errores.

Todas las suites informadas finalizaron correctamente.

Estos resultados representan la validación del software en Linux nativo. No representan una validación del hardware físico.

## 21. Documentación relacionada

- [Arquitectura](architecture.md)
- [Diseño de hardware](hardware-design.md)
- [Hoja de ruta de desarrollo](development-roadmap.md)
- [README del proyecto](../README.md)
