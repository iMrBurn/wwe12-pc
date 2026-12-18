@echo off
rem Sonde du Paint Tool (logos 20 -> 200, 2026-12-18) : une ligne [paint] par bouton presse dans le Paint Tool.
rem Passage d une minute : CREATE > PAINT TOOL (la grille) : LB, RB, A ; ouvrir un logo (l editeur) : LB, RB ; sortir.
rem Donnees de test : Documents\wwe12_test. Journal : test_paint.log. Rien n est modifie dans le jeu.
cd /d "%~dp0..\..\port\out\build\win-amd64-release"
start "" wwe12.exe --user_data_root "%USERPROFILE%\Documents\wwe12_test" --wwe12_paint_probe=true %* --log_file "%~dp0..\..\test_paint.log" --log_flush_interval 1
