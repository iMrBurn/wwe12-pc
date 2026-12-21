@echo off
rem SUPERSTAR LOOKS L2 (2.0, 2026-12-21) : lunettes d'un CAW sur John Cena, tenue 1 (faites au demarrage).
rem Donnees : Documents\wwe12_test (sauvegarde seulement lue). Journal : test_looks.log (lignes [looks] ...).
cd /d "%~dp0..\..\port\out\build\win-amd64-release"
del /q "%~dp0..\..\test_looks.log" 2>nul
start "" wwe12.exe --user_data_root "%USERPROFILE%\Documents\wwe12_test" --wwe12_superstar_looks=true %* --log_file "%~dp0..\..\test_looks.log" --log_flush_interval 1
