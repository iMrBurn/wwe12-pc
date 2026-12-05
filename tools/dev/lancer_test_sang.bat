@echo off
rem #78 (Rendu, 2026-12-05) : sang en match avec svr_geometry_sample_min 32768 (nouvelle valeur par defaut).
rem Donnees de test Documents\wwe12_test. Journal : test_sang.log a la racine du depot.
rem Ancienne valeur pour comparer : lancer_test_sang.bat --svr_geometry_sample_min=4096
set BIN=%~dp0..\..\port\out\build\win-amd64-release
cd /d "%BIN%"
start "" "%BIN%\wwe12.exe" --user_data_root "%USERPROFILE%\Documents\wwe12_test" --log_file "%~dp0..\..\test_sang.log" --log_flush_interval 1 %*
exit 0
