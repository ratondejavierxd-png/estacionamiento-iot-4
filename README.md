# Estacionamiento Inteligente IoT con ESP32 real (TI3042 – Unidad 4)

INACAP Curicó · Aplicaciones Móviles para IoT · Sección D-IEI-N4-P2-C1
Autores: Javier Rojas y Benjamín Díaz · Docente: Rodrigo Hernán Orellana Núñez

Estacionamiento de 3 plazas: 3 sensores HC-SR04, barrera con servo SG90, **ESP32 real** que publica directo a AWS IoT Core (MQTT/TLS, certificado X.509), API Flask, RDS MySQL y app Android (Kotlin).

## Arquitectura

```
HC-SR04 x3 + SG90 -> ESP32 --MQTT/TLS 8883--> AWS IoT Core --regla--> DynamoDB (parqueo_mensajes)
                                                                          |
App Android --HTTP--> API Flask (VM) --lee--> DynamoDB / RDS MySQL (usuarios, bcrypt)
```

Esquema de conexión eléctrica: `docs/esquema/esquema_conexion.png`.

## Estructura

| Carpeta | Contenido |
|---|---|
| `esp32/parqueo_esp32/` | Firmware (Arduino): lectura con mediana de 3, publicación ante cambios + latido, búfer circular de 30 mensajes, reconexión con espera creciente, NTP, LWT |
| `raspbian/` | API Flask, esquema SQL, scripts de la VM (el gateway y el micro simulado son de la Unidad 3) |
| `android-cambios/` | Archivos Kotlin/XML modificados de la app |
| `arranque/` | `ARRANCAR.bat` y `iniciar_esp32.sh` para levantar todo el día de la evaluación |
| `docs/` | Esquema y capturas de la prueba real |

## Pines

Servo GPIO18 · TRIG 13/14/27 · ECHO 34/35/32 (con divisor 1k + 2,2k, 5 V a ≈3,4 V) · LED azul GPIO2 (conectado a AWS) · BOOT/GPIO0 alterna un corte de red simulado.

## Puesta en marcha del ESP32

1. Instalar Arduino IDE 2.x, el soporte «esp32 by Espressif» y las librerías **PubSubClient** y **ESP32Servo**.
2. Copiar `esp32/parqueo_esp32/secrets.example.h` como `secrets.h` y completar WiFi, endpoint de AWS IoT y los tres certificados.
3. Placa «ESP32 Dev Module», compilar y subir; monitor serie a 115200.

## Protocolo de tramas

`$LECT,seq,plaza,dist,ESTADO*CC` · `$CMD,id,BARRERA,ABRIR|CERRAR*CC` · `$ACK,id,BARRERA,ABIERTA|CERRADA*CC`. CC = XOR de los caracteres entre `$` y `*`, en hexadecimal. Tópicos: `parqueo/telemetria`, `/comando`, `/ack`, `/estado`.

## Seguridad

- **No se versionan** `secrets.h`, certificados (`*.pem`, `*.key`, `*.crt`), `env.sh` ni credenciales de AWS (ver `.gitignore`).
- Contraseñas con hash bcrypt; token de sesión de 1 h; TLS 1.2 hacia AWS IoT Core.
- En el prototipo el tramo app → API usa HTTP en red local; en producción debe usarse HTTPS.

## Resultados verificados

Telemetría real a DynamoDB, comando con ACK validado por checksum y corte de red con 21 mensajes guardados y reenviados sin pérdidas (ver `docs/capturas/`).
