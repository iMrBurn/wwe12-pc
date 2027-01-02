@echo off
rem Densite de la foule (Rendu, 2027-01-02, demande 113) : un quart des spectateurs au depart.
rem Donnees de test Documents\wwe12_test. Journal : test_foule.log a la racine du depot (lignes [crowd]).
rem Autre niveau : lancer_test_foule.bat --wwe12_crowd_density=50 (0 = vide, 100 = tout le monde)
set BIN=%~dp0..\..\port\out\build\win-amd64-release
cd /d "%BIN%"
start "" "%BIN%\wwe12.exe" --user_data_root "%USERPROFILE%\Documents\wwe12_test" --log_file "%~dp0..\..\test_foule.log" --log_flush_interval 1 --wwe12_crowd=true --wwe12_crowd_density=25 %*
exit 0
