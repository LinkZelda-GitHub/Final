@echo off
setlocal
cd /d "%~dp0"
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
if errorlevel 1 goto failed
cmake --build build -j 6
if errorlevel 1 goto failed
ctest --test-dir build --output-on-failure
if errorlevel 1 goto failed
cmake --install build --prefix release
if errorlevel 1 goto failed
echo Ready. Run release\Zhenhe.exe to walk through the town.
exit /b 0
:failed
echo Build or verification failed. See the messages above.
pause
exit /b 1

