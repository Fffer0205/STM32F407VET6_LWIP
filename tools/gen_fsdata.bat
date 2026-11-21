@echo off
rem ===========================================================================
rem Regenerate LWIP\App\fsdata_custom.c from BSP\web\fs\*.shtml
rem
rem Edit BSP\web\fs\index.shtml first, then run this script.
rem Requires gcc (MinGW-w64) to build the lwIP makefsdata tool.
rem ===========================================================================
setlocal
set "ROOT=%~dp0.."
set "LWIPPKG=D:\softinstall\STM32CubeMXPack\STM32Cube_FW_F4_V1.28.3\Middlewares\Third_Party\LwIP"
set "MAKEFS=%LWIPPKG%\src\apps\http\makefsdata"
set "TOOL=%TEMP%\makefsdata_stm32.exe"

where gcc >nul 2>nul
if errorlevel 1 (
  if exist "C:\devtools\mingw64\bin\gcc.exe" (
    set "GCC=C:\devtools\mingw64\bin\gcc.exe"
  ) else (
    echo [ERROR] gcc not found. Install MinGW-w64 or add it to PATH.
    exit /b 1
  )
) else (
  set "GCC=gcc"
)

echo Building makefsdata...
"%GCC%" -O2 -o "%TOOL%" "%MAKEFS%\makefsdata.c" -I"%ROOT%\tools\host_include" -I"%LWIPPKG%\src\include" -I"%LWIPPKG%\src" -I"%LWIPPKG%\system" -I"%LWIPPKG%\system\arch"
if errorlevel 1 (
  echo [ERROR] Failed to build makefsdata.
  exit /b 1
)

pushd "%TEMP%"
"%TOOL%" "%ROOT%\BSP\web\fs" -f:"%ROOT%\LWIP\App\fsdata_custom.c"
set "RC=%ERRORLEVEL%"
popd

if not "%RC%"=="0" (
  echo [ERROR] makefsdata failed.
  exit /b %RC%
)
echo [OK] Generated: %ROOT%\LWIP\App\fsdata_custom.c
exit /b 0
