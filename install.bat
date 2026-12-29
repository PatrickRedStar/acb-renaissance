@echo off
rem ACB Renaissance: install into / remove from the game folder on Windows 10 and 11.
rem   install.bat [GAME_FOLDER] [/notextures]     double click it, or drag the game folder onto it
rem   uninstall.bat [GAME_FOLDER] [/textures]     the same as install.bat /uninstall ...
rem The unpacked core archive is laid out like the game folder: the mod's files lie beside this script's folder.
rem Texture parts (acb-renaissance-gfx_*.zip) are looked for beside the unpacked archive and one folder above it.
rem Nothing is downloaded. Everything replaced goes to GAME_FOLDER\.acb-renaissance-backup\DATE.
rem Uses only cmd, reg, tasklist, certutil and tar from Windows itself. Paths with ! or = in them are not supported.
setlocal EnableExtensions EnableDelayedExpansion
chcp 65001 >nul
set "HERE=%~dp0"
for %%i in ("%HERE%..") do set "ROOT=%%~fi"
set "TAR=tar"
rem tests replace tar and certutil with batch files, and a batch file must be called
if defined ACB_TEST_SHIMS set "TAR=call tar"
set "MODE=install"
set "G="
set "PURGE="
set "NOTEX="
:args
if "%~1"=="" goto argsdone
if /i "%~1"=="/uninstall" set "MODE=uninstall"& goto nextarg
if /i "%~1"=="/textures" set "PURGE=1"& goto nextarg
if /i "%~1"=="/notextures" set "NOTEX=1"& goto nextarg
set "G=%~1"
:nextarg
shift
goto args
:argsdone

if defined G goto havegame
call :try "%ROOT%"
for /f "tokens=2,*" %%a in ('reg query "HKCU\Software\Valve\Steam" /v SteamPath 2^>nul ^| find /i "SteamPath"') do call :steam "%%b"
for /f "tokens=2,*" %%a in ('reg query "HKLM\SOFTWARE\WOW6432Node\Valve\Steam" /v InstallPath 2^>nul ^| find /i "InstallPath"') do call :steam "%%b"
for /f "tokens=2,*" %%a in ('reg query "HKLM\SOFTWARE\Valve\Steam" /v InstallPath 2^>nul ^| find /i "InstallPath"') do call :steam "%%b"
for /f "tokens=2,*" %%a in ('reg query "HKLM\SOFTWARE\WOW6432Node\Ubisoft\Launcher\Installs" /s /v InstallDir 2^>nul ^| find /i "InstallDir"') do call :try "%%b"
call :try "%ProgramFiles(x86)%\Ubisoft\Ubisoft Game Launcher\games\Assassin's Creed Brotherhood"
call :try "%ProgramFiles%\Ubisoft\Ubisoft Game Launcher\games\Assassin's Creed Brotherhood"
if defined G goto havegame
echo Игра не найдена. Вставьте путь к папке игры, где лежит ACBSP.exe, и нажмите Enter.
echo Game not found. Paste the path of the game folder, the one with ACBSP.exe, and press Enter.
set /p "G=> "
if not defined G goto fail
set "G=!G:"=!"
:havegame
if "!G:~-1!"=="\" set "G=!G:~0,-1!"
if not exist "!G!\ACBSP.exe" call :die "в папке нет ACBSP.exe / not the game folder: !G!"& goto fail
tasklist /FI "IMAGENAME eq ACBSP.exe" 2>nul | find /i "ACBSP.exe" >nul && call :die "игра запущена, закройте её / the game is running, close it first"&& goto fail
tasklist /FI "IMAGENAME eq ACBMP.exe" 2>nul | find /i "ACBMP.exe" >nul && call :die "игра запущена, закройте её / the game is running, close it first"&& goto fail
set "K=!G!\.acb-renaissance-backup"
echo Папка игры / game folder: !G!
if "%MODE%"=="uninstall" goto uninstall

rem ---------------- install
if not exist "%HERE%manifest.sha256" call :die "нет manifest.sha256: запускайте из распакованного архива / run from the unpacked core archive"& goto fail
set "BAD="
for /f "usebackq tokens=1,*" %%a in ("%HERE%manifest.sha256") do call :check "%%a" "!ROOT!" "%%b"
if defined BAD call :die "файлы архива повреждены, скачайте его заново / archive files do not match manifest.sha256: !BAD!"& goto fail

