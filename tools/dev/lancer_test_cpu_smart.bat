@echo off
rem CPU AI lot 2b (2.0, 2026-12-20) : IA MALIGNE allumee, leviers sur AUTO (valeurs de Kaiko selon la difficulte).
rem Donnees : Documents\wwe12_test. Journal : test_cpu_smart.log (lignes "[cpu ai] machine ... chances changed").
cd /d "%~dp0..\..\port\out\build\win-amd64-release"
del /q "%~dp0..\..\test_cpu_smart.log" 2>nul
start "" wwe12.exe --user_data_root "%USERPROFILE%\Documents\wwe12_test" --wwe12_cpu_ai_smart=true --wwe12_cpu_ai_log=true %* --log_file "%~dp0..\..\test_cpu_smart.log" --log_flush_interval 1
