@echo off
setlocal
set "root=%~dp0"
if not exist "%root%requirements.txt" goto extract
if not exist "%root%companion.py" goto extract
set "python=%root%.venv\Scripts\python.exe"
if not exist "%python%" (
  py -3.12 -m venv --without-pip "%root%.venv"
  if errorlevel 1 goto pythonfail
)
"%python%" -m pip --version >nul 2>&1
if not errorlevel 1 goto checkdeps
echo Restoring pip inside the ORBI environment...
"%python%" -m ensurepip --upgrade
if errorlevel 1 goto pipfail
"%python%" -m pip --version
if errorlevel 1 goto pipfail
goto install
:checkdeps
if exist "%root%.venv\complete-v13" goto launch
:install
  "%python%" -m pip install -r "%root%requirements.txt"
  if errorlevel 1 goto fail
  type nul > "%root%.venv\complete-v13"
:launch
"%python%" "%root%companion.py"
if errorlevel 1 goto fail
exit /b
:extract
echo Extract the whole ZIP to a writable folder before running this file.
goto fail
:pipfail
echo Python could not bootstrap pip. Repair the standard python.org Python 3.12 installation and retry.
goto fail
:pythonfail
echo Check that 64-bit Python 3.12 and the Windows py launcher are installed.
:fail
pause
exit /b 1
