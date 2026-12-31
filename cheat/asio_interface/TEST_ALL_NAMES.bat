@echo off
echo Testing AsIO device names...
echo.

set names=AsIO2 AsIO3 ASIO Asio AsIO

for %%n in (%names%) do (
    echo ========================================
    echo Testing: \\.\%%n
    echo ========================================
    
    powershell -Command "(Get-Content asio_driver.h) -replace '#define ASIO_DEVICE_NAME \".*\"', '#define ASIO_DEVICE_NAME \"\\\\.\\%%n\"' | Set-Content asio_driver.h"
    
    del /q test_asio.exe 2>nul
    del /q *.obj 2>nul
    
    cl.exe /c /EHsc /O2 /std:c++17 /nologo asio_driver.cpp >nul 2>&1
    cl.exe /c /EHsc /O2 /std:c++17 /nologo test_asio.cpp >nul 2>&1
    link.exe /OUT:test_asio.exe /nologo asio_driver.obj test_asio.obj >nul 2>&1
    
    if exist test_asio.exe (
        echo [*] Running test...
        test_asio.exe 2>&1 | findstr /C:"opened successfully" /C:"Failed to open"
        
        if !ERRORLEVEL! EQU 0 (
            echo.
            echo [+] FOUND WORKING NAME: \\.\%%n
            echo.
            pause
            exit /b 0
        )
    )
    
    echo.
)

echo [!] None of the common names worked
echo [*] May need to use different driver or find device name via WinObj
pause
