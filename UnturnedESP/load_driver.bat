@echo off
setlocal EnableExtensions
cd /d "%~dp0"


set "SVC=KprlMem"
set "DRVNAME=l1malwarebits.sys"
set "SRVDRV=%~dp0driver\%DRVNAME%"
set "SYSDRV=%SystemRoot%\System32\drivers\%DRVNAME%"

net session >nul 2>&1
if not "%errorlevel%"=="0" (
  echo [*] Pedindo admin...
  powershell -NoProfile -ExecutionPolicy Bypass -Command "Start-Process -FilePath '%~f0' -ArgumentList '%*' -Verb RunAs -WorkingDirectory '%~dp0'"
  exit /b
)

set "ACTION=%~1"
if "%ACTION%"=="" set "ACTION=load"

if /i "%ACTION%"=="status" goto :status
if /i "%ACTION%"=="unload" goto :unload
if /i "%ACTION%"=="load" goto :load
echo Uso: %~nx0 [load^|unload^|status]
exit /b 1

:load
if not exist "%SRVDRV%" (
  echo [ERRO] Driver nao encontrado: "%SRVDRV%"
  exit /b 1
)
echo [*] Copiando driver para %SYSDRV%
copy /y "%SRVDRV%" "%SYSDRV%" >nul
if errorlevel 1 (
  echo [AVISO] Falha ao copiar (pode ja estar em uso). Seguindo...
)

sc.exe query "%SVC%" >nul 2>&1
if errorlevel 1060 (
  echo [*] Criando servico %SVC%...
  sc.exe create "%SVC%" type= kernel start= demand binPath= "%SYSDRV%" DisplayName= "KPRL memory helper" >nul
) else (
  echo [*] Servico %SVC% ja existe.
  sc.exe config "%SVC%" type= kernel start= demand binPath= "%SYSDRV%" >nul 2>&1
)

echo [*] Iniciando servico %SVC%...
sc.exe start "%SVC%" >nul 2>&1
sc.exe query "%SVC%" | findstr /i "RUNNING STOPPED STATE ESTADO"
echo.
echo [OK] Driver pronto. Pode abrir o UnturnedESP.exe.
echo     Device: \\.\KPRL  Servico: %SVC%
echo     Dica: se o ESP ja estiver aberto, ele usa o device direto.
echo.
pause
exit /b 0

:unload
echo [*] Parando %SVC%...
sc.exe stop "%SVC%" >nul 2>&1
echo [*] Removendo servico %SVC%...
sc.exe delete "%SVC%" >nul 2>&1
echo [*] Removendo arquivo...
del /f /q "%SYSDRV%" >nul 2>&1
echo [OK] Driver descarregado/removido.
pause
exit /b 0

:status
sc.exe query "%SVC%"
echo.
if exist "%SYSDRV%" (echo Arquivo: %SYSDRV% [existe]) else (echo Arquivo: %SYSDRV% [nao existe])
pause
exit /b 0
