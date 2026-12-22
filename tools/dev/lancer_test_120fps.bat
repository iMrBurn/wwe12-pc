@echo off
rem Images intermediaires (Rendu, 2026-12-22) : 120 / 180 / 240 images par seconde affichees en match, jeu a 60.
rem Donnees de test Documents\wwe12_test. Journal : test_120fps.log a la racine du depot (lignes [interp]).
rem Autant que l'ecran le permet par defaut. Force : lancer_test_120fps.bat --wwe12_frame_interp=2 (3 = 180, 4 = 240)
set BIN=%~dp0..\..\port\out\build\win-amd64-release
cd /d "%BIN%"
start "" "%BIN%\wwe12.exe" --user_data_root "%USERPROFILE%\Documents\wwe12_test" --log_file "%~dp0..\..\test_120fps.log" --log_flush_interval 1 --wwe12_frame_interp=1 %*
exit 0
