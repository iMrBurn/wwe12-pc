@echo off
rem Nom annonce par un MP3 (Mods, 2026-12-27) : jeu de test avec l'option allumee. D'abord faire le pack dans le Mod Maker
rem (page MEDIA, "Son nom annonce"). Journal : test_nom_annonce.log a la racine du depot (lignes [announcer]).
set BIN=%~dp0..\..\port\out\build\win-amd64-release
cd /d "%BIN%"
start "" "%BIN%\wwe12.exe" --user_data_root "%USERPROFILE%\Documents\wwe12_test" --wwe12_announcer_names true --log_file "%~dp0..\..\test_nom_annonce.log" --log_flush_interval 1
