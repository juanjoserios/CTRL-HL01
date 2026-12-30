# CTRL-HL01 - Arquitectura del sistema

## 1. Propósito

Este documento describe la arquitectura funcional y técnica de CTRL-HL01.

La primera versión física está basada exclusivamente en ESP32-S3, ESP-IDF y FreeRTOS. El STM32 Nucleo-F446RE queda reservado como posible expansión futura.

## 2. Principios de diseño

- Autonomía del control térmico local.
- Separación entre lógica de negocio y hardware.
- Portabilidad del núcleo térmico.
- Interfaces explícitas entre componentes.
- Validación de datos antes de controlar actuadores.
- Estado seguro ante pérdida de temperatura o comunicación.
- Independencia entre la validez de temperatura y humedad.
- Interfaz desacoplada del controlador.
- Simulación nativa para pruebas reproducibles.

## 3. Arquitectura física

```text
                  ESP32-S3 N8R8
                 ESP-IDF / FreeRTOS
                         |
          +--------------+--------------+
          |              |              |
         I2C            GPIO           GPIO
          |              |              |
        SHT31           Relé        Botones / LED
                         |
                      Actuador

                     LCD 1602A

              Evolución futura:
                  Wi-Fi / MQTT
                       |
                    HomeLab
```

La ESP32-S3 es responsable de la adquisición, el procesamiento, la decisión de control y la gestión de las salidas.

La conectividad IoT no participa en el lazo de control local.

## 4. Capas de software

### 4.1 Thermostat Core

Ruta: `firmware/shared/thermostat/`

Contiene la lógica térmica:

- AUTO.
- MANUAL.
- Histéresis.
- Estado del controlador.
- Validación de entradas.
- Protección ante mediciones inválidas.
- Rearme manual.

No depende de ESP-IDF ni de periféricos físicos.

### 4.2 Thermostat Controller

Ruta: `firmware/shared/controller/`

Orquesta:

- Lectura del sensor.
- Validación de mediciones.
- Estado del sensor.
- Ejecución del Thermostat Core.
- Aplicación de la salida.
- Gestión de fallas del actuador.
- Publicación de eventos y snapshots.

### 4.3 SHT31 Protocol

Ruta: `firmware/shared/sht31_protocol/`

Implementa:

- Conversión de temperatura.
- Conversión de humedad.
- CRC-8.
- Validación independiente de cada medición.

### 4.4 Drivers ESP32-S3

Ruta: `firmware/esp32-controller/components/`

Incluye:

- Driver I2C SHT31.
- Adaptador SHT31.
- Gestor del relé.
- Gestor de botones.
- Driver LCD.
- Gestor LED.

## 5. Arquitectura FreeRTOS

La aplicación contiene dos responsabilidades principales.

### 5.1 Tarea de control

- Inicializa el adaptador SHT31.
- Inicializa el controlador.
- Recibe comandos.
- Ejecuta los ciclos de control.
- Publica snapshots.
- Mantiene la autoridad sobre las salidas del controlador.

La espera de comandos tiene un máximo de 500 ms antes de ejecutar el siguiente ciclo.

### 5.2 Tarea de interfaz

- Procesa botones.
- Actualiza el LCD.
- Actualiza el LED.
- Envía comandos.
- Consulta el último snapshot.

Su ciclo de ejecución es de aproximadamente 10 ms.

## 6. Comunicación entre tareas

Se utilizan dos colas FreeRTOS de longitud uno.

| Cola | Dirección | Contenido |
|---|---|---|
| Command Queue | UI → Control | Modo y solicitud manual |
| State Queue | Control → UI | Estado del sensor y controlador |

La interfaz no modifica directamente las estructuras internas del controlador.

## 7. Máquina de control

### 7.1 AUTO

Setpoint inicial: 24 °C.

Diferencial: 1 °C.

- Temperatura igual o superior a 25 °C: relé ON.
- Temperatura igual o inferior a 23 °C: relé OFF.
- Entre ambos umbrales: conservar estado.

### 7.2 MANUAL

UP alterna entre modos.

SET mantenido solicita ON. Al liberar SET se solicita OFF.

