@echo off
rem Issue 111 (2027-01-02) : MATCH CARDS, LB, MATCH OPTIONS, MYSTERY, "+ RANDOM: ???" : adversaire tire au hasard, nom cache.
rem Donnees de test : Documents\wwe12_test. Journal : test_univers_mystere_hasard.log (lignes [univers] random mystery).
cd /d "%~dp0..\..\port\out\build\win-amd64-release"
start "" wwe12.exe --user_data_root "%USERPROFILE%\Documents\wwe12_test" %* --log_file "%~dp0..\..\test_univers_mystere_hasard.log" --log_flush_interval 1
