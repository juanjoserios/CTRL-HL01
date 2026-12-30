# CTRL-HL01 - Hoja de ruta de desarrollo

## 1. Metodología

El desarrollo se organiza en etapas con criterios verificables.

Cada etapa debe diferenciar:

- Implementación.
- Pruebas nativas.
- Compilación.
- Validación física.
- Documentación.
- Publicación.

Una prueba simulada no se considera prueba de hardware.

## 2. Estado general

| Componente | Estado |
|---|---|
| Thermostat Core | Implementado y probado |
| Thermostat Controller | Implementado y probado |
| Simulador nativo | Implementado y probado |
| JSONL v2 | Implementado y probado |
| Protocolo SHT31 | Implementado y probado |
| Driver I2C | Implementado y probado con mocks |
| Adaptador SHT31 | Implementado y probado con mocks |
| Integración SHT31-Controlador | Implementada y probada con mocks |
| Firmware ESP32-S3 | Compila y ejecuta en placa |
| AUTO/MANUAL | Implementado; validación física parcial |
| Sensor físico | Pendiente |
| Relé físico | Validación eléctrica pendiente |
| LCD | Incidencia registrada y pospuesta |
| Infraestructura MQTT remota | Operativa y validada con cliente simulado |
| Backend HomeLab: API y persistencia de comandos | Implementados |
| Recorrido remoto de comandos con fixture | Validado |
| Integración firmware ESP32-S3 / HomeLab | Pendiente |
| STM32 | Expansión futura |

## 3. Etapa 1 - Thermostat Core

**Estado: COMPLETADA**

Entregables:

- Núcleo portable C.
- AUTO y MANUAL.
- Histéresis.
- Validación de temperatura.
- Estado seguro.
- Rearme manual.

Validación: 98 checks aprobados.

## 4. Etapa 2 - Controlador compartido y simulador

**Estado: COMPLETADA**

Entregables:

- Interfaces de sensor y relé.
- Controlador compartido.
- Validez independiente de temperatura y humedad.
- Gestión de fallas.
- Adaptadores simulados.
- Consola y JSONL v2.
- Modelo de potencia y energía.

Validación:

- Controlador: 225 checks.
- Simulador: 286 checks.

## 5. Etapa 3 - SHT31

**Estado: IMPLEMENTADA Y PROBADA CON MOCKS**

Entregables:

- Protocolo y CRC.
- Driver I2C ESP-IDF.
- Adaptador de sensor.
- Mocks.
- Integración con Thermostat Controller.

Resultados:

| Suite | Checks |
|---|---:|
| Protocolo | 33 |
| Driver I2C | 147 |
| Adaptador | 118 |
| Integración | 117 |
| **Total** | **415** |

La validación con el módulo físico sigue pendiente.

## 6. Etapa 4 - Firmware ESP32-S3

**Estado: IMPLEMENTADO; VALIDACIÓN FÍSICA EN CURSO**

Hardware: ESP32-S3-DevKitC-1-N8R8.

Entregables:

- Proyecto ESP-IDF 6.1.1.
- Inicialización de periféricos.
- Aplicación FreeRTOS.
- Controlador SHT31.
- Botones.
- LCD.
- LED.
- Relé.
- AUTO/MANUAL.
- Protección ante sensor ausente.

Validado en placa:

- Arranque.
- Inicialización I2C.
- Timeout con sensor ausente.
- Estado OFFLINE.
- Cambio de modo mediante UP.
- LED mediante DOWN.

Pendiente:

- Prueba específica de SET en MANUAL.
- Sensor físico.
- Recuperación del sensor.
- Relé físico.
- Validación eléctrica.

## 7. Etapa 5 - Documentación y publicación

**Estado: EN CURSO**

Entregables:

- README.
- Arquitectura.
- Diseño de hardware.
- Diseño de software.
- Roadmap.
- Revisión del código.
- Pruebas finales.
- Compilación.
- Commit.
- Push a GitHub.

Criterios:

- No confundir simulación con prueba física.
- Documentar correctamente ESP32-S3 como plataforma V1.
- Mantener STM32 como expansión futura.
- Registrar los resultados reales.
- No ocultar validaciones pendientes.
- Mantener la incidencia LCD registrada.

## 8. Etapa 6 - Validación física del SHT31

**Estado: PENDIENTE**

Secuencia:

