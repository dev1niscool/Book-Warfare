@echo off
setlocal
powershell.exe -NoLogo -NoProfile -ExecutionPolicy RemoteSigned -File "%~dp0Build-Windows.ps1" -Play
set "BOOK_WARFARE_EXIT=%ERRORLEVEL%"
if "%BOOK_WARFARE_EXIT%"=="0" exit /b 0
echo.
echo Book Warfare could not start. The build error is shown above.
pause
exit /b %BOOK_WARFARE_EXIT%
