@echo off
rem Sheamus entre dans l Elimination Chamber par la porte de la cage (wwe12_chamber_door, 2026-12-29).
rem Pave numerique - / + : descendre / monter la cage de 1 cm (maintenir : en continu).
rem Exhibition, Elimination Chamber, Sheamus joueur 1, ENTRANCE ON. Lignes [chamber door] dans test_porte_chamber.log.
setlocal
cd /d "%~dp0..\..\port\out\build\win-amd64-release"
start "" wwe12.exe --user_data_root "%USERPROFILE%\Documents\wwe12_test" --wwe12_chamber_entrances=true --wwe12_chamber_door=true --wwe12_chamber_screens=true --wwe12_screen_probe=true --wwe12_chamber_door_adjust=true %* --log_file "%~dp0..\..\test_porte_chamber.log" --log_flush_interval 1
