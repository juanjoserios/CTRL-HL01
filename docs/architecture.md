# CTRL-HL01 - Arquitectura del sistema

## 1. Propósito

Este documento describe la arquitectura del sistema CTRL-HL01, un controlador ambiental embebido diseñado para funcionar de manera autónoma y ofrecer capacidades de telemetría y control remoto mediante un gateway IoT.

La arquitectura separa el control local, la conectividad, la infraestructura de mensajería y la integración con la aplicación HomeLab.

El sistema cuenta actualmente con un núcleo de control compartido en C, un simulador nativo y una integración de software validada con HomeLab.

La implementación de los microcontroladores físicos y su integración todavía están pendientes.

## 2. Principios arquitectónicos

El sistema sigue los siguientes principios:

1. El control local no debe depender de la disponibilidad de la red.
2. El STM32 es la autoridad sobre las salidas físicas.
3. El ESP32 es un gateway de comunicación, no un reemplazo de la unidad de control.
4. Las fallas de comunicación no deben comprometer el control local.
5. El acceso al hardware debe permanecer separado de la lógica de aplicación.
6. El mismo núcleo de control debe poder reutilizarse en simulación y firmware embebido.
7. HomeLab debe mantenerse como capa central de aplicación y persistencia.
8. Los comandos y la telemetría deben utilizar contratos explícitos.
9. Las condiciones de seguridad locales tienen prioridad sobre las solicitudes remotas.
10. La integración de software debe poder desarrollarse y validarse sin depender inicialmente del hardware físico.

## 3. Arquitectura general

La arquitectura física objetivo utiliza dos microcontroladores con responsabilidades independientes.

```text
                    HOME LAB V2
                Frontend / Backend
                        |
                   MQTT Adapter
                        |
                 MOSQUITTO BROKER
                        |
                   ESP32-S3
              Gateway Wi-Fi / MQTT
                        |
                  Protocolo UART
                        |
                 STM32 NUCLEO
                Control local
                   /       \
                 I2C       GPIO
                  |          |
                SHT31    Módulo relé
```

El diagrama representa la arquitectura física prevista.

La integración de software actualmente validada utiliza el simulador nativo como fuente de telemetría y control:

```text
          CTRL-HL01 Native Simulator
                      |
                     JSONL
                      |
              Software Bridge
                      |
                    MQTT
                      |
               Mosquitto
                      |
               HomeLab Backend
                      |
                  PostgreSQL
                      |
                    API
                      |
               React Dashboard
```

Esta integración permite desarrollar y probar el flujo de software antes de implementar los firmwares específicos de cada microcontrolador.

La simulación no reemplaza la futura validación física del dispositivo.

## 4. Componentes del sistema

### 4.1. Controlador STM32

Hardware previsto: STM32 Nucleo-F446RE.

Será la unidad principal de control físico del dispositivo.

Responsabilidades:

- Inicializar el controlador.
- Adquirir mediciones ambientales.
- Validar los datos del sensor.
- Ejecutar el Thermostat Core.
- Gestionar los modos AUTO y MANUAL.
- Controlar las salidas físicas.
- Mantener un estado seguro ante fallas.
- Informar mediciones y estado del controlador.
- Funcionar independientemente de Wi-Fi y MQTT.

El STM32 será la autoridad sobre la activación del relé.

Los comandos remotos deberán atravesar las validaciones correspondientes antes de modificar una salida física.

El firmware STM32 todavía no está implementado.

### 4.2. Gateway ESP32

Hardware previsto: ESP32-S3-DevKitC-1-N8R8.

Será responsable de la conectividad del dispositivo.

Responsabilidades:

- Establecer conectividad Wi-Fi.
- Comunicarse con el STM32 mediante UART.
- Publicar telemetría mediante MQTT.
- Recibir comandos remotos.
- Reenviar solicitudes de comandos al STM32.
- Gestionar desconexiones y reconexiones del broker.
- Informar el estado de conectividad del gateway.

El ESP32 no decidirá de manera independiente cuándo debe activarse la refrigeración.

Ante una pérdida de comunicación, el STM32 deberá continuar funcionando con su última configuración local válida.

El firmware ESP32-S3 todavía no está implementado.

### 4.3. Broker MQTT

Infraestructura prevista: Eclipse Mosquitto.

Responsabilidades:

