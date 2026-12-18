@echo off
rem Pages de logos du Paint Tool (2026-12-18) : LB / RB dans la grille = page 1 a 10. Donnees : Documents\wwe12_test.
rem Journal : test_paint_pages.log (lignes [paint pages]). Pages 2-10 : wwe12_test\B13EBABEBABEBABE\54510890\paint\.
cd /d "%~dp0..\..\port\out\build\win-amd64-release"
start "" wwe12.exe --user_data_root "%USERPROFILE%\Documents\wwe12_test" %* --log_file "%~dp0..\..\test_paint_pages.log" --log_flush_interval 1
