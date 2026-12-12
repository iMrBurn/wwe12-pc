@echo off
rem Matchs tornado (2.0, session Gameplay, docs/etude_types_de_match_2_0.md) : wwe12_tornado = 3 nouvelles lignes
rem   PLAY > 6-MAN > TORNADO TAG, PLAY > 6-MAN > ELIMINATION TORNADO, PLAY > HANDICAP > TWO ON THREE TORNADO.
rem   + PLAY > 6-MAN > HARDCORE 3-TEAM TORNADO (wwe12_tornado_hardcore, coupe : ecran de choix a 2 camps).
rem   + PLAY > 6-MAN > 2 ON 2 ON 2 TAG (wwe12_tag_2v2v2, essai : places 1+4, 2+5, 3+6, un par equipe dans le ring).
rem Deja dans le jeu : TWO ON TWO > TORNADO TAG > TABLE / EXTREME RULES, TWO ON TWO > ELIMINATION TAG > TABLE TORNADO.
rem Donnees de test Documents\wwe12_test. Journal : test_tornado.log (lignes [tornado]).
set BIN=%~dp0..\..\port\out\build\win-amd64-release
cd /d "%BIN%"
start "" "%BIN%\wwe12.exe" --user_data_root "%USERPROFILE%\Documents\wwe12_test" --wwe12_tornado=true --wwe12_tag_2v2v2=true --log_file "%~dp0..\..\test_tornado.log" --log_flush_interval 1 %*
exit 0
