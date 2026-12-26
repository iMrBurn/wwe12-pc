@echo off
rem Test Univers (2026-12-20) : ligne UNIVERSE OPTIONS sous EDIT BRAND dans le menu Univers (methode de Kaiko, MIT).
rem Donnees de test : Documents\wwe12_test. Journal : test_ligne_options_univers.log (lignes [univers] menu line).
cd /d "%~dp0..\..\port\out\build\win-amd64-release"
start "" wwe12.exe --user_data_root "%USERPROFILE%\Documents\wwe12_test" --wwe12_universe_menu_line=true %* --log_file "%~dp0..\..\test_ligne_options_univers.log" --log_flush_interval 1