set "X="
set "FIRST="
if exist "%HERE%textures.sha256" for /f "usebackq tokens=1,*" %%a in ("%HERE%textures.sha256") do if not defined FIRST set "FIRST=%%b"
if defined NOTEX goto texdone
if not defined FIRST goto texkeep
if exist "!ROOT!\!FIRST!" set "X=!ROOT!"
if not defined X for %%i in ("!ROOT!\..") do if exist "%%~fi\!FIRST!" set "X=%%~fi"
if defined X goto texcheck
:texkeep
if exist "!G!\gfx_hd\index.bin" if exist "!G!\gfx_r01\" echo Текстуры уже стоят, оставляю их / textures are already there, keeping them& goto texdone
call :die "нет частей текстур acb-renaissance-gfx_*.zip рядом с распакованным архивом / texture parts not found beside the unpacked archive. Без текстур / without them: install.bat /notextures"
goto fail
:texcheck
echo Проверяю части текстур в !X!, это несколько минут / verifying the texture parts, a few minutes...
set "BAD="
for /f "usebackq tokens=1,*" %%a in ("%HERE%textures.sha256") do call :check "%%a" "!X!" "%%b"
if defined BAD call :die "часть текстур отсутствует или повреждена, скачайте её заново / a texture part is missing or damaged: !BAD!"& goto fail
:texdone

set "S=%date%-%time%"
set "S=!S:/=!"
set "S=!S:.=!"
set "S=!S::=!"
set "S=!S:,=!"
set "S=!S: =0!"
set "B=!K!\!S!"
mkdir "!B!\files" "!B!\meta"
if not exist "!B!\meta\" call :die "нет прав на запись в папку игры: правый клик по install.bat, «Запуск от имени администратора» / cannot write to the game folder, run install.bat as administrator"& goto fail
copy /y /b "%HERE%manifest.sha256" "!B!\meta\installed.sha256" >nul
if not defined X goto core
rem unpacked in place, holds.bin already lies in gfx_r01: nothing to set aside
if /i not "!ROOT!"=="!G!" for %%d in (gfx_hd gfx_r01) do if exist "!G!\%%d\" move "!G!\%%d" "!B!\files\%%d" >nul
for /f "usebackq tokens=1,*" %%a in ("%HERE%textures.sha256") do (
    echo Распаковываю / unpacking %%b
    %TAR% -xf "!X!\%%b" -C "!G!"
    if errorlevel 1 call :die "не распаковалось / cannot unpack %%b. Вернуть как было / to restore: uninstall.bat"& goto fail
)
:core
if /i "!ROOT!"=="!G!" goto placed
for /f "usebackq tokens=1,*" %%a in ("%HERE%manifest.sha256") do call :place "%%b"
:placed
if not exist "!G!\gfx_sh\" mkdir "!G!\gfx_sh"& type nul > "!B!\meta\made-gfx_sh"
set "BAD="
for /f "usebackq tokens=1,*" %%a in ("%HERE%manifest.sha256") do call :check "%%a" "!G!" "%%b"
if defined BAD call :die "после копирования файлы не совпали / copied files do not match: !BAD!"& goto fail
echo.
echo Готово / installed: !G!
echo Прежние файлы / backup: !B!
echo Проверка: после запуска игры в папке игры появится gfx_log.txt со строкой "модуль gfx_roma01.dll" и двумя ненулевыми числами.
echo Check: after starting the game, gfx_log.txt in the game folder has a line "gfx_roma01.dll ... Attach" with two non-zero numbers.
echo Ограничьте частоту кадров до 60 в драйвере видеокарты / cap the frame rate at 60 in the graphics driver.
goto done

