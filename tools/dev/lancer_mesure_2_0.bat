@echo off
rem Rendu 2.0, etape 1 (docs/rendu_2_0.md) : mesurer ce que la bibliotheque D3D du jeu coute et combien de temps le jeu
rem attend le GPU "null". Rien ne change dans le jeu : seulement des lignes de journal.
rem   - [perf] toutes les 10 s : "game D3D in hooks" (zone kGuestD3D) et le CPU du fil de rendu ;
rem   - [syncprobe] toutes les 2 s : SynchronizeToPresentationInterval (sub_82AA83D8) et les attentes du ring
rem     (sub_82AAAAF8 / sub_82AA7040), appels, temps total et pire temps, pointeur de lecture.
rem Il faut une compilation AVEC les sondes de dev (variable WWE12_DEV_PROBES definie avant la configuration).
rem Usage : lancer_mesure_2_0.bat [exe] [nom] [igpu]
rem   ex. lancer_mesure_2_0.bat wwe12.exe gros_pc
rem       lancer_mesure_2_0.bat wwe12.exe intel igpu   (carte Intel integree, rendu 720p)
rem Parcours demande : menu principal 30 s, un match d'exhibition AVEC entrees, 60 s de match, quitter.
rem Donnees de test : Documents\wwe12_test. Journal : mesure_2_0_<nom>.log a la racine du depot.
set EXE=%1
if "%EXE%"=="" set EXE=wwe12.exe
set NOM=%2
if "%NOM%"=="" set NOM=gros_pc
set GPU=
if /i "%3"=="igpu" set GPU=--svr_gpu_device "Intel(R) RaptorLake-S Mobile Graphics Controller" --svr_render_scale 1
cd /d "%~dp0..\..\port\out\build\win-amd64-release"
start "" %EXE% --user_data_root "%USERPROFILE%\Documents\wwe12_test" --wwe12_syncprobe=true %GPU% --log_file "%~dp0..\..\mesure_2_0_%NOM%.log" --log_flush_interval 1