1. Recibir el módulo.
2. Inspeccionar serigrafía y soldaduras.
3. Comprobar cortocircuitos.
4. Conectar VIN a 3V3.
5. Conectar GND.
6. Conectar SDA a GPIO 8.
7. Conectar SCL a GPIO 9.
8. Detectar dirección 0x44.
9. Verificar temperatura y humedad.
10. Validar CRC.
11. Desconectar el sensor y comprobar OFFLINE.
12. Reconectar y comprobar recuperación.

## 9. Etapa 7 - Validación del relé

**Estado: PENDIENTE**

- Verificar modelo y topología.
- Comprobar compatibilidad 3,3 V / 5 V.
- Confirmar polaridad.
- Confirmar estado OFF.
- Probar sin carga.
- Validar AUTO.
- Validar MANUAL.
- Validar pérdida del sensor.
- Validar recuperación segura.

No se utilizará tensión de red en protoboard.

## 10. Etapa 8 - Estabilidad física

**ESTADO: POSPUESTA HASTA EL FINAL DE LA ETAPA ACTUAL**

Incidencia conocida: inestabilidad intermitente del LCD 1602A.

La causa no está confirmada.

Se revisarán:

- Cableado.
- Contactos.
- Alimentación.
- Masas.
- Contraste.
- Ruido eléctrico.
- Temporización del driver.

No se interrumpe el desarrollo actual para investigar esta incidencia.

## 11. Etapa 9 - Conectividad IoT

**ESTADO: PARCIAL — INFRAESTRUCTURA REMOTA VALIDADA; FIRMWARE PENDIENTE**

Completado en la infraestructura HomeLab:

- Broker Mosquitto remoto.
- DNS dinámico mediante DuckDNS.
- Listener remoto TLS 8883.
- Certificado Let's Encrypt y timer de renovación configurado; recarga automática del certificado en Mosquitto pendiente de verificación.
- Autenticación MQTT obligatoria.
- Autorización mediante Dynamic Security.
- Pruebas externas de telemetría y comandos con cliente simulado.

Pendiente en el firmware físico:

- Integrar Wi-Fi en ESP32-S3.
- Integrar cliente MQTT y validación TLS.
- Aprovisionar la identidad real del dispositivo.
- Publicar telemetría desde el firmware.
- Recibir comandos y producir resultados desde el controlador.
- Reconexión y recuperación de conectividad.
- Disponibilidad, diagnóstico y validación física.

La conectividad no debe asumir el control local del actuador.

## 12. Etapa 10 - Integración HomeLab

**ESTADO: BACKEND IMPLEMENTADO; INTEGRACIÓN FÍSICA PENDIENTE**

Implementado en HomeLab:

- API HTTP de comandos con autenticación y autorización.
- Persistencia de órdenes y eventos en PostgreSQL.
- Publicación MQTT de órdenes.
- Consumidor MQTT de resultados.
- Persistencia de transiciones hasta `ACKNOWLEDGED` o `FAILED`.
- Recepción y persistencia de telemetría.

Validación realizada el 30/12/2026:

- Cliente externo simulado conectado al broker remoto mediante TLS.
- Telemetría simulada persistida por el backend.
- Orden `SET_TARGET_TEMPERATURE` publicada y recibida.
- Resultado `ACKNOWLEDGED` simulado enviado desde la notebook.
- Transiciones `PENDING`, `SENT` y `ACKNOWLEDGED` verificadas
  directamente en PostgreSQL.

La prueba invocó `DeviceCommandService` directamente; no fue una
validación completa desde la interfaz frontend.

Pendiente:

- Integrar Wi-Fi/MQTT en el firmware ESP32-S3.
- Adaptar el firmware al contrato utilizado por HomeLab.
- Validar telemetría real del SHT31.
- Recibir y ejecutar comandos en el controlador físico.
- Publicar resultados desde el dispositivo real.
- Verificar el recorrido HTTP/frontend/dispositivo físico.
- Resolver la reconciliación de órdenes inciertas tras reinicios.

## 13. Etapa 11 - Expansiones futuras

**ESTADO: FUTURO**

Evaluar el STM32 Nucleo-F446RE como plataforma de expansión.

No forma parte de la primera versión física.

## 14. Criterios de aceptación antes de publicar

1. Ejecutar `make test`.
2. Confirmar los resultados.
3. Compilar firmware con ESP-IDF.
4. Ejecutar `git diff --check`.
5. Revisar todos los archivos modificados.
6. Comprobar que no se publiquen binarios ni credenciales.
7. Crear un commit descriptivo.
8. Publicar en GitHub.
9. Verificar el commit remoto.

La documentación debe reflejar siempre el estado real del proyecto.
