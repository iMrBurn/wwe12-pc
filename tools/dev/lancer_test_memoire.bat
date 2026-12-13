@echo off
rem Memoire facon Jarrod (2.0, session Gameplay, docs/etude_limite_memoire_512mo_2_0.md section 9) : wwe12_mem_unbound
rem = le bloc des tas du jeu (184 Mo + 64) en memoire virtuelle, la zone de la carte graphique 266 -> ~450 Mo,
rem une fenetre graphique pleine prend de la place dans toute la zone. Donnees de test Documents\wwe12_test.
rem Journal : test_memoire.log (lignes [memunbound] et [heaps]).
cd /d "%~dp0..\..\port\out\build\win-amd64-release"
start "" wwe12.exe --user_data_root "%USERPROFILE%\Documents\wwe12_test" --wwe12_mem_unbound=true --wwe12_heap_watermark=true --wwe12_roster_probe=true %* --log_file "%~dp0..\..\test_memoire.log" --log_flush_interval 1
exit 0
