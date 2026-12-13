@echo off
rem Catcheur de test de Jay (MMC), "BRIE BIG TEST" : corps 3,6 Mo et cheveux 5,0 Mo (decompresses), au-dela des limites
rem d'avant (~1,08 / ~2,3 Mo). PRIVE : installe seulement dans le dossier mods du build de dev
rem (port\out\...\mods\.svrmods\Superstars\zz_jay_brie_big_test, ignore par git), jamais sur GitHub ni dans un zip.
rem Memoire facon Jarrod (ON par defaut), tas des modeles (18-23, 30-35) et des cheveux (24-26) a +8 Mo comme le test
rem "gros catcheurs" valide. Donnees de test Documents\wwe12_test. Journal : test_jay.log ([memunbound], [heaps]).
cd /d "%~dp0..\..\port\out\build\win-amd64-release"
start "" wwe12.exe --user_data_root "%USERPROFILE%\Documents\wwe12_test" --wwe12_mem_unbound=true --wwe12_mem_unbound_extra_mb=64 "--wwe12_heap_grow=12:16384@45,15:4096@25,18:8192@0,19:8192@0,20:8192@0,21:8192@0,22:8192@0,23:8192@0,24:8192@0,25:8192@0,26:8192@0,30:8192@0,31:8192@0,32:8192@0,33:8192@0,34:8192@0,35:8192@0" --wwe12_heap_watermark=true --wwe12_roster_probe=true %* --log_file "%~dp0..\..\test_jay.log" --log_flush_interval 1
exit 0
