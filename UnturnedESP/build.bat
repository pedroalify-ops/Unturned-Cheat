@echo off
setlocal
cd /d "%~dp0"
if not exist build mkdir build
call D:\msbuild\VC\Auxiliary\Build\vcvars64.bat >nul 2>&1
if errorlevel 1 (
  echo [erro] vcvars64.bat nao encontrado em D:\msbuild\VC\Auxiliary\Build
  exit /b 1
)
cl /nologo /std:c++20 /O2 /EHsc /utf-8 /DUNICODE /D_UNICODE /W3 ^
  /I third_party\rdr\include /I third_party\imgui /I third_party\imgui\backends /Fo:build\ /Fe:UnturnedESP.exe ^
  src\Spotify.cpp src\main.cpp src\kprl.cpp src\mem.cpp src\mono.cpp src\game.cpp src\overlay.cpp src\config.cpp ^
  third_party\imgui\imgui.cpp third_party\imgui\imgui_draw.cpp ^
  third_party\imgui\imgui_tables.cpp third_party\imgui\imgui_widgets.cpp ^
  third_party\imgui\backends\imgui_impl_win32.cpp third_party\imgui\backends\imgui_impl_dx11.cpp ^
  third_party\rdr\src\DrawList.cpp third_party\rdr\src\Font.cpp third_party\rdr\src\Input.cpp third_party\rdr\src\Renderer.cpp third_party\rdr\src\Ui.cpp /link /SUBSYSTEM:WINDOWS user32.lib gdi32.lib advapi32.lib shell32.lib d3d11.lib dxgi.lib d3dcompiler.lib dcomp.lib
if errorlevel 1 (
  echo [erro] build falhou
  exit /b 1
)
echo OK: %~dp0UnturnedESP.exe