- Recibir publicaciones de telemetría.
- Distribuir mensajes a los suscriptores.
- Recibir publicaciones de comandos.
- Permitir la comunicación entre el gateway y HomeLab.

MQTT es el mecanismo de transporte de mensajes. No constituye la fuente de verdad del estado físico del actuador.

La infraestructura Mosquitto y el flujo MQTT de software ya fueron utilizados y validados mediante la integración con el simulador nativo.

La conexión del ESP32-S3 físico al broker permanece pendiente.

### 4.4. Backend HomeLab

HomeLab V2 es la capa de integración de la aplicación.

Sus responsabilidades comprenden:

- Consumir telemetría de los dispositivos.
- Asociar mediciones con las entidades existentes del dominio.
- Persistir mediciones.
- Gestionar solicitudes de comandos remotos.
- Publicar solicitudes mediante MQTT.
- Procesar confirmaciones y estados informados por los dispositivos.
- Exponer información mediante la API REST existente.

La integración debe reutilizar el modelo de HomeLab en lugar de crear un sistema paralelo de administración de dispositivos.

La recepción de telemetría, persistencia y consulta mediante la API fueron validadas utilizando el simulador.

El ciclo completo de gestión de comandos desde la aplicación, incluyendo su API de negocio y autorización, todavía requiere implementación y validación.

## 5. Separación entre control y comunicación

El sistema posee dos caminos operativos independientes.

### 5.1. Camino de control local

Arquitectura física prevista:

```text
SHT31
  |
  v
Adquisición de sensores STM32
  |
  v
Validación de entradas
  |
  v
Thermostat Core
  |
  v
Gestión de salidas
  |
  v
Relé
```

Este camino debe permanecer operativo sin conectividad de red.

El controlador local es responsable de tomar las decisiones térmicas y aplicar las condiciones de seguridad.

El camino físico todavía debe implementarse y validarse con el hardware real.

### 5.2. Camino de comunicación remota

Arquitectura física prevista:

```text
STM32
  |
  v
UART
  |
  v
ESP32
  |
  v
Wi-Fi
  |
  v
Broker MQTT
  |
  v
Backend HomeLab
  |
  v
PostgreSQL / API REST
  |
  v
Frontend
```

Este camino proporciona supervisión y permite enviar solicitudes de control remoto.

Nunca debe omitir las validaciones locales de seguridad.

### 5.3. Camino de integración de software validado

Para desarrollar la integración antes de disponer del hardware físico se utiliza el siguiente flujo:

```text
Simulador nativo CTRL-HL01
           |
          JSONL
           |
     Software Bridge
           |
          MQTT
           |
     Broker Mosquitto
           |
     Backend HomeLab
           |
       PostgreSQL
           |
          API
           |
     Frontend React
```

Este camino permite validar la comunicación, el procesamiento de telemetría y la persistencia de datos utilizando el mismo núcleo de control que posteriormente se utilizará en el STM32.

## 6. Modos de funcionamiento

### 6.1. Modo AUTO

El Thermostat Core determina el estado del relé utilizando:

- Temperatura actual.
- Temperatura objetivo.
- Diferencial configurado.
- Estado anterior del relé.

La histéresis evita conmutaciones constantes cerca de los umbrales.

### 6.2. Modo MANUAL

Una solicitud manual de encendido o apagado determina el estado solicitado del relé, siempre que las condiciones de seguridad permitan la activación.

La solicitud manual no tiene prioridad sobre las condiciones de seguridad del controlador.

### 6.3. Interbloqueo de seguridad

Una lectura inválida del sensor fuerza el apagado del relé, independientemente del modo seleccionado.

Esta regla pertenece al controlador local y no puede ser anulada por un comando remoto.

Después de una falla del sensor, el controlador exige un rearme manual explícito antes de permitir que una solicitud de encendido previamente activa vuelva a producir una salida.

El núcleo implementa este comportamiento mediante el estado `manual_rearm_required`.

El gateway no tiene autoridad para omitir esta protección.

## 7. Estrategia ante fallas de comunicación y funcionamiento

El comportamiento esperado del sistema es:

