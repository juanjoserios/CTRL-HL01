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

## 5. Etapa 3 - Simulador nativo y protocolo JSONL v2

**Estado: IMPLEMENTADOS Y PROBADOS.**

### Entregables

- Simulador nativo Linux.
- Modelo térmico.
- Adaptador simulado de sensor ambiental.
- Adaptador simulado de relé.
- Consola interactiva tradicional.
- Interfaz de comunicación JSONL versión 2.
- Procesamiento y validación de comandos.
- Validación independiente de temperatura y humedad.
- Simulación de fallas de comunicación.
- Funcionamiento AUTO y MANUAL.
- Protección de rearme manual.
- Modelo de potencia.
- Acumulación y restauración de energía.
- Pruebas unitarias.
- Pruebas de integración.

### Validación

| Suite | Verificaciones / casos | Fallos |
|---|---:|---:|
| Simulador | 270 | 0 |
| Integración JSONL v2 | 6 | 0 |
| Integración consola tradicional | 3 | 0 |
| **Total de esta etapa** | **279** | **0** |

También se verificaron:

- Comportamiento de refrigeración.
- Comandos de temperatura objetivo.
- Integración y restauración energética.
- Entradas inválidas.
- Límites del analizador.
- Manejo de líneas demasiado largas.
- Finalización mediante EOF.
- Interbloqueo del sensor y rearme seguro.
- Validez independiente de temperatura y humedad.
- Pérdida y recuperación de comunicación.
- Compilación nativa con opciones estrictas.

### Criterios de aceptación

- El simulador utiliza el Thermostat Core y el controlador de aplicación compartidos.
- Las transiciones de estado son reproducibles.
- Los comandos inválidos no corrompen el estado.
- Las condiciones de seguridad se mantienen durante la recuperación de fallas.
- La potencia y la energía se calculan independientemente de los pasos térmicos.
- Las dos interfaces funcionan correctamente.
- La compilación se realiza con advertencias tratadas como errores.

---

## 6. Etapa 4 - Documentación y primera versión

**Estado: EN REVISIÓN.**

### Entregables

- README actualizado.
- Documentación de arquitectura.
- Documentación de diseño de hardware.
- Documentación de diseño de software.
- Hoja de ruta de desarrollo.
- Revisión de consistencia del repositorio.
- Verificación de referencias entre documentos.
- Revisión de estados de implementación.
- Actualización del contrato JSONL v2.

### Validación

- Revisar las referencias entre archivos.
- Revisar las afirmaciones técnicas.
- Confirmar las funcionalidades implementadas y pendientes.
- Ejecutar la suite completa.
- Compilar los ejecutables nativos.
- Verificar formato y estado de los cambios mediante Git.
- Revisar archivos modificados y nuevos.

### Criterios de aceptación

- La documentación coincide con la implementación.
- Los estados pendientes están claramente identificados.
- No se presentan pruebas simuladas como evidencia de funcionamiento físico.
- Los resultados de las pruebas están actualizados.
- El repositorio está preparado para una primera versión revisada.
- Los cambios se inspeccionan antes del primer commit de esta etapa.

---

## 7. Etapa 5 - Interfaces compartidas y controlador de aplicación

**Estado: IMPLEMENTADA Y PROBADA EN LINUX.**

### Entregables

- Contrato compartido para muestra ambiental.
- Interfaz de adquisición de temperatura y humedad.
- Indicadores independientes de validez.
- Interfaz de salida del relé.
- Controlador de aplicación compartido.
- Conservación explícita del estado de comunicación.
- Validación de rangos y valores no finitos.
- Gestión segura de fallas de sensor.
- Gestión de fallas de escritura del relé.
- Bloqueo del actuador y rearme explícito.
- Adaptadores simulados de sensor y relé.
- Pruebas unitarias del controlador.

### Validación

| Suite | Verificaciones | Fallos |
|---|---:|---:|
| Thermostat Controller | 190 | 0 |
| Simulator | 270 | 0 |

