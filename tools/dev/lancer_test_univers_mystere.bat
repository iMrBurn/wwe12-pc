@echo off
rem Test Univers (2026-12-14) : adversaire mystere pour un titre (challenger du jeu cache en "???", pas de tirage).
rem Donnees de test : Documents\wwe12_test. Journal : test_univers_mystere.log (lignes [univers] mystery / result / stats).
cd /d "%~dp0..\..\port\out\build\win-amd64-release"
start "" wwe12.exe --user_data_root "%USERPROFILE%\Documents\wwe12_test" --wwe12_universe_mystery_titles=100 %* --log_file "%~dp0..\..\test_univers_mystere.log" --log_flush_interval 1
