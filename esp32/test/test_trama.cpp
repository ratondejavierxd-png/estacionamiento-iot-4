// Prueba en el PC de trama.h:  g++ -std=c++11 -I../parqueo_esp32 test_trama.cpp -o t && ./t
#include <assert.h>
#include <stdio.h>
#include "trama.h"

int main() {
  char t[96], cuerpo[96], id[16], acc[12], json[160];

  // 1) El checksum coincide con el de las tramas de la Unidad 3 (calculado en Python)
  assert(tramaValidar("$CMD,1,BARRERA,ABRIR*48", cuerpo, sizeof(cuerpo)));
  assert(strcmp(cuerpo, "CMD,1,BARRERA,ABRIR") == 0);

  // 2) Armar y volver a validar
  assert(tramaArmar(t, sizeof(t), "LECT,7,2,0.25,OCUPADO"));
  assert(tramaValidar(t, cuerpo, sizeof(cuerpo)));
  printf("trama armada: %s\n", t);

  // 3) Checksum alterado -> rechazada (integridad)
  assert(!tramaValidar("$CMD,1,BARRERA,ABRIR*00", cuerpo, sizeof(cuerpo)));
  assert(!tramaValidar("$CMD,1,BARRERA,CERRAR*48", cuerpo, sizeof(cuerpo)));
  assert(!tramaValidar("CMD,1,BARRERA,ABRIR*48", cuerpo, sizeof(cuerpo)));
  assert(!tramaValidar("$CMD,1,BARRERA,ABRIR", cuerpo, sizeof(cuerpo)));

  // 4) Interpretar comandos
  assert(tramaParseCmd("CMD,12,BARRERA,CERRAR", id, sizeof(id), acc, sizeof(acc)));
  assert(strcmp(id, "12") == 0 && strcmp(acc, "CERRAR") == 0);
  assert(!tramaParseCmd("CMD,1,PUERTA,ABRIR", id, sizeof(id), acc, sizeof(acc)));
  assert(!tramaParseCmd("CMD,1,BARRERA,EXPLOTAR", id, sizeof(id), acc, sizeof(acc)));
  assert(!tramaParseCmd("CMD,1,BARRERA", id, sizeof(id), acc, sizeof(acc)));

  // 5) Extraer la trama del JSON que publica la API
  assert(tramaDesdeJson("{\"trama\":\"$CMD,1,BARRERA,ABRIR*48\",\"usuario\":\"javier\"}", json, sizeof(json)));
  assert(strcmp(json, "$CMD,1,BARRERA,ABRIR*48") == 0);
  assert(!tramaDesdeJson("{\"otra\":1}", json, sizeof(json)));

  printf("OK: todas las pruebas de trama.h pasaron\n");
  return 0;
}
