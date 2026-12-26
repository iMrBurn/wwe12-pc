@echo off
rem Jukebox : R3 (clic du stick droit) passe a la chanson suivante dans les menus (2026-12-19). Donnees : Documents\wwe12_test.
rem Journal : test_jukebox_r3.log (lignes [jukebox] R3 ...).
cd /d "%~dp0..\..\port\out\build\win-amd64-release"
start "" wwe12.exe --user_data_root "%USERPROFILE%\Documents\wwe12_test" --wwe12_jukebox=true --wwe12_jukebox_r3_skip=true %* --log_file "%~dp0..\..\test_jukebox_r3.log" --log_flush_interval 1
