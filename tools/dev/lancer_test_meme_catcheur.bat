@echo off
rem Le meme catcheur deux fois (2.0, 2026-12-22), option wwe12_same_superstar, coupee par defaut.
rem ONE ON ONE : John Cena tenue 1 contre John Cena tenue 2, entrees gardees, jusqu'a la fin du match.
rem Donnees : Documents\wwe12_test. Journal : test_meme_catcheur.log (lignes [same superstar]).
cd /d "%~dp0..\..\port\out\build\win-amd64-release"
del /q "%~dp0..\..\test_meme_catcheur.log" 2>nul
start "" wwe12.exe --user_data_root "%USERPROFILE%\Documents\wwe12_test" --wwe12_same_superstar=true %* --log_file "%~dp0..\..\test_meme_catcheur.log" --log_flush_interval 1
