@echo off
rem Test Univers (2026-12-20) : menu Univers court (6 lignes, comme WWE '13) : EDIT SUPERSTARS direct, EDIT UNIVERSE = boite
rem (EDIT TEAM, EDIT BRAND, titres, calendrier, matchs, UNIVERSE OPTIONS, tournois, reset).
rem Donnees de test : Documents\wwe12_test. Journal : test_menu_court_univers.log (lignes [univers] short menu).
cd /d "%~dp0..\..\port\out\build\win-amd64-release"
start "" wwe12.exe --user_data_root "%USERPROFILE%\Documents\wwe12_test" --wwe12_universe_short_menu=true %* --log_file "%~dp0..\..\test_menu_court_univers.log" --log_flush_interval 1
