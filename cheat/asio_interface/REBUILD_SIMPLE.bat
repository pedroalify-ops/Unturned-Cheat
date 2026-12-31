@echo off
echo [*] Recompiling with MSBuild...
echo.

if exist x64 rmdir /s /q x64
if exist Release rmdir /s /q Release
if exist Debug rmdir /s /q Debug
if exist test_asio.obj del test_asio.obj
if exist asio_driver.obj del asio_driver.obj

D:\msbuild\MSBuild\Current\Bin\MSBuild.exe AsIOTest.vcxproj /p:Configuration=Release /p:Platform=x64 /t:Rebuild

if exist x64\Release\test_asio.exe (
    echo.
    echo [+] SUCCESS - copying to current folder
    copy /Y x64\Release\test_asio.exe test_asio.exe
    echo.
    echo [*] Device name updated to: \\.\AsIO
    echo [*] Run:  test_asio.exe  (as admin)
) else (
    echo.
    echo [!] Build failed
)

pause
