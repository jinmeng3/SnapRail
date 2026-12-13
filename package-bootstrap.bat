@echo off
setlocal
cd /d "%~dp0"
if exist "%~dp0w64devkit\bin\gcc.exe" set "PATH=%~dp0w64devkit\bin;%PATH%"
for %%f in (gcc.exe windres.exe) do where %%f >nul 2>nul || (echo %%f not found: run build.bat with the project toolchain & exit /b 1)
if not exist build\SnapRail_setup_full_amd64.exe (echo Full setup is missing: run package-installer.bat first & exit /b 1)
for %%f in (build\SnapRail_setup_full_amd64.exe) do if %%~zf GTR 268435456 (echo Full installer exceeds the 256 MiB download cap & exit /b 1)
if not exist build\obj mkdir build\obj || exit /b 1
windres --input-format=rc -O coff -I res -DSETUP_BOOTSTRAP -o build\obj\setup_bootstrap.res res\setup.rc || goto :failed
set "CF=-Isrc -Isrc\app -Isrc\overlay -Ires -std=c11 -Os -Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers -D_WIN32_WINNT=0x0A00 -DWINVER=0x0A00 -fno-math-errno -ffunction-sections -fdata-sections -fno-ident -DSETUP -DSETUP_BOOTSTRAP"
set "LF=-nostdlib -nostartfiles -e start -s -Wl,--gc-sections -Wl,--nxcompat -Wl,--dynamicbase -Wl,--high-entropy-va"
gcc %CF% -Wl,--subsystem,windows -o build\SnapRail_setup_amd64.exe.new src\start.S src\app\bootstrap.c src\app\update.c src\app\util.c src\app\lang.c src\app\crt.c src\ini.c build\obj\setup_bootstrap.res %LF% -lkernel32 -luser32 -lgdi32 -lcomctl32 -lole32 -lshell32 -lshlwapi -luuid -lgcc || goto :failed
for %%f in (build\SnapRail_setup_amd64.exe.new) do if %%~zf GEQ 67108864 (echo Compatibility bootstrap must remain below 64 MiB; got %%~zf bytes & goto :failed)
for %%f in (build\SnapRail_setup_amd64.exe.new) do if %%~zf LSS 32768 (echo Compatibility bootstrap must be at least 32 KiB; got %%~zf bytes & goto :failed)
copy /y build\SnapRail_setup_amd64.exe.new build\sniplite_win_setup_amd64.exe.new >nul || goto :failed
move /y build\SnapRail_setup_amd64.exe.new build\SnapRail_setup_amd64.exe >nul || goto :failed
move /y build\sniplite_win_setup_amd64.exe.new build\sniplite_win_setup_amd64.exe >nul || goto :failed
for %%f in (build\SnapRail_setup_amd64.exe build\sniplite_win_setup_amd64.exe build\SnapRail_setup_full_amd64.exe) do echo %%~nxf  %%~zf bytes
exit /b 0
:failed
if exist build\SnapRail_setup_amd64.exe.new del /q build\SnapRail_setup_amd64.exe.new
if exist build\sniplite_win_setup_amd64.exe.new del /q build\sniplite_win_setup_amd64.exe.new
exit /b 1
