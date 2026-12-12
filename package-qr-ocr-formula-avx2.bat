@echo off
rem Build the QR + OCR + FormulaNet AVX2 portable ZIP. Run package-all.bat first.
setlocal
cd /d "%~dp0"
if not exist build\SnapRail_formula_avx2.dll (echo FormulaNet AVX2 engine missing: run build.bat first & exit /b 1)
if not exist build\stage\ocr\cpu-avx2\SnapRail_ocr.dll (echo OCR AVX2 engine missing: run package-all.bat first & exit /b 1)
if not exist build\stage\ocr\shared-runtime\cpu-avx2\ggml-cpu.dll (echo AVX2 runtime missing: run package-all.bat first & exit /b 1)
if not exist build\SnapRail_translate_avx2.dll (echo AVX2 translation engine is missing: run build.bat first & exit /b 1)
for %%f in (crispembed.dll vcruntime140.dll vcruntime140_1.dll msvcp140_1.dll msvcp140.dll Apache-2.0.txt LICENSE NOTICE.marker NOTICE.sheenbidi NOTICE.teleocr) do if not exist "build\stage\ocr\shared-runtime\cpu-generic\%%f" (echo Shared runtime missing: run package-all.bat first & exit /b 1)
for /f "tokens=3" %%v in ('findstr /C:"#define SNAPRAIL_VERSION" src\common.h') do set V=%%v
set V=%V:L"=%
set V=%V:"=%
set CPU=build\dist\SnapRail_%V%_portable_QR_OCR_FormulaNet_CPU_x64
set D=build\dist\SnapRail_%V%_portable_QR_OCR_FormulaNet_AVX2_x64
set STAGE=build\dist\SnapRail_%V%_portable_QR_OCR_FormulaNet_AVX2_x64_stage
set "ZIP=build\dist\SnapRail_%V%_portable_OCR_Translation_FormulaNet_AVX2_x64.zip"
set "ZIP_TMP=%ZIP%.tmp.zip"
if not exist "%CPU%\SnapRail.exe" (echo FormulaNet CPU package is missing: run package-qr-ocr-formula.bat first & exit /b 1)
if exist "%STAGE%" rmdir /s /q "%STAGE%"
xcopy /e /i /q /y "%CPU%\*" "%STAGE%\" >nul
if errorlevel 1 exit /b 1
mkdir "%STAGE%\ocr\cpu-avx2" || exit /b 1
mkdir "%STAGE%\shared-runtime\cpu-avx2" || exit /b 1
mkdir "%STAGE%\formula\cpu-avx2" || exit /b 1
copy /y "build\stage\ocr\cpu-avx2\SnapRail_ocr.dll" "%STAGE%\ocr\cpu-avx2\SnapRail_ocr.dll" >nul || exit /b 1
for %%f in (ggml.dll ggml-base.dll ggml-cpu.dll) do copy /y "build\stage\cpu-runtime-avx2\%%f" "%STAGE%\shared-runtime\cpu-avx2\%%f" >nul || exit /b 1
copy /y build\SnapRail_formula_avx2.dll "%STAGE%\formula\cpu-avx2\SnapRail_formula.dll" >nul || exit /b 1
mkdir "%STAGE%\translation\cpu-avx2" || exit /b 1
copy /y build\SnapRail_translate_avx2.dll "%STAGE%\translation\cpu-avx2\SnapRail_translate.dll" >nul || exit /b 1
if exist "%ZIP_TMP%" del /q "%ZIP_TMP%"
"%SystemRoot%\System32\tar.exe" -a -c -f "%ZIP_TMP%" -C "%STAGE%" SnapRail.exe SnapRail-cli.com SnapRail_qr.exe LICENSE-ZXing.txt LICENSE-MicroTeX.txt LICENSE-TinyXML2.txt ocr formula shared-runtime translation || (if exist "%ZIP_TMP%" del /q "%ZIP_TMP%" & exit /b 1)
move /y "%ZIP_TMP%" "%ZIP%" >nul || (if exist "%ZIP_TMP%" del /q "%ZIP_TMP%" & exit /b 1)
if exist "%D%" (rmdir /s /q "%D%" || exit /b 1)
move "%STAGE%" "%D%" >nul || exit /b 1
for %%f in ("%ZIP%") do echo %%~nxf  %%~zf bytes
exit /b 0
