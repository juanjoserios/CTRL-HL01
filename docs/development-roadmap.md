# CTRL-HL01 - Hoja de ruta de desarrollo

## 1. Propósito

Este documento define las etapas de desarrollo, los entregables, las dependencias y los criterios de aceptación del proyecto CTRL-HL01.

La hoja de ruta distingue entre el software nativo implementado y validado, la integración de software realizada mediante simulación, la futura implementación embebida y la validación con hardware físico.

El objetivo es avanzar por etapas verificables, evitando considerar terminada una integración únicamente porque sus componentes compilan o funcionan de manera aislada.

## 2. Metodología de desarrollo

Cada etapa sigue el siguiente procedimiento:

1. Definir el alcance.
2. Implementar la funcionalidad requerida.
3. Ejecutar las pruebas automatizadas.
4. Compilar con opciones estrictas de advertencias.
5. Realizar la validación funcional.
6. Revisar la implementación y la documentación.
7. Registrar los resultados.
8. Avanzar a la siguiente etapa.

Una etapa no se considera completa únicamente porque su código compile.

Las integraciones físicas requieren evidencia obtenida mediante pruebas con hardware real.

Las pruebas realizadas mediante simulación permiten validar el comportamiento del software, pero no sustituyen las verificaciones eléctricas y funcionales del dispositivo físico.

---

## 3. Etapa 1 - Estructura del proyecto

**Estado: COMPLETADA.**

### Entregables

- Estructura inicial de directorios.
- Repositorio Git inicializado.
- Makefile.
- Configuración de exclusión de archivos mediante `.gitignore`.
- Entorno de compilación nativo.

### Criterios de aceptación

- La estructura del proyecto está definida.
- GCC y GNU Make están disponibles.
- Los directorios de compilación están excluidos de Git.
- Los objetivos de compilación están definidos.

---

## 4. Etapa 2 - Thermostat Core

**Estado: IMPLEMENTADA Y PROBADA.**

### Entregables

- Implementación portable en C.
- API pública.
- Modo AUTO.
- Modo MANUAL.
- Histéresis.
- Validación de configuración.
- Validación de sensores.
- Gestión de fallas.
- Estado seguro ante condiciones inválidas.
- Protección de rearme manual después de una falla del sensor.
- Pruebas unitarias.

### Validación

- 98 verificaciones.
- 0 fallos.
- Compilación con opciones estrictas.
- Sin advertencias del compilador.

### Criterios de aceptación

- El comportamiento del control coincide con los umbrales definidos.
- Una lectura inválida del sensor fuerza el apagado del relé.
- Las configuraciones inválidas son rechazadas.
- Los modos de funcionamiento inválidos producen un estado seguro.
- El rearme manual funciona después de recuperar el sensor.
- El núcleo no depende de bibliotecas específicas de hardware.

---

## 5. Etapa 3 - Simulador nativo y protocolo JSONL

**Estado: IMPLEMENTADOS Y PROBADOS.**

### Entregables

- Simulador nativo Linux.
- Modelo térmico.
- Consola interactiva tradicional.
- Interfaz de comunicación JSONL.
- Procesamiento y validación de comandos.
- Validación de entradas.
- Simulación de fallas y recuperación del sensor.
- Funcionamiento AUTO y MANUAL.
- Protección de rearme manual.
- Modelo de potencia.
- Acumulación de energía.
- Restauración de energía acumulada.
- Pruebas unitarias.
- Pruebas de integración de las interfaces.

### Validación

| Suite | Verificaciones / casos | Fallos |
|---|---:|---:|
| Simulador | 168 | 0 |
| Integración JSONL | 5 | 0 |
| Integración consola tradicional | 3 | 0 |
| **Total de la etapa** | **176** | **0** |

También se verificaron:

- Comportamiento de refrigeración.
- Comandos de temperatura objetivo.
- Integración y restauración energética.
- Entradas inválidas.
- Límites del analizador.
- Manejo de líneas demasiado largas.
- Finalización mediante EOF.
- Interbloqueo del sensor y rearme seguro.
- Compilación nativa con opciones estrictas.