| Falla | Comportamiento esperado |
|---|---|
| Wi-Fi no disponible | El control local continúa funcionando |
| Broker MQTT no disponible | El control local continúa funcionando |
| Backend HomeLab no disponible | El control local continúa funcionando |
| Pérdida de comunicación UART | El control local continúa funcionando |
| Lectura inválida del sensor | Relé APAGADO |
| Configuración inválida | Estado seguro de las salidas |
| Modo de funcionamiento inválido | Relé APAGADO |
| Reinicio del STM32 | Las salidas físicas deben permanecer seguras |
| Reinicio del ESP32 | El STM32 continúa funcionando localmente |
| Recuperación del sensor | Se conserva la protección de rearme manual cuando corresponda |

El comportamiento definitivo ante reinicios también deberá verificarse eléctricamente y no únicamente mediante software.

La autonomía local es un requisito arquitectónico fundamental.

Las pruebas de estas condiciones sobre hardware físico todavía están pendientes.

## 8. Autoridad sobre los comandos

Un comando remoto representa una solicitud y no constituye una confirmación de que un actuador haya cambiado de estado.

### 8.1. Secuencia prevista para el hardware físico

La secuencia de comunicación será:

1. HomeLab genera un comando.
2. El backend publica la solicitud mediante MQTT.
3. El ESP32 recibe la solicitud.
4. El ESP32 la reenvía mediante UART.
5. El STM32 valida la solicitud.
6. El STM32 aplica la transición de estado permitida.
7. El STM32 informa el estado resultante.
8. El ESP32 publica la confirmación y el estado informado.
9. HomeLab actualiza el estado del comando y del dispositivo.

El estado físico informado por el STM32 será la autoridad sobre la condición del actuador.

### 8.2. Validación mediante simulación

El flujo de comandos de software ya permite probar una parte importante de este mecanismo:

1. Un proceso externo envía un comando al bridge de software.
2. El bridge transmite el comando al simulador mediante JSONL.
3. El simulador valida el comando.
4. El Thermostat Core procesa la solicitud cuando corresponde.
5. El simulador emite el resultado del comando.
6. Se publica una instantánea actualizada del estado.
7. El bridge correlaciona y procesa el resultado.

Los comandos remotos implementados en el simulador son:

- `SET_TARGET_TEMPERATURE`.
- `SET_THERMOSTAT_MODE`.
- `SET_RELAY`.

Esta validación utiliza el núcleo C compartido, pero todavía no representa la comunicación física STM32-ESP32.

La API de negocio y el flujo completo de autorización de comandos desde el frontend de HomeLab requieren implementación adicional.

## 9. Integración con HomeLab

La integración utiliza las entidades existentes del modelo de dominio de HomeLab:

- Device.
- Capability.
- Measurement.
- Command.
- Command Event.

El dispositivo CTRL-HL01 expondrá mediante capabilities apropiadas:

- Temperatura.
- Humedad relativa.
- Modo de funcionamiento.
- Estado del relé.
- Estado ambiental y diagnósticos pertinentes.

### 9.1. Integración de software anterior validada

El flujo de software anterior fue integrado y validado utilizando el simulador nativo como fuente de telemetría y control:

    Simulador CTRL-HL01
           |
          JSONL
           |
     Software Bridge
           |
          MQTT
           |
       Mosquitto
           |
     HomeLab Backend
           |
       PostgreSQL
           |
          API
           |
      React Dashboard

Se validaron la comunicación con el bridge, publicación y consumo MQTT, persistencia de mediciones, consulta mediante la API y visualización en el dashboard.

Esta integración utilizó el contrato JSONL anterior a la versión 2.

### 9.2. Nuevo contrato ambiental JSONL v2

CTRL-HL01 ahora expone una muestra ambiental con validez independiente:

- `temperatureC`
- `temperatureValid`
- `relativeHumidityPercent`
- `humidityValid`
- `communicationAvailable`

El campo anterior `sensorValid` se conserva por compatibilidad y representa la validez de temperatura.

La migración del bridge, los contratos MQTT, el backend, la persistencia, la API y el frontend al nuevo contrato todavía está pendiente.

No se considera validada la integración HomeLab con JSONL v2 hasta completar y probar esa migración.

### 9.3. Integración física pendiente

Todavía se deberá:

- Sustituir el simulador por el STM32 físico.
- Incorporar el ESP32-S3 como gateway físico.
- Implementar y validar el protocolo UART.
- Verificar la adquisición de sensores físicos.
- Verificar el control de actuadores reales.
- Validar el flujo completo de telemetría y comandos físicos.
- Verificar la continuidad del servicio ante fallas físicas y de comunicación.

