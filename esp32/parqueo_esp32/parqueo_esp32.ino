/*
  Estacionamiento Inteligente IoT - Unidad 4
  Microcontrolador real: ESP32 DevKit (WiFi integrado)

  - 3 sensores HC-SR04 (una por plaza)  -> telemetria  parqueo/telemetria
  - 1 servomotor SG90 (barrera)         <- comandos    parqueo/comando  -> ACK en parqueo/ack
  - MQTT sobre TLS 1.2 (puerto 8883) con certificado X.509 hacia AWS IoT Core
  - Mismos topics y formato de mensaje que el gateway de la Unidad 3: la API y la app NO cambian.

  Tramas (integridad con checksum XOR):
     $LECT,seq,plaza,dist_m,ESTADO*CC     ESP32 -> nube
     $CMD,id,BARRERA,ABRIR|CERRAR*CC      nube  -> ESP32
     $ACK,id,BARRERA,ABIERTA|CERRADA*CC   ESP32 -> nube

  Resiliencia y energia:
     - Reconexion automatica de WiFi y MQTT con espera creciente (1, 2, 4 ... 30 s).
     - Ultimo Will en parqueo/estado (offline) y mensaje "online" al conectar.
     - Buffer en RAM (30 mensajes) cuando no hay conexion; se reenvian con "reenviado":true.
     - Solo transmite si la distancia cambia (DELTA_M) o cada LATIDO_MS (ahorro de energia).
     - Boton BOOT (GPIO0): simula un corte de red (para la demostracion).

  Librerias (Gestor de bibliotecas de Arduino IDE): PubSubClient (Nick O'Leary), ESP32Servo.
  Placa: "ESP32 Dev Module".
*/
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <PubSubClient.h>
#include <ESP32Servo.h>
#include <sys/time.h>
#include "secrets.h"
#include "trama.h"

// ------------------------- Pines -------------------------
const uint8_t TRIG[3] = {13, 14, 27};    // salidas (disparo de 10 us)
const uint8_t ECHO[3] = {34, 35, 32};    // entradas (via divisor 1k/2k: el HC-SR04 saca 5 V)
const uint8_t PIN_SERVO = 18;
const uint8_t PIN_LED = 2;               // LED azul de la placa: encendido = conectado a AWS
const uint8_t PIN_BOOT = 0;              // boton BOOT: alterna "forzar sin conexion"

// ------------------------- Parametros -------------------------
const char* CLIENT_ID = "parqueo-micro-01";   // debe coincidir con la politica IoT
const float UMBRAL_M = 0.30f;       // OCUPADO si distancia < 30 cm (escala de maqueta; en obra real: 5 m)
const float SIN_ECO_M = 4.00f;      // si no vuelve eco, hay "libre" hasta el alcance maximo
const float DELTA_M = 0.05f;        // cambio minimo para transmitir (5 cm)
const unsigned long MUESTREO_MS = 500;
const unsigned long LATIDO_MS = 10000;
const int ANG_ABIERTA = 90;
const int ANG_CERRADA = 0;

// ------------------------- Estado -------------------------
WiFiClientSecure red;
PubSubClient mqtt(red);
Servo barrera;

bool barreraAbierta = false;
bool forzarOffline = false;
uint32_t seq = 0;
float ultimaDist[3] = {-1, -1, -1};
bool ultimoOcupado[3] = {false, false, false};
unsigned long ultimoEnvio[3] = {0, 0, 0};
unsigned long ultimoMuestreo = 0;

unsigned long esperaMs = 1000, proximoIntento = 0;
int intento = 0;

// Buffer circular en RAM para cuando no hay conexion
struct Msg { char topic[24]; char payload[320]; };
const int BUF_N = 30;
Msg bufferMsg[BUF_N];
int bufIni = 0, bufCant = 0;

// ------------------------- Utilidades -------------------------
uint64_t ahoraMs() {
  struct timeval tv;
  gettimeofday(&tv, nullptr);
  return (uint64_t)tv.tv_sec * 1000ULL + tv.tv_usec / 1000;
}

