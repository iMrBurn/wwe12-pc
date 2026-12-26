@echo off
rem SUPERSTAR LOOKS L3 (2.0, 2026-12-22) : vetements et couleurs de Create a Superstar sur les catcheurs du jeu.
rem Tenues de l'essai : tools\dev\superstar_looks_test.txt (John Cena 1, 2, 3 ; Cody Rhodes 1).
rem Donnees : Documents\wwe12_test (sauvegarde seulement lue). Journal : test_looks.log (lignes [looks] ...).
cd /d "%~dp0..\..\port\out\build\win-amd64-release"
del /q "%~dp0..\..\test_looks.log" 2>nul
copy /y "%~dp0superstar_looks_test.txt" "%USERPROFILE%\Documents\wwe12_test\superstar_looks.txt" >nul
start "" wwe12.exe --user_data_root "%USERPROFILE%\Documents\wwe12_test" --wwe12_superstar_looks=true %* --log_file "%~dp0..\..\test_looks.log" --log_flush_interval 1
