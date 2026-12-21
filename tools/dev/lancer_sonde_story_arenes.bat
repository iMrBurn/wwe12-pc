@echo off
rem Sonde Univers 3a (2026-12-21) : arenes ajoutees dans les matchs de Create a Story. Journal seul, rien ne change en jeu.
rem Donnees de test : Documents\wwe12_test. Journal : test_story_arenes.log (lignes [story arenas] et [arena pages]).
cd /d "%~dp0..\..\port\out\build\win-amd64-release"
start "" wwe12.exe --user_data_root "%USERPROFILE%\Documents\wwe12_test" --wwe12_story_arenas_probe=true --wwe12_story_probe=true %* --log_file "%~dp0..\..\test_story_arenes.log" --log_flush_interval 1