void guardarEnBuffer(const char* topic, const char* payload) {
  int pos = (bufIni + bufCant) % BUF_N;
  if (bufCant == BUF_N) {                 // lleno: se descarta el mas antiguo
    bufIni = (bufIni + 1) % BUF_N;
    pos = (bufIni + bufCant - 1) % BUF_N;
  } else {
    bufCant++;
  }
  strncpy(bufferMsg[pos].topic, topic, sizeof(bufferMsg[pos].topic) - 1);
  bufferMsg[pos].topic[sizeof(bufferMsg[pos].topic) - 1] = '\0';
  strncpy(bufferMsg[pos].payload, payload, sizeof(bufferMsg[pos].payload) - 1);
  bufferMsg[pos].payload[sizeof(bufferMsg[pos].payload) - 1] = '\0';
  Serial.printf("[BUF] Sin conexion: mensaje guardado (%d en cola)\n", bufCant);
}

bool conectado() { return mqtt.connected() && !forzarOffline; }

void publicar(const char* topic, const char* payload) {
  if (conectado()) {
    if (mqtt.publish(topic, payload)) return;
  }
  guardarEnBuffer(topic, payload);
}

void vaciarBuffer() {
  if (bufCant == 0) return;
  Serial.printf("[BUF] Sincronizando %d mensajes guardados...\n", bufCant);
  while (bufCant > 0 && conectado()) {
    Msg& m = bufferMsg[bufIni];
    char out[352];
    size_t len = strlen(m.payload);
    if (len > 0 && m.payload[len - 1] == '}') {
      snprintf(out, sizeof(out), "%.*s,\"reenviado\":true}", (int)(len - 1), m.payload);
    } else {
      snprintf(out, sizeof(out), "%s", m.payload);
    }
    if (!mqtt.publish(m.topic, out)) break;    // se cayo otra vez: se conserva el resto
    bufIni = (bufIni + 1) % BUF_N;
    bufCant--;
    mqtt.loop();
    delay(40);
  }
  Serial.println(bufCant == 0 ? "[BUF] Sincronizacion completa" : "[BUF] Quedaron mensajes pendientes");
}

// ------------------------- Sensores -------------------------
// Distancia en metros de un HC-SR04; mediana de 3 lecturas para filtrar ruido.
float medirUna(int i) {
  digitalWrite(TRIG[i], LOW);  delayMicroseconds(2);
  digitalWrite(TRIG[i], HIGH); delayMicroseconds(10);
  digitalWrite(TRIG[i], LOW);
  unsigned long us = pulseIn(ECHO[i], HIGH, 30000UL);     // timeout 30 ms (~5 m)
  if (us == 0) return SIN_ECO_M;
  float m = (us * 0.0343f / 2.0f) / 100.0f;               // cm/us -> m
  return m > SIN_ECO_M ? SIN_ECO_M : m;
}

float medir(int i) {
  float a = medirUna(i); delay(15);
  float b = medirUna(i); delay(15);
  float c = medirUna(i);
  if (a > b) { float t = a; a = b; b = t; }
  if (b > c) { float t = b; b = c; c = t; }
  if (a > b) { float t = a; a = b; b = t; }
  return b;                                                // mediana
}

void enviarLectura(int i, float dist, bool ocupado) {
  char cuerpo[64], trama[96], payload[320];
  const char* est = ocupado ? "OCUPADO" : "DISPONIBLE";
  snprintf(cuerpo, sizeof(cuerpo), "LECT,%lu,%d,%.2f,%s", (unsigned long)(++seq), i + 1, dist, est);
  tramaArmar(trama, sizeof(trama), cuerpo);
  snprintf(payload, sizeof(payload),
           "{\"seq\":%lu,\"plaza_id\":%d,\"distancia\":%.2f,\"estado\":\"%s\",\"origen\":\"%s\","
           "\"ts_origen\":%llu,\"trama\":\"%s\"}",
           (unsigned long)seq, i + 1, dist, est, CLIENT_ID, (unsigned long long)ahoraMs(), trama);
  Serial.printf("[MCU->AWS] %s\n", trama);
  publicar("parqueo/telemetria", payload);
}

