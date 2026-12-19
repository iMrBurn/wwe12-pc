@echo off
rem Musique du pyro (etude, 2026-12-19) : journal de chaque musique jouee par le jeu (lignes [pyro]) et des scenes
rem ([fps] scene script N asked). Faire un match dans l'arene RAW d'origine, puis un dans une arene portee.
rem Donnees : Documents\wwe12_test. Journal (vide a chaque lancement) : test_pyro_journal.log.
cd /d "%~dp0..\..\port\out\build\win-amd64-release"
if exist "%~dp0..\..\test_pyro_journal.log" del "%~dp0..\..\test_pyro_journal.log"
start "" wwe12.exe --user_data_root "%USERPROFILE%\Documents\wwe12_test" --wwe12_pyro_log=true %* --log_file "%~dp0..\..\test_pyro_journal.log" --log_flush_interval 1
