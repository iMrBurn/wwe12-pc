@echo off
rem Sang des catcheuses (2.0, session Gameplay, docs/etude_sang_catcheuses_2_0.md) : option de test
rem wwe12_dev_diva_blood = tous les personnages recoivent le composant sang (BBLD). Faire saigner une catcheuse :
rem match entre 2 catcheuses, Extreme Rules, MATCH CREATOR > WIN CONDITION > FIRST BLOOD = ON. BLOOD active dans OPTIONS.
rem Donnees de test Documents\wwe12_test. Journal : test_sang_catcheuses.log (lignes [sang]).
set BIN=%~dp0..\..\port\out\build\win-amd64-release
cd /d "%BIN%"
start "" "%BIN%\wwe12.exe" --user_data_root "%USERPROFILE%\Documents\wwe12_test" --wwe12_dev_diva_blood=true --log_file "%~dp0..\..\test_sang_catcheuses.log" --log_flush_interval 1 %*
exit 0
