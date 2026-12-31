@echo off
del /q test_phymem.exe *.obj 2>nul
cl.exe /c /EHsc /O2 /std:c++17 /nologo phymem_driver.cpp
cl.exe /c /EHsc /O2 /std:c++17 /nologo test_phymem.cpp
link.exe /OUT:test_phymem.exe /nologo phymem_driver.obj test_phymem.obj
if exist test_phymem.exe echo [+] Built test_phymem.exe
pause
