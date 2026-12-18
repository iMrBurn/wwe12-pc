@echo off
rem Test Univers (2026-12-18) : page RELATIONS (RB sur la fiche), TAG TEAM FORMATION NORMAL et TAG TEAM SPLITS MORE.
rem Donnees de test : Documents\wwe12_test. Journal : test_univers_rivalites.log (lignes [univers] rivalries / teams).
cd /d "%~dp0..\..\port\out\build\win-amd64-release"
start "" wwe12.exe --user_data_root "%USERPROFILE%\Documents\wwe12_test" --wwe12_universe_edit_rivalries=true --wwe12_universe_min_teams=2 --wwe12_universe_team_splits=3 %* --log_file "%~dp0..\..\test_univers_rivalites.log" --log_flush_interval 1
