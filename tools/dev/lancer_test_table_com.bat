@echo off
rem Montee sur la table des commentateurs comme WWE 13 (2026-12-12), sans mod depuis le 2026-12-14
rem (1400, 1403, 1401, 1410, 1411 de WWE 13 en 1578, 1581, 1582, 1583, 1584, dans l exe ; faits depuis le WWE 13 du joueur par tools/dev/w13_motions_convert.cpp).
rem Deroule : au sol pres de la table des commentateurs, mains vides, LB -> il monte et reste debout dessus ;
rem LB sur la table -> il descend ; prise depuis le sol sur celui qui est sur la table -> il tombe (1410/1411 de WWE 13). Journal : test_table_com.log (lignes [table com]).
cd /d "%~dp0..\..\port\out\build\win-amd64-release"
start "" wwe12.exe --user_data_root "%USERPROFILE%\Documents\wwe12_test" --wwe12_announcer_climb=true --wwe12_announcer_knockoff=true --wwe12_announcer_cpu_climb=true --wwe12_announcer_log=true --wwe12_dive_trace=true --wwe12_motion_trace=true %* --log_file "%~dp0..\..\test_table_com.log" --log_flush_interval 1
