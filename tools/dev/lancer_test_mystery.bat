@echo off
rem Test MYSTERY OPPONENT (stipulation, 2.0) : PLAY ^> (ONE ON ONE, TWO ON TWO, TRIPLE THREAT...) ^> MYSTERY OPPONENT.
rem Chaque place validee avec RANDOM devient mystere : tiree au hasard et cachee en ??? a l'ecran PRET ; les places choisies a la main restent visibles.
rem Journal : test_mystery.log (lignes [mystery opponent]).
cd /d "%~dp0..\..\port\out\build\win-amd64-release"
start "" wwe12.exe --user_data_root "%USERPROFILE%\Documents\wwe12_test" --wwe12_mystery_opponent=true %* --log_file "%~dp0..\..\test_mystery.log" --log_flush_interval 1
