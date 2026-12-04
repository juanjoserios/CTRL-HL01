# CTRL-HL01
## Controlador ambiental inteligente IoT

CTRL-HL01 es un proyecto de sistemas embebidos orientado al desarrollo de un controlador ambiental inteligente con regulación térmica local, adquisición de sensores, control de actuadores y conectividad IoT.

El sistema está diseñado para integrarse posteriormente con HomeLab, permitiendo supervisar mediciones, consultar estados y enviar comandos desde una interfaz centralizada.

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

\`\`\`text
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
                  /          \\
               I2C            GPIO
                |               |
              SHT31          MODULO RELE
\`\`\`

## STM32 Controller

Será el controlador principal del dispositivo.

Responsabilidades:

- Adquisición de temperatura y humedad.
- Validación de mediciones.
- Ejecución del algoritmo de termostato.
- Gestión de modos AUTO y MANUAL.
- Control de las salidas físicas.
- Gestión de fallos.
- Funcionamiento autónomo sin conectividad.

## ESP32-S3 Gateway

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

\`\`\`text
firmware/shared/thermostat/
├── include/
│   └── thermostat.h
└── src/
    └── thermostat.c
\`\`\`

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

Se rechazan:

- NaN.
- Valores infinitos.
- Temperaturas inferiores a -40 °C.
- Temperaturas superiores a 125 °C.

Las configuraciones inválidas también producen una salida segura.

---

# 5. Simulador nativo

El simulador permite desarrollar y probar el controlador en Linux antes de disponer de la integración física.

Ubicación:

\`\`\`text
simulation/native-controller/
├── include/
│   └── simulator.h
└── src/
    ├── main.c
    ├── console.c
    └── simulator.c
\`\`\`

## Responsabilidades

### main.c

Punto de entrada del programa.

Inicializa el simulador y ejecuta la interfaz de consola.

### console.c

Gestiona:

- Entrada de comandos.
- Validación de argumentos.
- Mensajes de ayuda.
- Visualización del estado.
- Rechazo de entradas inválidas.
- Manejo de líneas demasiado largas.
- Finalización del programa.

### simulator.c

Implementa el modelo térmico y utiliza el Thermostat Core.

Permite:

- Inicializar el controlador.
- Cambiar temperatura.
- Cambiar modo.
- Solicitar control manual.
- Simular fallos de sensor.
- Recuperar el sensor.
- Avanzar la simulación térmica.
- Consultar estados.

## Parámetros del modelo térmico

| Parámetro | Valor |
|---|---:|
| Temperatura inicial | 22 °C |
| Setpoint | 24 °C |
| Diferencial | 1 °C |
| Refrigeración por paso con relé ON | 0,35 °C |
| Calentamiento por paso con relé OFF | 0,15 °C |
| Pasos máximos por comando | 1000 |

El modelo es una simplificación para pruebas de software. No representa la dinámica térmica real de una habitación ni de un equipo de climatización.

---

# 6. Comandos del simulador

## Iniciar

\`\`\`bash
make simulator
\`\`\`

También se puede compilar y ejecutar por separado:

\`\`\`bash
make build/native_controller
./build/native_controller
\`\`\`

## Comandos disponibles

| Comando | Descripción |
|---|---|
| \`status\` | Consultar estado del controlador |
| \`temp 26\` | Establecer temperatura |
| \`mode auto\` | Activar modo automático |
| \`mode manual\` | Activar modo manual |
| \`relay on\` | Solicitar encendido manual |
| \`relay off\` | Solicitar apagado manual |
| \`sensor ok\` | Simular recuperación del sensor |
| \`sensor fault\` | Simular fallo del sensor |
| \`tick\` | Avanzar un paso térmico |
| \`tick 9\` | Avanzar nueve pasos térmicos |
| \`help\` | Mostrar ayuda |
| \`quit\` | Finalizar el simulador |

## Ejemplo de funcionamiento

\`\`\`text
status
temp 26
status
tick 9
status
quit
\`\`\`

Con la temperatura en 26 °C, el controlador activa el relé.

Después de nueve pasos de refrigeración simulada, la temperatura alcanza aproximadamente 22,85 °C y el relé se apaga al cruzar el umbral inferior.

## Validaciones de consola

La interfaz rechaza:

- Argumentos faltantes.
- Argumentos adicionales.
- Comandos desconocidos.
- Valores no numéricos.
- NaN e infinitos.
- Temperaturas fuera de rango.
- Cantidad de pasos fuera de rango.
- Líneas excesivamente largas.

El programa también finaliza correctamente al recibir EOF.

---

# 7. Pruebas automatizadas

Ubicación:

\`\`\`text
tests/unit/
├── thermostat/
│   └── test_thermostat.c
└── simulator/
    └── test_simulator.c
\`\`\`

## Ejecutar todas las pruebas

\`\`\`bash
make clean
make test
\`\`\`

## Ejecutar por separado

\`\`\`bash
make test-thermostat
make test-simulator
\`\`\`

## Compilar el simulador

\`\`\`bash
make build/native_controller
\`\`\`

## Resultado validado

| Suite | Checks | Fallos |
|---|---:|---:|
| Thermostat Core | 83 | 0 |
| Simulator | 78 | 0 |
| Total | 161 | 0 |

Compilación realizada con:

\`\`\`text
-std=c11
-Wall
-Wextra
-Werror
-Wpedantic
\`\`\`

No se reportaron warnings ni errores.

Las pruebas corresponden al entorno nativo Linux. No representan todavía pruebas sobre hardware físico.

---

# 8. Estructura del proyecto

\`\`\`text
CTRL-HL01/
├── docs/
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
│           └── simulator.c
├── infrastructure/
│   └── mosquitto/
├── tests/
│   └── unit/
│       ├── thermostat/
│       │   └── test_thermostat.c
│       └── simulator/
│           └── test_simulator.c
├── .gitignore
├── Makefile
└── README.md
\`\`\`

Las carpetas destinadas a firmware específico, infraestructura y pruebas de integración se incorporarán a medida que avance su implementación.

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
- Validación de configuración.
- Validación de sensor.
- Gestión de fallos.
- Pruebas unitarias.

## Etapa 3 - Simulador nativo

Estado: implementado y probado.

- Modelo térmico.
- Interfaz de consola.
- Validación de comandos.
- Manejo de entradas largas.
- Cierre por EOF.
- Pruebas unitarias.

## Etapa 4 - Documentación y primera versión

Estado: en preparación.

- Documentación técnica.
- Auditoría del repositorio.
- Validación integral.
- Primer commit.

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

Pendiente.

- Configuración del ESP32-S3.
- UART bidireccional.
- Protocolo de comunicación.
- Wi-Fi.
- Reconexión.
- MQTT.
- Diagnóstico de comunicaciones.

## Etapa 8 - Infraestructura MQTT

Pendiente.

- Broker Mosquitto.
- Definición de topics.
- Definición de payloads.
- Autenticación.
- Pruebas con MQTTX.
- Gestión de desconexiones.

## Etapa 9 - Integración HomeLab

Pendiente.

- Registro del dispositivo.
- Vinculación de capabilities.
- Recepción de telemetría.
- Gestión de comandos.
- Persistencia PostgreSQL.
- Visualización en dashboard.

La integración respetará el modelo de datos existente en HomeLab.

## Etapa 10 - Validación integral

Pendiente.

- Pruebas de sensores físicos.
- Pruebas de actuadores.
- Pruebas de pérdida de Wi-Fi.
- Pruebas de caída del broker.
- Pruebas de reinicio del gateway.
- Pruebas de reinicio del STM32.
- Verificación de autonomía local.
- Verificación de estados seguros.
- Integración completa con HomeLab.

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
