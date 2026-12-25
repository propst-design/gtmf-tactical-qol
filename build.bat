@echo off
setlocal enabledelayedexpansion
call "C:\Program Files (x86)\Microsoft Visual Studio\2019\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 (
    echo [ERROR] Could not initialize VS 2019 x64 Build Tools!
    exit /b 1
)

if not exist build mkdir build

echo [1/4] Compiling gtmf_tactical_qol.dll (Universal Plugin)...
cl /nologo /std:c++17 /O2 /MT /utf-8 /EHsc /W3 /DNOMINMAX /D_CRT_SECURE_NO_WARNINGS /LD ^
   /Fo:build\ /Fe:build\gtmf_tactical_qol.dll ^
   src\common\log.cpp ^
   src\common\hook.cpp ^
   src\qol\qol_engine.cpp ^
   src\qol\qol_overlay.cpp ^
   src\qol\qol_runtime.cpp ^
   src\dllmain.cpp ^
   /link user32.lib gdi32.lib d3d11.lib dxgi.lib d3dcompiler.lib
if !errorlevel! neq 0 exit /b !errorlevel!

echo [2/4] Compiling test_qol.exe...
cl /nologo /std:c++17 /O2 /MT /utf-8 /EHsc /W3 /DNOMINMAX /D_CRT_SECURE_NO_WARNINGS ^
   /Fo:build\ /Fe:build\test_qol.exe ^
   tests\test_qol.cpp ^
   src\common\log.cpp ^
   src\common\hook.cpp
if !errorlevel! neq 0 exit /b !errorlevel!

echo [3/4] Running automated unit and DLL load tests...
build\test_qol.exe
if !errorlevel! neq 0 exit /b !errorlevel!

echo [4/4] Packaging clean release zip...
if exist build\pkg rmdir /s /q build\pkg
mkdir build\pkg
copy /Y gtmf_mod.json build\pkg\gtmf_mod.json >nul
copy /Y build\gtmf_tactical_qol.dll build\pkg\gtmf_tactical_qol.dll >nul
copy /Y gtmf_tactical_qol.ini build\pkg\gtmf_tactical_qol.ini >nul
copy /Y README.md build\pkg\README.md >nul
copy /Y LICENSE build\pkg\LICENSE >nul
if exist build\gtmf-tactical-qol-v1.6.0.zip del /Q build\gtmf-tactical-qol-v1.6.0.zip
powershell -NoProfile -Command "Compress-Archive -Path 'build\pkg\*' -DestinationPath 'build\gtmf-tactical-qol-v1.6.0.zip' -Force"
if !errorlevel! neq 0 exit /b !errorlevel!
rmdir /s /q build\pkg

echo [OK] Build, tests, and package build\gtmf-tactical-qol-v1.6.0.zip succeeded!
