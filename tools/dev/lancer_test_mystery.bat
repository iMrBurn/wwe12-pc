@echo off
rem Test MYSTERY OPPONENT (stipulation, 2.0) : PLAY ^> ONE ON ONE ^> MYSTERY OPPONENT.
rem Choisir son catcheur et n'importe quel adversaire : a l'ecran PRET, l'adversaire devient ??? (tire au hasard).
rem Journal : test_mystery.log (lignes [mystery opponent]).
cd /d "%~dp0..\..\port\out\build\win-amd64-release"
start "" wwe12.exe --user_data_root "%USERPROFILE%\Documents\wwe12_test" --wwe12_mystery_opponent=true %* --log_file "%~dp0..\..\test_mystery.log" --log_flush_interval 1
