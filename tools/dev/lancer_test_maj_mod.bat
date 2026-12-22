@echo off
rem Mise a jour d'un mod sans perdre les prises et entrees changees en jeu (2.0, 2026-12-22), option
rem wwe12_mods_keep_edits, coupee par defaut. 1er lancement : l'ancienne version du mod est notee (mod_moves).
rem Changer une prise en jeu, sauvegarder, quitter ; mettre a jour le mod ; relancer : la prise doit rester.
rem Donnees : Documents\wwe12_test. Journal : test_maj_mod.log (ligne "the player's edits kept").
cd /d "%~dp0..\..\port\out\build\win-amd64-release"
del /q "%~dp0..\..\test_maj_mod.log" 2>nul
start "" wwe12.exe --user_data_root "%USERPROFILE%\Documents\wwe12_test" --wwe12_mods_keep_edits=true %* --log_file "%~dp0..\..\test_maj_mod.log" --log_flush_interval 1
