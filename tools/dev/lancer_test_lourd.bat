@echo off
rem Essai d'un catcheur lourd (2027-01-01, docs/etude_kaiko_2_3_0_modding.md) : corps 27 872 points (2,69 Mo deplie, le jeu
rem en a 0,76 au plus sur les tenues regardees), cheveux 0,70 Mo, tenue de 3,92 Mo pour une place d'origine de 3,62 Mo.
rem   lancer_test_lourd.bat normal   les places memoire du jeu (ce qu'aurait un joueur)
rem   lancer_test_lourd.bat agrandi  les places des modeles et cheveux a +8 Mo chacune
rem   lancer_test_lourd.bat fin      recoupe seulement le mod (si la fenetre de l'essai a ete fermee avant le jeu)
rem Le mod (zz_test_lourd, dossier mods du build de dev, ignore par git, prive) n'est allume que pendant l'essai. Donnees a
rem part (Documents\wwe12_test\lourd) : il n'entre pas dans le pack des catcheurs de wwe12_test.
set MOD=%~dp0..\..\port\out\build\win-amd64-release\mods\.svrmods\Superstars\zz_test_lourd
if not exist "%MOD%\manifest.txt" echo Mod d'essai absent & exit 1
if /i "%1"=="fin" goto fin
set GROW=
if /i "%1"=="agrandi" set GROW="--wwe12_heap_grow=12:16384@45,15:4096@25,18:8192@0,19:8192@0,20:8192@0,21:8192@0,22:8192@0,23:8192@0,24:8192@0,25:8192@0,26:8192@0,30:8192@0,31:8192@0,32:8192@0,33:8192@0,34:8192@0,35:8192@0"
if /i not "%1"=="agrandi" if /i not "%1"=="normal" echo Dire normal, agrandi ou fin & exit 1
if exist "%MOD%\disabled" del "%MOD%\disabled"
cd /d "%~dp0..\..\port\out\build\win-amd64-release"
start "" /wait wwe12.exe --user_data_root "%USERPROFILE%\Documents\wwe12_test\lourd" %GROW% --wwe12_heap_watermark=true --wwe12_roster_probe=true --log_file "%~dp0..\..\test_lourd_%1.log" --log_flush_interval 1
:fin
echo off> "%MOD%\disabled"
exit 0
