@echo off
rem Needs: Visual Studio (Desktop development with C++), CMake and Git
cd /d "%~dp0"
cmake -B build || goto :fail
cmake --build build --config Release --target WorshipBoard_All --parallel || goto :fail
echo.
echo DONE. Look in build\WorshipBoard_artefacts\Release
pause
exit /b 0
:fail
echo BUILD FAILED - copy the error above and send it for help.
pause
exit /b 1
