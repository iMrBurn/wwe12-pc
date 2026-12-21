@echo off
rem Une entree par tenue (2.0, 2026-12-21) : CREATE AN ENTRANCE demande ALL ATTIRES ou une tenue.
rem Donnees : Documents\wwe12_test. Journal : test_tenues.log (lignes [attire entrances] ...).
cd /d "%~dp0..\..\port\out\build\win-amd64-release"
del /q "%~dp0..\..\test_tenues.log" 2>nul
start "" wwe12.exe --user_data_root "%USERPROFILE%\Documents\wwe12_test" --wwe12_attire_entrances=true %* --log_file "%~dp0..\..\test_tenues.log" --log_flush_interval 1