Las interfaces y el controlador están validados con adaptadores simulados en Linux. Esto no equivale a una HAL STM32 física.

### Criterios de aceptación

- Thermostat Core permanece portable.
- Las interfaces están desacopladas del hardware específico.
- Temperatura y humedad tienen validez independiente.
- Una falla de comunicación invalida ambas mediciones.
- La humedad inválida no bloquea el control térmico si la temperatura es válida.
- Una falla del actuador mantiene el bloqueo hasta el rearme explícito.
- El controlador distingue decisión de control y resultado de la operación de salida.

---

## 8. Etapa 6 - Adaptación de HomeLab al contrato JSONL v2

**Estado: PENDIENTE. SIGUIENTE ETAPA.**

Se migrará la integración de software existente al nuevo contrato ambiental.

### Alcance

- Adaptar el bridge para reconocer `schemaVersion: 2`.
- Transportar temperatura y validez.
- Transportar humedad y validez independiente.
- Transportar el estado de comunicación del sensor.
- Mantener la compatibilidad necesaria con consumidores anteriores.
- Adaptar publicación y consumo MQTT.
- Adaptar validación, mapeo y persistencia del backend.
- Adaptar consultas de la API.
- Incorporar las mediciones al frontend.
- Actualizar las pruebas de integración.

La integración anterior con HomeLab fue validada usando el contrato previo. No debe considerarse completada la migración v2 hasta ejecutar y validar el nuevo flujo completo.

---

## 9. Etapa 7 - Firmware STM32

**Estado: PENDIENTE.**

Hardware objetivo: STM32 Nucleo-F446RE.

### Alcance

- Configurar el proyecto STM32.
- Configurar GPIO.
- Configurar I2C.
- Preparar comunicación UART.
- Implementar el driver I2C del SHT31.
- Implementar la adaptación física de las interfaces compartidas.
- Integrar Thermostat Core y el controlador de aplicación.
- Implementar la salida física del relé.
- Implementar gestión de fallas.
- Definir estrategia de watchdog.
- Implementar ejecución periódica del control.
- Implementar inicialización segura del hardware.

### Criterios de aceptación

- Los datos del sensor se adquieren correctamente.
- Temperatura y humedad se validan independientemente.
- Una falla de comunicación invalida ambas mediciones.
- La humedad inválida no impide control térmico con temperatura válida.
- La lógica de control coincide con las pruebas nativas.
- El relé sigue la salida del controlador.
- Una falla térmica fuerza el apagado.
- El control local funciona sin ESP32 ni Wi-Fi.
- El arranque y el reinicio mantienen un estado seguro.
- Las pruebas físicas iniciales se realizan con cargas de baja tensión DC.

---

## 10. Etapa 8 - Gateway ESP32-S3

**Estado: PENDIENTE.**

Hardware objetivo: ESP32-S3-DevKitC-1-N8R8.

### Alcance

- Configurar el proyecto ESP32.
- Configurar Wi-Fi.
- Configurar UART.
- Definir el protocolo de comunicación física.
- Implementar análisis de mensajes.
- Implementar cliente MQTT.
- Implementar reconexiones.
- Implementar reenvío de comandos.
- Implementar diagnósticos del gateway.
- Gestionar errores y pérdida de comunicación.

### Criterios de aceptación

- La comunicación UART bidireccional funciona.
- Los mensajes inválidos se rechazan de manera segura.
- La reconexión Wi-Fi funciona.
- La reconexión MQTT funciona.
- Los comandos se reenvían al STM32 correctamente.
- El reinicio del gateway no compromete el control local.
- El gateway no modifica directamente el estado físico del relé.

---

## 11. Etapa 9 - Integración MQTT física

**Estado: SOFTWARE ANTERIOR VALIDADO CON SIMULADOR; INTEGRACIÓN FÍSICA PENDIENTE.**

### Trabajo anterior validado

