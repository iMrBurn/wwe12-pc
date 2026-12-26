@echo off
rem Chrono du match (2.0, session Gameplay, docs/etude_types_de_match_2_0.md) : sonde, journal seulement.
rem Piege materiel en LECTURE sur les minutes de la limite de temps du match (G+20 = 0x8317C864) : chaque fonction qui
rem les lit est notee une fois, puis toutes les 10 s le nombre de lectures de chacune.
rem A FAIRE : 1) un match 1 contre 1 avec MATCH CREATOR > RULES > TIME LIMIT (ex. 10 minutes), 1 minute de jeu ;
rem 2) retour au menu, un match 1 contre 1 NORMAL sans limite, 1 minute ; puis quitter.
rem Le jeu peut etre un peu plus lent (sonde). Donnees de test Documents\wwe12_test. Journal : test_chrono.log.
set BIN=%~dp0..\..\port\out\build\win-amd64-release
cd /d "%BIN%"
start "" "%BIN%\wwe12.exe" --user_data_root "%USERPROFILE%\Documents\wwe12_test" --wwe12_pin_trap=true --wwe12_watch_addr=-2095593372 --wwe12_watch_reads=true --log_file "%~dp0..\..\test_chrono.log" --log_flush_interval 1 %*
exit 0
