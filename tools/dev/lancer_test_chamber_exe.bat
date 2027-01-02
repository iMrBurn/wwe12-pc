@echo off
rem Les scenes de l Elimination Chamber embarquees dans l exe (2027-01-02) : aucun reglage Chamber force, aucun chamber_scene_*.bin dans wwe12_test.
rem Exhibition, Elimination Chamber, entrees ON. Lignes [chamber door] dans test_chamber_exe.log.
setlocal
cd /d "%~dp0..\..\port\out\build\win-amd64-release"
start "" wwe12.exe --user_data_root "%USERPROFILE%\Documents\wwe12_test" %* --log_file "%~dp0..\..\test_chamber_exe.log" --log_flush_interval 1
