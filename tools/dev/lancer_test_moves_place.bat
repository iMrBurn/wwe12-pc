@echo off
rem Prises des catcheurs ajoutes : la place des moves verifiee sur tous les catcheurs (rapport de joueur, 2026-12-20).
rem --wwe12_moves_place_test=true fait comme si la verification sur Cena seule avait echoue.
rem Journal : test_moves_place.log (ligne [superstar mods] the save's moves place checked on every superstar ...).
cd /d "%~dp0..\..\port\out\build\win-amd64-release"
del /q "%~dp0..\..\test_moves_place.log" 2>nul
start "" wwe12.exe --user_data_root "%USERPROFILE%\Documents\wwe12_test" --wwe12_moves_place_test=true %* --log_file "%~dp0..\..\test_moves_place.log" --log_flush_interval 1
