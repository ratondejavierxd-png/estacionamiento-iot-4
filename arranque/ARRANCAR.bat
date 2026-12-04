@echo off
setlocal EnableExtensions EnableDelayedExpansion
title Parqueo IoT - arranque
cd /d "%~dp0"

rem ======================= CONFIGURACION (editar solo aqui) =======================
set "VM_NAME=RASPBIAN-IOT 1"
set "VM_USER=pi"
set "COM_PORT=COM3"
set "BAUD=115200"
set "AVD_NAME="
set "APK="
set "REGION=us-east-1"
set "TABLA=parqueo_mensajes"
set "VBOX_DIR=C:\Program Files\Oracle\VirtualBox"
set "SDK=%LOCALAPPDATA%\Android\Sdk"
rem ================================================================================

set "PATH=%PATH%;%VBOX_DIR%;%SDK%\emulator;%SDK%\platform-tools"
set "MODO=esp32"
if /i "%~1"=="sim" set "MODO=sim"

echo.
echo ===== Parqueo IoT - arranque (modo %MODO%) =====
echo.

where VBoxManage >nul 2>&1
if errorlevel 1 (
  echo No encuentro VBoxManage. Revisa VBOX_DIR en este archivo.
  pause
  exit /b 1
)
where ssh >nul 2>&1
if errorlevel 1 (
  echo No encuentro ssh. En Windows: Configuracion, Aplicaciones, Caracteristicas opcionales, Cliente OpenSSH.
  pause
  exit /b 1
)

rem ---------------- 1. Maquina virtual ----------------
echo [1/7] Maquina virtual
VBoxManage list runningvms | find "%VM_NAME%" >nul
if errorlevel 1 (
  echo Iniciando %VM_NAME% sin ventana...
  VBoxManage startvm "%VM_NAME%" --type headless
) else (
  echo Ya estaba encendida.
)

rem ---------------- 2. IP de la VM ----------------
echo [2/7] Buscando la IP de la VM
set /a TRIES=0
:buscarip
set "VM_IP="
for /f "tokens=2" %%a in ('VBoxManage guestproperty get "%VM_NAME%" /VirtualBox/GuestInfo/Net/0/V4/IP 2^>nul ^| findstr "Value:"') do set "VM_IP=%%a"
if defined VM_IP (
  ping -n 1 -w 1000 !VM_IP! >nul 2>&1
  if errorlevel 1 set "VM_IP="
)
if defined VM_IP goto ipok
set /a TRIES+=1
if !TRIES! GEQ 40 goto pediripl
timeout /t 3 /nobreak >nul
goto buscarip
:pediripl
echo No pude detectar la IP sola. En la VM escribe:  hostname -I
set /p "VM_IP=Escribe la IP de la VM: "
:ipok
echo IP de la VM: %VM_IP%

rem ---------------- 3. Credenciales del Learner Lab ----------------
echo [3/7] Credenciales de AWS Learner Lab
choice /c SN /m "Pegar credenciales nuevas (S) o usar las que ya estan en la VM (N)"
if errorlevel 2 goto sincreds
if exist credenciales_tmp.txt del /q credenciales_tmp.txt
type nul > credenciales_tmp.txt
echo Se abre el Bloc de notas. Pega el bloque de AWS Details, CLI, Show. Guarda y cierra.
start /wait notepad credenciales_tmp.txt
for %%F in (credenciales_tmp.txt) do set "TAM=%%~zF"
if !TAM! LSS 40 (
  echo El archivo quedo vacio, sigo con las credenciales que ya estaban.
  del /q credenciales_tmp.txt
  goto sincreds
)
echo Copiando credenciales a la VM. Te pedira la clave de %VM_USER% si no configuraste llave SSH.
scp -o StrictHostKeyChecking=accept-new credenciales_tmp.txt %VM_USER%@%VM_IP%:/tmp/aws_creds_tmp
del /q credenciales_tmp.txt
set "SUBIDAS=1"
:sincreds

rem ---------------- 4. Arranque en la VM ----------------
echo [4/7] Arrancando servicios en la VM
for /f %%t in ('powershell -NoProfile -Command "[DateTimeOffset]::UtcNow.ToUnixTimeSeconds()"') do set "EPOCH=%%t"
set "REMOTE=sudo -n date -u -s @%EPOCH% >/dev/null 2>&1 || echo [aviso] no pude sincronizar la hora de la VM"
if defined SUBIDAS set "REMOTE=%REMOTE%; mkdir -p ~/.aws && sed 's/\r$//' /tmp/aws_creds_tmp > ~/.aws/credentials && chmod 600 ~/.aws/credentials && rm -f /tmp/aws_creds_tmp"
if "%MODO%"=="sim" (
  set "REMOTE=%REMOTE%; bash ~/estacionamiento/iniciar.sh"
) else (
  set "REMOTE=%REMOTE%; bash ~/estacionamiento/iniciar_esp32.sh"
)
ssh -o StrictHostKeyChecking=accept-new %VM_USER%@%VM_IP% "%REMOTE%"

rem ---------------- 5. Comprobar la API desde Windows ----------------
echo [5/7] Comprobando la API desde este PC
curl -s -m 5 http://%VM_IP%:5000/salud
echo.

rem ---------------- 6. Monitor serial del ESP32 ----------------
echo [6/7] Monitor serial del ESP32
if /i "%MODO%"=="sim" goto sinserial
mode %COM_PORT% >nul 2>&1
if errorlevel 1 (
  echo No veo el puerto %COM_PORT%. Enchufa el ESP32 y corrige COM_PORT en este archivo. Sigo sin monitor.
  goto sinserial
)
start "ESP32 serial" powershell -NoProfile -NoExit -Command "$p=New-Object System.IO.Ports.SerialPort '%COM_PORT%',%BAUD%; $p.DtrEnable=$false; $p.RtsEnable=$false; try{$p.Open()}catch{Write-Host 'No pude abrir el puerto. Cierra el Monitor Serie de Arduino IDE.'}; while($p.IsOpen){$p.ReadLine()}"
:sinserial

rem ---------------- 7. Emulador y consola AWS ----------------
echo [7/7] Emulador de Android y consola de AWS
where emulator >nul 2>&1
if errorlevel 1 (
  echo No encuentro el emulador. Abre el dispositivo desde Android Studio.
  goto sinemu
)
if not defined AVD_NAME (
  for /f "delims=" %%a in ('emulator -list-avds') do if not defined AVD_NAME set "AVD_NAME=%%a"
)
if not defined AVD_NAME (
  echo No hay dispositivos virtuales. Crea uno en Android Studio.
  goto sinemu
)
echo Dispositivo: %AVD_NAME%
start "" emulator -avd %AVD_NAME%
if defined APK if exist "%APK%" (
  adb wait-for-device
  adb install -r "%APK%"
)
:sinemu
start "" "https://%REGION%.console.aws.amazon.com/dynamodbv2/home?region=%REGION%#item-explorer?table=%TABLA%"
start "" "https://%REGION%.console.aws.amazon.com/iot/home?region=%REGION%#/test"

echo.
echo ===== Listo =====
echo La API esta en  http://%VM_IP%:5000
echo Si la app no conecta, revisa que apunte a esa IP.
echo Si las pestanas de AWS piden login, entra desde el boton AWS del Learner Lab.
echo.
pause