El controlador conserva la autoridad para rechazar una solicitud cuando existe una condición de seguridad.

## 8. Gestión de sensores

El estado del sensor distingue:

- INITIALIZING.
- ONLINE.
- OFFLINE.
- ERROR.

La disponibilidad de comunicación, la validez de temperatura y la validez de humedad son estados independientes.

| Condición | Resultado |
|---|---|
| Comunicación fallida | OFFLINE, relé OFF |
| Temperatura inválida | ERROR, relé OFF |
| Temperatura válida y humedad válida | Control habilitado |
| Temperatura válida y humedad inválida | Control térmico habilitado |

Una falla de humedad no debe bloquear el control térmico cuando la temperatura continúa siendo válida.

## 9. Política de seguridad del actuador

La pérdida de comunicación o de temperatura válida obliga a apagar el relé en AUTO y MANUAL.

La solicitud manual activa se elimina.

La recuperación del sensor no restaura automáticamente la solicitud anterior.

Para volver a activar en MANUAL se requiere:

1. Recuperar una medición válida.
2. Liberar SET.
3. Presionar SET nuevamente.

Un error de escritura del relé puede generar un fallo enclavado del actuador.

## 10. Autoridad sobre la salida

La tarea de control ejecuta el controlador, que utiliza la interfaz de relé para aplicar la decisión.

La interfaz de usuario no tiene una ruta directa para activar el relé.

Las escrituras directas de apagado en la aplicación están reservadas a procedimientos de seguridad durante fallas de inicialización.

La orden enviada al módulo no equivale a una confirmación física del contacto.

## 11. Simulador nativo

El simulador utiliza los mismos componentes compartidos.

```text
Native Simulator
       |
Thermostat Controller
       |
 Thermostat Core
       |
Simulated Sensor / Relay
       |
Console / JSONL v2
```

Permite verificar la lógica sin hardware físico.

## 12. Integración HomeLab

Al 30 de diciembre de 2026, HomeLab dispone de un backend con API
de comandos, persistencia PostgreSQL y consumidores MQTT de telemetría
y resultados. La infraestructura MQTT remota utiliza TLS, autenticación
y autorización por cliente.

Se realizó una validación con un cliente MQTT externo simulado:
se persistió telemetría, se publicó y recibió una orden y el backend
persistió un resultado `ACKNOWLEDGED`.

Esta validación no utilizó el firmware ESP32-S3 ni accionó hardware.
La orden se solicitó directamente al servicio de comandos del backend;
no fue una prueba completa de interfaz HTTP/frontend.

JSONL v2 incorpora:

- temperatureC.
- temperatureValid.
- relativeHumidityPercent.
- humidityValid.
- communicationAvailable.

La integración remota de HomeLab con un fixture simulado está validada
a nivel de backend y broker. La implementación Wi-Fi/MQTT en el firmware
ESP32-S3 y la validación física de extremo a extremo continúan pendientes.

El informe técnico está en el repositorio `homelab-backend`, archivo
`docs/ctrl-hl01-remote-mqtt-validation-2026-12-30.md`.

## 13. Expansiones futuras

El STM32 Nucleo-F446RE queda reservado para evaluar una plataforma alternativa o complementaria.

No forma parte de la primera versión física.

## 14. Estado de validación

### Validado en Linux

- Thermostat Core.
- Thermostat Controller.
- Protocolo SHT31.
- Driver I2C mediante mocks.
- Adaptador mediante mocks.
- Integración simulada sensor-controlador.
- Simulador.
- JSONL v2.

### Validado en ESP32-S3

- Arranque.
- Inicialización de la aplicación.
- Inicialización del bus I2C.
- Detección de timeout con sensor ausente.
- Transición a OFFLINE.
- Cambio de modos mediante UP.
- Funcionamiento de DOWN y LED.

### Pendiente

- SHT31 físico.
- Lecturas reales y CRC.
- Recuperación del sensor.
- Prueba específica SET en MANUAL.
- Validación eléctrica del relé.
- Estabilidad prolongada.
- Implementación de Wi-Fi y MQTT en el firmware ESP32-S3.
- Validación física de la integración HomeLab.
