# ESP32 – Unidad 4 (microcontrolador real)

Sustituye al `microcontrolador.py` + `gateway.py` de la Unidad 3. Publica a AWS IoT Core con los **mismos tópicos y formato**, así que la API y la app no cambian.

## 1. Qué pedir en clase
- 1 × ESP32 DevKit (30 pines) y cable USB **de datos**
- 3 × sensor HC-SR04
- 1 × servo SG90
- 3 × resistencia 1 kΩ y 3 × resistencia 2 kΩ (divisores de voltaje)
- Protoboard, cables dupont, condensador 470 µF (opcional) y un multímetro

## 2. Preparar el software (en tu PC)
1. Arduino IDE 2.x → *Gestor de placas* → instalar **esp32 (Espressif Systems)** → placa **ESP32 Dev Module**.
2. *Gestor de bibliotecas* → instalar **PubSubClient** (Nick O'Leary) y **ESP32Servo**.
3. Copia `secrets.example.h` como `secrets.h` y completa: WiFi, `AWS_ENDPOINT` y los 3 certificados (los de la carpeta `certs/` de la VM: `AmazonRootCA1.pem`, `certificado.pem.crt`, `clave-privada.pem.key`).
   **`secrets.h` nunca se sube a GitHub.**

## 3. Preparar la VM
- El ESP32 usa el mismo `client_id` (`parqueo-micro-01`): **apaga el gateway** o AWS desconectará a uno de los dos:
  `pkill -f gateway.py`
- La API sigue corriendo: `cd ~/estacionamiento && source env.sh && nohup python3 api.py > api.log 2>&1 &`
- Renueva `~/.aws/credentials` desde el Learner Lab (AWS Details → AWS CLI).

## 4. Conexiones (ver `esquema/esquema_conexion.png`)
| Señal | Pin |
|---|---|
| TRIG plazas 1, 2, 3 | GPIO13, 14, 27 |
| ECHO plazas 1, 2, 3 | GPIO34, 35, 32 **vía divisor 1k/2k** |
| Servo (señal) | GPIO18 |
| VCC sensores y servo | VIN (5 V) |
| GND | GND común |

Antes de conectar un ECHO al ESP32, mide con el multímetro que el punto del divisor da ≈ 3,3 V.

## 5. Probar
1. Abre `parqueo_esp32.ino`, elige el puerto y sube. Monitor serie a **115200**.
2. Deberías ver: `[WiFi] ... ok`, `[NTP] ... ok`, `[MQTT] Conectado a AWS IoT Core`, y líneas `[MCU->AWS] $LECT,...`.
3. En DynamoDB (*Explorar elementos*) aparecen filas `parqueo/telemetria` y `parqueo/estado = online`.
4. En la app: Abrir/Cerrar barrera → el servo se mueve y aparece el ACK.
5. Botón **BOOT** = corte de red simulado; al soltarlo se reenvía lo acumulado (`reenviado: true`).

## 6. Si falla
| Síntoma (`state`) | Causa probable |
|---|---|
| -2 | No llega al endpoint: revisa `AWS_ENDPOINT` y el WiFi |
| 5 (no autorizado) | Certificado sin política adjunta o `client_id` distinto |
| Falla NTP | Sin internet o puerto UDP 123 bloqueado |
| Se reinicia al mover el servo | Fuente USB débil: usa el condensador de 470 µF o una fuente de 5 V externa |
| Lecturas siempre 4,00 m | ECHO mal conectado o sensor sin 5 V |

## Prueba en el PC (sin placa)
`cd test && g++ -std=c++11 -I../parqueo_esp32 test_trama.cpp -o t && ./t`
