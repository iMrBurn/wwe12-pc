@echo off
rem Mesure (Rendu, 2026-11-19) : le test de performance integre (une passe seule : menus -> 1 contre 1 avec ses
rem 2 entrees -> 30 s de match, ~3 min, puis le jeu se ferme), avec en plus :
rem   - [syncprobe] toutes les 2 s : SynchronizeToPresentationInterval (sub_82AA83D8) et les attentes du ring
rem     (sub_82AAAAF8 / sub_82AA7040) : appels, temps total, pire temps (Rendu 2.0, etape 1, docs/rendu_2_0.md) ;
rem   - [clockprobe] toutes les 2 s : ecart entre le vblank du jeu (invite) et nos presentations ("deux horloges") ;
rem   - [perf] toutes les 10 s, deja dans tous les journaux : "game D3D in hooks", CPU du fil de rendu, et
rem     "[perf] frames:" (images montrees / abandonnees, #70).
rem Build : celui de la branche 2.0-natif (dossier wwe12-pc-2.0, compile avec WWE12_DEV_PROBES), pas celui du dossier partage.
rem Rien ne change dans le jeu. Donnees : Documents\wwe12_benchmark (efface a chaque lancement, comme le benchmark).
rem Le trajet fixe du benchmark suppose les memes DLC et mods que le build partage : dlc, mods, music et textures
rem a cote de l'exe sont des jonctions vers ceux du dossier partage (sans eux : mauvais type de match, 77 au lieu de 0).
rem Usage : lancer_mesure_2_0.bat [exe] [nom] [rtx^|igpu]
rem   ex. lancer_mesure_2_0.bat wwe12.exe gros_pc rtx   (carte NVIDIA)
rem       lancer_mesure_2_0.bat wwe12.exe intel igpu    (carte Intel integree, rendu 720p)
rem   Sans 3e argument, le jeu choisit lui-meme la carte (sur ce PC il peut prendre l'Intel).
rem Journal : mesure_2_0_<nom>.log a la racine du depot ; resultat du benchmark dans Documents\wwe12_benchmark\logs.
set BIN=%~dp0..\..\port\out\build\win-amd64-release
set EXE=%1
if "%EXE%"=="" set EXE=wwe12.exe
set NOM=%2
if "%NOM%"=="" set NOM=gros_pc
set GPU=
if /i "%3"=="rtx" set GPU=--svr_gpu_device "NVIDIA GeForce RTX 5070 Laptop GPU"
if /i "%3"=="igpu" set GPU=--svr_gpu_device "Intel(R) RaptorLake-S Mobile Graphics Controller" --svr_render_scale 1
set ROOT=%USERPROFILE%\Documents\wwe12_benchmark
if exist "%ROOT%" rmdir /s /q "%ROOT%"
cd /d "%BIN%"
start "" "%BIN%\%EXE%" --user_data_root "%ROOT%" --wwe12_benchmark=true --wwe12_syncprobe=true --wwe12_clockprobe=true %GPU% --log_file "%~dp0..\..\mesure_2_0_%NOM%.log" --log_flush_interval 1
exit 0
