@echo off
rem TITLE BELT AT RINGSIDE (2.0, 2026-12-20) : dans un match a titre, la ceinture posee pres de la cloche.
rem Donnees : Documents\wwe12_test. Journal : test_ceinture.log (lignes [ceinture] ...).
cd /d "%~dp0..\..\port\out\build\win-amd64-release"
del /q "%~dp0..\..\test_ceinture.log" 2>nul
start "" wwe12.exe --user_data_root "%USERPROFILE%\Documents\wwe12_test" --wwe12_title_belt_ringside=true %* --log_file "%~dp0..\..\test_ceinture.log" --log_flush_interval 1