void revisarSensores() {
  unsigned long t = millis();
  if (t - ultimoMuestreo < MUESTREO_MS) return;
  ultimoMuestreo = t;
  for (int i = 0; i < 3; i++) {
    float d = medir(i);
    bool ocupado = d < UMBRAL_M;
    bool cambio = (ultimaDist[i] < 0) || (ocupado != ultimoOcupado[i]) || (fabsf(d - ultimaDist[i]) >= DELTA_M);
    bool latido = (t - ultimoEnvio[i]) >= LATIDO_MS;
    if (cambio || latido) {
      enviarLectura(i, d, ocupado);
      ultimaDist[i] = d;
      ultimoOcupado[i] = ocupado;
      ultimoEnvio[i] = t;
      delay(20);
    }
    delay(40);                                             // evita que un sensor oiga el eco de otro
  }
}

// ------------------------- Comandos (barrera) -------------------------
void alMensaje(char* topic, byte* datos, unsigned int len) {
  if (strcmp(topic, "parqueo/comando") != 0) return;
  char json[256];
  if (len >= sizeof(json)) return;
  memcpy(json, datos, len);
  json[len] = '\0';

  char trama[128], cuerpo[96], id[16], accion[12];
  if (!tramaDesdeJson(json, trama, sizeof(trama))) { Serial.println("[CMD] Mensaje ilegible"); return; }
  if (!tramaValidar(trama, cuerpo, sizeof(cuerpo))) { Serial.printf("[CMD] Checksum invalido, descartado: %s\n", trama); return; }
  if (!tramaParseCmd(cuerpo, id, sizeof(id), accion, sizeof(accion))) { Serial.printf("[CMD] NAK, comando no valido: %s\n", cuerpo); return; }

  barreraAbierta = (strcmp(accion, "ABRIR") == 0);
  barrera.write(barreraAbierta ? ANG_ABIERTA : ANG_CERRADA);
  Serial.printf("[CMD] %s recibido (id %s) -> barrera %s\n", accion, id, barreraAbierta ? "ABIERTA" : "CERRADA");

  char cb[64], tr[96], payload[320];
  snprintf(cb, sizeof(cb), "ACK,%s,BARRERA,%s", id, barreraAbierta ? "ABIERTA" : "CERRADA");
  tramaArmar(tr, sizeof(tr), cb);
  snprintf(payload, sizeof(payload),
           "{\"id\":\"%s\",\"actuador\":\"BARRERA\",\"estado\":\"%s\",\"origen\":\"%s\",\"ts_origen\":%llu,\"trama\":\"%s\"}",
           id, barreraAbierta ? "ABIERTA" : "CERRADA", CLIENT_ID, (unsigned long long)ahoraMs(), tr);
  Serial.printf("[MCU->AWS] %s\n", tr);
  publicar("parqueo/ack", payload);
}

// ------------------------- Conexion -------------------------
void publicarEstado(const char* estado) {
  char p[160];
  snprintf(p, sizeof(p), "{\"dispositivo\":\"%s\",\"estado\":\"%s\",\"ts_origen\":%llu}",
           CLIENT_ID, estado, (unsigned long long)ahoraMs());
  mqtt.publish("parqueo/estado", p);
}

bool conectarMQTT() {
  char will[96];
  snprintf(will, sizeof(will), "{\"dispositivo\":\"%s\",\"estado\":\"offline\"}", CLIENT_ID);
  if (!mqtt.connect(CLIENT_ID, nullptr, nullptr, "parqueo/estado", 1, false, will)) return false;
  mqtt.subscribe("parqueo/comando", 1);
  publicarEstado("online");
  return true;
}

