# CTRL-HL01 - Diseño de hardware

## 1. Propósito

Este documento describe la arquitectura de hardware prevista, las responsabilidades de los componentes, las interfaces eléctricas y los requisitos de seguridad de CTRL-HL01.

Se distinguen los componentes disponibles de aquellos que fueron seleccionados pero todavía no se integraron ni validaron físicamente.

El diseño actual define una arquitectura objetivo. Las asignaciones de pines y las conexiones eléctricas deberán verificarse antes de realizar el montaje físico.

## 2. Inventario de hardware

### 2.1. Controlador principal

**STM32 Nucleo-F446RE**

Responsabilidades previstas:

- Controlador principal.
- Adquisición de sensores.
- Ejecución del termostato.
- Gestión de salidas GPIO.
- Comunicación UART con ESP32.
- Gestión local de fallas.

### 2.2. Gateway de comunicación

**ESP32-S3-DevKitC-1-N8R8**

Responsabilidades previstas:

- Conectividad Wi-Fi.
- Comunicación MQTT.
- Interfaz UART con STM32.
- Reenvío de comandos remotos.
- Transmisión de telemetría.

### 2.3. Módulos de relés

Hardware disponible:

- Módulo de relés de ocho canales, 5 V.
- Módulo de relé independiente de un canal, 5 V.

El diseño inicial reserva un canal del módulo de ocho relés para el prototipo.

Los canales restantes no forman parte de la implementación inicial.

### 2.4. Sensor

Sensor seleccionado: SHT31.

Funciones previstas:

- Medición de temperatura.
- Medición de humedad relativa.
- Comunicación I2C.

El sensor todavía no fue integrado ni validado físicamente.

### 2.5. Otros elementos disponibles

- Protoboard.
- Cables de conexión.
- Multímetro.
- Equipamiento de soldadura.
- Fuentes de alimentación disponibles.

Las especificaciones de las fuentes de alimentación y las conexiones definitivas deberán verificarse antes del montaje.

## 3. Arquitectura de hardware

```text
                 STM32 NUCLEO-F446RE
                +--------------------+
                |                    |
       I2C -----| Interfaz de sensor |
       GPIO ----| Control del relé   |
       UART ----| Comunicación       |
                |                    |
                +--------------------+
                          |
                          | UART
                          |
                +--------------------+
                | ESP32-S3           |
                | Wi-Fi / MQTT       |
                +--------------------+
                          |
                       Red
                          |
                    Broker MQTT
```

El STM32 será responsable del control local y de las salidas físicas.

El ESP32-S3 será responsable de la conectividad y del intercambio de mensajes con HomeLab.

La arquitectura deberá garantizar que una pérdida de comunicación no impida el funcionamiento autónomo del controlador.

## 4. Interfaz del sensor

### SHT31

El SHT31 fue seleccionado como sensor ambiental para el prototipo.

Funciones previstas:

- Medición de temperatura.
- Medición de humedad relativa.
- Comunicación I2C.
- Alimentación lógica prevista de 3,3 V.

El sensor todavía no fue integrado ni validado físicamente.

### Relación con la interfaz de software

La capa compartida de software ya dispone de un contrato ambiental que recibe temperatura y humedad relativa como mediciones independientes.

El callback de adquisición distingue el resultado de comunicación de la validez individual de cada medición.

Comportamiento previsto para el adaptador físico:

- Una transacción I2C fallida invalida ambas mediciones.
- Una muestra recibida con temperatura inválida y humedad válida conserva la humedad.
- Una muestra con humedad inválida y temperatura válida permite continuar el control térmico.
- Los valores fuera de rango o no finitos son rechazados por el controlador compartido.

El Thermostat Core utiliza la temperatura. La humedad se conserva para telemetría y supervisión, pero no interviene en la decisión térmica.

Este contrato está implementado y probado con un sensor simulado. El driver físico I2C del SHT31 todavía está pendiente.

### Asignación preliminar de pines STM32

| Función | Pin STM32 | Estado |
|---|---|---|
| I2C SDA | PB9 / D14 | Preliminar |
| I2C SCL | PB8 / D15 | Preliminar |
| UART TX | PA9 / D8 | Preliminar |
| UART RX | PA10 / D2 | Preliminar |
| Control del relé | PB0 / A3 | Preliminar |

