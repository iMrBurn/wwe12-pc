@echo off
setlocal
rem Mise a jour d'un mod sans perdre les prises changees en jeu (2.0), option wwe12_mods_keep_edits, activee par defaut (essai valide le 2026-12-23).
rem Tout est automatique : sauvegarde copiee, mod d'essai v1 pose (Randy Orton : finisher 1 = Pedigree 2, finisher 2 =
rem Super Kick 2), jeu lance ; a sa fermeture le mod passe en v2 (Attitude Adjustment 4, Tombstone Piledriver 3) et le
rem jeu se relance ; a la fin le mod d'essai est retire (Orton reprend ses prises au lancement suivant).
rem A faire : 1er lancement, changer SEULEMENT le finisher 1 d'Orton, sauvegarder, quitter. 2e lancement : finisher 1 =
rem le choix du joueur, finisher 2 = Tombstone Piledriver 3.
rem Donnees : Documents\wwe12_test. Journaux : test_maj_mod_1.log, test_maj_mod_2.log.
set "ROOT=%~dp0..\.."
set "EXE=%ROOT%\port\out\build\win-amd64-release"
set "DATA=%USERPROFILE%\Documents\wwe12_test"
set "MOD=%EXE%\mods\.svrmods\Moves\zz_essai_maj"
tasklist | findstr /i /b "wwe12.exe wwe12_d3d" >nul && (echo Un jeu est deja ouvert : fermez-le d'abord. & pause & exit /b 1)
if not exist "%DATA%\B13EBABEBABEBABE" (echo Sauvegarde d'essai introuvable. & pause & exit /b 1)
set "COPIE=%DATA%\_sauvegarde_avant_maj_mod"
if not exist "%COPIE%" robocopy "%DATA%\B13EBABEBABEBABE" "%COPIE%\B13EBABEBABEBABE" /e /njh /njs /ndl /nfl >nul
if not exist "%COPIE%\B13EBABEBABEBABE" (echo La copie de la sauvegarde a echoue. & pause & exit /b 1)
rem (un essai deja fait : ce qu'il a note sur Orton, 161, est oublie)
if exist "%DATA%\moves_applied.txt" (
  if not exist "%COPIE%\moves_applied.txt" copy /y "%DATA%\moves_applied.txt" "%COPIE%\" >nul
  findstr /v /b "161=" "%COPIE%\moves_applied.txt" >nul && findstr /v /b "161=" "%DATA%\moves_applied.txt" > "%DATA%\moves_applied.tmp" && move /y "%DATA%\moves_applied.tmp" "%DATA%\moves_applied.txt" >nul
)
del /q "%DATA%\mod_moves\161*.bin" 2>nul
cd /d "%EXE%"

call :mod 1 "26:40644,28:56004"
echo 1er lancement (mod v1) : changez le finisher 1 de RANDY ORTON, sauvegardez, quittez le jeu.
call :jeu 1
call :mod 2 "26:38596,28:30148"
echo 2e lancement (mod mis a jour, v2) : regardez les deux finishers de RANDY ORTON.
call :jeu 2
rd /s /q "%MOD%"
echo Fini : mod d'essai retire.
exit /b 0

:mod
if not exist "%MOD%" md "%MOD%"
>"%MOD%\manifest.txt" (
  echo game=wwe12
  echo type=moves
  echo id=zz_essai_maj
  echo name=Essai mise a jour v%1
  echo version=%1.0
  echo superstar=161
  echo moves=%~2
)
exit /b 0

:jeu
del /q "%ROOT%\test_maj_mod_%1.log" 2>nul
start "" /wait wwe12.exe --user_data_root "%DATA%" --wwe12_mods_keep_edits=true --log_file "%ROOT%\test_maj_mod_%1.log" --log_flush_interval 1
:attend
ping -n 4 127.0.0.1 >nul
tasklist | findstr /i /b "wwe12.exe wwe12_d3d" >nul && goto attend
exit /b 0
