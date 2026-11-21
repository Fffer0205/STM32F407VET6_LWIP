@echo off
rem ===========================================================================
rem Run this script after STM32CubeMX generates code.
rem
rem CubeMX 6.17 references the file
rem   Middlewares\Third_Party\LwIP\src\apps\httpd\fsdata.c
rem but STM32Cube FW_F4 V1.28.3 keeps it in src\apps\http\, so the copy fails.
rem Regeneration also rebuilds src\apps and deletes the placeholder file.
rem This script recreates it so the Keil project reference resolves.
rem
rem The real filesystem data is LWIP\App\fsdata_custom.c because lwipopts.h
rem defines HTTPD_USE_CUSTOM_FSDATA=1. The placeholder defines no symbols.
rem ===========================================================================
setlocal
set "ROOT=%~dp0.."
set "DIR=%ROOT%\Middlewares\Third_Party\LwIP\src\apps\httpd"
set "FILE=%DIR%\fsdata.c"

if not exist "%DIR%" mkdir "%DIR%"
if exist "%FILE%" goto :exists

> "%FILE%" echo /* CubeMX placeholder file - no filesystem symbols. */
>> "%FILE%" echo /* Real data: LWIP/App/fsdata_custom.c (HTTPD_USE_CUSTOM_FSDATA=1). */
>> "%FILE%" echo /* Recreate this file after each CubeMX code generation. */
>> "%FILE%" echo typedef int fsdata_placeholder_t;
echo [OK] Created placeholder: "%FILE%"
exit /b 0

:exists
echo [OK] Placeholder already exists: "%FILE%"
exit /b 0
