@echo off
rem Memoire facon Jarrod (2.0, session Gameplay) : test de sauvegarde Univers et des exe DirectX avec wwe12_mem_unbound,
rem reglages normaux (sans tas agrandis ni repli force). Donnees de test Documents\wwe12_test.
rem   lancer_test_memoire_univers.bat          -> wwe12.exe (Vulkan), journal test_memoire_vulkan.log
rem   lancer_test_memoire_univers.bat d3d12    -> wwe12_d3d12.exe, journal test_memoire_d3d12.log
rem   lancer_test_memoire_univers.bat d3d11    -> wwe12_d3d11.exe, journal test_memoire_d3d11.log
set EXE=wwe12.exe
set TAG=vulkan
if /i "%~1"=="d3d12" (set EXE=wwe12_d3d12.exe& set TAG=d3d12)
if /i "%~1"=="d3d11" (set EXE=wwe12_d3d11.exe& set TAG=d3d11)
cd /d "%~dp0..\..\port\out\build\win-amd64-release"
start "" %EXE% --user_data_root "%USERPROFILE%\Documents\wwe12_test" --wwe12_mem_unbound=true --wwe12_heap_watermark=true --log_file "%~dp0..\..\test_memoire_%TAG%.log" --log_flush_interval 1
exit 0
