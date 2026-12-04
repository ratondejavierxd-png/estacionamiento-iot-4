# Arranque del dia de la evaluacion

Archivos:
- `ARRANCAR.bat`  : se ejecuta en tu notebook Windows (doble clic).
- `iniciar_esp32.sh` : va en la VM, en `~/estacionamiento/` (junto a api.py e iniciar.sh).

## Preparacion (una sola vez, en casa)
1. Copia `iniciar_esp32.sh` a la VM:  `scp iniciar_esp32.sh pi@IP_VM:~/estacionamiento/`
2. Llave SSH para no escribir la clave cada vez (en PowerShell):
   - `ssh-keygen -t ed25519`  (Enter a todo)
   - `type $env:USERPROFILE\.ssh\id_ed25519.pub | ssh pi@IP_VM "mkdir -p ~/.ssh && cat >> ~/.ssh/authorized_keys"`
3. Abre `ARRANCAR.bat` con el Bloc de notas y revisa la seccion CONFIGURACION:
   - `COM_PORT`: el puerto del ESP32 (Administrador de dispositivos, Puertos COM, o Arduino IDE).
   - `AVD_NAME`: vacio usa el primer dispositivo virtual. `APK`: ruta opcional de la app para instalarla.
4. Una vez: en la VM `sudo -n true && echo ok` debe decir ok (sino la hora no se sincroniza sola).

## El dia
1. Enchufa el ESP32 (el firmware ya queda grabado en la placa, no hay que programarlo).
2. Inicia el Learner Lab, entra a AWS Details y deja la ventana a mano.
3. Doble clic en `ARRANCAR.bat`. Responde S para pegar credenciales nuevas.
4. `ARRANCAR.bat sim` arranca el modo Unidad 3 (microcontrolador simulado) en vez del ESP32.

## Importante
- Antes de usar el ESP32 la VM NO debe tener el gateway corriendo (mismo client_id). El script lo detiene.
- Al terminar de usar la VM, apagala con Apagar y no con Guardar estado. Al restaurar un estado guardado
  la VM puede conservar una IP vieja o una hora atrasada (AWS rechaza firmas con hora mala).
- Si cambias de red (casa a sede), la IP de la VM cambia: revisa a que IP apunta la app.
- `credenciales_tmp.txt` se borra solo, nunca lo subas a GitHub.
