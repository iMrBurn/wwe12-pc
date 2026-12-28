@echo off
rem Road to WrestleMania bloque en NOW LOADING / ecran noir (issue GitHub 108) : la course est FORCEE a chaque demande
rem (wwe12_sound_race_test_ms), le correctif doit la rattraper : lignes [bankfix] sound event dans test_rtwm.log.
setlocal
cd /d "%~dp0..\..\port\out\build\win-amd64-release"
start "" wwe12.exe --user_data_root "%USERPROFILE%\Documents\wwe12_test" --wwe12_sound_race_test_ms=20 --wwe12_sound_probe=true %* --log_file "%~dp0..\..\test_rtwm.log" --log_flush_interval 1
