@echo off
echo [*] Direct compilation bypass MSBuild cache...
echo.

del /q test_asio.exe 2>nul
del /q *.obj 2>nul
rmdir /s /q x64 2>nul
rmdir /s /q Release 2>nul
rmdir /s /q Debug 2>nul
rmdir /s /q .vs 2>nul

set "VSWHERE=C:\Program Files (x86)\Microsoft Visual Studio\Installer\vswhere.exe"
if exist "%VSWHERE%" (
    for /f "usebackq tokens=*" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do (
        set "VSPATH=%%i"
    )
)

if not defined VSPATH (
    if exist "D:\msbuild\VC\Tools\MSVC" (
        for /f "delims=" %%i in ('dir /b /ad /o-n "D:\msbuild\VC\Tools\MSVC"') do (
            set "VSPATH=D:\msbuild"
            set "VCTOOLS=D:\msbuild\VC\Tools\MSVC\%%i"
            goto :found
        )
    )
)

:found
if not defined VSPATH (
    echo [!] Cannot find Visual Studio / Build Tools
    pause
    exit /b 1
)

if exist "%VSPATH%\VC\Auxiliary\Build\vcvarsall.bat" (
    call "%VSPATH%\VC\Auxiliary\Build\vcvarsall.bat" x64 >nul 2>&1
) else if defined VCTOOLS (
    set "PATH=%VCTOOLS%\bin\Hostx64\x64;%PATH%"
    set "INCLUDE=%VCTOOLS%\include;C:\Program Files (x86)\Windows Kits\10\Include\10.0.22621.0\ucrt;C:\Program Files (x86)\Windows Kits\10\Include\10.0.22621.0\um;C:\Program Files (x86)\Windows Kits\10\Include\10.0.22621.0\shared"
    set "LIB=%VCTOOLS%\lib\x64;C:\Program Files (x86)\Windows Kits\10\Lib\10.0.22621.0\ucrt\x64;C:\Program Files (x86)\Windows Kits\10\Lib\10.0.22621.0\um\x64"
)

echo [*] Compiling phymem_driver.cpp...
cl.exe /c /EHsc /O2 /std:c++17 phymem_driver.cpp

echo [*] Compiling test_phymem.cpp...
cl.exe /c /EHsc /O2 /std:c++17 test_phymem.cpp

echo [*] Linking...
link.exe /OUT:test_phymem.exe phymem_driver.obj test_phymem.obj

if exist test_phymem.exe (
    echo.
    echo [+] SUCCESS: test_phymem.exe built fresh
    echo.
    echo Run:  test_phymem.exe
) else (
    echo.
    echo [!] Build failed
    pause
)