---

## 10. Límites y responsabilidades arquitectónicas

La arquitectura separa las decisiones de control, las interfaces de entrada y salida, los adaptadores de hardware y las responsabilidades de conectividad.

| Capa | Responsabilidad | Estado |
|---|---|---|
| Thermostat Core | Decisiones de control | Implementado y probado |
| Interfaces compartidas de E/S | Contratos de sensor y relé | Implementadas y probadas |
| Controlador de aplicación | Orquestación de control, seguridad y adaptadores | Implementado y probado en Linux |
| Adaptadores simulados | Sensor ambiental y relé simulados | Implementados y probados |
| Drivers físicos STM32 | I2C, SHT31 y GPIO | Pendientes |
| Firmware STM32 | Orquestación del control físico | Pendiente |
| Gateway ESP32-S3 | Comunicación de red y UART | Pendiente |
| Interfaz JSONL v2 | Comunicación del simulador nativo | Implementada y probada |
| Bridge y MQTT de software | Transporte de la integración anterior | Validados con el contrato anterior |
| Migración HomeLab a JSONL v2 | Adaptación de bridge, MQTT y backend | Pendiente |
| MQTT físico | Comunicación del gateway real | Pendiente |
| Validación física | Sensores, actuadores y autonomía | Pendiente |

Las interfaces compartidas no equivalen a drivers físicos. Los adaptadores simulados permiten validar el contrato y el controlador en Linux, pero la adquisición I2C, la salida GPIO y sus condiciones eléctricas deberán implementarse y verificarse sobre el hardware real.

El gateway no debe ejecutar decisiones térmicas y el backend no debe asumir autoridad directa sobre el estado eléctrico del actuador.

---

## 11. Estado actual de implementación

### Implementado y probado en Linux

- Thermostat Core portable en C.
- Control AUTO y MANUAL.
- Histéresis.
- Validación de configuración y temperatura.
- Contrato ambiental con temperatura y humedad independientes.
- Interfaces compartidas de lectura ambiental y escritura del relé.
- Controlador de aplicación compartido.
- Gestión de fallas de sensor y actuador.
- Rearme explícito del actuador.
- Adaptadores simulados de sensor y relé.
- Simulador térmico nativo Linux.
- Modelo de potencia y energía.
- Consola interactiva tradicional.
- Protocolo JSONL versión 2.
- Comandos de simulación para modificar humedad y validez individual.
- Pruebas unitarias en C y de integración en Python.

### Integración de software anterior validada

- Bridge entre el simulador y HomeLab.
- Comunicación MQTT con Mosquitto.
- Consumo de telemetría anterior.
- Persistencia PostgreSQL.
- Consulta mediante API REST.
- Visualización de telemetría en dashboard React.
- Comunicación de comandos entre bridge y simulador.

Esta validación corresponde al contrato anterior y no demuestra todavía la migración a JSONL v2.

### Próxima etapa de software

- Adaptación del bridge al contrato JSONL v2.
- Publicación de temperatura y humedad con validez independiente.
- Transporte explícito del estado de comunicación.
- Adaptación de MQTT, backend, persistencia, API y frontend.
- Pruebas de integración de extremo a extremo con el nuevo contrato.

### Pendiente de implementación o validación física

- Driver I2C del SHT31.
- Driver físico del relé por GPIO.
- Firmware STM32.
- Firmware ESP32-S3.
- Protocolo UART físico.
- Integración MQTT mediante el ESP32-S3.
- Validación eléctrica de las salidas.
- Pruebas de autonomía local sobre hardware real.
- Validación integral del dispositivo físico.

### Resultados de pruebas nativas

| Suite | Checks / casos | Fallos |
|---|---:|---:|
| Thermostat Core | 98 | 0 |
| Thermostat Controller | 190 | 0 |
| Simulador | 270 | 0 |
| Integración JSONL v2 | 6 | 0 |
| Integración consola tradicional | 3 | 0 |
| **Total** | **567** | **0** |

Estos resultados corresponden a pruebas realizadas en Linux. No representan una validación del hardware físico.

---

## 12. Documentación relacionada

- [Diseño de hardware](hardware-design.md)
- [Diseño de software](software-design.md)
- [Hoja de ruta de desarrollo](development-roadmap.md)
- [README del proyecto](../README.md)
