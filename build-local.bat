@echo off
rem Builds HidHideCLI and HidHideClient (x64 Release) with the locally installed Visual Studio toolset.
rem Usage: build-local.bat [Configuration] [Platform] [Toolset]   (defaults: Release x64 v145)
setlocal

set "CONFIG=%~1"
if "%CONFIG%"=="" set "CONFIG=Release"
set "PLATFORM=%~2"
if "%PLATFORM%"=="" set "PLATFORM=x64"
set "TOOLSET=%~3"
if "%TOOLSET%"=="" set "TOOLSET=v145"

set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -prerelease -products * -find MSBuild\**\Bin\amd64\MSBuild.exe`) do set "MSBUILD=%%i"
if not defined MSBUILD (
    echo MSBuild not found.
    exit /b 1
)

set "ROOT=%~dp0"

for %%p in (HidHideCLI HidHideClient) do (
    echo === Building %%p ^(%CONFIG% %PLATFORM% %TOOLSET%^) ===
    "%MSBUILD%" "%ROOT%%%p\%%p.vcxproj" /p:Configuration=%CONFIG% /p:Platform=%PLATFORM% /p:PlatformToolset=%TOOLSET% /p:SolutionDir="%ROOT%\" /m /nologo /v:m
    if errorlevel 1 (
        echo Build of %%p failed.
        exit /b 1
    )
)

echo.
echo Output: %ROOT%bin\%CONFIG%\%PLATFORM%
endlocal
