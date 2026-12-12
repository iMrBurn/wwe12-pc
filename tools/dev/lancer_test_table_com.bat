@echo off
rem Montee sur la table des commentateurs comme WWE 13 (2026-12-12) : mod mods\.svrmods\Motions\announce_table_wwe13
rem (1400, 1403, 1401 de WWE 13 en 1578, 1581, 1582, faits depuis le WWE 13 du joueur par tools/dev/w13_motions_convert.cpp).
rem Deroule : au sol pres de la table des commentateurs, mains vides, LB -> il monte et reste debout dessus ;
rem LB sur la table -> il descend. Journal : test_table_com.log (lignes [table com]).
cd /d "%~dp0..\..\port\out\build\win-amd64-release"
start "" wwe12.exe --user_data_root "%USERPROFILE%\Documents\wwe12_test" --wwe12_announcer_climb=true --wwe12_announcer_log=true --wwe12_motion_trace=true %* --log_file "%~dp0..\..\test_table_com.log" --log_flush_interval 1