Estas asignaciones son candidatas de diseño y no constituyen una especificación definitiva de cableado.

Antes de realizar conexiones físicas deberán verificarse:

- Revisión de la placa Nucleo.
- Distribución de pines de los conectores.
- Funciones alternativas de los pines.
- Configuración del firmware.

---

## 5. Comunicación entre STM32 y ESP32

La interfaz prevista es UART.

Asignación preliminar del ESP32-S3:

| Función | GPIO |
|---|---|
| UART RX | GPIO17 |
| UART TX | GPIO18 |

La conexión UART requiere:

- TX del STM32 conectado a RX del ESP32.
- TX del ESP32 conectado a RX del STM32.
- Niveles lógicos compatibles de 3,3 V.
- Masa común.
- Velocidad de transmisión definida.
- Encuadre de mensajes definido.
- Estrategia de detección y recuperación de errores.

La configuración definitiva de pines deberá verificarse según la placa ESP32-S3 específica y la configuración del firmware.

Se evita intencionalmente utilizar USART2 en el diseño inicial porque la placa Nucleo utiliza esa interfaz para el puerto COM virtual de ST-LINK.

## 6. Interfaz del módulo de relés

### 6.1. Comportamiento funcional informado

De acuerdo con las especificaciones del módulo proporcionadas para este proyecto:

- INx = 5 V: nivel HIGH, relé activado.
- INx = 0 V: nivel LOW, relé desactivado.
- Cuando se activa, la bobina del relé se energiza.
- El contacto NO se cierra contra COM cuando el relé está activado.

Para el diseño se considera inicialmente que el módulo tiene una entrada activa en HIGH.

Este comportamiento deberá verificarse sobre el módulo físico antes de conectarlo al microcontrolador.

### 6.2. Compatibilidad eléctrica

Los GPIO del STM32 operan con niveles lógicos de 3,3 V.

Según las especificaciones informadas, el módulo de relés utiliza un nivel de activación de 5 V.

No debe suponerse que una conexión directa será segura o confiable.

Antes de seleccionar la interfaz definitiva deberán verificarse:

- Topología del circuito de entrada.
- Requisitos de corriente de las entradas.
- Umbral real de reconocimiento del nivel HIGH.
- Necesidad de una señal de 5 V en la entrada.
- Presencia de optoacopladores o etapas con transistores.
- Existencia de una configuración de alimentación JD-VCC.
- Necesidad de una masa común.

Se consideró el uso de un adaptador de niveles 74AHCT125 como posible interfaz. Su compatibilidad deberá comprobarse según la corriente de entrada y los requisitos eléctricos del módulo.

Todavía no constituye un diseño definitivo aprobado.

### 6.3. Estado de la interfaz de software

La interfaz compartida del relé y el adaptador simulado están implementados y probados en Linux.

El controlador distingue una solicitud de salida, el resultado de la escritura y un bloqueo por falla del actuador.

La interfaz actual no proporciona realimentación física del contacto del relé.

El driver GPIO físico, su adaptación eléctrica y la verificación del estado del contacto permanecen pendientes.

### 6.4. Estado seguro por defecto

El relé debe permanecer desactivado durante:

- Encendido del sistema.
- Reinicio del STM32.
- Inicialización de GPIO.
- Fallas del firmware.
- Condiciones de temperatura inválida.
- Fallas al aplicar una orden de salida segura.

Debe diseñarse y verificarse un estado seguro definido por hardware.

Podría ser necesario incorporar una disposición de polarización externa adecuada para garantizar dicho estado.

---

## 7. Contactos del relé y carga del prototipo

El módulo de relés está destinado a controlar una carga de prueba de baja tensión DC.

La primera demostración física utilizará una lámpara u otra carga equivalente de baja tensión como indicador visual.

Las especificaciones nominales de los contactos del módulo no autorizan a utilizar esas tensiones en el prototipo.

**No se conectará tensión de red en una protoboard.**

Cualquier aplicación futura con tensión de red requerirá un diseño de seguridad eléctrica independiente, con gabinete adecuado, aislamiento, distancias eléctricas, protecciones e instalación realizada por personal calificado.

## 8. Arquitectura de alimentación

La distribución definitiva de alimentación todavía no está definida.

El diseño deberá considerar:

