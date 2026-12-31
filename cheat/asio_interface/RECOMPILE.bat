@echo off
echo [*] Recompiling test_asio.exe with updated device name...
echo.

if exist test_asio.exe del test_asio.exe
if exist test_asio.obj del test_asio.obj
if exist asio_driver.obj del asio_driver.obj

set "VSPATH=C:\Program Files\Microsoft Visual Studio\2022\Community"
if not exist "%VSPATH%" set "VSPATH=C:\Program Files (x86)\Microsoft Visual Studio\2019\Community"
if not exist "%VSPATH%" set "VSPATH=C:\Program Files (x86)\Microsoft Visual Studio\2019\BuildTools"

if not exist "%VSPATH%" (
    echo [!] Visual Studio not found
    pause
    exit /b 1
)

call "%VSPATH%\VC\Auxiliary\Build\vcvarsall.bat" x64 >nul 2>&1

echo [*] Compiling asio_driver.cpp...
cl.exe /c /EHsc /O2 /std:c++17 /I"C:\Program Files (x86)\Windows Kits\10\Include\10.0.22621.0\um" /I"C:\Program Files (x86)\Windows Kits\10\Include\10.0.22621.0\shared" asio_driver.cpp

echo [*] Compiling test_asio.cpp...
cl.exe /c /EHsc /O2 /std:c++17 /I"C:\Program Files (x86)\Windows Kits\10\Include\10.0.22621.0\um" /I"C:\Program Files (x86)\Windows Kits\10\Include\10.0.22621.0\shared" test_asio.cpp

echo [*] Linking...
link.exe /OUT:test_asio.exe asio_driver.obj test_asio.obj /LIBPATH:"C:\Program Files (x86)\Windows Kits\10\Lib\10.0.22621.0\um\x64"

if exist test_asio.exe (
    echo.
    echo [+] SUCCESS: test_asio.exe compiled
    echo [*] Device name is now: \\.\AsIO
    echo.
    echo [*] Run as ADMIN:  test_asio.exe
) else (
    echo.
    echo [!] Build failed
)

pause
