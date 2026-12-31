@echo off
setlocal
cd /d "%~dp0.."
if not exist build mkdir build
call "D:\msbuild\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
if errorlevel 1 exit /b 1
cl /nologo /std:c++20 /EHsc /utf-8 /W4 /DUNICODE /D_UNICODE /Fo:build\ /Fe:build\ui_regression_tests.exe tests\ui_regression_tests.cpp src\config.cpp
if errorlevel 1 exit /b 1
build\ui_regression_tests.exe
if errorlevel 1 exit /b 1
cl /nologo /std:c++20 /EHsc /utf-8 /W4 /I third_party\rdr\include /Fo:build\ /Fe:build\keybind_capture_tests.exe third_party\rdr\tests\keybind_capture_tests.cpp
if errorlevel 1 exit /b 1
build\keybind_capture_tests.exe
if errorlevel 1 exit /b 1
cl /nologo /std:c++20 /EHsc /utf-8 /W4 /Fo:build\ /Fe:build\skeleton_geometry_tests.exe tests\skeleton_geometry_tests.cpp
if errorlevel 1 exit /b 1
build\skeleton_geometry_tests.exe
if errorlevel 1 exit /b 1
cl /nologo /std:c++20 /EHsc /utf-8 /W3 /DUNICODE /D_UNICODE /Zs /I third_party\rdr\include /I third_party\imgui /I third_party\imgui\backends src\main.cpp src\overlay.cpp third_party\rdr\src\Ui.cpp
exit /b %errorlevel%