### Criterios de aceptación

- El simulador utiliza el Thermostat Core compartido.
- Las transiciones de estado son reproducibles.
- Los comandos inválidos no corrompen el estado del simulador.
- Las condiciones de seguridad se mantienen durante la recuperación de fallas.
- La potencia y la energía se calculan de manera independiente de los pasos térmicos.
- Las dos interfaces funcionan correctamente.
- La compilación se realiza con advertencias tratadas como errores.

---

## 6. Etapa 4 - Documentación y primera versión

**Estado: EN PROGRESO.**

### Entregables

- README completo.
- Documentación de arquitectura.
- Documentación de diseño de hardware.
- Documentación de diseño de software.
- Hoja de ruta de desarrollo.
- Revisión de consistencia del repositorio.
- Verificación de referencias entre documentos.
- Revisión de los estados de implementación.

### Validación

- Revisar las referencias entre archivos.
- Revisar las afirmaciones técnicas.
- Confirmar qué funcionalidades están implementadas y cuáles permanecen pendientes.
- Ejecutar la suite completa de pruebas.
- Compilar los ejecutables nativos.
- Verificar el formato de los cambios mediante Git.
- Revisar los archivos modificados y no versionados.

### Criterios de aceptación

- La documentación coincide con la implementación.
- Los estados pendientes están claramente identificados.
- No se presentan pruebas simuladas como evidencia de funcionamiento físico.
- Los resultados de pruebas están actualizados.
- El repositorio está preparado para su primera versión.
- Los cambios están revisados antes de realizar el primer commit de esta etapa.

---

## 7. Etapa 5 - Abstracción de hardware

**Estado: PENDIENTE.**

### Alcance

- Definir interfaces independientes del hardware.
- Separar la adquisición de sensores de la lógica de control.
- Separar las salidas del relé de las decisiones del controlador.
- Definir la inicialización del controlador.
- Definir la inicialización segura de las salidas.
- Definir el manejo de fallas.
- Preparar la integración del núcleo compartido.
- Definir las responsabilidades de la aplicación STM32.

### Criterios de aceptación

- Thermostat Core permanece portable.
- El código específico del hardware está aislado.
- El comportamiento de las salidas durante el arranque está definido.
- Las interfaces pueden probarse independientemente.
- La lógica de control no depende directamente de los periféricos.

---

## 8. Etapa 6 - Firmware STM32

**Estado: PENDIENTE.**

Hardware objetivo: STM32 Nucleo-F446RE.

### Alcance

- Configurar el proyecto STM32.
- Configurar GPIO.
- Configurar I2C.
- Preparar la comunicación UART.
- Integrar el controlador del sensor SHT31.
- Integrar Thermostat Core.
- Implementar la salida física del relé.
- Implementar la gestión de fallas.
- Definir la estrategia de watchdog.
- Implementar la ejecución periódica del control.
- Implementar la inicialización segura del hardware.

### Criterios de aceptación

- Los datos del sensor se adquieren correctamente.
- Las mediciones son validadas.
- La lógica de control se comporta de acuerdo con las pruebas nativas.
- El relé sigue la salida del controlador.
- Una falla del sensor fuerza el apagado del relé.
- El control local funciona sin ESP32 ni Wi-Fi.
- El comportamiento durante el arranque y el reinicio es seguro.
- Las pruebas físicas se realizan inicialmente con cargas de baja tensión DC.

---

## 9. Etapa 7 - Gateway ESP32-S3

**Estado: PENDIENTE.**

Hardware objetivo: ESP32-S3-DevKitC-1-N8R8.

### Alcance

- Configurar el proyecto ESP32.
- Configurar Wi-Fi.
- Configurar UART.
- Definir el protocolo de comunicación física.
- Implementar el análisis de mensajes.
- Implementar el cliente MQTT.
- Implementar mecanismos de reconexión.
- Implementar el reenvío de comandos.
- Implementar diagnósticos del gateway.
- Gestionar errores de comunicación.