rem ---------------- uninstall
:uninstall
set "B="
for /f "delims=" %%d in ('dir /b /ad /o-d "!K!" 2^>nul') do if not defined B set "B=!K!\%%d"
if not defined B call :die "нет резервной копии установщика / no backup made by the installer in !K!"& goto fail
if not exist "!B!\meta\installed.sha256" call :die "нет резервной копии установщика / no backup made by the installer in !K!"& goto fail
for /f "usebackq tokens=1,*" %%a in ("!B!\meta\installed.sha256") do call :remove "%%a" "%%b"
for %%d in (gfx_hd gfx_r01) do call :texback "%%d"
if exist "!B!\files\" for /f "delims=" %%f in ('dir /s /b /a-d "!B!\files" 2^>nul') do call :restore "%%f"
for %%f in (gfx_log.txt acbw.bin acbw-mesh.bin acbw-map.bin acbw-stream.bin) do if exist "!G!\%%f" del /q "!G!\%%f"
if exist "!B!\meta\made-gfx_sh" rmdir /s /q "!G!\gfx_sh" 2>nul
rmdir "!G!\gfx_r01" 2>nul
rmdir /s /q "!B!\meta"
for /f "delims=" %%d in ('dir /s /b /ad "!B!" 2^>nul ^| sort /r') do rmdir "%%d" 2>nul
rmdir "!B!" 2>nul
rmdir "!K!" 2>nul
if exist "!B!\" echo В резервной копии остались файлы / left in the backup: !B!
echo.
echo Удалено, прежние файлы возвращены / removed, previous files restored: !G!
goto done

rem ---------------- helpers
:try
if defined G exit /b
set "t=%~1"
if not defined t exit /b
set "t=!t:/=\!"
set "t=!t:\\=\!"
if "!t:~-1!"=="\" set "t=!t:~0,-1!"
if exist "!t!\ACBSP.exe" set "G=!t!"
exit /b

:steam
set "st=%~1"
if not defined st exit /b
set "st=!st:/=\!"
call :try "!st!\steamapps\common\Assassins Creed Brotherhood"
if not exist "!st!\steamapps\libraryfolders.vdf" exit /b
for /f "usebackq tokens=1,*" %%p in ("!st!\steamapps\libraryfolders.vdf") do if /i "%%~p"=="path" call :try "%%~q\steamapps\common\Assassins Creed Brotherhood"
exit /b

:sha
set "H="
if not exist "%~1" exit /b
for /f "skip=1 delims=" %%h in ('certutil -hashfile "%~1" SHA256 2^>nul') do if not defined H set "H=%%h"
if defined H set "H=!H: =!"
exit /b

:check
set "n=%~3"
set "n=!n:/=\!"
call :sha "%~2\!n!"
if /i not "!H!"=="%~1" set "BAD=!BAD! !n!"
exit /b

:place
set "n=%~1"
set "n=!n:/=\!"
if exist "!G!\!n!" (
    for %%p in ("!B!\files\!n!") do if not exist "%%~dpp" mkdir "%%~dpp"
    move /y "!G!\!n!" "!B!\files\!n!" >nul
)
for %%p in ("!G!\!n!") do if not exist "%%~dpp" mkdir "%%~dpp"
copy /y /b "!ROOT!\!n!" "!G!\!n!" >nul
exit /b

:remove
set "n=%~2"
set "n=!n:/=\!"
if not exist "!G!\!n!" exit /b
call :sha "!G!\!n!"
if /i "!H!"=="%~1" (del /q "!G!\!n!") else echo изменён, оставлен / changed since install, kept: !n!
exit /b

:texback
if exist "!B!\files\%~1\" (
    rmdir /s /q "!G!\%~1" 2>nul
    move "!B!\files\%~1" "!G!\%~1" >nul
    exit /b
)
if defined PURGE rmdir /s /q "!G!\%~1" 2>nul& exit /b
if exist "!G!\%~1\" echo Текстуры оставлены / textures kept: !G!\%~1 - удалить / to delete: uninstall.bat /textures
exit /b

:restore
set "f=%~1"
set "rel=!f:%B%\files\=!"
if exist "!G!\!rel!" echo не восстановлено, имя занято / not restored, the name is taken: !rel!& exit /b
for %%p in ("!G!\!rel!") do if not exist "%%~dpp" mkdir "%%~dpp"
move "!f!" "!G!\!rel!" >nul
exit /b

:die
echo.
echo ОШИБКА / ERROR: %~1
exit /b 0

:fail
echo.
pause
exit /b 1
:done
echo.
pause
exit /b 0
