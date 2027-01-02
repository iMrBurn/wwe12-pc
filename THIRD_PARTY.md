# Composants tiers

Le code propre au projet est sous licence **GPL-3.0** (voir le README). Les composants
ci-dessous gardent leur propre licence. Aucune donnée du jeu (XEX, fichiers du disque,
shaders extraits, code généré) n'est incluse dans ce dépôt ni dans ses versions publiées.

| Composant | Utilisation | Licence |
|---|---|---|
| [ReXGlue SDK](https://github.com/rexglue/rexglue-sdk) | recompilation statique, runtime | BSD 3 clauses (dérivé de [Xenia](https://xenia.jp)) |
| [XenosRecomp](https://github.com/hedge-dev/XenosRecomp) | conversion des shaders Xbox 360 en HLSL | MIT |
| [re:Blue](https://github.com/zolaware/reblue) | cœur du rendu natif (`port/src/reblue`) ; pour `wwe12_d3d12.exe`, `gpu/shaders/shader_linker.*` et `dxc_link.*` repris tels quels du dépôt (zolaware, commit 85aae68, 2026-10-26) | BSD 3 clauses (`port/src/reblue/LICENSE.reblue`) |
| [plume](https://github.com/zolaware/plume) | couche Vulkan / D3D12 du rendu natif | MIT |
| [DirectX Shader Compiler](https://github.com/microsoft/DirectXShaderCompiler) | compilation HLSL → DXIL / SPIR-V ; `dxcompiler.dll` et `dxil.dll` livrés à côté de `wwe12_d3d12.exe` (liaison des shaders à l'exécution) | MIT (LLVM : Apache 2.0 avec exception LLVM) |
| [miniz](https://github.com/richgel999/miniz) | `wwe12_d3d12.exe` : décompression du cache de shaders préliés de re:Blue | domaine public (unlicense) |
| [aoTuV](https://github.com/AO-Yumi/vorbis_aotuv) beta6.03-2020 (libvorbis de Xiph + réglages d'Aoyumi) + [libogg](https://xiph.org/ogg/) 1.3.5 | Mod Maker : encodeur Vorbis des thèmes portés, écrits comme les thèmes Wwise Vorbis du disque (`port/src/modmaker/third_party/vorbis_aotuv`, `libogg`, fichiers de l'encodeur seulement, non modifiés ; accord de l'utilisateur le 2026-11-10) | BSD 3 clauses (Aoyumi, Xiph.org ; `COPYING` de chaque dossier) |
| [libmspack](https://github.com/kyz/libmspack) ((C) 2003-2023 Stuart Caie) | Mod Maker : décompression LZX des archives de WWE '13 à 2K17 (`port/src/modmaker/third_party/libmspack`, copie de celle du SDK avec un changement marqué dans `lzxd.c` : blocs non compressés de longueur impaire) | LGPL 2.1 (`COPYING.LIB`) |
| [ooz](https://github.com/powzix/ooz) (Powzix, commit 0503806) | Mod Maker : décompression Kraken des fichiers de WWE 2K19 PC (`port/src/modmaker/third_party/ooz`, la seule partie Kraken, avec des vérifications de taille et une mémoire protégée ajoutées ; accord de l'utilisateur le 2026-12-29) | GPL-3.0 ou plus récente (en-tête gardé dans `kraken.cpp`) |
| [vgmstream](https://github.com/vgmstream/vgmstream) | Mod Maker : lecture des musiques des autres jeux ; `vgmstream-cli.exe` et ses DLL, release Windows officielle r2168 non modifiée, livrées dans `vgmstream\` avec son `COPYING` (pas dans le dépôt) | ISC (vgmstream) ; DLL des codecs : FFmpeg et mpg123 LGPL 2.1, Vorbis et Speex BSD, CELT BSD |
| [libadrenotools](https://github.com/bylaws/libadrenotools) + [liblinkernsbypass](https://github.com/bylaws/liblinkernsbypass) | version Android : chargement d'un pilote Vulkan personnalisé (Turnip) | BSD 2 clauses (Billy Laws) |

Modifications locales appliquées par `setup.ps1` :

- `port/patches/rexglue-sdk-wwe12.patch` : diagnostic DRED, marqueurs et historique des
  draws D3D12, option `d3d12_dred`.
- `port/patches/xenosrecomp-wwe12.patch` : constantes de spécialisation fixées à la
  compilation, interpolateurs de WWE '12, cube maps.

Projets dont ce portage s'inspire :

- [wwe-svr2011-pc](https://github.com/KaikoClanworth1/wwe-svr2011-pc) (portage PC de SvR 2011,
  KaikoClanworth1) : pas de licence publiée ; **avec son accord écrit du 2026-10-26**, son backend
  Direct3D 11 pour plume (`plume_d3d11.h/.cpp`, de son `plume-svr2011.patch`, dépôt au commit b2521fe)
  est repris et adapté dans `port/patches/plume-d3d11.patch` (version DirectX 11, en cours), crédité
  « SvR 2011 PC port (KaikoClanworth1) ». Son « native_widescreen » (constante de rapport de la
  caméra patchée, champ de vision vertical élargi en 16:10, cibles plein écran élargies ou plus
  hautes) est adapté, avec le même accord, dans `port/src/native/wwe12_widescreen.cpp` et
  `svr_resources.cpp` (cvar `wwe12_widescreen`). Le dépôt a depuis une licence MIT (vue le 2026-11-04,
  commit 5fcae1a) : l'étiquette de page de l'écran des arènes (« LB  PAGE 1 / 2  RB », son
  `arena_mods.cpp` ArenaPageLabel) est adaptée dans `port/src/native/wwe12_arena_pages.cpp`. Le reste :
  méthode uniquement. Android (README du dépôt, 2026-11-07) : la variable `FD_DEV_FEATURES=enable_tp_ubwc_flag_hint=1`
  pour les pilotes Turnip sous HyperOS (case facultative du launcher, `DriverManager.java`) et l'idée du retour au
  pilote du téléphone quand un pilote personnalisé échoue. Page MUSIC du launcher Android (2.0, `MusicPage.java` :
  ajouter ses chansons d'entrée depuis le téléphone) : idée de son onglet « Movies & music » ; code écrit pour ce port, puis comparé au sien (2.2.9, 608bf8c8, licence MIT) : deux protections reprises en méthode dans le lecteur (`rexglue-sdk-zz-android-user-music.patch` : fin de chanson que certains téléphones ne signalent pas, format qui change en route).
  **Sources PS2 du Mod Maker (2.0, accord général de Kaiko du 2026-12-07, licence MIT du dépôt)** : réécrits en C++ d'après ses outils Python (`tools/discfs.py`, `tools/ps2_*.py`, `svr11_build.py`, convertisseurs d'entrées) et sa liste de disques (`port/modmaker/disc_list.cpp`) : lecture des ISO PS2 (`port/src/launcher/game_disc.h`), jeux PS2 de MES DISQUES (`port/src/modmaker/game_discs.h`). Catcheurs PS2 : `port/src/modmaker/ps2_star.h` (d'après `tools/ps2_char.py`, `ps2_records.py`, `ps2_port.py`) ; portrait dessiné à partir du modèle : `port/src/modmaker/model_portrait.h` (idée de `bust_render`, `ps2_char.py`). Musique, vidéo et entrée du catcheur : `port/src/modmaker/ps2_media.h` (emplacements d'après `tools/ps2_media.py`) ; le lecteur vidéo `ps2_movie.h` est le nôtre. Entrées PS2 Just Bring It / Shut Your Mouth / HCTP / SvR 2004 / SvR 2006 : `port/src/modmaker/ps2_old_entrance.h` (d'après `tools/hctp_entrance.py`, `hctp_motion.py`, `sym_entrance.py`, `jbi_entrance.py`, `svr06_entrance.py` ; mains : `hand_tracks.py`, `svr06_hands.py`). Notice : « Copyright (c) 2026 KaikoClanworth1 and the SvR 2011 PC port contributors », licence MIT. Aucune donnée de jeu : le joueur donne ses propres disques.
  **Arènes PS2, scènes et arbitres du Mod Maker (2.0, même accord, licence MIT du dépôt)** : `ps2_arena.h` réécrit en C++
  d'après ses outils PS2 ; `scenes12.h` / `scenes_page.h` (scènes de WWE '13, 2K14, 2K15 pour Créer une histoire) et
  `staff12.h` (arbitre et annonceur d'une arène, d'après `STAFF_MODS.md`) : ses idées, notre code. Page ARBITRES
  (`staff_page.h`, d'après son `staff_page.cpp`) et choix de l'arbitre et de l'annonceur dans la page ARÈNES
  (`staff_pick.h`, d'après son `StaffPicker`) : même disposition et mêmes clés de manifest, adaptés à notre Mod Maker,
  « Copyright (c) 2026 KaikoClanworth1 and the SvR 2011 PC port contributors ».
  La liste des scènes d'attaque (`cutscene_port.py`) et la scène de remplacement quand un mod manque
  (`cutscene_mods.cpp` : méthode et liste des scènes) viennent de lui : `port/src/native/wwe12_story_scenes.cpp`.
  Page SHOWS (`show_page.h`) : disposition et clés de manifest d'après son `show_page.cpp`, écrite pour WWE '12.
  **SUPERSTAR LOOKS (2.0, accord général de Kaiko du 2026-12-07, licence MIT du dépôt)** : `port/src/native/wwe12_superstar_looks.cpp` d'après ses « stock looks » (`stock_looks.cpp`) : des pièces de Create a Superstar (accessoires, vêtements, couleurs) mises aux catcheurs du jeu, ajustées à leur visage et à leur corps, et ajoutées au modèle de leur tenue au démarrage. Réécrit pour les fichiers de WWE '12, notice MIT gardée dans le fichier : « Copyright (c) 2026 KaikoClanworth1 and the SvR 2011 PC port contributors ».
  **Même catcheur deux fois, mods mis à jour (2.0, même accord, licence MIT)** : `port/src/native/wwe12_same_superstar.cpp`
  (d'après `roster.cpp` et `title_new.cpp` : places des managers, titre par équipe gagné par un catcheur et lui-même) et
  `wwe12_mods_keep_edits` dans `wwe12_superstar_mods.cpp` (d'après `superstar_mods.cpp` : la fiche modifiée en jeu
  reconnue par son empreinte). Écrits pour le code de WWE '12.
  **Chansons du joueur dans le jukebox (2.1, même accord, licence MIT)** : `wwe12_jukebox_my_music` dans
  `port/src/native/wwe12_jukebox.cpp`, idée de « MY MUSIC » de son jukebox (`port/src/jukebox.cpp`), écrit pour WWE '12 ;
  notice MIT gardée dans le fichier.
  **Nom annoncé par un enregistrement (2.1, même accord, licence MIT)** : `port/src/native/wwe12_announcer_names.cpp` et la
  page MÉDIA du Mod Maker (`media_page.h`), idée et principe de `voice=` de ses mods de catcheur (`superstar_mods.cpp`,
  `PlayClip` de `music.cpp`), écrits pour WWE '12. « Copyright (c) 2026 KaikoClanworth1 and the SvR 2011 PC port contributors ».
  **Types de match (2.0, accord de Kaiko du 2026-12-07, licence MIT du dépôt)** : Gauntlet Eliminator
  (`port/src/native/wwe12_gauntlet_eliminator.cpp`) d'après son Gauntlet Eliminator (`port/src/gauntlet_eliminator.cpp`) :
  la règle gauntlet agrandie, chacun son équipe, les entrées à la minute (plus tôt si un seul reste dans le ring), le
  tombé qui élimine et le dernier laissé au juge. Réécrit pour le code de WWE '12, notice MIT gardée dans le fichier :
  « Copyright (c) 2026 KaikoClanworth1 and the SvR 2011 PC port contributors ».
  Royal Rumble dans n'importe quelle arène (`port/src/native/wwe12_rumble_arena.cpp`, 2026-12-14) d'après son « Royal
  Rumble: SELECT ARENA » (2.2.7, `port/src/match_types.cpp`) : même verrou (fiche de règle +36 / +40), réécrit pour WWE '12.
  Three Stages of Hell (`port/src/native/wwe12_three_stages.cpp`) d'après son Three Stages of Hell
  (`port/src/three_stages.cpp`) : un seul match en deux manches gagnantes, le tombé qui ne décide pas le match compté
  puis repris, les options vivantes changées à chaque manche (seulement ce qui fait gagner, décomptes à l'extérieur
  coupés), ses séries de manches. Réécrit pour le code de WWE '12, même notice MIT gardée dans le fichier.
  **Réglages du CPU (2.0, 2026-12-20, licence MIT du dépôt)** : OPTIONS > GAMEPLAY > MATCH OPTIONS > BALANCING > CPU AI
  (`port/src/native/wwe12_cpu_ai.cpp`) d'après son onglet CPU (`port/src/cpu_difficulty.cpp`, `port/src/cpu_smart.cpp`,
  `docs/CPU_DIFFICULTY.md`, `docs/CPU_AI.md`) : chance de contre du CPU, REVERSAL WINDOW, CPU AI: KICK-OUTS (ses
  pourcentages par couleur de dégâts) et PIN BAR BY DAMAGE (sa formule). Fonctions retrouvées dans le code de WWE '12,
  même notice MIT gardée dans le fichier. Lot 2a (2026-12-20) : l'écran a la disposition de son onglet CPU (PRESET
  AUTO / LEGEND+, une ligne d'aide), et les lignes CPU REVERSAL RATES, DAMAGE et MOMENTUM reprennent sa méthode
  (le niveau de difficulté lu pendant un seul appel, ses taux de contre). Lot 2b : les leviers de l'IA (agressivité, variété des
  prises, finishers, tombés, armes, poursuite hors du ring, IA MALIGNE et ses valeurs par difficulté) reprennent sa
  méthode et ses formules (`cpu_smart.cpp`) et sa liste de machines (`cpu_smart_machines.inc`), retrouvées par leur
  nom dans le com.pac de WWE '12 (`port/src/native/wwe12_cpu_ai_machines.inc`).
  **Univers : show d'une autre marque (2.0, 2026-12-22, licence MIT du dépôt)** : `RecastBrandNight` et CREATE A SHOW
  (`port/src/native/wwe12_universe.cpp`) d'après son `ThirdBrandNight` (`port/src/extra_universe.cpp`,
  `docs/EXTRA_UNIVERSE.md` § 49), dont l'idée vient du mod Universe de BryanCisf (MIT). Réécrit pour WWE '12, même notice
  MIT gardée dans le fichier.
  TITLE BELT AT RINGSIDE (2026-12-20, `port/src/native/wwe12_title_belt.cpp`) : son idée et sa méthode (`match_types.cpp` :
  dans un match à titre, la ceinture-arme posée près de la cloche avec le mouvement 15010, au sol), refaites avec les
  fonctions et l'objet ceinture de WWE '12 (type 14, modèle 1140_belt).
  Une entrée par tenue (2026-12-20, `port/src/native/wwe12_superstar_mods.cpp`) : sa ligne de manifeste
  `attire<N>_entrance=` et sa méthode (`superstar_mods.cpp`, `port/docs/ENTRANCE_ATTIRES.md` : les trois « getters » du
  numéro d'entrée crochetés, sauf entrée créée ou d'équipe), refaites sur les getters de WWE '12 (sub_828C82E8,
  sub_828C9390, sub_828C93E8).
  Son étage 2 (une entrée par tenue pour les catcheurs du jeu, fichier à part) : `port/src/native/wwe12_attire_entrances.cpp`
  (2026-12-21), notre propre fichier `attire_entrances.bin` et notre crochet sur sub_828C7EC0 ; le choix de la tenue
  comme dans son portage SvR 2011 (une ligne « < ATTIRE n > » dans la boîte EASY / ADVANCED CREATION), refait avec la
  boîte à 3 lignes du jeu (sub_82596A38).
  Caméra de match (2026-11-27, Rendu) : sa méthode pour SvR 2011 (crocheter la fonction « vue depuis l'œil et la
  direction », changer l'œil juste avant l'appel puis remettre celui du jeu ; l'œil et la direction côte à côte dans
  la caméra qui suit) guide la sonde `port/src/native/wwe12_camera_probe.cpp` et l'étude
  `docs/etude_camera_libre.md`. Méthode seulement, code réécrit. Caméra libre (2026-11-27) : les touches de sa
  caméra libre (F6 voler, F5 revenir, F7 cacher l'interface, F8 pause), son 2e F6 qui garde la caméra en place pour
  jouer avec cette vue, START laissé au jeu pendant le vol (son `free_cam.cpp`, lu) sont repris en méthode
  seulement, réécrits pour WWE '12, dans `port/src/native/wwe12_match_camera.cpp`.
  Benchmark (1.3) : sa méthode du match de test (un trajet fixe dans les menus, puis une vérification du
  match obtenu, `test_match.cpp`) est reprise en méthode seulement dans `port/src/native/wwe12_benchmark.cpp`
  (scénario `hiac6`, trajet enregistré, vérification au départ du match), ainsi que l'idée de sa condition
  « faible » (`opt_bench.ps1` : cœurs limités et un fil occupé à côté).
  Mod Maker (1.3, licence MIT) : l'aperçu complet des entrées (`port/src/modmaker/entrance_preview.h`) suit son
  « Full preview » (`port/modmaker/full_preview.cpp` : fenêtre, parties, caméra A / B, thème et titantron, tapis du
  ring à y 0 dans les pistes) et le lecteur de son `port/src/modmaker/audio_out.h` est adapté de son `audio_out.cpp`.
  Filet des animations absentes (1.4.2, coupé par défaut, `wwe12_motion_guard`) : son idée du commit c529dfe (un
  catcheur figé 1 s dans une animation qu'aucune banque n'a est relancé, jamais un seul des deux d'une prise) est
  reprise en méthode seulement, réécrite pour WWE '12, dans `port/src/native/wwe12_motion_guard.cpp`.
- **LA Max** (outils de mods WWE '12, faits sur les modules de Kaiko) : son convertisseur d'entrées SvR 2011 →
  WWE '12 (accord du 2026-11-01) et, pour les prises (2026-11-10), la méthode de son `wwe12_port.py` : une animation
  ajoutée rangée à côté de sa prise modèle dans les « situations » ZMVM de m.pac qui l'ont. Méthode seulement, code
  écrit par nous (`port/src/modmaker/zmvm_add.h`).
- **quinoesteban555** (signalement GitHub #108, 2026-12-24) : la cause du chargement sans fin de Road to WrestleMania
  (réponse du son arrivée trop tôt dans `sub_82DF1410`), les journaux et le premier brouillon du correctif. Relu dans
  le code de WWE '12 et réécrit dans `port/src/native/wwe12_bank_race_fix.cpp`.
- **BryanCisf** (mod Universe pour SvR 2011) : l'idée des titres de l'Univers (2.0, 2026-12-23,
  `port/src/native/wwe12_universe.cpp`) : premier champion d'une ceinture, titres vacants, titres par équipes séparés,
  choix des titres par marque, titres partagés ; puis (2026-12-25, `port/src/native/wwe12_universe_mitb.h`) les matchs
  de qualification au choix, l'encaissement avant un match ou par l'IA, l'enjeu de l'Elimination Chamber, les tournois
  Title Shot et Prestige Cup ; et (2026-12-26, `port/src/native/wwe12_universe_mitb_entrance.h`) la case MITB ENTRANCE
  de CREATE AN ENTRANCE, jouée pour qui a la mallette. Pour tout cela, l'idée seulement : code écrit pour WWE '12.
  Repris de ses fichiers : ses 17 entrées avec mallette (de WWE 2K25), converties pour WWE '12 (`port/res/mitb_2k25.bin`, 2026-12-26).
  Aussi (2026-12-26) la ligne CASH IN du menu pause (`port/src/native/wwe12_universe_cash_pause.h`) : son idée et son
  déroulement, code écrit pour WWE '12 ; et sa scène d'encaissement (de WWE 2K25), convertie (`port/res/cashin_2k25.bin`).
  Accord écrit de BryanCisf (Discord, 2026-12-19) pour reprendre du code et des idées de son travail, avec crédit.
- [wwe2k14-recomp](https://github.com/Jarrodfeng/wwe2k14-recomp) (recomp de WWE 2K14, Jarrodfeng) :
  licence BSD 3 clauses (vérifiée sur le dépôt le 2026-10-31) ; accord oral de l'auteur (Discord, 2026-10-31) pour s'inspirer de ses mises à
  jour. Idées Android étudiées dans `docs/android_optimisation_jarrod.md` (cadence 90/120 Hz, résolution
  dynamique, SGSR, cœurs rapides, copies GPU), correction de la ceinture à 60 fps (méthode) et, pour Android
  (2026-11-07), le constat de ses notes android-v0.2.4 : les réveils d'événements fusionnés bloquent l'enregistreur
  de moments forts, d'où le réveil forcé de `port/src/android/wwe12_jobwatch.cpp` (code écrit par nous).
  **Code repris (2026-12-13, accord de l'utilisateur « t'as le droit de prendre du code de Jarrod, on le crédite »)** :
  `port/src/native/wwe12_mem_unbound.cpp` reprend sa méthode et la forme de son code « 512 MB memory limit gone »
  (v0.5.0 : `src/mem_unbound.h`, `src/mem_unbound_core.h`, `src/gpu_window_overflow.h`, `_core.h`, `.hooks.cpp`),
  adaptée aux fonctions de WWE '12 : bloc des tas en mémoire virtuelle, repli des fenêtres GPU pleines sur toute la
  zone. Licence de ce code :

  > BSD 3-Clause License. Copyright (c) 2026, Jarrod (github.com/Jarrodfeng). Redistribution and use in source and binary forms, with or
  > without modification, are permitted provided that the following conditions are met: 1. Redistributions of
  > source code must retain the above copyright notice, this list of conditions and the following disclaimer.
  > 2. Redistributions in binary form must reproduce the above copyright notice, this list of conditions and the
  > following disclaimer in the documentation and/or other materials provided with the distribution. 3. Neither
  > the name of the copyright holder nor the names of its contributors may be used to endorse or promote products
  > derived from this software without specific prior written permission. THIS SOFTWARE IS PROVIDED BY THE
  > COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED
  > TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT
  > SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY,
  > OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF
  > USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN
  > CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF
  > THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
  Le 2026-12-08, l'utilisateur a autorisé la reprise de son code (BSD 3 clauses, notice à garder). Repris pour la
  table des commentateurs et les armes de la foule (`port/src/native/wwe12_announcer_table.cpp`) : des faits de ses
  notes (`src/assets/arena_props_table.h`, `src/scene_live/desk_keys.h`). La table des commentateurs et son dessus
  sont les objets 6 et 7 posés à (0, 0, -760), le dessus repose à y -48,25, et le numéro d'objet vaut le numéro de
  modèle / 10. Aucune ligne de code copiée. Copyright (c) the wwe2k14-recomp authors, BSD-3-Clause.
- **Yexclsv**, co-mainteneur de la version Android (travail donné pour le projet, crédité dans les notes
  de version) : gestionnaire de pilotes GPU (`DriverManager.java`), vérification du téléphone
  (`DeviceCheck.java`), température et avertissement de chauffe, import de sauvegardes (idée de
  `SaveImporter`), réglages et préréglages en un appui, et le **nouveau look du launcher** (jaune et noir,
  écran de chargement : `Ui.java`, `GameLoading.java`, `android/game/UI_REDESIGN.md`, 1.1).
  Le launcher Android de la 2.0.1 (aspect du launcher PC) est refait à partir du sien.
- Portages SvR 2008/2009/2010 de [nefariousjosiah](https://github.com/nefariousjosiah)
  (GPL-3.0) : leur rendu natif (src/native, adaptations de src/reblue) est la base du rendu
  natif de WWE '12.

La liste complète des bibliothèques incluses dans l'exe et les DLL, avec leurs licences, est
dans `port/dist/THIRD_PARTY_NOTICES.txt` (livré avec chaque version, textes dans `licenses/`).

- Icône de `wwe12.exe` (`port/res/wwe12.ico`) : composée à partir du logo de WWE '12, marque de WWE/THQ, utilisée par ce projet de fans sans affiliation.
- Icônes de boutons PlayStation (`port/res/ps3_buttons.bin`, intégrées à `wwe12.exe`) : extraites de la version PS3 de WWE '12 (THQ/Yuke's ; symboles des manettes PlayStation, marques de Sony Interactive Entertainment), utilisées par ce projet de fans sans affiliation, à la demande de l'auteur du projet.
- Netteté de l'image agrandie (1.3, `svr_upscale_sharpness`, `port/src/reblue/gpu/shaders/hlsl/gamma_correction_ps.hlsl`) :
  idée du mode 720p du recomp WWE 2K14 de Jarrodfeng ; formule de netteté adaptative au contraste décrite par AMD
  FidelityFX CAS (licence MIT), réécrite par nous (aucun code copié).
- Manettes Android (2.0, `android/game/gamecontrollerdb.txt`, copiée dans le dossier de l'appli et lue par SDL) : les lignes
  `platform:Android` de [SDL_GameControllerDB](https://github.com/mdqinc/SDL_GameControllerDB) (licence zlib,
  Copyright (C) 1997-2025 Sam Lantinga). Fichier modifié (filtré sur Android), la mention est dans son en-tête.
- Police des titres du launcher Android (2.0.1, `android/game/art/Anton-Regular.ttf`) : **Anton**, Copyright 2020 The Anton
  Project Authors (https://github.com/googlefonts/AntonFont), licence SIL Open Font License 1.1, texte dans
  `android/game/art/Anton-OFL.txt` et dans l'APK. Fichier non modifié. Le logo et les flammes du même dossier sont tirés de
  `port/res/wwe12.png`.
- Images intermédiaires (2.0, `wwe12_frame_interp`, `port/src/native/wwe12_frame_interp.cpp`) : idée de KaikoClanworth1
  (`native_frame_interp` de son portage de SvR 2011, licence MIT du dépôt), écrite par nous, puis comparée à sa source
  (2.2.9). Repris de lui, réécrit pour WWE '12 : les règles d'association des dessins (copie la plus proche, même caméra,
  caméra en miroir, effets, catcheur estompé), la règle des os et des matrices, leurs seuils mesurés, et la table des
  matrices par shader (`tools/gen_interp_shaders.py`, d'après son `port/tools/interp_shader_blocks.py`).
  Copyright (c) 2026 KaikoClanworth1 and the SvR 2011 PC port contributors.
- Densité de la foule (2.2, `wwe12_crowd_density`, `port/src/reblue/gpu/hooks/draw.cpp`) : idée et niveaux de
  KaikoClanworth1 (« CROWD DENSITY » de son portage de SvR 2011, licence MIT du dépôt) ; méthode et code à nous (lui retire
  des gens des fichiers d'arène, nous sautons leurs dessins).
- Son des explosions des entrées ajoutées (2.0, `wwe12_entrance_pyro_sound`, `port/src/native/wwe12_pyro_banks.h`) :
  cause trouvée par Jay (un joueur), avec la description de la liste de `sound.pac` et la table son -> banque
  (note transmise à l'utilisateur, 2026-12-26). Vérifiées dans les données du jeu, code écrit par nous.
