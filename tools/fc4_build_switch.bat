@echo off
rem fc4-nx: toolsbuild_switch.bat with Python 3.15. Builds the Switch NRO: app\out\switch\renut.nro
rem Usage: tools\build_switch.bat [extra cmake --build args]
rem   NVK_SDK (env) overrides the Mesa/NVK SDK folder (must contain lib\libvulkan.a).
rem   BUILD_DIR (env) another build folder; CMAKE_EXTRA (env) more configure options for a new folder
rem   (docs/pgo-lto.md of banjo-nx: -DBANJO_PGO=generate, or -DBANJO_PGO=use -DBANJO_SWITCH_LTO=ON).
rem Uses the VS-bundled CMake/Ninja (Windows paths) and devkitA64 GCC via the toolchain file.
set "VSROOT=C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools"
set "PATH=C:\Python314;%VSROOT%\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin;%VSROOT%\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja;%PATH%"
set "DEVKITPRO=C:/devkitPro"
set "ROOT=%~dp0.."
rem fc4-nx: no Mesa/NVK SDK here; deko3d only, so only Vulkan headers are needed (plume includes NVK_SDK/include).
if "%NVK_SDK%"=="" set "NVK_SDK=%~dp0..\sdk\thirdparty\vulkan-headers"
if "%BUILD_DIR%"=="" set "BUILD_DIR=%ROOT%\app\out\switch"
if "%JOBS%"=="" set "JOBS=10"
if not exist "%BUILD_DIR%\CMakeCache.txt" (
  cmake -S "%ROOT%\app" -B "%BUILD_DIR%" -G Ninja -DCMAKE_BUILD_TYPE=Release ^
    "-DCMAKE_TOOLCHAIN_FILE=%ROOT%\tools\switch\cmake\switch-devkitA64.cmake" ^
    "-DREXSDK_DIR=%ROOT%\sdk" "-DREXGLUE_SWITCH_NVK_SDK=%NVK_SDK%" ^
    -DPYTHON_EXECUTABLE=C:/Python315/python.exe -DPython3_EXECUTABLE=C:/Python315/python.exe %CMAKE_EXTRA% || exit /b 1
)
rem fc4-nx (2026-11-12): the base's IN_PLACE / GUARD_FORMS switches (toolsuild_switch.bat, ports 78 and 81).
set "BANJO_IN_PLACE=%IN_PLACE%"
if "%BANJO_IN_PLACE%"=="" if /i "%GUARD_FORMS%"=="ON" set "BANJO_IN_PLACE=OFF"
set "BANJO_RECONFIGURE="
if not "%BANJO_IN_PLACE%"=="" findstr /x /i /c:"SASRT_HOT_IN_PLACE:BOOL=%BANJO_IN_PLACE%" "%BUILD_DIR%\CMakeCache.txt" >nul || set "BANJO_RECONFIGURE=-DSASRT_HOT_IN_PLACE=%BANJO_IN_PLACE%"
if not "%GUARD_FORMS%"=="" findstr /x /i /c:"SASRT_HOT_GUARD_FORMS:BOOL=%GUARD_FORMS%" "%BUILD_DIR%\CMakeCache.txt" >nul || set "BANJO_RECONFIGURE=%BANJO_RECONFIGURE% -DSASRT_HOT_GUARD_FORMS=%GUARD_FORMS%"
if not "%BANJO_RECONFIGURE%"=="" (
  cmake %BANJO_RECONFIGURE% "%BUILD_DIR%" || exit /b 1
)
cmake --build "%BUILD_DIR%" -j %JOBS% %*
