#!/bin/bash
# Modo ESP32 real: levanta SOLO la API.
# El gateway y el micro simulado deben estar detenidos: el ESP32 usa el mismo client_id
# en AWS IoT y dos conexiones con el mismo id se expulsan entre si.
# Uso (en la VM):  bash ~/estacionamiento/iniciar_esp32.sh
cd ~/estacionamiento || exit 1
source env.sh
pkill -f "python3 gateway.py" 2>/dev/null
pkill -f "python3 microcontrolador.py" 2>/dev/null
pkill -f "socat.*ttyMICRO" 2>/dev/null
pkill -f "python3 api.py" 2>/dev/null
sleep 1
setsid nohup python3 api.py > api.log 2>&1 < /dev/null &
sleep 3
if curl -s -m 3 http://127.0.0.1:5000/salud > /dev/null; then
  echo "API OK en el puerto 5000"
else
  echo "API NO RESPONDE. Ultimas lineas de api.log:"
  tail -n 8 api.log
fi