void sincronizarHora() {
  configTime(0, 0, "pool.ntp.org", "time.google.com");      // TLS necesita la hora para validar el certificado
  Serial.print("[NTP] Sincronizando hora");
  unsigned long ini = millis();
  while (time(nullptr) < 1700000000 && millis() - ini < 20000) { delay(300); Serial.print("."); }
  Serial.println(time(nullptr) >= 1700000000 ? " ok" : " FALLO (se reintentara al reconectar)");
}

void conectarWiFi() {
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  Serial.printf("[WiFi] Conectando a %s", WIFI_SSID);
  unsigned long ini = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - ini < 20000) { delay(400); Serial.print("."); }
  if (WiFi.status() == WL_CONNECTED) Serial.printf(" ok, IP %s\n", WiFi.localIP().toString().c_str());
  else Serial.println(" sin conexion (se reintentara)");
}

void asegurarConexion() {
  if (forzarOffline) {
    if (mqtt.connected()) { publicarEstado("offline"); delay(200); mqtt.disconnect(); Serial.println("[RED] *** MODO SIN CONEXION (simulado) ***"); }
    return;
  }
  if (WiFi.status() != WL_CONNECTED) {
    static unsigned long ult = 0;
    if (millis() - ult > 5000) { ult = millis(); Serial.println("[WiFi] Reconectando..."); WiFi.reconnect(); }
    return;
  }
  if (!mqtt.connected()) {
    if (millis() < proximoIntento) return;
    if (time(nullptr) < 1700000000) sincronizarHora();
    intento++;
    Serial.printf("[MQTT] Conectando a AWS IoT (intento %d)...\n", intento);
    if (conectarMQTT()) {
      Serial.println("[MQTT] Conectado a AWS IoT Core (TLS 1.2, certificado X.509)");
      esperaMs = 1000; intento = 0;
      vaciarBuffer();
    } else {
      Serial.printf("[MQTT] Fallo (estado %d). Reintento en %lu s\n", mqtt.state(), esperaMs / 1000);
      proximoIntento = millis() + esperaMs;
      esperaMs = min(esperaMs * 2, 30000UL);
    }
  }
}

void revisarBoton() {
  static unsigned long ult = 0;
  if (digitalRead(PIN_BOOT) == LOW && millis() - ult > 400) {
    ult = millis();
    forzarOffline = !forzarOffline;
    Serial.println(forzarOffline ? "[BOTON] Corte de red simulado" : "[BOTON] Red restablecida");
    if (!forzarOffline) { esperaMs = 1000; proximoIntento = 0; }
  }
}

// ------------------------- Arduino -------------------------
void setup() {
  Serial.begin(115200);
  delay(300);
  Serial.println("\n=== Estacionamiento Inteligente - ESP32 (Unidad 4) ===");
  for (int i = 0; i < 3; i++) { pinMode(TRIG[i], OUTPUT); pinMode(ECHO[i], INPUT); digitalWrite(TRIG[i], LOW); }
  pinMode(PIN_LED, OUTPUT);
  pinMode(PIN_BOOT, INPUT_PULLUP);
  barrera.setPeriodHertz(50);
  barrera.attach(PIN_SERVO, 500, 2400);
  barrera.write(ANG_CERRADA);

  conectarWiFi();
  sincronizarHora();
  red.setCACert(AWS_CERT_CA);
  red.setCertificate(AWS_CERT_CRT);
  red.setPrivateKey(AWS_CERT_PRIVATE);
  mqtt.setServer(AWS_ENDPOINT, 8883);
  mqtt.setCallback(alMensaje);
  mqtt.setBufferSize(512);
  mqtt.setKeepAlive(30);
  mqtt.setSocketTimeout(5);
}

void loop() {
  revisarBoton();
  asegurarConexion();
  if (mqtt.connected()) mqtt.loop();
  digitalWrite(PIN_LED, conectado() ? HIGH : LOW);
  revisarSensores();
}