- Utilización del broker Mosquitto.
- Comunicación MQTT desde el bridge de software.
- Publicación de telemetría.
- Recepción y consumo de mensajes.
- Integración con el consumidor MQTT del backend.
- Procesamiento de comandos entre bridge y simulador.
- Correlación de resultados.

### Trabajo pendiente

- Conectar el ESP32-S3 físico al broker.
- Definir los topics de producción.
- Alinear los contratos físicos con JSONL v2 y el modelo de HomeLab.
- Configurar autenticación y despliegue.
- Validar recuperación ante desconexiones.
- Validar la comunicación MQTT con el dispositivo físico.

La migración del bridge de software al contrato JSONL v2 forma parte de la etapa 6 y deberá estar validada antes de considerar completo el flujo de software.

---

## 12. Etapa 10 - Integración física con HomeLab

**Estado: PENDIENTE.**

### Alcance

- Sustituir la fuente simulada por el STM32 físico.
- Incorporar el ESP32-S3 como gateway.
- Completar la integración UART y MQTT física.
- Mantener el contrato ambiental y las capabilities de HomeLab.
- Validar telemetría real.
- Validar persistencia de mediciones.
- Validar consulta mediante la API.
- Completar el ciclo de comandos y confirmaciones.
- Verificar permisos y autorización.
- Verificar el estado informado por el controlador local.

### Criterios de aceptación

- El dispositivo se representa con las entidades existentes de HomeLab.
- Temperatura y humedad se procesan con validez independiente.
- La comunicación y los fallos se informan claramente.
- La telemetría se persiste correctamente.
- Los comandos tienen un ciclo de vida trazable.
- El estado informado representa el resultado de control.
- La aplicación no omite las validaciones locales de seguridad.

---

## 13. Etapa 11 - Validación integral física

**Estado: PENDIENTE.**

### Alcance

- Validación física del sensor.
- Validación eléctrica del relé.
- Validación de comunicación UART.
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
- La humedad inválida no bloquea indebidamente el control térmico.
- Las fallas de red no deshabilitan el control local.
- Los comandos se confirman correctamente.
- Los estados informados corresponden al controlador.
- El comportamiento de recuperación es predecible.
- Las pruebas están documentadas y son reproducibles.
- La integración física funciona de extremo a extremo.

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
| Interfaces compartidas de E/S | Implementadas y probadas |
| Controlador de aplicación | Implementado y probado en Linux |
| Adaptadores simulados | Implementados y probados |
| Simulador nativo | Implementado y probado |
| Consola tradicional | Implementada y probada |
| Protocolo JSONL v2 | Implementado y probado |
| Modelo de potencia y energía | Implementado y probado |
| Integración MQTT de software anterior | Validada con simulador |
| Integración de telemetría HomeLab anterior | Validada con contrato previo |
| Migración HomeLab a JSONL v2 | Pendiente |
| Firmware STM32 | Pendiente |
| Driver físico SHT31 | Pendiente |
| Driver físico del relé | Pendiente |
| Firmware ESP32-S3 | Pendiente |
| Protocolo UART físico | Pendiente |
| MQTT físico mediante ESP32 | Pendiente |
| Integración física HomeLab | Pendiente |
| Validación física | Pendiente |

### Resultados de validación del software nativo

| Suite | Verificaciones / casos | Fallos |
|---|---:|---:|
| Thermostat Core | 98 | 0 |
| Thermostat Controller | 190 | 0 |
| Simulador | 270 | 0 |
| Integración JSONL v2 | 6 | 0 |
| Integración consola tradicional | 3 | 0 |
| **Total** | **567** | **0** |

Los resultados corresponden al entorno nativo Linux.

No representan pruebas de funcionamiento eléctrico, sensores físicos ni actuadores reales.

---

## 16. Documentación relacionada

- [Arquitectura del sistema](architecture.md)
- [Diseño de hardware](hardware-design.md)
- [Diseño de software](software-design.md)
- [README del proyecto](../README.md)
