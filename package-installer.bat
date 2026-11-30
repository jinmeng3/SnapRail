@echo off
setlocal
cd /d "%~dp0"
if exist "%~dp0w64devkit\bin\gcc.exe" set "PATH=%~dp0w64devkit\bin;%PATH%"
for %%f in (gcc.exe windres.exe) do where %%f >nul 2>nul || (echo %%f not found: run build.bat with the project toolchain & exit /b 1)
for %%f in (build\SnapRail.exe build\SnapRail.com build\SnapRail_qr.exe build\SnapRail_formula.dll build\SnapRail_translate.dll build\SnapRail_translate_avx2.dll build\SnapRail_translate_vulkan.dll build\LICENSE-Translation.txt build\stage\translation\opus-mt-en-zh-q8_0.gguf build\stage\formula\texo-distill-q8_0.gguf third_party\formulanet\LICENSE) do if not exist "%%f" (echo Required installer input is missing: %%f & exit /b 1)
set "RUNTIME=build\stage\ocr\shared-runtime\cpu-generic"
for %%f in (crispembed.dll ggml.dll ggml-base.dll ggml-cpu.dll vcruntime140.dll vcruntime140_1.dll msvcp140_1.dll msvcp140.dll Apache-2.0.txt LICENSE NOTICE.marker NOTICE.sheenbidi NOTICE.teleocr) do if not exist "%RUNTIME%\%%f" (echo FormulaNet CPU runtime is missing: %RUNTIME%\%%f & exit /b 1)
if not exist build\obj mkdir build\obj || exit /b 1
copy /y build\SnapRail_formula.dll build\setup_formula_engine.dll >nul || goto :failed
copy /y third_party\formulanet\LICENSE build\setup_formula_engine_license.txt >nul || goto :failed
copy /y build\stage\formula\texo-distill-q8_0.gguf build\setup_formula_model.gguf >nul || goto :failed
copy /y build\stage\translation\opus-mt-en-zh-q8_0.gguf build\opus-mt-en-zh-q8_0.gguf >nul || goto :failed
copy /y "%RUNTIME%\crispembed.dll" build\setup_crispembed.dll >nul || goto :failed
copy /y "%RUNTIME%\ggml.dll" build\setup_ggml.dll >nul || goto :failed
copy /y "%RUNTIME%\ggml-base.dll" build\setup_ggml_base.dll >nul || goto :failed
copy /y "%RUNTIME%\ggml-cpu.dll" build\setup_ggml_cpu.dll >nul || goto :failed
copy /y "%RUNTIME%\vcruntime140.dll" build\setup_vcruntime140.dll >nul || goto :failed
copy /y "%RUNTIME%\vcruntime140_1.dll" build\setup_vcruntime140_1.dll >nul || goto :failed
copy /y "%RUNTIME%\msvcp140_1.dll" build\setup_msvcp140_1.dll >nul || goto :failed
copy /y "%RUNTIME%\msvcp140.dll" build\setup_msvcp140.dll >nul || goto :failed
copy /y "%RUNTIME%\Apache-2.0.txt" build\setup_apache-2.0.txt >nul || goto :failed
copy /y "%RUNTIME%\LICENSE" build\setup_crispembed_license.txt >nul || goto :failed
copy /y "%RUNTIME%\NOTICE.marker" build\setup_notice.marker >nul || goto :failed
copy /y "%RUNTIME%\NOTICE.sheenbidi" build\setup_notice.sheenbidi >nul || goto :failed
copy /y "%RUNTIME%\NOTICE.teleocr" build\setup_notice.teleocr >nul || goto :failed
for %%f in (build\setup_crispembed.dll build\setup_ggml.dll build\setup_ggml_base.dll build\setup_ggml_cpu.dll build\setup_vcruntime140.dll build\setup_vcruntime140_1.dll build\setup_msvcp140_1.dll build\setup_msvcp140.dll build\setup_formula_engine.dll) do if %%~zf EQU 0 (echo Empty installer resource: %%f & goto :failed)
call :expect_size build\setup_formula_model.gguf 22739744 || goto :failed
call :expect_size build\setup_crispembed.dll 7956992 || goto :failed
call :expect_size build\setup_apache-2.0.txt 11560 || goto :failed
call :expect_size build\setup_crispembed_license.txt 4850 || goto :failed
call :expect_size build\setup_notice.marker 4252 || goto :failed
call :expect_size build\setup_notice.sheenbidi 433 || goto :failed
call :expect_size build\setup_notice.teleocr 3276 || goto :failed
windres --input-format=rc -O coff -I res -I build -DSETUP_FORMULA_RESOURCES -o build\obj\setup_full.res res\setup.rc || goto :failed
gcc -Isrc -Isrc\app -Ires -std=c11 -Os -Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers -D_WIN32_WINNT=0x0A00 -DWINVER=0x0A00 -fno-math-errno -ffunction-sections -fdata-sections -fno-ident -DSETUP_FORMULA_RESOURCES -DSETUP -Wl,--subsystem,windows -o build\SnapRail_setup_amd64.exe.new src\start.S src\app\setup.c src\app\util.c src\app\lang.c src\app\crt.c build\obj\setup_full.res -nostdlib -nostartfiles -e start -s -Wl,--gc-sections -Wl,--nxcompat -Wl,--dynamicbase -Wl,--high-entropy-va -lkernel32 -luser32 -lgdi32 -lole32 -lshell32 -lshlwapi -luuid -lgcc || goto :failed
move /y build\SnapRail_setup_amd64.exe.new build\SnapRail_setup_amd64.exe >nul || goto :failed
call :cleanup
for %%f in (build\SnapRail_setup_amd64.exe) do echo %%~nxf  %%~zf bytes
exit /b 0
:failed
call :cleanup
exit /b 1
:expect_size
for %%f in ("%~1") do if not "%%~zf"=="%~2" (echo Size mismatch: %~1. Expected %~2 bytes, got %%~zf & exit /b 1)
exit /b 0
:cleanup
for %%f in (build\opus-mt-en-zh-q8_0.gguf build\setup_formula_engine.dll build\setup_formula_engine_license.txt build\setup_formula_model.gguf build\setup_crispembed.dll build\setup_ggml.dll build\setup_ggml_base.dll build\setup_ggml_cpu.dll build\setup_vcruntime140.dll build\setup_vcruntime140_1.dll build\setup_msvcp140_1.dll build\setup_msvcp140.dll build\setup_apache-2.0.txt build\setup_crispembed_license.txt build\setup_notice.marker build\setup_notice.sheenbidi build\setup_notice.teleocr build\SnapRail_setup_amd64.exe.new) do if exist "%%f" del /q "%%f"
exit /b
