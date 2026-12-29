@echo off
rem Remove ACB Renaissance and bring back the files it replaced. See install.bat.
call "%~dp0install.bat" /uninstall %*
