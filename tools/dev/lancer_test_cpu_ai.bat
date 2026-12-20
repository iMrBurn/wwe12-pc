@echo off
rem OPTIONS ^> GRAPHICS ^> CPU AI (2.0, 2026-12-20) : la 4e entree et sa page. Donnees : Documents\wwe12_test.
rem Journal : test_cpu_ai.log (lignes [graphics] CPU AI page ... et [cpu ai] ...).
cd /d "%~dp0..\..\port\out\build\win-amd64-release"
del /q "%~dp0..\..\test_cpu_ai.log" 2>nul
start "" wwe12.exe --user_data_root "%USERPROFILE%\Documents\wwe12_test" %* --log_file "%~dp0..\..\test_cpu_ai.log" --log_flush_interval 1
