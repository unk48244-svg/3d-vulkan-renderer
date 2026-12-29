@echo off
setlocal
cd /d "%~dp0"

set "PATH=C:\msys64\mingw64\bin;%PATH%"

echo Building Vulkan Renderer...

if not defined VULKAN_SDK (
    echo ERROR: Vulkan SDK not found!
    pause
    exit /b 1
)

echo Compiling shaders...

"%VULKAN_SDK%\Bin\glslc.exe" vk\shaders\vertex.vert -o vk\shaders\vertex.spv
if errorlevel 1 goto error

"%VULKAN_SDK%\Bin\glslc.exe" vk\shaders\fragment.frag -o vk\shaders\fragment.spv
if errorlevel 1 goto error

echo Compiling C++...

g++ -std=c++17 -O2 main.cpp ^
-I. ^
-Ilib ^
-I"%VULKAN_SDK%\Include" ^
-Llib ^
-L"%VULKAN_SDK%\Lib" ^
-static ^
-static-libgcc ^
-static-libstdc++ ^
-lglfw3 ^
-lwinpthread ^
-lvulkan-1 ^
-lgdi32 ^
-luser32 ^
-lshell32 ^
-o "Vulkan Renderer.exe"

if errorlevel 1 goto error

echo.
echo Build successful!
pause
exit /b 0

:error
echo.
echo Build failed!
pause
exit /b 1