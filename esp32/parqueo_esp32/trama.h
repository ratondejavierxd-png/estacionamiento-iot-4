// trama.h - Tramas seriales tipo NMEA:  $TIPO,campo1,campo2*CC
// CC = XOR de todos los caracteres entre '$' y '*', en hexadecimal (2 digitos).
// Es C/C++ puro (sin Arduino.h) para poder probarlo en el PC con g++.
#pragma once
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <ctype.h>

// Calcula el checksum de "cuerpo" y lo deja en out como 2 caracteres hex + '\0'.
inline void tramaChecksum(const char* cuerpo, char out[3]) {
  uint8_t c = 0;
  for (const char* p = cuerpo; *p; ++p) c ^= (uint8_t)*p;
  snprintf(out, 3, "%02X", c);
}

// Arma "$cuerpo*CC" en dst. Devuelve false si no cabe.
inline bool tramaArmar(char* dst, size_t n, const char* cuerpo) {
  char cc[3];
  tramaChecksum(cuerpo, cc);
  int w = snprintf(dst, n, "$%s*%s", cuerpo, cc);
  return w > 0 && (size_t)w < n;
}

// Valida "$cuerpo*CC". Si es valida copia el cuerpo (sin $ ni *CC) a cuerpoOut.
inline bool tramaValidar(const char* trama, char* cuerpoOut, size_t n) {
  if (!trama || trama[0] != '$') return false;
  const char* est = strrchr(trama, '*');
  if (!est || strlen(est) < 3) return false;
  size_t len = (size_t)(est - (trama + 1));
  if (len == 0 || len >= n) return false;
  memcpy(cuerpoOut, trama + 1, len);
  cuerpoOut[len] = '\0';
  char esperado[3];
  tramaChecksum(cuerpoOut, esperado);
  return toupper((unsigned char)est[1]) == esperado[0] &&
         toupper((unsigned char)est[2]) == esperado[1];
}

// Interpreta el cuerpo "CMD,<id>,BARRERA,<ABRIR|CERRAR>".
inline bool tramaParseCmd(const char* cuerpo, char* id, size_t nId, char* accion, size_t nAcc) {
  char copia[96];
  if (strlen(cuerpo) >= sizeof(copia)) return false;
  strcpy(copia, cuerpo);
  char* campos[4];
  int k = 0;
  char* p = copia;
  while (k < 4) {
    campos[k++] = p;
    char* coma = strchr(p, ',');
    if (!coma) break;
    *coma = '\0';
    p = coma + 1;
  }
  if (k != 4) return false;
  if (strcmp(campos[0], "CMD") != 0 || strcmp(campos[2], "BARRERA") != 0) return false;
  if (strcmp(campos[3], "ABRIR") != 0 && strcmp(campos[3], "CERRAR") != 0) return false;
  if (strlen(campos[1]) == 0 || strlen(campos[1]) >= nId || strlen(campos[3]) >= nAcc) return false;
  strcpy(id, campos[1]);
  strcpy(accion, campos[3]);
  return true;
}

// Saca el valor del campo "trama" de un JSON simple: {"trama":"$CMD,1,...*48"}
inline bool tramaDesdeJson(const char* json, char* out, size_t n) {
  const char* k = strstr(json, "\"trama\"");
  if (!k) return false;
  k = strchr(k + 7, ':');
  if (!k) return false;
  k = strchr(k, '"');
  if (!k) return false;
  ++k;
  const char* fin = strchr(k, '"');
  if (!fin) return false;
  size_t len = (size_t)(fin - k);
  if (len == 0 || len >= n) return false;
  memcpy(out, k, len);
  out[len] = '\0';
  return true;
}
