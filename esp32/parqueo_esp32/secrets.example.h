// secrets.example.h  ->  COPIA ESTE ARCHIVO COMO "secrets.h" Y COMPLETA LOS VALORES.
// secrets.h NO debe subirse a GitHub (esta en .gitignore).

#pragma once

#define WIFI_SSID   "NOMBRE_DE_TU_RED"
#define WIFI_PASS   "CLAVE_DE_TU_RED"

// Endpoint de AWS IoT Core: consola IoT -> Configuracion (xxxx-ats.iot.us-east-1.amazonaws.com)
#define AWS_ENDPOINT "xxxxxxxxxxxxxx-ats.iot.us-east-1.amazonaws.com"

// Pega el contenido de cada archivo de la carpeta certs/ de la VM (incluidas las lineas BEGIN/END).
// AmazonRootCA1.pem
static const char AWS_CERT_CA[] = R"EOF(
-----BEGIN CERTIFICATE-----
PEGAR_AQUI
-----END CERTIFICATE-----
)EOF";

// certificado.pem.crt
static const char AWS_CERT_CRT[] = R"EOF(
-----BEGIN CERTIFICATE-----
PEGAR_AQUI
-----END CERTIFICATE-----
)EOF";

// clave-privada.pem.key
static const char AWS_CERT_PRIVATE[] = R"EOF(
-----BEGIN RSA PRIVATE KEY-----
PEGAR_AQUI
-----END RSA PRIVATE KEY-----
)EOF";
