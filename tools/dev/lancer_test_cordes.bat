@echo off
rem Essai A du plan des prises (2027-01-01, docs/plan_prises_importees.md) : deux mods de prises ajoutees (Maria SvR 2009 sur
rem Chavo Guerrero, 13 prises ; AJ Styles 2K17 sur John Cena, 3 prises), les cas des bugs de novembre 2026.
rem   lancer_test_cordes.bat       prises ajoutees allumees, pour ce lancement seulement
rem   lancer_test_cordes.bat fin   recoupe seulement les deux mods (si la fenetre a ete fermee avant le jeu)
rem A jouer avec The Rock contre Randy Orton, pas les deux catcheurs des mods. Donnees a part (Documents\wwe12_test\cordes).
set MODS=%~dp0..\..\port\out\build\win-amd64-release\mods\.svrmods\Moves
if not exist "%MODS%\zz_test_cordes_maria\manifest.txt" echo Mods d'essai absents & exit 1
if not exist "%MODS%\zz_test_cordes_aj\manifest.txt" echo Mods d'essai absents & exit 1
if /i "%1"=="fin" goto fin
if exist "%MODS%\zz_test_cordes_maria\disabled" del "%MODS%\zz_test_cordes_maria\disabled"
if exist "%MODS%\zz_test_cordes_aj\disabled" del "%MODS%\zz_test_cordes_aj\disabled"
cd /d "%~dp0..\..\port\out\build\win-amd64-release"
start "" /wait wwe12.exe --user_data_root "%USERPROFILE%\Documents\wwe12_test\cordes" --wwe12_added_moves=true --log_file "%~dp0..\..\test_cordes.log" --log_flush_interval 1
:fin
echo off> "%MODS%\zz_test_cordes_maria\disabled"
echo off> "%MODS%\zz_test_cordes_aj\disabled"
exit 0