### Criterios de aceptación

- La comunicación UART bidireccional funciona correctamente.
- Los mensajes inválidos son rechazados de manera segura.
- La reconexión Wi-Fi funciona.
- La reconexión MQTT funciona.
- Los comandos se reenvían al STM32 correctamente.
- El reinicio del gateway no compromete el control local del STM32.
- El gateway no modifica directamente el estado físico del relé.

---

## 10. Etapa 8 - Infraestructura MQTT

**Estado: INTEGRACIÓN DE SOFTWARE VALIDADA; INTEGRACIÓN FÍSICA PENDIENTE.**

### Trabajo validado

- Utilización del broker Mosquitto.
- Comunicación MQTT desde el bridge de software.
- Publicación de telemetría.
- Recepción y consumo de mensajes.
- Integración con el consumidor MQTT del backend.
- Procesamiento de comandos entre el bridge y el simulador.
- Correlación de resultados de comandos.
- Pruebas de continuidad dentro del entorno simulado.

### Trabajo pendiente para hardware físico

- Conectar el ESP32-S3 al broker.
- Definir los topics definitivos de producción.
- Definir los contratos físicos de telemetría.
- Definir los contratos de comandos y confirmaciones.
- Configurar autenticación y despliegue.
- Validar la recuperación ante desconexiones del gateway.
- Validar la comunicación MQTT con el dispositivo físico.

### Criterios de aceptación

- La telemetría puede publicarse y consumirse.
- Los comandos llegan al gateway físico.
- Las confirmaciones pueden observarse y correlacionarse.
- Los mensajes inválidos son rechazados.
- La desconexión del broker no interrumpe el control local.
- La recuperación de comunicaciones no compromete el estado del controlador.

---

## 11. Etapa 9 - Integración con HomeLab

**Estado: INTEGRACIÓN DE TELEMETRÍA VALIDADA CON SIMULADOR; IMPLEMENTACIÓN DE COMANDOS DE APLICACIÓN E INTEGRACIÓN FÍSICA PENDIENTES.**

### Trabajo validado

- Comunicación entre el simulador CTRL-HL01 y el bridge de software.
- Integración con Mosquitto.
- Consumo de telemetría por el backend.
- Asociación de mediciones con las entidades existentes.
- Persistencia de datos en PostgreSQL.
- Consulta de información mediante la API existente.
- Visualización de telemetría en el frontend.
- Integración de la información energética simulada.
- Comunicación de comandos desde el bridge hacia el simulador.

### Trabajo pendiente

- Completar el ciclo de vida de comandos en la aplicación.
- Implementar o completar la API de negocio para comandos.
- Integrar autorización y permisos de control.
- Gestionar estados y eventos del ciclo de vida de los comandos.
- Completar la vinculación de capabilities necesarias.
- Incorporar el STM32 físico como fuente de telemetría.
- Incorporar el ESP32-S3 como gateway físico.
- Validar el flujo de comandos sobre el dispositivo real.

### Criterios de aceptación

- El dispositivo está representado mediante las entidades existentes de HomeLab.
- La telemetría se persiste correctamente.
- Los comandos poseen estados de ciclo de vida trazables.
- El estado informado representa la respuesta del controlador.
- El frontend muestra mediciones reales del dispositivo.
- Los permisos se validan antes de ejecutar operaciones de control.
- No se introduce un modelo paralelo de administración de dispositivos.
- La integración física utiliza el mismo modelo de dominio.

---

## 12. Etapa 10 - Validación integral

**Estado: PENDIENTE PARA HARDWARE FÍSICO.**

### Alcance