- Requisitos de alimentación de la placa STM32.
- Requisitos de alimentación del ESP32-S3.
- Alimentación del sensor.
- Alimentación del módulo de relés.
- Corriente de la bobina del relé.
- Referencia de masa.
- Picos de corriente durante el arranque.
- Ruido en las fuentes de alimentación.
- Desacoplamiento.
- Protección contra polaridad incorrecta.

No debe suponerse que una única fuente disponible puede alimentar de manera segura todos los módulos.

Las especificaciones de las fuentes deberán medirse y verificarse antes de realizar el cableado.

## 9. Requisitos de seguridad eléctrica

1. Nunca aplicar 5 V a un GPIO que admita exclusivamente 3,3 V.
2. Nunca conectar entradas de relés directamente a salidas del microcontrolador sin verificar su compatibilidad.
3. Verificar los requisitos de masa común.
4. Verificar la tensión y la capacidad de corriente de las fuentes.
5. Mantener la tensión de red alejada del prototipo montado sobre protoboard.
6. Probar primero el relé sin una carga externa.
7. Confirmar el estado APAGADO durante el reinicio y el arranque.
8. Verificar el estado de las salidas utilizando un multímetro.
9. Desconectar la alimentación antes de modificar el cableado.
10. No asumir que la presencia de un optoacoplador garantiza aislamiento completo en cualquier configuración del módulo.

## 10. Secuencia prevista de validación de hardware

### Etapa A - Validación de alimentación

- Inspeccionar las etiquetas de las placas.
- Identificar las especificaciones de las fuentes.
- Medir las tensiones de salida.
- Verificar las referencias de masa.

### Etapa B - Validación del sensor

- Conectar el SHT31.
- Detectar su dirección I2C.
- Leer temperatura.
- Leer humedad relativa.
- Comprobar validez independiente de cada medición.
- Verificar la reacción ante una falla de comunicación.
- Verificar rangos, valores no finitos y recuperación.

### Etapa C - Validación del relé

- Inspeccionar las etiquetas y la topología del módulo.
- Verificar los requisitos eléctricos de las entradas.
- Determinar el circuito de adaptación de niveles.
- Probar el relé sin carga.
- Confirmar el comportamiento de encendido y apagado.
- Confirmar el comportamiento seguro durante el reinicio.
- Verificar las salidas con multímetro.

### Etapa D - Validación UART

- Verificar conexiones TX/RX.
- Establecer comunicación serial.
- Probar mensajes bidireccionales.
- Probar mensajes malformados y pérdida de comunicación.
- Verificar límites y recuperación.

### Etapa E - Validación integrada

- Integrar sensor, controlador, relé y gateway.
- Verificar control local sin Wi-Fi.
- Verificar el comportamiento durante el reinicio del gateway.
- Verificar el comportamiento ante la desconexión del broker.
- Confirmar que una falla de comunicación externa no deshabilita el control térmico local.

---

## 11. Estado actual del hardware

### Componentes disponibles

- STM32 Nucleo-F446RE.
- ESP32-S3-DevKitC-1-N8R8.
- Módulos de relés.
- Herramientas básicas de prototipado.

### Componentes seleccionados pero todavía no integrados

- Sensor SHT31.

### Software de abstracción implementado

Se encuentran implementados en Linux:

- Contrato compartido de muestra ambiental.
- Indicadores de validez independientes para temperatura y humedad.
- Interfaz de lectura del sensor.
- Interfaz de escritura del relé.
- Controlador de aplicación.
- Adaptadores simulados de sensor y relé.

Estos elementos prueban la separación entre lógica de control y acceso al hardware, pero no representan drivers físicos ni verificaciones eléctricas.

### Verificaciones pendientes

- Especificaciones de las fuentes de alimentación.
- Integración física del SHT31.
- Implementación del driver I2C.
- Circuito de entrada del módulo de relés.
- Adaptación de niveles lógicos.
- Implementación del driver GPIO.
- Asignaciones definitivas de GPIO.
- Cableado físico.
- Validación completa del hardware.

La disponibilidad de los componentes no implica que estén integrados o validados eléctricamente.

---

## 12. Documentación relacionada

- [Arquitectura del sistema](architecture.md)
- [Diseño de software](software-design.md)
- [Hoja de ruta de desarrollo](development-roadmap.md)
- [README del proyecto](../README.md)
