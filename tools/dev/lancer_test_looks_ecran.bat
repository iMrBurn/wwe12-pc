@echo off
rem SUPERSTAR LOOKS L4 (2.0, 2026-12-22) : l'ecran du jeu, WWE CREATIONS - SUPERSTAR - SUPERSTAR LOOKS.
rem Les looks choisis dans l'ecran sont gardes d'un lancement a l'autre (le fichier d'essai n'est pas recopie).
rem Donnees : Documents\wwe12_test. Journal : test_looks_ecran.log (lignes [looks page] et [looks]).
cd /d "%~dp0..\..\port\out\build\win-amd64-release"
del /q "%~dp0..\..\test_looks_ecran.log" 2>nul
start "" wwe12.exe --user_data_root "%USERPROFILE%\Documents\wwe12_test" --wwe12_superstar_looks=true %* --log_file "%~dp0..\..\test_looks_ecran.log" --log_flush_interval 1
