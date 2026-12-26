@echo off
rem Test groupe Univers (2026-12-14) : adversaire mystere pour un titre, Survivor Series 3 contre 3, PPV d une seule marque.
rem Donnees de test : Documents\wwe12_test (copie de la sauvegarde avant test dans SaveBackups\avant_test_univers_3points_2026-12-14).
rem Journal : test_univers_3points.log (lignes [univers]).
cd /d "%~dp0..\..\port\out\build\win-amd64-release"
start "" wwe12.exe --user_data_root "%USERPROFILE%\Documents\wwe12_test" --wwe12_universe_mystery_titles=100 --wwe12_universe_survivor_teams=true --wwe12_universe_ppv_one_brand=true %* --log_file "%~dp0..\..\test_univers_3points.log" --log_flush_interval 1
