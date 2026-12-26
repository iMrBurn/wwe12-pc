@echo off
rem Test : son des explosions d une entree ajoutee (2026-12-26). TEST KANE PYRO = l entree de Kane sous le numero 490.
rem Donnees de test : Documents\wwe12_test. Journal : test_son_explosions.log (lignes [pyro]).
cd /d "%~dp0..\..\port\out\build\win-amd64-release"
start "" wwe12.exe --user_data_root "%USERPROFILE%\Documents\wwe12_test" --wwe12_entrance_pyro_sound=true %* --log_file "%~dp0..\..\test_son_explosions.log" --log_flush_interval 1
