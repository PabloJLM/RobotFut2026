@echo off
rem Compila el visor con gcc de w64devkit y raylib para mingw-w64.
rem Uso   build.bat [carpeta de raylib]
set RAYLIB=%USERPROFILE%\tools\raylib-6.2_win64_mingw-w64
if not "%~1"=="" set RAYLIB=%~1
where gcc >nul 2>nul || set PATH=%USERPROFILE%\tools\w64devkit\bin;%PATH%

gcc -O2 -Wall -std=c99 -I..\include -I"%RAYLIB%\include" ^
    visor.c serie.c trama.c ..\src\crc8.c ^
    -o visor.exe -L"%RAYLIB%\lib" -lraylib -lopengl32 -lgdi32 -lwinmm -ladvapi32
if errorlevel 1 exit /b 1
echo Listo, visor.exe
