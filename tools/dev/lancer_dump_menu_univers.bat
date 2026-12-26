@echo off
rem Dump du menu Univers (2026-12-20) : entrer dans le mode Univers, attendre 3 s sur le menu
rem (MATCH CARDS ... EDIT BRAND), descendre jusqu'a EDIT BRAND puis encore une fois en bas, puis quitter.
rem Fichiers : Documents\wwe12_test\logs\umenu_*.txt. Journal : test_dump_menu_univers.log.
cd /d "%~dp0..\..\port\out\build\win-amd64-release"
start "" wwe12.exe --user_data_root "%USERPROFILE%\Documents\wwe12_test" --wwe12_universe_menu_dump=true %* --log_file "%~dp0..\..\test_dump_menu_univers.log" --log_flush_interval 1
