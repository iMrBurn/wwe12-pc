@echo off
rem Memoire facon Jarrod, test "gros catcheurs" (2.0, session Gameplay) sans le catcheur de Jay :
rem - tas des modeles des catcheurs du match (18-23, 30-35) et des cheveux (24-26) a +8 Mo chacun (120 Mo de plus),
rem   pris sur 256 Mo de marge du bloc des tas en memoire virtuelle ;
rem - toute allocation graphique de 256 Ko ou plus passe par le repli des fenetres pleines (comme un corps trop gros).
rem (le reglage par defaut 12:16384@45,15:4096@25 est garde en tete : sans lui, 46 copies remplissent le tas 15.)
rem Donnees de test Documents\wwe12_test. Journal : test_memoire.log.
cd /d "%~dp0..\..\port\out\build\win-amd64-release"
start "" wwe12.exe --user_data_root "%USERPROFILE%\Documents\wwe12_test" --wwe12_mem_unbound=true --wwe12_mem_unbound_extra_mb=256 --wwe12_mem_unbound_test_window_kb=256 "--wwe12_heap_grow=12:16384@45,15:4096@25,18:8192@0,19:8192@0,20:8192@0,21:8192@0,22:8192@0,23:8192@0,24:8192@0,25:8192@0,26:8192@0,30:8192@0,31:8192@0,32:8192@0,33:8192@0,34:8192@0,35:8192@0" --wwe12_heap_watermark=true --wwe12_roster_probe=true %* --log_file "%~dp0..\..\test_memoire.log" --log_flush_interval 1
exit 0
