@echo off
rem Univers 3b (2026-12-22) : chaque match de Create a Story garde son arene ajoutee (option wwe12_story_added_arenas).
rem Donnees de test : Documents\wwe12_test. Journal : test_story_arenes_3b.log (lignes [story arenas] et [arena pages]).
cd /d "%~dp0..\..\port\out\build\win-amd64-release"
start "" wwe12.exe --user_data_root "%USERPROFILE%\Documents\wwe12_test" --wwe12_story_added_arenas=true --wwe12_dir_log=true --wwe12_dead_texture_probe=true %* --log_file "%~dp0..\..\test_story_arenes_3b.log" --log_flush_interval 1
