@echo off
rem Royal Rumble dans n importe quelle arene (2026-12-14, idee de Kaiko SvR 2011 2.2.7, MIT ; verrou lu dans WWE 12).
rem Deroule : PLAY, Royal Rumble -> la ligne ARENA n est plus grisee -> choisir une arene -> le Rumble s y joue.
rem Journal : test_rumble_arena.log (lignes [rumble arena]).
cd /d "%~dp0..\..\port\out\build\win-amd64-release"
start "" wwe12.exe --user_data_root "%USERPROFILE%\Documents\wwe12_test" --wwe12_rumble_any_arena=true --wwe12_rumble_arena_trace=true %* --log_file "%~dp0..\..\test_rumble_arena.log" --log_flush_interval 1