- Validación física del sensor.
- Validación eléctrica del relé.
- Validación de la comunicación UART.
- Validación MQTT.
- Integración completa con HomeLab.
- Pruebas de pérdida y recuperación de alimentación.
- Pruebas de fallas de red.
- Pruebas de reinicio del gateway.
- Pruebas de reinicio del controlador.
- Pruebas de estabilidad prolongada.
- Verificación de autonomía local.
- Verificación de estados seguros.

### Criterios de aceptación

- El control local permanece autónomo.
- Las fallas del sensor producen una salida segura.
- Las fallas de red no deshabilitan el control local.
- Los comandos se confirman correctamente.
- Los estados informados corresponden a las salidas del controlador.
- El comportamiento de recuperación es predecible.
- Las pruebas están documentadas y pueden reproducirse.
- La integración física funciona de extremo a extremo.

---

## 13. Dependencias entre etapas

La siguiente secuencia representa las dependencias principales del desarrollo:

```text
Etapa 1 - Estructura del proyecto
                |
                v
Etapa 2 - Thermostat Core
                |
                v
Etapa 3 - Simulador y JSONL
                |
                v
Etapa 4 - Documentación y primera versión
                |
                v
Etapa 5 - Abstracción de hardware
                |
                v
Etapa 6 - Firmware STM32
                |
                v
Etapa 7 - Gateway ESP32-S3
                |
                v
Etapa 8 - MQTT físico
                |
                v
Etapa 9 - Integración física HomeLab
                |
                v
Etapa 10 - Validación integral
```

La integración de software con HomeLab ya dispone de un camino independiente de hardware, validado mediante el simulador nativo:

```text
Etapa 3 - Simulador y JSONL
                |
                v
        Software Bridge
                |
                v
       MQTT / Mosquitto
                |
                v
       Backend HomeLab
                |
                v
      PostgreSQL / API
                |
                v
       Dashboard React
```

Este camino permite desarrollar y verificar el software mientras se prepara la implementación física.

Algunas actividades pueden avanzar en paralelo, pero los criterios de aceptación de cada etapa dependiente deberán cumplirse antes de considerar validado el sistema completo.

---

## 14. Política de versiones y Git

El primer commit del repositorio se realizará después de completar:

- Revisión de la documentación.
- Ejecución de todas las pruebas.
- Compilación nativa.
- Verificación de formato y espacios mediante Git.
- Inspección del estado del repositorio.
- Revisión de los archivos incluidos en la primera versión.

Los commits posteriores deberán representar etapas de desarrollo coherentes.

No se marcará una etapa como completada sin evidencia de implementación y validación.

---

## 15. Estado actual del proyecto

| Área | Estado |
|---|---|
| Estructura del proyecto | Completada |
| Thermostat Core | Implementado y probado |
| Simulador nativo | Implementado y probado |
| Consola tradicional | Implementada y probada |
| Protocolo JSONL | Implementado y probado |
| Modelo de potencia y energía | Implementado y probado |
| Integración MQTT de software | Validada con simulador |
| Integración de telemetría HomeLab | Validada con simulador |
| API de negocio para comandos | Pendiente |
| Documentación | En progreso |
| Abstracción de hardware | Pendiente |
| Firmware STM32 | Pendiente |
| Firmware ESP32-S3 | Pendiente |
| Protocolo UART físico | Pendiente |
| MQTT físico mediante ESP32 | Pendiente |
| Integración física HomeLab | Pendiente |
| Validación física | Pendiente |

### Resultados de validación del software nativo

| Suite | Verificaciones / casos | Fallos |
|---|---:|---:|
| Thermostat Core | 98 | 0 |
| Simulador | 168 | 0 |
| Integración JSONL | 5 | 0 |
| Integración consola tradicional | 3 | 0 |
| **Total** | **274** | **0** |

Los resultados corresponden al entorno nativo Linux.

No representan pruebas de funcionamiento eléctrico, sensores físicos ni actuadores reales.

---

## 16. Documentación relacionada

- [Arquitectura del sistema](architecture.md)
- [Diseño de hardware](hardware-design.md)
- [Diseño de software](software-design.md)
- [README del proyecto](../README.md)
