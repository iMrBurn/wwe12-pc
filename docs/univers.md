# Mode Univers : état, savoir et historique

Conversation « WWE 12 PC (Univers) ». Code : `port/src/native/wwe12_universe.cpp` (et `wwe12_jukebox.cpp`, le
jukebox). Les parties périmées (premiers plans, listes d'idées, étapes remplacées, étude abandonnée, plantage corrigé)
sont dans `docs/archives/univers_anciennes_parties.md` et `docs/archives/univers_anciennes_parties_2026-11-12.md` ;
rien n'a été supprimé. Les numéros de partie (§) ne changent pas.

## État au 2026-11-13

**1.4 (commits locaux, non poussés ; liste « Suivi 1.4 » de `docs/feuille_de_route.md`)** :
- **Deux mallettes Money in the Bank** (UNIVERSE OPTIONS > MALLETTES = 2, `wwe12_universe_mitb_briefcases`, défaut 1 =
  le jeu) : testé par l'utilisateur. Au PPV, le match MITB du jeu prend les hommes de RAW et une copie de son fiche
  remplace un match ordinaire (sinon une rivalité, sinon un titre mineur) pour SmackDown (`MakeSecondMitb`, au 1er
  `sub_826EAEB0` de la carte du booker PPV 0x8203EB44). Le 2e détenteur n'existe que dans `universe_stats.txt`
  (« mitb / mitbbrand / mitbclear » : `BriefcaseHolders`). Tout ce que le jeu fait avec SON détenteur (U+51004) marche
  pour les deux : tests « est-il le détenteur ? » (`sub_826CC718` selon l'adresse de retour : 0x826C0BE8 r29,
  0x82DEA6B4 r30, 0x826DB618 [r28+8], 0x826E6278 r31, 0x826D7A94 [r31+8]) ; proposition d'encaissement
  (`sub_82554460`) demandée pour l'autre en le mettant dans U+51004. Choix de qui encaisse : un NON au premier remplace
  la question par celle du second (`sub_825572C8`, état 2 de MATCH CARDS, réponse `sub_8288EEF8` : 1 = OUI, 0 = NON) ;
  deux NON remettent le premier. Mallette bleue pour SmackDown : Mods sert la copie bleue de SOBJ 2557 (et des scènes
  MitB) quand `Wwe12MitbBlue()` le dit ; le match d'encaissement charge « /SOBJ/2557 » directement. Pas d'entrée avec
  la mallette (WWE '12 n'en a pas ; celles de 2K18+ ne sont pas lisibles par nos outils).
- **Blessures** (UNIVERSE OPTIONS > BLESSURES, `wwe12_universe_injuries`) : refus de `sub_826CEA88(vue, id, 1)`. Gardé
  sans preuve en jeu : le jeu ne blesse que dans les matchs JOUÉS (`sub_826C55E0` sort si simulé) ou par une histoire.
  WWE '12 n'a pas d'autre « fin de carrière ».
- **Photo des arènes ajoutées** dans SHOW EDIT (crochet `sub_82586428`, nom donné par `Wwe12ArenaPictureName` de Mods) :
  codée, pas testée (il faut une arène de mod installée).
- **Plus de news** (`wwe12_universe_more_news`, idées et textes de Jay) : encaissement réussi / raté, séries de 5, 10, 15
  victoires et de 5 défaites (« res » par match), mallette gardée plus de 3 mois, Double Gold (titres qui ont déjà
  changé de mains seulement), règnes de 10 / 25 / 52 semaines, Fighting Champion (6 et 10 défenses), nouvelles médicales,
  match #1 contender (à 2 ou 3) et son vainqueur, adversaire ou partenaire mystère (« ??? »). Séries et Double Gold vus dans le
  journal ; #1 contender, mystère et fonds testés le 2026-11-13 (résultats : fond « grande victoire » newsBG_04). Notre news : type 5, +14 = 0x53, +15 le genre, +10 l'argument
  (titres, nombre), +2 / +4 d'autres catcheurs ; textes composés au dessin. Le jeu vide NEWS à chaque show.
- **Fiche de carte** (104 octets, journal `wwe12_universe_card_probe`) : +0 type, +1 titre (FF aucun), +2 places,
  +3 état, +6 en-tête (1-8 MATCH #n, 9 MAIN EVENT, 10 #1 CONTENDER'S MATCH ; +7 n'est pas l'en-tête) ; places à +16 + 12 × p : +0 catcheur (u16), +3 camp,
  +6 = 1 caché (« ??? »).
- UNIVERSE OPTIONS : 5 lignes avec RETOUR (à 4 lignes le jeu dispose la boîte en 2 colonnes qui se chevauchent).
- Accents des news du draft corrigés (UTF-8 relu en Latin-1 par nos scripts : toujours écrire les textes en \x).

**1.3 (publiée)** : les CAW comptés dans les effectifs (12eb321, avec Gameplay) ; jukebox sans musique du jeu dessous.

**1.2 (publiée le 2026-11-10)** :
- Un catcheur ajouté garde sa marque après un redémarrage, un match et une remise à zéro de l'Univers. La part de Mods
  ne recopie plus la marque du pack. Chez nous, RestoreBrands saute les catcheurs ajoutés (`Wwe12AddedSuperstar`).
- Les news nomment un catcheur ajouté par son propre nom (crochet `sub_82559100`, `wwe12_universe_news_added_names`) :
  le jeu avait des textes fixes pour 12 numéros (115, 131, 135, 165, 182, 261, 272, 278, 330, 331, 338, 340).
- Journal des étapes (`wwe12_universe_flow_log`) : lignes « step id N made » de la fabrique `sub_823DCC38`. Ordre
  après un match joué : 19, 27, 22, 15, 17, « result: », 18, 28, 0. Testé : comportement inchangé.

**1.3 (publiée, détails)** :
- Les CAW comptent dans l'effectif des émissions, comme la TU2 : `wwe12_tu_caw_roster`, chez Gameplay
  (`wwe12_title_update.cpp`). Chez nous, le recomptage d'EDIT BRAND n'exclut plus les CAW, et le compte du départ d'une
  émission (`sub_826D0598` appelé depuis 0x826D3C84) reçoit r5 = 1 : il compte alors depuis le numéro 0 et non plus 100.
  Commit 12eb321.
- Jukebox, testé par l'utilisateur le 2026-11-11 (e587ded, 51e1b5f ; nettoyage 0370c86) : plus de musique du jeu
  sous un thème. Le menu principal (et chaque retour après un écran de chargement) remet [M+32] = 1 et la mise à jour
  relance la piste 0. Tant qu'un thème joue, la garde coupe la piste 0 ou 1 dès qu'elle démarre. Avec aucun thème en
  cours, un écran qui lance la musique (`sub_821D6368`) rend la main au jukebox.

**Fait et testé en jeu** (1.0 et 1.1, poussé) :
- EDIT UNIVERSE (menu en pages) : EDIT SUPERSTARS (marques, tenues), EDIT TITLES (VACANT titre par titre), EDIT
  CALENDAR, MATCHES PER SHOW, UNIVERSE OPTIONS, RESET UNIVERSE (marques et shows d'origine remis) : §11-§13, §16, §27,
  §29, §37.
- SCHEDULE façon 2K14 (Y EDIT DAY : ajouter, déplacer, matchs, retirer ; jours vides ; logos) : §31, §34 ; SHOW EDIT >
  Y MATCHES : §34.
- Cartes : choix du vainqueur à X SIMULATE, SAVE sur un match modifié : §17, §32 ; matchs par show (plantage 5/5 de la
  1.0.0 corrigé) : §29, §39.
- Classements complets et modifiables : §18, §19 ; fiche du Superstar façon 2K14 et STATISTICS (Y dans RANKINGS) :
  §22, §26, §29, §30 ; Money in the Bank noté : §28 ; shows de moins de 15 catcheurs : §20.
- Réglages 1.0 : défenses de titre en weekly (§35), qualifications MITB / Elimination Chamber + news (§36, §36 bis).
- 1.1 (§40) : jukebox arrêté à chaque écran de chargement (NEXT MATCH) ; image du PPV dans les news de qualification ;
  alliés / rivaux vides pour les catcheurs ajoutés (`Wwe12UniverseForgetRelations`, appelée par Mods à l'écran de
  sélection et par nous à l'entrée de l'Univers, une fois par ajouté et par mod).

**PPV à une seule marque** : validé en jeu le 2026-12-14 (Hell in a Cell organisé par RAW : 4 matchs, que des RAW) ;
voir la section « 2.0 : idées de Kaiko » en fin de fichier.

**Abandonné / retiré** : enchaînement automatique après un match (§33, archivé) ; qualifications du Royal Rumble ;
« MOVE » (changer l'ordre des matchs) : malentendu, le joueur voulait des catcheurs animés dans les écrans de choix et
VS (pas l'Univers, « à voir » pour l'utilisateur).

**Reste pour 1.3 / 1.4** (décision de l'utilisateur du 2026-11-07, puis du 2026-11-08 : Univers en 1.4) : deux
mallettes Money in the Bank
(§38, réglage 1 ou 2) ; couper blessures / fins de carrière ; classement des titres par équipe ; rivalités menées au
PPV ; rivalité inter-marques sans match ; titres de SmackDown dans EDIT SUPERSTAR (si c'est le jeu d'origine) ; photo
propre des arènes ajoutées (§41) ; ajout de logos / matchup screens (§41) ; surprises du Royal Rumble ; idées de joueurs
restantes (`docs/suggestions_joueurs.md`).

**Réglages** : `wwe12_universe_edit`, `wwe12_universe_min_roster`, `wwe12_universe_title_defenses`,
`wwe12_universe_qualifiers`, `wwe12_universe_news_ppv_picture`, `wwe12_universe_added_relations`,
`wwe12_universe_news_added_names`, `wwe12_universe_flow_log`, `wwe12_universe_added_arenas`,
`wwe12_universe_draft_news`, `wwe12_universe_probe` (sonde, coupée) ; jukebox : `wwe12_jukebox_stop_on_load`,
`wwe12_jukebox_keep_theme`, `wwe12_jukebox_log_screens`. Fichiers à côté de la sauvegarde : `universe_shows.txt`, `universe_attires.txt`,
`universe_contenders.txt`, `universe_stats.txt` (+ `_before_reset`), `universe_reset_hint.txt` ; `relations_cleared.txt`
(Mods).

**Pièges durables** : un crochet par fonction (une 2e définition casse le lien) ; un « return n » partagé n'a pas
toujours un objet en r3 (vérifier la vtable) ; la liste des news est vidée par le jeu après le 1er match d'un show ;
le jeu ne dessine pas le type de news 6 ni une news sans catcheur ; la table des relations est à la vue +12 (pas +4) ;
tester sur une COPIE de la sauvegarde, dans le seul dossier de test `Documents\wwe12_test`
(`lancer_test_effectif.bat`, `lancer_test_univers.bat`, `lancer_test_jukebox.bat`).

**Marques (page ROSTERS du launcher, 2026-11-10)** : fiche du catcheur = [0x8317FA08] + index × 286, avec
index = u16 [0x8307B5E0 + numéro × 2], soit numéro − 50, sur 323 fiches (`sub_82683878`). Le numéro est écrit dans la
fiche, en u16 big-endian à +0x28 : ne jamais le lire sur le seul octet +41. +24..+27 = marque, mais l'Univers lit et
écrit SEULEMENT +27 (`sub_826CEC60`, `sub_826D3DC0`, transferts `sub_8258A830` / `sub_8258B5F0`, et le résultat de
match `sub_826CEF28`, qui met le vainqueur du Royal Rumble hors RAW / SmackDown dans la plus petite des deux). +24..+26 servent aux
autres modes. Valeurs : 0 RAW, 1 SmackDown, 2 NXT, 3 Diva, 4 LEGENDS, 5 WCW, 6 FREE AGENT, 7-12 vides
à créer dans EDIT BRAND (table des marques à U + 0xC348, voir `etude_3e_marque_et_arenes_story_2_0.md` § 2.6). Effectif d'une émission = catcheurs dont la marque +27 est cochée dans la fiche d'émission
(U + 27360 + k × 984, +929 + marque, `sub_826CC0B8`) : il n'y a pas d'autre copie de la marque.

## Sommaire

- 1. En bref
- 2. Les données (`.pac`)
  - 2.1 Format des archives (sûr)
  - 2.2 `pac/wuniData.pac` (546 Ko) : le cœur du mode Univers
  - 2.3 Cinématiques : `pac/evt/` et `pac/evtdsc/` (sûr pour le rangement, probable pour le rôle)
  - 2.4 Textes : `pac/string.pac` (sûr)
- 3. La sauvegarde et la mémoire
  - 3.1 Où est l'état de la partie (sûr)
  - 3.2 Dans le bloc Univers (probable)
  - 3.3 Champions, fiches Univers et format du fichier (2026-10-18, sûr)
- 4. Le code : qui fait quoi
  - 4.1 Les grandes fonctions repérées
  - 4.2 Le déroulement, tel qu'on le voit dans `univers.log`
- 5. Ce qu'on ne sait pas encore (à faire avant de modifier) (archivé)
- 6. Ce que ça veut dire pour la suite (étapes 1 à 4) (archivé)
- 7. Ce que fait WWE '13 (étudié le 2026-10-18, pour s'en inspirer) (archivé)
- 8. Tests en jeu (2026-10-18, sauvegarde de l'utilisateur mise de côté puis remise) (archivé)
- 9. Comment le jeu crée l'Univers (test « sauvegarde neuve », 2026-10-20) (archivé)
- 10. Remise à zéro : ça marche (2026-10-20) (archivé)
- 11. EDIT UNIVERSE > RESET UNIVERSE dans le jeu (2026-10-20, testé en jeu)
- 12. VACANT titre par titre, comme SvR 2011 (2026-10-20, testé en jeu en FR)
- 13. MODIFIER L'UNIVERS façon WWE '13, avec les vrais menus du jeu (2026-10-20, testé en jeu)
- 14. Idées suivantes (suggestions de joueurs, 2026-10-20) (archivé)
- 15. Tenue de chaque Superstar dans l'Univers (2026-10-21, testé en jeu)
- 16. Remise à zéro enregistrée tout de suite (2026-10-21, testé en jeu)
- 17. SAVE sur un match modifié de la carte, comme WWE '13 (2026-10-21, testé en jeu)
- 18. Classement complet pour tous les titres (2026-10-21, testé en jeu)
- 19. Classements changés à la main, comme WWE '13 (2026-10-21, testé en jeu)
- 20. Émissions de moins de 15 catcheurs (2026-10-27, testé en jeu sur une copie)
- 21. Idées venues de WWE 2K14 (captures de l'utilisateur, 2026-10-27) : ce qu'on sait (archivé)
- 22. Fiche du Superstar façon 2K14 : ce qui est fait (2026-10-27)
- 23. Pages ASPIRANT et STATISTIQUES sur la fiche, avec RB / LB (2026-10-27, testé sur la copie) (archivé)
- 24. Page STATISTIQUES en tableau, comme 2K14 (2026-10-27, testé sur la copie) (archivé)
- 25. Résultats des matchs notés pour les statistiques (2026-10-27, compilé, pas encore vu en jeu) (archivé)
- 26. Pages de la fiche façon 2K14, version finale (2026-10-27, vue en jeu par l'utilisateur)
- 27. Émissions d'origine remises à la remise à zéro (2026-10-27)
- 28. Money in the Bank noté (2026-10-27)
- 29. Façon 2K14 : stats générales, calendrier, matchs par show, menu EDIT UNIVERSE (2026-10-27)
- 30. Ceintures dans les statistiques générales (2026-10-27, testé seul à la télécommande)
- 31. SCHEDULE dessine les shows déplacés (2026-10-27, testé seul à la télécommande)
- 32. Choisir le vainqueur (X SIMULATE, comme les 2K récents) et SAVE corrigé (2026-10-27, testé par l'utilisateur)
- 33. Enchaînement automatique après un match : étude (2026-10-27, pas encore de correctif) (archivé)
- 34. SCHEDULE géré comme le PLANNING de 2K14 (2026-10-27, testé par l'utilisateur et à la télécommande)
- 35. Défenses de titre en weekly (1.0, 2026-10-27, testé sur la copie)
- 36. Matchs de qualification Money in the Bank / Elimination Chamber + news (1.0, 2026-10-27)
  - 36 bis. Elimination Chamber, news (suite, 2026-10-27, vu par l'utilisateur)
- 37. UNIVERSE OPTIONS dans EDIT UNIVERSE (1.0, 2026-11-01, vu par l'utilisateur)
- 38. Plan 1.1 : deux mallettes Money in the Bank (demande de l'utilisateur, 2026-11-01)
- 39. Plantage 1.0.0 « 5 matchs RAW + 5 SmackDown » corrigé (2026-11-03, testé sur la copie, candidat 1.0.1) (archivé)
- 40. 1.1 : jukebox, news des PPV, relations des catcheurs ajoutés (2026-11-05, vus par l'utilisateur)
- 41. Arènes ajoutées, logos et matchup screens dans SHOW EDIT (étude puis arènes faites, 2026-11-06)
- 42. Matchs par show : contenders en double et cartes incomplètes (1.1, 2026-11-06)
- 43. News du draft (1.1, 2026-11-06)

---

## 1. En bref

| Quoi | Où c'est | Données ou code ? |
|---|---|---|
| Calendrier, émissions (RAW, SmackDown, Superstars, PPV), mois | code + textes de `string.pac` | règles dans le **code**, noms dans les **données** |
| Modèles de matchs (qui affronte qui, types de matchs) | `pac/wuniData.pac`, table **MTDT** | **données** |
| Scénarios / rivalités scriptées (« StoryTemplate ») | `pac/wuniData.pac`, table **STYT** (136 scénarios) | **données** (le choix se fait dans le code) |
| Table **WCID** (4 listes, 261 fiches) | `pac/wuniData.pac` | **données**, rôle **à vérifier** |
| Place des ceintures sur chaque catcheur | `pac/wuniData.pac`, table **BLTS** | **données** |
| Cinématiques (scènes jouées) | `pac/evt/Season*.pac`, `RSC*.pac`, `Winning*.pac`, `Nyujyo*.pac` (entrées) + `evtdsc/` | **données** ; le **choix** est dans le **code** |
| Textes des actualités (NEWS) | `pac/string.pac`, ids 27059 à 27098 | **données** ; **quand** et **pour qui** : **code** |
| Roster, titres, rivalités, alliances, cartes générées, classements **de la partie en cours** | sauvegarde `SaveData.Dat`, bloc Univers en mémoire à `*(0x8317FA08) + 0x3F394` | état de la partie (ni .pac ni code) |
| Classements, choix des matchs, Draft, Money in the Bank, Royal Rumble, blessures, turns | code, module Univers `0x826BA000`–`0x826F5000` (~1 170 fonctions, ~230 Ko) | **code** |

En une phrase : **les « ingrédients » sont dans les données** (`wuniData.pac` : modèles de matchs et de
scénarios ; `string.pac` : textes ; `evt/*.pac` : scènes), **la « recette » est dans le code** (qui
affronte qui, quel scénario démarre, quelle scène joue, quelle actualité est écrite), et **le résultat
est dans la sauvegarde**.

---

## 2. Les données (`.pac`)

### 2.1 Format des archives (sûr)

Toutes les `.pac` utiles sont des **EPAC** de Yuke's :

- `+0x000` « EPAC » ; à `+0x800` un répertoire d'entrées de 12 octets
  `{nom 4 lettres, début (en secteurs de 0x800 après 0x4000), taille (en unités de 0x100)}`.
  La première entrée est le nom du groupe (ex. `WWEU`), les suivantes les sections.
- Chaque section est un **PACH** : `"PACH", nombre N, puis N × {id, offset, taille}` (u32
  little-endian), les données suivent (offset compté depuis la fin de la table).
- Les blocs peuvent être compressés en **BPE** (`tools/yukes_bpe.py` sait les ouvrir).
- Les données sont en **little-endian** (le jeu les retourne au chargement).

Les scripts de lecture écrits pour cette cartographie (lecture EPAC/PACH, recherche de références dans
l'exe, désassemblage depuis le code généré) sont restés dans le dossier temporaire de la conversation.
On pourra les ajouter à `tools/` à l'étape 1.

### 2.2 `pac/wuniData.pac` (546 Ko) : le cœur du mode Univers

Groupe `WWEU`, chargé par le jeu sous les noms `/WWEU/MTDT`, `/WWEU/STYT`, `/WWEU/WCID`, `/WWEU/BLTS`
(chaînes à 0x8203E813…, une petite classe de chargement par table, vtables vers 0x8203E7D8–0x8203E904).

| Section | Contenu (taille de fiche) | Ce que c'est |
|---|---|---|
| **MTDT** (17 tables « WMT ») | fiches de **508 octets** ; tables 0–12 : 3 fiches chacune ; 13 : 32 ; 14 : 12 ; 15 : 2 ; **16 : 465** | **Modèles de matchs**. Chaque fiche : n° de fiche, type, nombre de participants, places (`0x18 0x00`, `0x18 0x01`…) et règles. La table 16 (465 fiches) est probablement la réserve des matchs d'émission ordinaires ; les 13 petites tables de 3 fiches correspondent sans doute aux **PPV** (12 noms de PPV dans `string.pac` ; à vérifier). |
| **STYT** (« WST », 1 bloc de 197 Ko) | **136 scénarios** (~1 452 octets chacun) | **Scénarios** (« StoryTemplate ») : déclencheur et rôles **CastA à CastF** (le jeu imprime `StoryNo,Trigger,CastA,CastB,CastC,CastD,CastE,CastF`). Contient la suite d'« actes » (scènes) du scénario (probable). |
| **WCID** (4 tables « WCI ») | **564 octets** par fiche : 40 + 55 + 52 + 114 = **261 fiches**, plus un petit bloc « WUE » (52 octets) | **À vérifier.** Valeurs du type 100 (« dddd ») et quelques nombres qui ressemblent à des drapeaux. Hypothèse : réglages des scènes/situations par catégorie. Le chargeur de WCID est voisin du message `StEliminateData file size is over.` |
| **BLTS** (1 PACH de 296 textes) | id = n° du catcheur ; texte `x,y,z,échelle…` | **Position, rotation et échelle de la ceinture de champion** sur chaque catcheur (cinématiques, entrées). |

### 2.3 Cinématiques : `pac/evt/` et `pac/evtdsc/` (sûr pour le rangement, probable pour le rôle)

Chaque archive contient des scènes **numérotées** :

| Archives | Numéros | Rôle (probable) |
|---|---|---|
| `Nyujyo0`–`NyujyoA.pac` (« nyūjō » = entrée en japonais) | 100–1412 | entrées / arrivées |
| `Season0`–`Season6.pac` | 1010–1140, 3500–3840… | scènes de **scénario** Univers (agressions en coulisses, promos…) |
| `RSC0`–`RSC3.pac` | 4000–4068 | autres scènes Univers (sigle inconnu) |
| `Winning0`–`WinningA.pac` | 6100–6342 | scènes **d'après-match / de victoire** |
| `evtdata.pac` (« CSDT ») | groupes `U/E/I/F/G/S` × `000/001/002/006` | données des scènes par **langue** (U = anglais US, E, I, F, G = allemand, S = espagnol) |
| `evtmot.pac`, `evtobj.pac` (531 objets), `evtmov.pac` (vidéos `M000`…) | | mouvements, accessoires, vidéos des scènes |
| `evtdsc/evtdsc0-2.pac` (« DSC0/1/2 », entrées `R000`, `L010`…, `M000`…) | | **descripteurs** des scènes (caméra, déroulé ; à vérifier) |
| `wunimot.pac` (18 Ko, groupe `UNIV` vide) | | presque vide |

Le jeu construit aussi des noms `UNVS/%1d%03d` et `UNVS/%04d` (numéro de scène sur 4 chiffres).

### 2.4 Textes : `pac/string.pac` (sûr)

Tables de textes zlib (voir CLAUDE.md, menu). Ce qui concerne l'Univers (anglais, table `0000ED34`) :

- **Actualités (NEWS)** 27059–27098, un titre et un texte à `%s` :
  New Alliance / New Rivalry / New Team / New Stable / New Champion! / Fan Favorite (face) / Why %s Why?
  (heel) / Rankings / Upset Victory / Royal Rumble Winner / Mr. Money in the Bank! / Bitter Rivals /
  Strong Alliance / Serious Injury / Surprising Return! / Complete Recovery!
  → **il n'existe que ces ~20 modèles** ; on peut changer les textes par le dossier `mods`, mais
  **ajouter un nouveau type d'actualité** (ex. « X s'est qualifié pour le Money in the Bank ») demande
  de toucher au code.
- **Cartes** : MATCH #1–#8, MAIN EVENT, #1 CONTENDER'S MATCH, GRUDGE MATCH, SMACKDOWN VS. RAW, WWE
  DRAFT MATCH… et 4 `RESERVE_03`–`RESERVE_06` vides (places libres pour de nouveaux en-têtes !).
- **Calendrier** : mois, jours, émissions RAW (lundi), SUPERSTARS, SMACKDOWN (vendredi), PPV
  (dimanche) ; les 12 PPV (Royal Rumble → TLC, WrestleMania XXVII).
- **Titres** (7 suivis par l'Univers) : WWE, United States, Women's, World Heavyweight,
  Intercontinental, Divas, Unified Tag Team (+ ECW, WCW, Hardcore, Cruiserweight non suivis).
- Types de matchs 27400+ ; messages (simulation, cash-in du Money in the Bank, formation d'équipe…).

Note : « GetNews », « NewsTicker » dans l'exe concernent les **services en ligne de THQ**, pas l'Univers.

---

## 3. La sauvegarde et la mémoire

### 3.1 Où est l'état de la partie (sûr)

- Toute la sauvegarde est en mémoire à l'adresse contenue dans **`0x8317FA08`**.
- Petites fonctions d'accès (toutes près de 0x82683xxx) :

| Fonction | Renvoie | Contenu |
|---|---|---|
| `sub_82683850` | base | début de la sauvegarde |
| `sub_82684910(id)` | base + id × **286** (catcheurs du jeu), sinon zone des CAW (index × **1 832** à base + 0x1B9CC) | **fiche d'un catcheur** (nom, etc.) |
| `sub_82683898` | base + 0x168DC | ? |
| `sub_82683CD8` / `sub_826838F0` | base + 0x3BAC8 / 0x3BB4C | ? |
| `sub_82683CC0` / `sub_82683908` | base + 0x3F36C / 0x3F388 | ? (juste avant l'Univers) |
| **`sub_82683A30`** | **base + 0x3F394** | **bloc Univers** |

- Sur le disque : `Documents\wwe12\B13EBABEBABEBABE\54510890\00000001\SaveData.dat\SaveData.Dat`
  (5,7 Mo, **non chiffré**, noms des catcheurs lisibles, fiches de 286 octets). La correspondance
  exacte entre une adresse en mémoire et une position dans le fichier reste à vérifier (décalage
  d'en-tête).

### 3.2 Dans le bloc Univers (probable)

`sub_826CDC48` fabrique un petit objet de 428 octets qui « range » le bloc Univers (U = base + 0x3F394) :
un pointeur vers U + 20160, puis des listes `{début, nombre, capacité = 8}` à U + 27360 + k × 984.
**Probable** : ce sont les **cartes pré-générées**, une liste de 8 matchs (MATCH #1–#8) par émission,
984 octets par émission (123 par match). Les classements, les champions, les relations
(rivaux/alliés), les équipes et les scénarios en cours sont aussi dans ce bloc (**offsets à trouver**).

### 3.3 Champions, fiches Univers et format du fichier (2026-10-18, sûr)

**Format de `SaveData.Dat`** : en-tête de 28 octets (7 u32 gros-boutistes)
`{0x4F490, 0x5EE90, 0x38, 0x13, 9, 2, total}`, puis **trois blocs de mémoire copiés tels quels** :

| Bloc | Adresse en mémoire | Taille | Position dans le fichier |
|---|---|---|---|
| 1 : catcheurs, **Univers**… | `0x8317FA14` (`*0x8317FA08`) | 0x4F490 | 28 |
| 2 : réglages du jeu, **titres**… | `0x831CEEA8` (`sub_82684BE8`) | 0x5EE90 | 28 + 0x4F490 |
| 3 | `0x8317F9D0` | 0x38 | 28 + 0x4F490 + 0x5EE90 |

Le dernier mot de l'en-tête est la **somme simple des octets** des trois blocs (0xAE358 octets ;
vérifié sur la sauvegarde de l'utilisateur). Il faut la recalculer après chaque modification. Le reste
du fichier (au-delà de 28 + 0xAE358) n'entre pas dans cette somme.

**Champions** : ils ne sont pas dans le bloc Univers. Il y a deux tables de 23 titres × 2 places
(u16 = n° de catcheur dans le jeu ; **512 = personne, donc ceinture vacante**) :

- hors Univers : bloc 2 + 0x57604 (`0x832264AC`) ;
- **Univers** : bloc 2 + 0x57660 (`0x83226508`), utilisée quand `*0x8324E51C == 1` (drapeau « en
  mode Univers », `sub_82A39ED8` l'écrit et `sub_82A39EE8` le lit).
- Lire : `sub_82A39FC8(titre, place, …)`. **Écrire : `sub_82A3A060(titre, catcheur, place)`** (la
  fonction du jeu elle-même). Remettre les champions par défaut : `sub_82A39E08(titre)` (un titre) ou
  `sub_82A39D98` (tous), à partir d'une table de champions par défaut à `0x8324E3A8` (fiches de
  16 octets).
- Dans la sauvegarde de l'utilisateur, les deux tables sont presque identiques : 1 = Del Rio,
  2 = Orton, 5 = Ezekiel Jackson, 6 = Ziggler, 8 = Layla, 12 = Kelly Kelly, 13 = Otunga & McGillicutty,
  et aussi Hawk & Animal, Ax & Smash, Undertaker, Triple H… (titres des légendes). Le nom de chaque
  numéro de titre reste à confirmer en jeu.
- **Aspirants n° 1** : même format dans le bloc Univers à U + 0xC750 (`sub_826D5088`).
- Points de classement (`sub_826CE180`) : 1000 pour le champion, 999 pour l'aspirant n° 1, sinon la
  fiche Univers du catcheur.

**Numéros de catcheurs** : le jeu utilise des numéros 0–372 (0–49 = catcheurs créés). La table
`0x8307B5E0` (u16[373]) donne la fiche de sauvegarde (base + n × 286, nom court à +178).

**Fiches Univers** : une fiche de **112 octets par catcheur** au début du bloc Univers
(U + index × 112, index = `sub_826D3320(n°)`), environ 180 fiches jusqu'à U + 20160. Viennent ensuite
d'autres données, puis les cartes (U + 27360…). Le bloc Univers s'arrête à la fin du bloc 1
(U + 0x100FC).

**Qui est suivi** : catcheurs créés (n° 0–49, fiche = n°) et **80 superstars** dont la liste est à
`0x83073BA0` (u16[80], fiche = 100 + position) ; les autres ne sont pas suivis (« This Superstar is not
tracked in Universe Mode »).

**Contenu d'une fiche de 112 octets** (lue dans la sauvegarde de l'utilisateur) :

| Octets | Contenu |
|---|---|
| +0 à +45 | 23 × u16 : **points cette semaine** pour chaque titre (0 = pas dans ce classement) |
| +46 à +91 | 23 × u16 : **points la semaine dernière** (écran THIS WEEK / LAST WEEK) |
| +92, +96 | 2 × u32, à 0 partout (même pour The Miz qui a combattu) |
| +100 | u16, 512 = personne (partenaire / allié ? à vérifier) |
| +102 à +111 | octets : +102 variation (ex. −5), +103 = 13 par défaut, +104… |

→ **Le jeu ne garde ni victoires ni défaites** : le « suivi des stats » façon WWE '13 devra être noté
par notre propre code (après chaque match) dans un fichier à nous.

**Vider l'Univers : `sub_826D5938(U)`** (sûr). C'est l'initialisation du bloc Univers, appelée au
démarrage (`sub_82F6DC70`) et à la création de la structure de sauvegarde (`sub_8258FAF0`). Elle remet
les 180 fiches à zéro (points 0, +100 = 512, +103 = 13), la zone U + 20160 à 512, les cartes
(`sub_826D5228` sur U + 27360 + k × 984, 10 + 13 émissions), les aspirants et d'autres listes à
512/0, et garde seulement les bits 0x60 de l'octet U + 0xDE07 (réglages ?), U + 0xDE08 = 50.
**Hypothèse forte** : un Univers dans cet état est recréé par le jeu au prochain passage dans le mode
Univers (texte « BEING CREATED... »). À confirmer en jeu. La remise à zéro = appeler cette fonction,
remettre les champions Univers par défaut (table `0x8324E3A8`), puis laisser le jeu enregistrer.

---

## 4. Le code : qui fait quoi

Le module Univers occupe **0x826BA000 à ~0x826F5000** (ses textes de débogage sont rangés dans le même
ordre, de 0x8203D598 à 0x8203EB00). Yuke's y a laissé des `printf` de débogage, tous imprimés par
**`sub_826D4228`** (que `wwe12_game_log` recopie dans le journal).

### 4.1 Les grandes fonctions repérées

| Fonction | Rôle | Indice | Certitude |
|---|---|---|---|
| `sub_826C8690` (2,3 Ko) | **Avancer le calendrier / mettre à jour l'Univers** : appelle la génération des cartes, le Rumble, etc. | appelée par `826C9050`, `826C9128`, `826C95E0` | probable |
| `sub_826E3FF8` → `sub_826E3920` | **Génère la carte d'une émission** (match par match) | appelée par 826C8690 | probable |
| `sub_826E3310` | calcule **rang et « rate »** de chaque participant (`rank = %2d, rate = %f`) | appelée par 826E3920 | sûr (texte) |
| `sub_826E3738` | imprime la carte : `n: NOM: pts[rang], pts[rang], pts[rang]` | appelée par 826E3920 | sûr (texte) |
| `sub_826D4958(this, sortie, i)` | lit le **i-ème participant** d'un match (id sur 16 bits, 512 = vide) | | probable |
| `sub_826C9018` | **mise à jour des scénarios** : `826C83D8` (démarrer) puis `826C6328` (annuler) | appelée depuis les menus 0x82546700, 0x8255EC88 | probable |
| `sub_826E9338` | **choisit un scénario** parmi les 136 (`StoryTemplate,None` si aucun) | appelée par 826C83D8 | sûr (texte) |
| `sub_826E8228` | liste les scénarios possibles (`StoryTemplateList`, `StoryNo,Trigger,CastA…F`) | | sûr |
| `sub_826E8010` | **démarre** un scénario (`Story Start,StoryNo=%3d`) | | sûr |
| `sub_826E8F60` | **annule** un scénario (`Story Cancel,[%d]`) | | sûr |
| `sub_826E86D0` / `sub_826E7630` | distribue les **rôles** du scénario (`StoryCast Error`) | | probable |
| `sub_826E9ED8` / `sub_826E9C40` | **déroulé d'un scénario** : saut d'acte en acte (`JumpActWarp`) | | probable |
| `sub_826DF6D8` (3 Ko) | **lance une cinématique** au bon moment (`Timing[%d][%2d]:CutScene Start`) | | sûr (texte) |
| `sub_826DF400` → `sub_826DDFF0` → `sub_826ECE78` | choisit **la scène** : `Act=%4d,Sub=%2d,Track%2d` (Act = n° de scène sur 4 chiffres, voir §2.3) | | probable |
| `sub_826C3258` → `sub_826C3090` | **après un match** : Draft (`826C0910`), changements d'attributs / momentum (`826BF2D8`), etc. | appelée par 0x828AD3A0 (fin de match) | probable |
| `sub_826C0910` | **Draft** (`Draft Event Success` / `Cancel`) | | sûr |
| `sub_826CD010(jour)` | « y a-t-il un Draft ce jour-là ? » | | sûr (sonde) |
| `sub_826F1028` | **Money in the Bank** : nombre d'entrants par marque (`MIB Entry:RAW = %d, Smack = %d`) | | sûr (texte) |
| `sub_826CCA20`, `sub_826D22C8`, `sub_826C8520` | **Royal Rumble** : enregistre le résultat (`SetRoyalRumbleResult() Failed`) | 826C8520 appelée par les écrans de fin de match | sûr (texte) |
| `sub_826BE3C0` | réglage « RP » par catcheur (`RP Setup,Status,RosterID,No`, `RP Setup,Disable`) : RP = probablement les points de **relation/rivalité** | | à vérifier |
| `sub_826BF2D8` | `Change Attribute.`, `%s,Momentum,%d,OverAll,%d,%d` (momentum, note globale) | | sûr |
| `sub_826C8120` | retire des matchs des CAW désactivés (`Include disable CAS`, `Match No = %d.Delete`) | | sûr |
| `sub_826C93A0` / `sub_826C98B0` | **intervention** d'un joueur dans un match IA (`PlayableIF…`) | | probable |
| `sub_826BAC88` | **commentateur invité** qui s'en va (`Guest Commentator Get Out`) | | sûr |
| `sub_826EC280`, `826EC4C8`, `826EC678`, `826ED578`, `826EC0A8` | **chargent** MTDT, STYT, WCID, BLTS et `BATL/SAVE` | méthodes virtuelles | sûr |
| `sub_826D4228` | imprime les messages de débogage du module | 46 appels | sûr |

Une table de mots-clés à 0x83073C40 (`C, Win, Los, Ally, Enem, ID, Play, RTop, RTag, RMid, RDiv, STop,
STag, SMid, SDiv, RRW, Btm, P)A, P)E, P)SF, P)DF, M`) sert sans doute à **décrire les rôles** des
scénarios et des scènes : gagnant/perdant, allié/ennemi, joueur, haut de carte/équipe/milieu/Divas de
RAW (R…) ou de SmackDown (S…), Royal Rumble… (**probable**).

### 4.2 Le déroulement, tel qu'on le voit dans `univers.log`

```
Entrée dans l'Univers
  └─ scénarios : StoryTemplate,None (aucun scénario possible ce jour-là)
  └─ génération d'UN MOIS DE CARTES d'un coup (≈ 3 s) :
        pour chaque jour d'émission (0, 3, 4, 7, 10, 11, … 27) :
            test « Draft ce jour-là ? » (sub_826CD010)
            pour chaque match : rang + rate de chaque participant, puis la carte
              « 1: JOHN CENA: 901[ 2], 1[26], 400[-1] »
Après chaque match joué ou simulé
  └─ résultat (Rumble, MITB, titres), Draft, attributs/momentum, relations
  └─ actualités (NEWS) d'après les modèles de string.pac
Avant/après un match
  └─ cinématique choisie par le scénario en cours (Act/Sub/Track) → scène des archives evt
```

Chaque ligne de carte donne 3 couples **points[rang]** (rang −1 = non classé). Ce sont probablement les
classements de division (solo, équipe…). Les catcheurs à `0[0]` partout sont ceux d'une émission
secondaire (ex. Superstars) ou des CAW. **À vérifier.**

Remarque : le « rate » s'affiche `?` dans le journal (nombre à virgule mal recopié par la sonde) ; à
corriger quand on reprendra la sonde.

---

## 5. Ce qu'on ne sait pas encore (à faire avant de modifier)

→ partie déplacée dans `docs/archives/univers_anciennes_parties.md` (2026-11-06).

## 6. Ce que ça veut dire pour la suite (étapes 1 à 4)

→ partie déplacée dans `docs/archives/univers_anciennes_parties.md` (2026-11-06).

## 7. Ce que fait WWE '13 (étudié le 2026-10-18, pour s'en inspirer) (archivé)

Déplacé le 2026-11-12 dans `docs/archives/univers_anciennes_parties_2026-11-12.md`.

## 8. Tests en jeu (2026-10-18, sauvegarde de l'utilisateur mise de côté puis remise)

→ partie déplacée dans `docs/archives/univers_anciennes_parties.md` (2026-11-06).

## 9. Comment le jeu crée l'Univers (test « sauvegarde neuve », 2026-10-20) (archivé)

Déplacé le 2026-11-12 dans `docs/archives/univers_anciennes_parties_2026-11-12.md`.

## 10. Remise à zéro : ça marche (2026-10-20) (archivé)

Déplacé le 2026-11-12 dans `docs/archives/univers_anciennes_parties_2026-11-12.md`.

## 11. EDIT UNIVERSE > RESET UNIVERSE dans le jeu (2026-10-20, testé en jeu)

`wwe12_universe.cpp`, cvar `wwe12_universe_edit` (off par défaut pour l'instant ;
`tools/dev/lancer_test_univers.bat` l'allume). Dans le menu de l'Univers, EDIT SUPERSTAR s'appelle
EDIT UNIVERSE (FR « UNIVERS », DE « WELT », ES « UNIVERSO », IT « UNIVERSE »). Le choisir ouvre la boîte
Oui/Non du jeu « Reset the WWE Universe? Choose No to edit your Superstars. » (curseur sur NON) :
NON → l'éditeur des Superstars, comme avant ; OUI → seconde confirmation (« All WWE Universe
progress will be lost… ») ; OUI → remise à zéro + message « The WWE Universe has been reset. Leave
WWE Universe and come back to see it. ». Vérifié : après être ressorti et rentré, cartes neuves.

Comment le menu a été trouvé (sondes retirées depuis) :
- le menu Univers est un écran « à calques » (vtable 0x82021F98), pas un menu de menu.pac ; tous
  les écrans de l'Univers sont construits d'un coup à l'entrée (`sub_8255EC88`) ;
- le son « Decision » joué à la validation a donné la chaîne : `sub_824D1FB0(écran)` = bouton A des
  menus à calques → vtbl[18] = `sub_825453D8` (action de l'écran Univers : lance la transition,
  +268 = 1) ; l'entrée choisie est le mot +28 (0 MATCH CARDS … 4 EDIT SUPERSTAR, 5 EDIT TEAM) ;
  vtbl[1] = `sub_824D3458`, mise à jour de chaque image (partagée par tous les menus à calques) ;
- boîtes du jeu (objet *0x8324DEF0) : `sub_8254E7E8(id)` question Oui/Non, `sub_8254E680(id)`
  information, `sub_8254E8C8(&réponse)` ≠ 0 une fois fermée (réponse 1 = oui) ;
- textes : `sub_821A4400(this, id)` ; nos questions utilisent les numéros 27026–27028, vides dans
  WWE '12.

Demandes de la Main (faites et testées en jeu le 2026-10-20) : avant le OUI final, copie
automatique de la sauvegarde au format du launcher (`Documents\wwe12\SaveBackups\<date>\`,
`backup.txt` = « auto » / « Before RESET UNIVERSE », 10 copies automatiques gardées ; si la copie
échoue, rien n'est remis à zéro) ; les messages disent qu'une copie est faite et que la remise à
zéro sera enregistrée à la prochaine sauvegarde du jeu (après la prochaine émission).

À faire : déclencher la sauvegarde du jeu juste après la remise à zéro (amélioration) ; vérifier
l'affichage DE/ES/IT (le français est vérifié à l'écran : accents, boîtes qui s'agrandissent) ;
fait aussi (demande de l'utilisateur, pour que les joueurs trouvent l'option) : nom d'entrée plus
clair (FR « MODIFIER L'UNIVERS », DE « WELT BEARBEITEN », ES « EDITAR UNIVERSO », IT « MODIFICA
UNIVERSE ») et message « Nouveau » affiché une seule fois au premier passage dans le menu de
l'Univers (texte 27029, fichier `Documents\wwe12\universe_reset_hint.txt`), vérifiés en jeu en FR ; activer `wwe12_universe_edit` par défaut quand
l'utilisateur valide ; ensuite VACANT.

**2026-10-20 : `wwe12_universe_edit` est activé par défaut** (validé par l'utilisateur). `false` dans
wwe12.toml le coupe. Reste : forcer la sauvegarde du jeu juste après la remise à zéro (amélioration),
puis VACANT pour les titres qu'aucune émission n'utilise.

## 12. VACANT titre par titre, comme SvR 2011 (2026-10-20, testé en jeu en FR)

Fiche d'un Superstar (MODIFIER L'UNIVERS → Non → liste → Superstar) → case du titre → grille des
ceintures (écran vtable 0x82029BB8, action `sub_825B47B0`). En mode Univers, revalider **la
ceinture que le Superstar détient déjà** (le jeu d'origine ne fait alors rien), pour un titre
**qu'aucune émission n'utilise**, demande « Rendre ce titre vacant ? Aucune émission ne l'utilise :
il restera vacant jusqu'à ce que vous le donniez à un Superstar. » ; Oui → les deux places du titre
passent à 512 (`sub_82A3A060`) et « Le titre est maintenant vacant. ». Pas de copie de sauvegarde :
c'est réversible (redonner la ceinture dans la même grille).
- Grille : grid = r3, owner = grid − 28 ; case choisie = owner + (118 + grid[+640]) × 4 (nombre de
  cases owner+656), une case = {titre, place} ; Superstar édité = grid+256 ; détenteur =
  `sub_82A39FC8(titre, place, 1)` ; titre par équipe = `sub_82A39CE8`.
- Titres d'une émission : fiche d'émission U + 27360 + n × 984 (n = 0–9), à +904 un octet par titre
  (0 = pas utilisé, 1–4 = MAJOR / MINOR / TAG / DIVA), lu par `sub_826CC180`.
- Testé : Del Rio (WWE, utilisé par RAW) → pas de question ; Big Show (Hardcore, titre 8,
  inutilisé) → question, OUI → vacant.
- Attention : le curseur de la grille démarre toujours sur la 1re ceinture (WWE), pas sur celle du
  Superstar ; valider une autre ceinture la donne au Superstar (comportement du jeu d'origine).
- Les numéros de titres lus dans `SaveData.Dat` aux §3.3 et §8 sont décalés d'un cran par rapport
  au jeu (le jeu dit titre 8 = Hardcore de Big Show, la lecture du fichier disait 9) : se fier aux
  adresses mémoire du code, pas à ces lectures de fichier.
- Sonde de développement gardée (off) : cvar `wwe12_universe_probe` (écran, vtable, action et mots
  à chaque bouton A des menus à calques + chaîne d'appels des sons Decision/Cancel).
- **Titres d'une émission modifiables en jeu** (testé le 2026-10-20) : CALENDRIER → X sur une émission
  → MODIFIER LE SHOW → CHAMPIONSHIPS (MAJEUR / MINEUR / TAG TEAM / DIVA) → ACCEPTER → SAUVEGARDER.
  Le VACANT suit ces choix (il relit les titres des émissions à chaque fois) : avec le Hardcore en
  MAJEUR de RAW, la ceinture WWE de Del Rio devient « vacantable » (testé : titre 0 libéré, la
  ceinture disparaît de sa fiche).
- **SAUVEGARDER de MODIFIER LE SHOW écrit tout de suite sur le disque** (« SAUVEGARDE… ») et débloque
  le succès n° 46 (« On est à l'antenne ! »). Piste pour enregistrer la remise à zéro tout de suite :
  trouver l'appel d'enregistrement de cet écran et le refaire après le reset.

## 13. MODIFIER L'UNIVERS façon WWE '13, avec les vrais menus du jeu (2026-10-20, testé en jeu)

Demande de l'utilisateur : pas d'écran dessiné par-dessus (comme OPTIONS > GRAPHICS), mais les vrais
éléments du jeu. EDIT UNIVERSE (FR « MODIFIER L'UNIVERS ») ouvre maintenant la **boîte de choix du jeu**
« EDIT UNIVERSE / What do you want to edit? » avec trois lignes :

- **EDIT SUPERSTARS** : l'éditeur des Superstars, comme avant ;
- **EDIT TITLES** : le **vrai écran TITLE MANAGEMENT** d'OPTIONS > TITLE SETTINGS, ouvert depuis
  l'Univers, donc sur **les champions de l'Univers** (Del Rio, pas Cena) ; X = VACATE TITLE ; en
  sortant, « Would you like to save these settings? » (YES enregistre tout de suite sur le disque) ;
- **RESET UNIVERSE** : la confirmation et la remise à zéro de la section 11.

**Boîte de choix** : la boîte du jeu (*0x8324DEF0) a un mode liste (demande de type 4 : texte, +24 =
nombre de choix, +28 = tableau de pointeurs de textes), ouvert par `sub_8260DD80(-, texte, choix, nombre,
0, 0)` (le jeu s'en sert pour « Do Not Review / Remind Me Later ») ; la réponse (`sub_8254E8C8`) est la
ligne choisie, à partir de 0. Pas de retour avec B. Le calque de la boîte n'a que **deux lignes de choix** :
éléments de 240 octets (calque = boîte+1952, tableau à +8, nombre à +24) ; 0xD2/0xD3 = textes (police
font001, y −8/+8), 0xD6/0xD7 = traits rouges (`red_line01`) ; un 3e choix va dans 0xD4 (police font000,
échelle 0,7, posé sur la 1re ligne) et son « trait » est 0xD8 (= le YES des boîtes Oui/Non). Champs : +4 x,
+8 y, +12/+16 échelle, +80 police, +176 parent, +180 caché, +184..+196 couleur RGBA, +200 texte.
Le curseur (`sub_8288F0A0`) rougit le texte 0xD2+i et montre le trait 0xD6+i. Ce que fait le module tant
que le sous-menu est ouvert : 0xD4 devient une copie de 0xD3 un cran plus bas, les trois lignes et leurs
traits remontent de 3/4 de cran (sinon la 3e touche le bas de la boîte), et quand le curseur est sur la
3e ligne le trait 0xD7 descend sous elle (un trait d'un autre groupe, comme 0xDC, reste caché par le jeu) ;
c'est refait après `sub_8288F0A0`, qui passe après le masquage des éléments inutilisés. Les éléments
(0xD2, 0xD3, 0xD4, 0xD6, 0xD7 et 0xD8) sont remis en état à la fermeture (sinon le YES de la boîte
suivante restait pâle). Relevé fait avec `wwe12_universe_probe` (boîte telle que le jeu la dessine,
éléments 0xC8–0xE8 dans le journal à chaque mouvement du curseur).

**TITLE MANAGEMENT depuis l'Univers** : la scène du menu principal (`sub_825477E8`) crée l'objet
(2 560 octets, `sub_821A0000`) avec `sub_82564548(objet, manette)` ; il s'inscrit seul comme écran à
calques (mis à jour et dessiné tout seul) ; fini quand objet+228+16 vaut 5, détruit par
`sub_82565A30(objet, 1)`. Ses lignes (24 octets à objet+376 : détenteur, titre, place…) viennent de
`sub_82A39FC8(titre, place, 1)`, qui lit la table de l'Univers dans l'Univers. Pendant qu'il est ouvert,
le menu de l'Univers ne prend pas les touches (son mot +224 = 0 ; 1 les rend à l'image suivante). En
sortant, la barre des boutons reprend le jeu 9 du menu de l'Univers (`sub_828942C0(9)`, « A SELECT,
B BACK ») ; sinon « X VACATE TITLE » restait affiché. Le X (`sub_82565390`, case = [+28] + [+2520],
titre à +380 + case × 24) garde notre limite dans l'Univers : un titre qu'une émission utilise est
refusé avec un message (texte 27032). Testé : WWE (RAW) refusé, Cruiserweight libéré, NO = rien
d'enregistré.

Textes ajoutés : 27032 (refus du X) et 27033–27035 (les trois lignes), en cinq langues.

## 14. Idées suivantes (suggestions de joueurs, 2026-10-20)

→ partie déplacée dans `docs/archives/univers_anciennes_parties.md` (2026-11-06).

## 15. Tenue de chaque Superstar dans l'Univers (2026-10-21, testé en jeu)

Comme dans WWE 2K14, mais avec les vrais menus du jeu : sur la fiche d'un Superstar dans l'Univers,
**Y** (triangle sur PlayStation) ouvre la boîte de choix du jeu « UNIVERSE ATTIRE / Current: … »
avec ORIGINAL, ses tenues débloquées (noms du jeu), ses tenues **Superstar Threads** (nom donné par le
joueur) et RANDOM ; au-delà de 3 lignes, « MORE... » mène à la page suivante. La barre du bas affiche
« … X DEFAULT  Y ATTIRE ». Choix gardés dans `Documents\wwe12\universe_attires.txt` (« id tenue
emplacement Threads », -1 -1 = aléatoire), pas dans la sauvegarde. Testé : Kelly Kelly en tenue Threads
« BLANC » à l'entrée d'un match de la carte.

- Un match de l'Univers repart toujours en tenue 0 : `sub_826BE900(this, M, match, 1)` remplit l'objet
  de sélection M (*0x8324DEFC) depuis la carte, et `sub_828A9E50` remet la tenue à 0. Places : M +
  [M+15960] × 1596 + 124 + i × 244 (+0 id, +16 tenue, +20 emplacement Threads ou -1, +44 manette). Après
  ce chargement, le crochet applique le choix comme l'écran des participants (`sub_825AE158`) :
  `sub_828AA050(M, place, tenue)` et `sub_828AA070(M, place, emplacement)`. Le joueur peut encore
  changer dans MODIFIER LES PARTICIPANTS.
- Liste des tenues comme l'écran des participants (`sub_825ADD48`) : ORIGINAL (texte 6571) ; table T =
  *0x8324E524 ([T+3200] fiches de 40 octets {id, nombre, 4 × {nom, déblocage}} ; `sub_82A41D50` nombre,
  `sub_82A41C70` fiche de la tenue k, `sub_82A3FE18` débloquée) ; Superstar Threads : 3 fiches de 108
  octets à `sub_82685CD8(id)` + 744 (+0 tenue de départ ou -1, +40 nom). Catcheurs créés (id < 50) : pas
  gérés (leurs tenues sont ailleurs).
- L'octet +4 d'une place de la carte enregistrée (§14) est la **manette** (0xFF = CPU), pas la tenue.
- Fiche du Superstar : écran vtable 0x82028C88 (propriétaire 0x82028D10), Superstar = `sub_82DEA3A8()`.
  Boutons des écrans à calques : table à 0x8201ADF0 {masque, fonction} ; A = 0x10, B = 0x20, **Y = 0x40**
  (`sub_824D1AF0` : emplacement 21 « permis ? » puis 8 « action »), **X = 0x80** (`sub_824D1B68`,
  emplacements 22 / 9 ; X = DEFAULT sur la fiche).
- Barre des boutons : données *0x8324DF18, fiches de 20 octets à [+48] (nombre [+52]) : trois places
  {bouton, libellé} en u16 + l'id du jeu à +12 ; la fiche affiche le jeu 505 ({45000 SELECT}, {45001
  BACK}, {45003 DEFAULT}), sans place libre. Le libellé DEFAULT (45087) devient le nôtre, « DEFAULT
  [U+E007] ATTIRE » : les icônes de boutons (caractères privés U+E0xx) peuvent être dans un texte.
- Calque des écrans de l'Univers : `sub_8254E920()` (UMSI de MnLayHD.pac, YXMLBIN) ; relevé possible
  avec `wwe12_universe_probe` (`Documents\wwe12\logs\umsi_layout.txt`). Une vraie ligne ATTIRE comme
  2K14 a été écartée : pas d'élément de rechange pour le fond et le cadre d'une ligne.
- B / rond ferme les deux boîtes de choix (MODIFIER L'UNIVERS et tenues) sans rien changer : demande
  +12 = 1 (`sub_8260DD80(…, 1, 0)`), comme la boîte du jeu de `sub_82623608`. Fermée par B, la boîte
  renvoie quand même la ligne sous le curseur : c'est son mot +20 qui les distingue (1 après A,
  `sub_824D1A20` ; 0 après B, `sub_824D1A50`). Testé en jeu le 2026-10-21.

## 16. Remise à zéro enregistrée tout de suite (2026-10-21, testé en jeu)

Après le OUI final (copie automatique puis remise à zéro), on lance la sauvegarde du jeu comme le fait
TITLE MANAGEMENT quand on le quitte avec des changements (`sub_82564DD0`) : si le profil peut
enregistrer (`sub_82A27208(sub_8267CD10())`) et que la sauvegarde existe (`[sub_82684BE8()]` ≠ 0),
on crée l'objet « enregistreur » du jeu (33 720 octets, `sub_828955A0`) dans le tas du jeu
(`sub_827D1C68/1F18/28D0/2950/1F98`), on met à 1 le drapeau +0x576BC du bloc 2, puis
`sub_825391F0(enregistreur)` (ou `sub_82539130(enregistreur, 0)` si l'octet +0x57667 du bloc 2 vaut 0).
Il affiche ses propres messages (« SAVING... ») ; quand son mot +32 devient non nul, on le détruit
(`sub_82895740(enregistreur, 1)`) et on montre le texte 27040 (« remise à zéro et enregistrée »).
Sans profil ou sans sauvegarde : ancien message (enregistré à la prochaine sauvegarde du jeu).
Journal : `[univers] save: started` / `save: done`. Testé : la sauvegarde sur le disque change tout
de suite.

## 17. SAVE sur un match modifié de la carte, comme WWE '13 (2026-10-21, testé en jeu)

EDIT sur un match de la carte ouvre l'écran du match (2 976 octets, `sub_82575688(drapeaux, curseur)`,
état 2 de la machine des cartes `sub_8254A778` = `sub_82548F80`). Son menu (`sub_82574BD8`) a une ligne
par bit des drapeaux : 1 PLAY (texte 284), 2 MATCH CREATOR (286), 4 SELECT ARENA (282), 8 CHANGE
PARTICIPANTS (514), 16 SIMULATE (487). Ligne j : écran+276+4j = son bit (le résultat, lu au curseur
écran+72 par `sub_82571F88`), écran+296+4j = active, `[écran+2964]`+20+4j = son texte. Dans l'Univers,
4 et 8 ne sont jamais tous les deux là : le libre devient **SAVE** (texte 238 du jeu, déjà traduit) avec
notre résultat 32. Vu : drapeaux 0x17, SAVE en 4e ligne, avant SIMULATE.

Avec SAVE : le match est écrit dans la carte comme SIMULATE le fait avant de simuler
(`sub_826C63D8(-, match, M)` : l'objet de sélection M → la fiche du match ; n° du match = octet +32 du
contexte `*0x83231548`, ou `sub_826BAF28` si son +20 = 1), puis le A de l'écran devient un B
(`[écran+20]` = 0) : le jeu revient à la carte par son propre chemin, rien n'est joué. La fermeture
fait comme SELECT ARENA (pas `sub_82893B30(0)`, réservé à PLAY). Le jeu a enregistré la sauvegarde sur
le disque juste après (4 s) de lui-même. Journal : `[univers] match edit: SAVE, card match N written`.

## 18. Classement complet pour tous les titres (2026-10-21, testé en jeu)

Avant : seul le premier titre d'une émission (WWE, World) avait sa liste complète (5, 6, 7…) ; les
titres mineurs, par équipes et Divas s'arrêtaient au champion + 4 challengers. Le jeu calcule pourtant
le classement de chaque titre (`sub_825530A0` → `sub_826D2508`, jusqu'à 180 : `sub_826D0000` en solo,
`sub_826D18E8` en équipes ; filtre = émissions qui portent le titre + sexe via `sub_82A39EF8`). C'est
la mise en place de l'écran (`sub_825535E0`) qui coupe le défilement : à l'entrée, +56 = place du titre
dans l'émission (0 majeur, 1 mineur, 2 équipes, 3 Divas), puis +56..+68 = {page, pages, 0, défilement},
pages = 2 + (n − 6) / 12 si n > 5, et défilement = 0 avec les flèches 900/901 cachées si la place ≠ 0.
Crochet : dans l'Univers, défilement = 1 et flèche du bas (901) montrée s'il y a plus d'une page.
Vu : US 29 classés (3 pages), équipes 6, Divas 13. Rien n'est écrit dans la sauvegarde.

## 19. Classements changés à la main, comme WWE '13 (2026-10-21, testé en jeu)

Sur un classement de titre en solo (majeur, mineur, Divas), **X EDIT** (ajouté à la barre du bas, set
515 = {B BACK} + notre {45003 X, 45409 EDIT}) lance la modification : un curseur rouge (le rouge des
menus du jeu, 0.80/0.08/0.08) sur un Superstar, haut/bas pour le déplacer (les pages suivent), **A** le
prend (doré) et haut/bas le monte ou le descend d'une place, A le repose, B ou X termine. Le champion ne
bouge pas.

- Ordre affiché = points de la semaine, du plus haut au plus bas (tri `sub_82552A00` sur +24, à
  égalité par numéro) ; `sub_826CE180` donne 1000 au champion, 999 à l'aspirant n° 1 (table U+0xC750,
  écrite par `sub_826D5118(table, titre, Superstar, 0)`), sinon les points de la fiche Univers
  (U + `sub_826D3320(id)` × 112 + titre × 2, u16).
- Un déplacement réécrit l'aspirant n° 1 et ces points, strictement décroissants dans le nouvel ordre
  (mêmes valeurs, montées au besoin, 998 au plus), puis `sub_825530A0(R)` refait la liste. Copie
  automatique de la sauvegarde avant le premier changement (« Before RANKINGS EDIT »). Le jeu enregistre
  ensuite à sa prochaine sauvegarde.
- Écran : S (vtable 0x82023240), R = S − 28. Touches de l'image en S+64 (16 A, 32 B, 128 X ; haut/bas
  selon la direction de la liste S+20 et la table 0x8201AD80 : ici 3 → 0x10000 / 0x40000), lues par
  `sub_824D20A0` ; pendant la modification elles sont à nous. Page = S+28 ; changer de page = S+28 puis
  `sub_823D35B8(S, 1|2)` et `sub_82552CE8(S)` (dessin des lignes, aussi après chaque échange).
- Noms surlignés par numéro d'élément : page 0, #1..#4 = 948..951 ; pages de liste, lignes 1020..1031
  (chercher par texte trouvait parfois le même nom sur l'écran des titres, caché).
- Pas pour les titres par équipes (la liste classe des équipes).

## 20. Émissions de moins de 15 catcheurs (2026-10-27, testé en jeu sur une copie)

Réglage `wwe12_universe_min_roster` (wwe12.toml, **15 par défaut = jeu d'origine**, de 1 à 15). Le jeu
teste « 15 » en dur à trois endroits ; chacun a son crochet :

- `sub_826D3B58(id)` « peut quitter son émission » (transfert vers une autre marque, retour par défaut :
  textes 51274 / 51275 ; aussi `sub_8258A088`) : effectif `sub_826D0598(émission, 0, 0, 1)` > 15. Le crochet
  de `sub_826D0598` ajoute 15 − minimum, seulement pour l'appel fait là (adresse de retour 0x826D3C84).
- `sub_82599DB0`, contrat (texte 51411) : compte les catcheurs de l'émission avec `sub_826CC0B8` sur les 373,
  il en faut 15. Pendant cet appel (adresse de retour 0x8259A028), jusqu'à 15 − minimum réponses « non »
  deviennent « oui ».
- `sub_82583B78`, marques choisies dans EDIT BRAND (texte 51413) : compte les catcheurs (hommes) des marques
  cochées (S + (marque + 66) × 4 = 1) ; sous 15, S+428 = {0, 51413, 1}. Après un refus, notre propre compte ;
  s'il atteint le minimum, le refus est défait et on fait la fin « acceptée » du jeu (`sub_826CC0E0` pour les
  13 émissions, drapeau de fin [S+444] = 1, `sub_82550538(S − 28)`).

Copie automatique de la sauvegarde la première fois qu'un effectif sous 15 passe (« Before a show under 15
Superstars »). Le jeu prévient lui-même (texte 51303) que sous le minimum les matchs risquent d'être mal
formés. **Test** (lanceur `tools/dev/lancer_test_effectif.bat`, copie dans `Documents\wwe12_test_effectif`,
minimum 8) : SmackDown à 8 catcheurs ; la carte se forme (2 matchs, un match d'aspirant n° 1 et un main event,
parfois « ??? » = adversaire mystère du jeu), toujours 2 matchs trois semaines plus tard, aucun plantage.
Le contrat (51411) n'a pas été essayé à part.

Suite du test (2026-10-27) : avec SmackDown à 8, le PPV Royal Rumble passe. **Une émission vide (0 catcheur)
est refusée** (minimum réglable de 1 à 15) : essayée avec un minimum de 0, le jeu accepte SmackDown sans
marque (carte vide, X ADVANCE pour la passer), mais **plante au Royal Rumble** en fabriquant la carte du PPV
(`sub_826F0290`, appel de `sub_826F0228`, écriture hors limites). D'où l'abandon de « un seul show majeur »
(décision de l'utilisateur) : il faudrait réécrire le booking des PPV.

## 21. Idées venues de WWE 2K14 (captures de l'utilisateur, 2026-10-27) : ce qu'on sait

→ partie déplacée dans `docs/archives/univers_anciennes_parties.md` (2026-11-06).

## 22. Fiche du Superstar façon 2K14 : ce qui est fait (2026-10-27)

Dans 2K14, la fiche a 4 pages (LB/RB) : OPTIONS, PARAMÈTRES ASPIRANT, RELATIONS, STATISTIQUES.

- **RELATIONS** : la fiche de WWE '12 montre déjà ALLIES et RIVALS (et le MOMENTUM) : rien à ajouter.
- **PARAMÈTRES ASPIRANT** et **STATISTIQUES** : dans la boîte Y de la fiche (vraie boîte du jeu), lignes
  « STATISTICS... » et « CONTENDER SETTINGS... » (§21), après les tenues.
- **Statistiques** : chaque changement de tenant d'un titre de l'Univers (`sub_82A3A060`, résultats de match,
  TITLE MANAGEMENT…) est écrit dans `universe_stats.txt` (à côté du dossier de sauvegarde) : « title <titre>
  <place> <nouveau> <ancien> <jour> ». Le jour = compteur de l'Univers **U + 0xDDC4** (mois = jour / 28 % 12,
  `sub_826D2890` ; semaine = jour / 7, `sub_826D2860`). La boîte « TITLE HISTORY » donne, par titre, le
  nombre de règnes et les semaines détenues (nom du titre : `sub_826D2C30(titre)`). Testé sur la copie :
  WWE Championship donné à Alex Riley dans TITLE MANAGEMENT → « WWE Championship: 1 reign(s), 0 week(s) ».
  Une remise à zéro de l'Univers met le fichier de côté (`universe_stats_before_reset.txt`). Pas encore
  notés : Royal Rumble, Money in the Bank, WrestleMania (§21 pour les pistes).
- **Pages LB/RB** : RB arrive bien sur la fiche (masque 0x200, la fiche n'en fait rien), mais montrer
  l'écran d'accueil de RANKINGS depuis la fiche n'a pas marché : la fiche et RANKINGS partagent un grand
  affichage (celui de l'objet RANKINGS, R+296 ; R = menu Univers +264, menu = r3 de `sub_82545A70`, qui crée
  aussi +260 MATCH CARDS, +268, +272, +276, +280…), où seuls les éléments 3/5 (et 826/829) changent de
  « caché », et dans l'affichage du cadre (`sub_8254E920`) les éléments 8/9, 40/46, 59/72 ; basculer ces
  drapeaux ne change rien à l'image : le jeu passe d'un écran à l'autre autrement (à trouver : l'écran actif
  du menu Univers). Sonde : `wwe12_universe_probe` + LB/RB → `logs/umsi_*.txt`, `logs/rlay_*.txt`.
- **Blessures** : un réglage pour les couper (`wwe12_universe_injuries`, refus de `sub_826CEA88(vue, id, 1)`)
  a été codé puis **retiré à la demande de l'utilisateur** (2026-10-27) : les blessures restent comme dans le jeu.

## 23. Pages ASPIRANT et STATISTIQUES sur la fiche, avec RB / LB (2026-10-27, testé sur la copie)

→ partie déplacée dans `docs/archives/univers_anciennes_parties.md` (2026-11-06).

## 24. Page STATISTIQUES en tableau, comme 2K14 (2026-10-27, testé sur la copie)

→ partie déplacée dans `docs/archives/univers_anciennes_parties.md` (2026-11-06).

## 25. Résultats des matchs notés pour les statistiques (2026-10-27, compilé, pas encore vu en jeu)

→ partie déplacée dans `docs/archives/univers_anciennes_parties.md` (2026-11-06).

## 26. Pages de la fiche façon 2K14, version finale (2026-10-27, vue en jeu par l'utilisateur)

- Haut des deux pages : icônes LB / RB (U+E00B / U+E00E ; U+E00D est le stick gauche) + nom de la page.
  CHAMPIONSHIPS (ex-CONTENDER SETTINGS, sans le nom du catcheur) : A ou X met le titre de la ligne sur OFF / ON.
- STATISTICS : bandeau du champion (éléments 907-921) caché, nom du catcheur en haut (897), « LB RB
  STATISTICS » en dessous (898, x 96 y 55), 12 lignes espacées (bandes 996/1008 + k à y = 92 + 17k, libellés
  1020 + k à y - 18 échelle 0,8, valeurs dans la colonne 1032 + k déplacée à x 392, blanche ; 1044 + k cachée).
  Élément : +4 x, +8 y, +12/+16 échelle, +180 caché. Valeurs d'origine gardées et remises à la fermeture du
  tableau (`RestoreTableLayout`), l'écran RANKINGS du jeu est inchangé.
- Boîte Y : tenues seulement (les lignes STATISTICS... et titres sont retirées, la fiche a ses pages RB / LB).
- Main event de WrestleMania : la carte a 8 fiches, les vides ont 0 place (fiche +2) ; l'entrée +8 de
  `sub_826CCC38` est un pointeur, pas un nombre.
- À faire : la remise à zéro de l'Univers ne remet pas les effectifs des émissions (l'émission d'un Superstar
  est dans SA fiche : `sub_826D2B50(id)` = `sub_82A341A0(id, 3)` = octet +27 de `sub_82684910(id)`).

## 27. Émissions d'origine remises à la remise à zéro (2026-10-27)

L'émission d'un catcheur est dans SA fiche (286 octets, `sub_82684910(id)`, octets +24..+27 identiques,
l'Univers lit +27 par `sub_826D2B50`), pas dans le bloc Univers. Les fiches d'origine viennent de misc.pac,
groupe /CHAR/DAT (classe à 0x820ECC78), lu à chaque lancement par `sub_82DCAA58(this, données, taille)` :
place k < 323 → catcheur `sub_82A33440(k)`, entrée de 4 + 286 octets ; avec this+48 non nul, il écrit dans ce
tampon au lieu des fiches. On garde les données lues, et la remise à zéro les relit dans un tampon à nous puis
remet +24..+27 de chaque fiche (catcheurs créés, ids < 50, gardés). Valeurs : 0 RAW, 1 SmackDown, 4 et 6
autres marques (6 = 164 catcheurs, sans doute FreeAgent). Testé sur la copie : les fiches étaient déjà à
l'origine (0 octet changé) et SmackDown montre ses 20 catcheurs débloqués (27 dans les données).
Le « 8 à SmackDown » vu avant n'a pas été reproduit. Sonde : `wwe12_universe_probe` écrit logs/brands.txt et
les lignes « [univers] brands: » à la remise à zéro.

## 28. Money in the Bank noté (2026-10-27)

Détenteur de la mallette : U + 51004 (u16, 512 = personne ; vainqueur du Rumble en U + 51000), lu par
`sub_826CC718(vue)`, posé par `sub_826CCA90(vue, id, drapeau)` juste après un match Money in the Bank (type 76,
`sub_82A2F998`) pour son gagnant, effacé par `sub_826CCAB8(vue)` au cash-in. Vu en jeu : le match du cash-in est
ajouté à la fin de la carte du PPV et la mallette est effacée **après** son résultat (autre chemin dans
`sub_826C95E0` : effacée avant le match). Notre crochet de résultat garde les catcheurs du dernier match ; à
l'effacement, si le détenteur y était, « cashin <id> <gagné> <jour> », sinon on attend son prochain résultat.
« mitb <id> <jour> » à la pose. Testé : Mark Henry gagne la mallette (WINS 1) puis encaisse et gagne le titre ;
la première version (drapeau +5020 de l'objet 0x83231548) ne voyait pas ce cash-in, corrigé ensuite.
L'option qui coupait les blessures a été retirée (choix de l'utilisateur).

## 29. Façon 2K14 : stats générales, calendrier, matchs par show, menu EDIT UNIVERSE (2026-10-27)

Testé seul sur la copie, à la télécommande.

- **Statistiques générales** : Y sur l'écran d'accueil de RANKINGS ; même tableau que la fiche (page d'un classement),
  LB/RB = TITLES (plus de règnes, plus de semaines par titre), CHAMPIONS (champion + 5 anciens, semaines), MONEY IN
  THE BANK (détenteur U + 51004, taux après cash-in, anciens vainqueurs et résultat), ROYAL RUMBLE (vainqueurs et leur
  match de WrestleMania suivant) ; haut/bas = pages, B = retour (R+56 remis). Vu en jeu : OK. La barre du bas montre
  encore « X EDIT » du jeu (X ne fait rien ici).
- **Menu EDIT UNIVERSE** : boîte à choix du jeu en pages de 2 lignes + MORE... (`Choose`, texte 27051 pour la question,
  toujours sur 2 lignes sinon la boîte la pose sur la 1re option) : EDIT SUPERSTARS, EDIT TITLES, EDIT CALENDAR,
  MATCHES PER SHOW, RESET UNIVERSE.
- **Calendrier** (étude : table des jours U + 0xDE00, 7 octets, lundi d'abord, 0 RAW / 1 SmackDown / 2 Superstars /
  0xFF ; le dimanche n'y est jamais lu ; table des PPV U + 0xDDD0, 12 mois × 4 semaines, PPV 10-22 ; fiches de show
  U + 27360 + k × 984, +832 nom, +929/+930 marques RAW/SmackDown ; seuls les shows 0-2 ont un booker, `sub_826EB218`) :
  déplacer / retirer un show de la semaine (lundi-samedi), déplacer (mois + semaine, échange avec le PPV déjà là) /
  retirer un PPV, choisir son organisateur. Vu en jeu : SmackDown mis au mardi passe bien juste après RAW.
  L'écran SCHEDULE ne dessinait pas le logo d'un show dans un jour qui n'était pas le sien : corrigé (§31). Ligne de journal « calendar:
  weekdays … | PPVs by month … » à chaque ouverture du menu Univers. Retirer RAW/SmackDown et l'organisateur d'un
  PPV : pas encore essayés en jeu.
- **Matchs par show** (étude : chaque type de show a une classe de booker, son slot virtuel 3 = nombre de matchs :
  RAW/SmackDown `sub_826F19E0` 4, Superstars `sub_82E05C90` 3 (fonction partagée, reconnue par la vtable 0x8203EB30),
  PPV `sub_826F1EF8` 6) : notre réglage (`universe_shows.txt`, « matches <0/1/2/10> <n> ») le remplace. **Plantage vu**
  avec RAW à 6 : 4 modèles de match seulement (`sub_826DC6E8(table, groupe, i)`, table +4 groupes, groupe à table + 8 +
  g × 508, +2 = modèles), la case sans modèle était lue par une règle de la carte. Corrigé : pour l'appel du booker
  (retour 0x826F1690), le dernier match prend le dernier modèle (main event / titre) et les autres tournent sur les
  modèles normaux. Vu en jeu : RAW à 6 = MATCH #1 à #5 + MAIN EVENT, pas de plantage. PPV : 6 au plus.

## 30. Ceintures dans les statistiques générales (2026-10-27, testé seul à la télécommande)

TITLES et CHAMPIONS : un titre par page du tableau (haut/bas = titre suivant). Pour un titre solo, le bandeau du
jeu reste visible : `sub_82552910(R)` dessine la ceinture de R+8848 (éléments 908/917), et `sub_82552240(R)` la photo
du premier Superstar du haut, lu en R+8900 (puis les 4 aspirants tous les 8 octets). On y met le titre et son champion,
puis on remet R+8848 / R+8900 de RANKINGS à la fermeture. Un titre par équipes a une autre mise en page (grands
portraits) : sa page est dessinée comme un titre solo, sans bandeau, avec le titre et ses champions en premières
lignes. Les lignes du tableau sont dessinées pour le premier titre solo de la liste. Chaque élément touché
(position, taille, caché, texte +200, drapeaux +228, couleur +184) est gardé (`Keep`) et remis à la fermeture :
le vrai classement retrouve THIS WEEK / LAST WEEK.

## 31. SCHEDULE dessine les shows déplacés (2026-10-27, testé seul à la télécommande)

SCHEDULE (`sub_8255C408`) : 28 cases (4 semaines × 7 jours), chacune une entrée de 16 octets (table 0x82023790… :
+4 groupe du layout 0x29-0x2C = la semaine, +8 premier élément de la case (8 par case), +12 l'image « jour choisi »
(3 éléments par jour à partir de 56)). `sub_8255BFD8(écran, jour, case)` prend le show du jour
(`sub_826CCCD8(écran+29708, jour)`, journal : bonnes données) et donne son logo à l'objet image de la case
(écran + (case + 2) × 336). Mais la mise en page n'a de vraie image (élément de type 0xBCA, sprite « PPV_raw ») que
dans les cases des jours d'origine (lundi, jeudi, vendredi) ; les autres ont un « dummy » (type 0x1027) qui ne dessine
rien. Correctif : avant `sub_8255BFD8`, pour un show de la semaine (fiche +927 < 10, pas le dimanche : ses cases
dessinent les PPV autrement), chaque élément dummy de la case (+0 image, +3 2e image, +6 cadre, +7 cadre « aujourd'hui »,
+12 image du jour choisi) reçoit une copie de l'élément au même rang d'une vraie case, en gardant sa place (+4/+8),
son nom (+96) et **son objet image (+204)** (sinon il montre le logo du modèle). Vu : SmackDown au mardi, Superstars
au samedi, case du jour en grand, mois suivants, dimanche (SummerSlam) intact.

## 32. Choisir le vainqueur (X SIMULATE, comme les 2K récents) et SAVE corrigé (2026-10-27, testé par l'utilisateur)

Demande de joueurs (Discord). MATCH CARDS (panneau C = menu Univers + 260, écran S = C + 28, vtable 0x82023358) : X =
`sub_82556500(S)`, qui simule le match sous le curseur (C+552 la ligne, C+4100 + 4 × ligne le match) par
`sub_82554048(C, 1)` → `sub_826C9050(owner, match, mode 0, -1, -1)`. La simulation a un mode « résultat imposé » :
r5 = 2, r6 = place du gagnant, r7 = place du perdant (-1 : la 1re place d'une autre équipe) → `sub_826C4358`, qui écrit
le résultat comme le jeu (titres, momentum, news, nos stats). Notre X ouvre d'abord « Choose the winner of this
match » : une ligne par équipe (ses catcheurs joints par « & »), ou par catcheur au Royal Rumble, puis RANDOM (le
tirage du jeu) ; la réponse arme le mode imposé et appelle le X du jeu. Vu : le catcheur choisi gagne (WON / LOST).

**Boîte à plus de 3 lignes** : la boîte du jeu n'est faite que pour 2 lignes (textes D2/D3, copies petite police D4/D5
aux mêmes places, soulignements D6/D7) ; son code de curseur (`sub_8288F0A0`, vtable) parcourt count lignes sur
0xD2 + i et colore 0xD6 + i ; sa liste cachée de 7 lignes (E1-E8) n'est jamais dessinée. Un élément texte dessine
« 
 » comme un retour à la ligne et centre son bloc sur son y : on écrit deux colonnes (D2 blanc / D3 rouge à
gauche, D4 / D5 à droite, la colonne de droite complétée de lignes vides pour aligner les rangées), la ligne du
curseur seulement dans le bloc rouge. Gauche / droite (bits 4 / 8 de l'écran du cadre, `sub_824D20A0`) changent de
colonne (box + 56 = curseur). Jusqu'à 7 lignes (6 catcheurs + RANDOM) ; le Royal Rumble garde des pages (MORE...).
Le menu EDIT UNIVERSE et le calendrier profitent aussi des 7 lignes.

**SAVE d'un match modifié** : le match écrit était « le prochain à jouer » quand le jeu joue la carte dans l'ordre
(+20 = 1), d'où « modifier le match 3 change le match 1 ». Corrigé : RB EDIT (`sub_82554270(C)`) note le match sous le
curseur, SAVE l'écrit. Vu : le match 3 change, le match 1 reste.

## 33. Enchaînement automatique après un match : étude (2026-10-27, pas encore de correctif)

→ partie déplacée dans `docs/archives/univers_anciennes_parties.md` (2026-11-06).

## 34. SCHEDULE géré comme le PLANNING de 2K14 (2026-10-27, testé par l'utilisateur et à la télécommande)

Écran SCHEDULE : S (vtable 0x82023988, propriétaire S−28), S+284 le jour du curseur, S+29680 la vue ;
`sub_8255C408(S−28)` redessine les 28 cases ; X = `sub_8255CB08` (ouvre le SHOW EDIT du jeu, objet de 1332 octets
`sub_82589958`). **Y EDIT DAY** (Y libre sur cet écran) ouvre notre boîte pour le jour du curseur : jour de semaine vide
→ y mettre RAW / SMACKDOWN / SUPERSTARS (retiré de son ancien jour) ; jour avec un show → MOVE / MATCHES / REMOVE ;
dimanche vide → y mettre un PPV ; dimanche avec un PPV → MOVE / HOST SHOW / REMOVE (comme EDIT CALENDAR).
- Le curseur du jeu (`sub_8255C770`) saute les jours vides (`sub_826CE6C0(vue, jour)` = 255) : appelé depuis là, un
  jour vide répond 254, le curseur s'y pose. Sur un jour vide, la grande image du jour choisi (élément +12 de la case)
  est cachée et les cadres (+6, +7) sont donnés à la case, sinon le curseur est invisible ; une case à qui on avait
  donné une image retrouve son « dummy » quand son jour devient vide (sinon le logo d'un autre mois reste).
- Barres du bas (données d'aide 0x8324DF18, fiches de 20 octets, 3 paires {bouton, texte}, le jeu en +12) : 522
  (B BACK, X EDIT) reçoit Y ; 518 (A SELECT, B BACK, X EDIT, pleine) et 6 (B BACK, partagée avec d'autres écrans)
  ont leur dernier texte remplacé par 27053 / 27054 = le texte du jeu (45409 EDIT / 45040 BACK) suivi de
  « Y EDIT DAY » quand SCHEDULE est affiché (menu Univers +288 == +276), le texte seul ailleurs. Bouton Y = 45002.
- Matchs par show : le modèle n° (défaut − 1) du jeu est son main event (le 4e des 4 de RAW) : seul notre dernier
  match le prend, les autres tournent sur 0 .. défaut − 2 (vu : SmackDown à 5 = 4 matchs + 1 MAIN EVENT).
- **SHOW EDIT** (X EDIT sur SCHEDULE : propriétaire O de 1332 octets `sub_82589958`, écran O+28 vtable 0x82027188,
  O+320 sa copie de la fiche du show, +832 le nom, +927 le show) : écran plein (une vraie ligne MATCHES demanderait
  de déplacer UNIVERSE DRAFT, SAVE, DEFAULT et d'apprendre une ligne à son curseur). **Y MATCHES** ouvre le nombre de
  matchs de ce show ; sa barre (jeu 4 : A SELECT, B CANCEL, partagé) montre CANCEL = 27055 (« CANCEL   Y MATCHES »
  tant que SHOW EDIT est ouvert, posé avant que sa barre soit faite).

## 35. Défenses de titre en weekly (1.0, 2026-10-27, testé sur la copie)

Sonde : le jeu ne réserve jamais de match de titre dans les shows hebdo (drapeau à 0 sur toutes les cartes vues).
Un match devient un match de titre par un drapeau du jeu : à l'écriture de la carte (`sub_826EAEB0(booker, entrée, i)`,
fiche i = booker + 20 + i × 1320 → entrée de carte de 104 octets), entrée +4 bit 0 (`sub_826D4DD8(entrée, 1)`, lu par
`sub_826D4DC8`) et octet +1 = le titre. Le reste suit : le titre change de main avec le résultat (`sub_826D4030`), nos
stats. Fiche : +0 type, +4 titre, +12 drapeau titre, +16 places, +24 build WrestleMania, +28 rivalité, +40 + k × 32 les
places (+0 catcheur, +4 équipe) ; booker +4..+16 = les 4 titres du show.
Réglage `wwe12_universe_title_defenses` (pourcentage, **0 par défaut = le jeu d'origine**) : un match d'un show hebdo où
est déjà un champion du show (les deux champions dans une même équipe contre une seule autre pour un titre par équipes)
devient la défense de ce titre, avec cette chance ; une par carte au plus ; jamais un Royal Rumble, MITB, Elimination
Chamber, build WrestleMania ou match de rivalité ; personne n'est déplacé. Sur MATCH CARDS, le jeu ne montre un match
de titre que par l'image du show derrière les portraits (élément 23) : `sub_82554B68` est suivi d'un en-tête (élément 30)
= le nom du titre. Vu : US Evan Bourne vs Mason Ryan → Mason Ryan champion ; « WWE CHAMPIONSHIP » sur Mark Henry vs
Triple H.

## 36. Matchs de qualification Money in the Bank / Elimination Chamber + news (1.0, 2026-10-27)

Réglage `wwe12_universe_qualifiers` (**false par défaut = le jeu d'origine**). Pas de qualifs pour le Royal Rumble
(choix de l'utilisateur). Dans les 2 semaines avant le PPV (MITB = show 16, juillet semaine 3 ; EC = show 11, février
semaine 3 ; là où le calendrier met le PPV), chaque carte hebdo a **un match de qualification** : un 1 contre 1 de deux
hommes (pas de titre, pas de match spécial, pas déjà qualifiés), 6 au plus par événement et par année (année = jour /
336). Marqué à l'écriture de la carte (`sub_826EAEB0`, avant la défense de titre, qui ne s'y ajoute pas). Le gagnant
est qualifié (crochet de résultat `sub_826CEF28`). À l'écriture de la carte du PPV (booker vtable 0x8203EB44), les
qualifiés prennent les places du match MITB (type 76, `sub_82A2F998`) / EC (`sub_82A2FA98`) dans la fiche du booker,
avant qu'elle soit écrite, sauf s'ils sont déjà ailleurs sur la carte.
- En-tête de la carte : « MONEY IN THE BANK QUALIFYING MATCH » (élément 30, remis au nom du type de match du jeu,
  27400 + type, quand le curseur passe sur une autre ligne).
- News (écrivain du jeu `sub_826D1630(vue, fiche de 16 octets)`, liste de 240 à U + 51116) : types 5 et 6, non
  utilisés par le jeu et aux textes vides (27068-27071) ; +4 = 0x51000000 + événement ; nos textes (5 langues) remplacent
  27068-27071 pendant que cette news est dessinée (`sub_82559468` corps, `sub_82559A08` titre, la news en r4). Type 6 =
  « … qualifying matches begin this week … », type 5 = « X PLACE SECURED! / X has qualified … ». La liste ne garde que
  les news écrites avec les résultats : les deux news partent avec le résultat du 1er match de qualif.
- Fichier `universe_stats.txt` : « qualbegin / qualnews <év> <année> », « qualifier <év> <année> <a> <b> <jour> »,
  « qualdone … », « qualified <év> <année> <id> <jour> ».
Vu à la télécommande (MITB, copie) : en-tête QUALIFYING MATCH (Sin Cara vs Tyson Kidd), news « MONEY IN THE BANK PLACE
SECURED! — Sin Cara has qualified for the Money in the Bank Ladder Match! », 5 qualifiés sur 2 semaines, 4 placés dans
le match MITB du PPV (le 5e était déjà sur la carte). Elimination Chamber : même code, **pas encore vu en jeu**
(février).

### 36 bis. Elimination Chamber, news (suite, 2026-10-27, vu par l'utilisateur)

- Chamber par marque : la carte du PPV a une Chamber par titre (RAW, SmackDown). 5 qualifiés par marque (matchs de qualif
  entre deux catcheurs de la même marque, jusqu'à 3 par carte pendant les 2 semaines), placés dans la Chamber du titre
  dont le champion est de leur marque ; le champion garde sa place ; un qualifié déjà ailleurs sur la carte est échangé
  avec celui qu'il remplace. Money in the Bank : 6 en tout, 1 match par carte.
- **News : le jeu vide la liste** (`sub_826CD138`) dans `sub_826C8690(owner, match, 1)` après le 1er match joué d'un show
  (`sub_826C4778`), puis écrit les siennes : nos news (file d'attente) sont écrites après `sub_826C8690`, et la news
  « … begin this week » quand la 1re carte de qualif est préparée (RAW de février / juillet semaine 1) : elle est dans
  NEWS en arrivant sur ce RAW, avec celles du show d'avant (Royal Rumble). Le jeu ne dessine pas le type 6 : les deux
  news sont du type 5, +15 bit 7 = « begin ». Une news sans catcheur n'est pas affichée : « begin » prend la photo du
  champion WWE. Les marqueurs « news déjà écrite » restent en mémoire (une sauvegarde rechargée la réécrit) ; les lignes
  du fichier d'un jour plus tard que le jour courant sont ignorées (sauvegarde plus ancienne rechargée).
Vu : « Elimination Chamber qualifying matches begin this week… » au RAW de février semaine 1, puis « ELIMINATION CHAMBER
PLACE SECURED! — Kofi Kingston has qualified… » avec une seule photo.

## 37. UNIVERSE OPTIONS dans EDIT UNIVERSE (1.0, 2026-11-01, vu par l'utilisateur)

EDIT UNIVERSE > UNIVERSE OPTIONS : TITLE DEFENSES (OFF / 10 / 25 / 50 / 100 %) et QUALIFYING MATCHES (OFF / ON),
textes en 5 langues, message de confirmation. Le choix change le réglage tout de suite (`SetFlagByName`) et l'écrit
dans `wwe12.toml` à côté de l'exe (même fichier que le launcher, RÉGLAGES > AVANCÉ). Vu : « Title defenses on weekly
shows: 25 %. », et `wwe12_universe_title_defenses = 25` / `wwe12_universe_qualifiers = true` écrits dans le toml.

## 38. Plan 1.1 : deux mallettes Money in the Bank (demande de l'utilisateur, 2026-11-01)

Comme en 2010/2011 : un match MITB par marque au PPV (show 16) et **deux détenteurs** en même temps.
- Carte du PPV : deux matchs MITB (RAW / SmackDown), placés comme les deux Chambers (§36 bis) ; qualifs par marque.
- Le jeu n'a qu'un détenteur (U + 51004, u16, `sub_826CCA90` pose / `sub_826CC718` lit / `sub_826CCAB8` efface). La
  1re mallette reste celle du jeu (son cash-in d'origine) ; la 2e est à nous : détenteur noté dans `universe_stats.txt`
  (« mitb2 <id> <jour> »), gardé au reset/rechargement comme les autres lignes.
- Le cash-in de la 2e mallette est à faire nous-mêmes : étudier d'abord comment le jeu décide et ajoute le sien (match
  ajouté à la fin de la carte du PPV, chemin de `sub_826C95E0`), puis le rejouer pour notre détenteur (match de titre
  contre le champion de sa marque, changement de champion `sub_826D4030`, effacement + news).
- Affichage : fiche du Superstar, STATISTICS (page MITB), news de la victoire et du cash-in.
- Ordre : 1) étude du cash-in du jeu (sans rien modifier) ; 2) deux matchs au PPV ; 3) 2e détenteur ; 4) cash-in ;
  5) affichage. Réglage prévu dans UNIVERSE OPTIONS, validé par l'utilisateur : MONEY IN THE BANK = 1 ou 2
  (1 = un match et une mallette, le jeu d'origine, défaut ; 2 = deux matchs au PPV et deux mallettes).

## 39. Plantage 1.0.0 « 5 matchs RAW + 5 SmackDown » corrigé (2026-11-03, testé sur la copie, candidat 1.0.1) (archivé)

Déplacé le 2026-11-12 dans `docs/archives/univers_anciennes_parties_2026-11-12.md`.

## 40. 1.1 : jukebox, news des PPV, relations des catcheurs ajoutés (2026-11-05, vus par l'utilisateur)

- **Jukebox + NEXT MATCH** (bug Discord) : le thème ne s'arrêtait que quand le jeu coupait lui-même la musique des
  menus ; NEXT MATCH (pause de l'Univers) n'y passe pas. Il s'arrête maintenant à chaque écran de chargement (le temps
  de `Wwe12MsSinceLoadScreen()` redescend), dans le crochet de `sub_8271BFD0`. Réglage `wwe12_jukebox_stop_on_load`.
- **Image des news de qualification** : `sub_82558FC8(S, news)` nomme les 6 images de news (« newsBG_01..06 »,
  éléments 390-395, S + 1040 + i × 336 par `sub_82550B68` + `sub_828366A8`) et montre celle du type (table
  0x820236A8, type 5 = newsBG_03 = globe). Pour nos news, la n° 3 devient PPVbg_MinB / PPVbg_EC (les fonds du
  calendrier) : vu, fond Elimination Chamber derrière la photo. Réglage `wwe12_universe_news_ppv_picture`.
- **Alliés / rivaux** : table de la vue +12 (180 fiches de 40 octets, copiée par `sub_826CBCD0(vue + 8)`) ; fiche d'un
  catcheur `sub_826D4F98(table, id)` : +0 5 alliés, +20 5 rivaux (u32, 512 = personne ; non symétriques). Un catcheur
  ajouté gardait celles de l'ancien occupant de son numéro (Sandow à 116 : Eve et 4 Divas). `Wwe12UniverseForgetRelations`
  les vide et le retire des listes des autres, une fois par ajouté et par mod (`relations_cleared.txt` de Mods), à
  l'écran de sélection et à l'entrée de l'Univers ; copie de la sauvegarde avant. Réglage `wwe12_universe_added_relations`.
  Piège : la vue +4 est une AUTRE table (première version fausse, vue sur la copie seulement).

## 41. Arènes ajoutées, logos et matchup screens dans SHOW EDIT (étude, 2026-11-06)

Demande de l'utilisateur (par Main) : arènes du Mod Maker jouables dans l'Univers, CUSTOM LOGO, matchup screens et
photo d'arène. Étude en lecture seule du code recompilé (agent + Mods pour les images) ; rien n'est vérifié en jeu.

**Fiche d'un show** (984 octets, U + 27360 + k × 984 ; copiée par `sub_82588EA0`, dessinée par `sub_825871F8`) :
- +896 u8 logo : 0..39 = table 0x82022CB8 (40 × {PPV_x 256×128, PPV_x2}, dont Add_01..15 = 24..38, 39 = PPV_WWE) ;
  40 = logo perso, alors +952 u32 = case perso 0..19.
- +897 u8 matchup screen : < 31, table 0x82022DF8 (PPVbg_*, 512×128 ; onglet 1 = 0..20, onglet 2 = PPVbg_origin01..10).
- +898 u16 scène (`sub_826CBFB8` lit, `sub_826CBFD0` écrit ; 300 par défaut, `sub_826D5228`).
- +928 bit 0x40 = « réglé par SHOW EDIT » (`sub_826CBE70` à SAVE, `sub_826CBE50`) ; sans lui le match prend la scène 1.
- Vérif `sub_826CD8D0` : logo < 41, matchup < 31, scène < 300.
- Images : `MnLayHD.pac` MLYE/USEI (199 DDS), noms écrits dans l'image.

**Grilles** : SHOW LOGO `sub_82588788` (objet de 14224 octets, 41 cases fixes ; mode +14216 : 1 = 40 logos de show,
0 = 9 logos de marque 0x82022E74, liste pleine). Onglet CUSTOM (+14212 = 1) = 20 cases, lues par `sub_8254FD88` dans
l'objet `*(0x8317C5C4)+14204` (`sub_82587388`, chargé par `sub_82586160`, demande 55 au gestionnaire de sauvegarde
`sub_828955A0`, 20 fiches de 0x50468 octets) : ce sont les logos du Paint Tool / Create-A-Logo (`%02dPaintTool.pt`,
probable). « EMPTY » = aucun logo créé dans la sauvegarde. MATCH-UP SCREEN : `sub_82588B90`, onglets `sub_82586858`,
pas d'onglet perso.

**Arène** : choix = l'écran partagé `sub_825A67A0` (une seule page dans l'Univers, `wwe12_arena_pages.cpp`) ; liste du
jeu = registre des lieux (nombre 0x8324E250, fiches de 36 octets `*0x8324E24C`, scène u8 à +4). Photo de la case
ARENA : `sub_82586428`, table de 21 {scène, Uni_arena_*} (256×64), 200..249 = Uni_arena_CAR, sinon rien. Match de
l'Univers : `sub_826BBE30` (depuis `sub_82548818`, `sub_826BE900`) → `sub_828AC150(setup, scène, 1)`, qui n'écrit la
scène (+88) que si elle est dans le registre (`sub_828A98A8`), sinon garde l'ancienne. Autres tables à 21 :
`sub_826BB500`, `sub_82742D50`.

**Conclusion** : un numéro de scène fictif (150 + n) ne peut pas aller dans la fiche (pas de photo, refusé au match,
reste dans la sauvegarde si le mod est retiré). Voie propre : la fiche garde le numéro de la BASE, et un fichier à côté
de la sauvegarde (`universe_arenas.txt` : show → id du mod) dit quelle arène ajoutée joue ; avant chaque match de
l'Univers on sert l'arène du show (ou la base). Mod retiré = la base joue, rien de cassé.

**Fait (1.1, 2026-11-06, vu en jeu par l'utilisateur sur une copie : Breaking Point de SvR 2011 sur RAW, OK)** :
`wwe12_universe.cpp` (crochets `sub_826CBFD0` à 0x82584054 = choix de SHOW EDIT, `sub_826CBE70` à 0x825893C4 = SAVE,
`sub_828AC150` depuis 0x826BBE88 = match de l'Univers ; r31 y est le PORTEUR de la fiche, fiche = [r31]) et
`wwe12_arena_pages.cpp` (`Wwe12ArenaChosen/Id/Find/Play`, pages gardées dans l'Univers seulement sur la ligne ARENA de
SHOW EDIT). Réglage `wwe12_universe_added_arenas` (true). **Piège** : ne jamais laisser `g_reload_vs` (« écran VS à
refaire », `sub_828A9898` remet la scène de la préparation à -1) dans l'Univers : rien n'y remet la scène ensuite, le
match chargeait la scène -1 (plantage avant l'entrée dans `sub_822EE080`, lecture de 0x50, ou écran blanc).
`Wwe12ArenaPlay` le remet à false. Remarque de l'utilisateur (pour Mods) : sur Breaking Point, la foule gêne quand la
caméra s'éloigne.

## 42. Matchs par show : contenders en double et cartes incomplètes (1.1, 2026-11-06, vu sur la copie)

Liste d'un joueur (points 2, 4, 9) + capture de Bartók (2 « #1 contender » Divas, Natalya deux fois, SmackDown d'après
TLC) ; l'utilisateur : « des fois 2, des fois 3, des fois 4 » avec 6 demandés.
- **Modèles** (wuniData MTDT, lus en petit-boutiste dans le fichier, 84 octets, +4 = genre ; `sub_826EA830` donne le
  titre visé) : tables 0-12 = PPV (6 modèles), 13 = RAW / SmackDown (32 groupes de 4 ; genres 1, 2, 3, 8, 19 ; le 4e
  toujours genre 4 = main event), 14 = Superstars (12 × 3), 15 = shows d'après un PPV (`sub_826CD010` : 4 modèles,
  tous genre 8 = #1 contender, un par titre). Nos matchs en plus reprenaient ces modèles : contender en double.
  Correctif : les matchs en plus prennent les modèles de la semaine autres que le genre 8 ; après un PPV ils gardent
  leur modèle de la semaine (`t_regular_template`, crochet `sub_826DC6E8` à 0x826F16C8).
- **Cartes incomplètes** : avant une carte (`sub_826EB510`), le jeu met au repos tout catcheur d'une carte des 7
  derniers jours jusqu'au dernier PPV (`sub_826E2340(ensemble, id)` depuis 0x826EB8B4). Avec plus de matchs, la moitié
  de la marque se repose, une place reste « personne » (512), le match est invalide (`sub_826EAAF8`) et la réparation
  du jeu (règle 22, `sub_826F09D0`, un simple entre deux catcheurs libres du classement) ne trouve personne → match
  abandonné. Correctif : pour un match sur le point d'être abandonné seulement, les catcheurs au repos qui ne sont pas
  sur la carte redeviennent libres le temps de la réparation. Ligne de journal par carte : « card of …: x of n valid ».
  Vu : RAW et SmackDown à 6 sur 6 pendant plusieurs semaines, « match 1 had nobody free, 18 rested … booked ».

Note : la table 15 (`sub_826CD010` = « draft ce jour-là ») est celle des **matchs du draft** (en-tête « WWE DRAFT
MATCH », vu le 2026-11-06) ; le genre 8 s'affiche « #1 CONTENDER'S MATCH » dans une semaine normale (table 13).

## 43. News du draft (1.1, 2026-11-06, vu par l'utilisateur sur une copie)

Demande de l'utilisateur : en simulant le draft d'après WrestleMania, on ne savait pas qui changeait de marque. Le draft
se joue au 1er RAW et au 1er SmackDown d'après WrestleMania (matchs « WWE DRAFT MATCH ») ; un catcheur change de marque
(+27 de sa fiche, `sub_82684910(id)`) juste après son match (rien ne change dans `sub_826C0910`). Les marques de tout
l'effectif (`sub_82A33440(k)`, k < 323) sont gardées et comparées après chaque résultat (`sub_826C8690`) et à
l'ouverture du menu Univers, seulement un jour de draft (`sub_826CD010(vue, sub_826CC618(vue))`) ou juste après : chaque
catcheur passé à RAW / SmackDown reçoit une news de type 5 (+14 = 0x52, +15 la marque), textes en 5 langues
(« DRAFTED TO RAW! » / « %s has been drafted to RAW! »). Réglage `wwe12_universe_draft_news` (true). Vu : Cody Rhodes
→ RAW, Triple H → SmackDown dans NEWS (le jeu vide la liste à chaque show : chaque show du draft montre les siens).

## 44. Interférence et scènes de l'Univers : étude (2026-11-13, lecture seule, pas vérifié en jeu)

Demande de l'utilisateur (liste 1.4) : embuscade en coulisses, choix du type d'intervention, cinématiques des autres jeux.
Étude par un agent, sur le code recompilé et `image.bin` ; certitude indiquée.
- **Carte** (sûr) : bits 4-5 de l'octet +4 de l'entrée de carte (104 octets) = mode (`sub_826D4EC8` pose,
  `sub_826D4E68` lit, `sub_826D4F28` teste 1). Mode 1 posé par `sub_826C63D8` / `sub_826C3A18` / `sub_826C1C38` :
  « interférence possible » (en-tête de la ligne : texte 27519 au lieu du type de match, `sub_82554B68`, probable) ;
  mode 2 vient du modèle MTDT (+24 = 1, `sub_826EAEB0`), texte 27520 (probable : « regarder en vainqueur du Rumble »).
  La boîte Oui / Non elle-même n'est pas trouvée.
- **Réponse** (sûr) : l'objet de préparation du match `[x+52]` +48 (veut interférer), +52 (l'interférant, choisi par le
  joueur, qui le joue) → `sub_82546E48` les copie en this+144 / +148 → `sub_82547460` → `sub_826BB878(mgr, id)` :
  mgr+5052 = 1, mgr+5056 = l'interférant (mgr = *0x83231548).
- **Genre d'interférence** (sûr) : `sub_826BCD40` (depuis `sub_826C1578` ← `sub_826C3090`) lit la relation de
  l'interférant avec les 2 adversaires (`sub_826CBCE8`, 5 alliés / 5 rivaux) ; table 0x8203D5C8 : rival des deux = 0,
  allié des deux = 2, sinon 1 ; mode 2 = 3 ; écrit en mgr+5064, puis met en file des scènes WCID par `sub_826DC408(buf,
  liste, n°)` (genre 0 : liste 0 n° 29-31 au hasard, liste 2 n° 44, liste 3 n° 89 ; genre 1 : 48, 43, 89 ; genre 2 :
  47, 44, 94 / 95 ; genre 3 : 49, 45, 97). Avec 5052 posé, les scènes au hasard (`sub_826DBA10`, `sub_826DBCE0`) sont
  sautées.
- **L'entrée en cours de match** (sûr) : `sub_826C93A0` (depuis `sub_823B9B58`, `sub_823F3508`) teste mgr+5052 et
  construit PlayableIFCtrl (`sub_826C98B0`, genre de mgr+5064 par `sub_826BC578`) ; départ `sub_826C99A0`, suivi des
  PV `sub_826C9D88`, arbitre / deux finishers `sub_826C9F40`.
- **WCID** (sûr pour la forme, probable pour le sens) : table des scènes de situation, dans `wuniData.pac` (BPE, « WCI »
  + nombre) : 4 listes de 40, 55, 52, 114 fiches de 564 octets (pointeurs à 0x83231558 ; probablement les moments
  où une scène se joue). Fiche : +0 liste, +2 n° (index + 1), +192..+312 six rôles de 24 octets (CastA-F), +468 un u16
  (32100+, 32200+… selon la liste, sens inconnu). `sub_826DC408` → `sub_826BF660` → `sub_826BD970` remplit les rôles
  (catcheurs choisis par `sub_826DB8F0` / `sub_826DAC88`) dans une case de 596 octets en mgr+16 (+296 = 6 × 20).
- **Histoires** : STYT (136 × 1452 octets) ; liste d'actes {u16 acte, u8 sous-acte, u8 piste} jouée par `sub_826ECE78`
  (journal « Act=… ») ; départ d'une scène `sub_826DF6D8` (« Timing[%d][%2d]:CutScene Start »). Actes : RSC0-3 =
  4000-4399, Season0-6 = 1010-3840, Winning = 6050-9xxx.
- **Inconnu** : comment une fiche WCID ou un acte devient le nom `/EVPx/NNNN` (les chaînes « UNVS/%1d%03d » et
  « UNVS/%04d » n'ont pas de référence directe trouvée).
- **Prochaine expérience** (la plus petite) : `wwe12_game_log` + trois lignes de journal (`sub_826DC408` : liste, n°,
  retour, +2 / +468 ; `sub_826BCD40` : le genre ; `sub_826BF660` : les 6 rôles), puis un match de carte avec
  interférence et un sans : on relie fiche WCID → acte → scène.
- **Estimations** (de l'agent) : embuscade en coulisses 15-25 h (choix 3 h, trouver la scène 3-5 h, imposer les acteurs
  4-6 h, faire perdre la cible 4-8 h : seul levier connu = le vainqueur forcé d'un match SIMULÉ, `sub_826C9050`
  mode 2). Scènes portées au même moment et aux mêmes rôles : WWE '13 2-4 jours si ses formats sont ceux de WWE '12,
  2K14-2K17 des semaines. Story Collection (2K15+) : un système entier à créer.

**Test du 2026-11-13 (sonde `wwe12_universe_scene_probe` + `wwe12_game_log` + `wwe12_dir_log`)** :
- Interférence (sûr) : l'interférant 131, genre 1 → fiches WCID mises en file : liste 1 n° 48 (id 49), liste 2 n° 43
  (id 44), liste 3 n° 89 (id 90). Puis « Timing[1][49]:CutScene Start » et « Act=32203 », « Timing[2][44] » et
  « Act=32307 ». Donc **+468 de la fiche WCID = le numéro d'acte** joué, et le Timing est [liste][id de la fiche].
- Scènes au hasard (sûr) : Timing[0][33] Act=32102, Timing[2][29] Act=32323, Timing[4][46] Act=32432 (la liste 4 est
  lue comme la 3, `sub_826D66F0`). Actes 321xx = liste 0, 322xx = 1, 323xx = 2, 324xx = 3.
- Ces actes ne lisent **aucun** `/EVPx/NNNN` (journal des fichiers vide pendant eux), contrairement aux entrées
  (`/EVP2/139`) et aux victoires (`/EVPA/6139`) : les actes 32xxx viennent d'ailleurs (wuniData.pac ou un paquet déjà
  chargé ; « UNVS/%04d » reste à relier). C'est la prochaine inconnue avant tout portage de scènes.
- Ce que l'utilisateur a vu : 1er match Triple H contre Swagger, interférence avec CM Punk (131) → les actes 32203 et
  32307 sont les scènes de cette interférence (genre 1 : CM Punk ni allié ni rival des deux). 2e match (Cena 139
  contre 218, entrées `/EVP2/139`, `/EVP3/218`, victoire `/EVPA/6139`) : 3 cinématiques = les actes 32102, 32323 et
  32432 tirés au hasard (avant, pendant / après le match).
- **Où sont les actes 32xxx (trouvé le 2026-11-13, sûr)** : dans `pac/m.pac`, groupe **`UN00`** (≈ 7,7 Mo, 30407 × 256
  octets), que le jeu demande en une fois au chargement du match (« /ZMOT/UN00 found » dans le journal des fichiers).
  Ses tables PACH ont pour numéros les actes : 32100-32127, 32200-32239, … (une table par liste WCID). Les scènes de
  l'Univers sont donc des **animations jouées dans l'arène** (rôles + caméra), avec les mouvements propres à chaque
  catcheur dans `/EMD/00NNNNSS` (NNNN = son numéro, SS = 02, 04, 05, 06 ; vu : 00013102 pour CM Punk, 00010202 pour
  Triple H, 00026702 pour Swagger). Pas de fichier `/EVPx/` par acte.
- **Ce que ça ouvre** : (1) l'embuscade peut reprendre un acte existant (une fiche WCID de bagarre en coulisses) imposé
  au moment de l'interférence ; (2) des scènes d'autres jeux seraient des actes ajoutés à une copie servie de `UN00`
  (`m.pac`, par l'overlay de Mods) + des fiches ajoutées à une copie de `WCID` (`wuniData.pac`), seulement si le
  format de WWE '13 est le même (à vérifier : son `m.pac` / `UN00`).
- **Les autres jeux (2026-11-13)** : WWE '13 (dossier extrait `Desktop\WWE13-Recomp-x64\WWE 13`) range ses actes dans
  `pac/mot01.pac` (archive EPK8, entrées de 16 octets), groupe `UN00`, même en-tête que WWE '12 (« PACH 2, 0x4F… ») mais
  bien plus petit (61 unités contre 30407) ; une seule table PACH lisible en clair (actes 32467-32468), le reste
  probablement compressé (BPE, comme ailleurs). SvR 2011 n'a pas de groupe `UN` dans `m.pac`. 2K14-2K17 : seulement en
  ISO (`modmaker_discs.txt`), à lire avec les outils de Mods (lecture d'ISO, BPE). `wuniData.pac` de WWE '13 n'a pas
  la même forme (répertoire de 4000 entrées illisible tel quel : autre format ou chiffré).
- **Actes comparés (2026-11-13, lecteur d'ISO en lecture seule, scripts dans le dossier temporaire de la conversation)** :
  WWE '12 `m.pac` UN00 = **117 actes** (32100-32127, 32200-32239, 32300-32327, 32400-32468, avec des trous). WWE '13
  `mot01.pac` UN00 n'en a plus que 2 (32467-32468) ; 2K14 et 2K15 `mot01.pac` UN00 (≈ 80 Ko) aucun. À la place, ces jeux
  ont des paquets de scènes **`pac/evt/Universe00..03.pac`** (WWE '13) et **`Universe00..09.pac`** (2K15) : leurs scènes
  d'Univers sont des scripts EVP, comme les entrées et les victoires (que le Mod Maker sait déjà porter). 2K16 / 2K17 :
  pas de groupe UN dans les `pac/*.pac` du haut (à regarder dans `pac/evt/`).
- **Piste pour les porter** : dans WWE '12, les actes < 32000 sont des scènes EVP (Season0-6 : 1010-3840 ; RSC0-3 :
  4000-4399) jouées par le même système d'actes (`sub_826ECE78`). Une scène d'un autre jeu pourrait donc devenir un acte
  EVP ajouté à une copie servie d'un `Season*.pac` / `RSC*.pac` (mécanisme de Mods, `sub_827F29F0`), lancé par une fiche
  WCID ajoutée (+468 = son numéro) ou imposé par nous. À vérifier : comment un acte < 32000 trouve son `/EVPx/NNNN`, et
  si les rôles (CastA-F) se remplissent pareil.
- **Suite (2026-11-13)** : un nom de scène EVP se cherche dans **tous** les groupes montés, `/EVP0/N` à `/EVPD/N`
  (journal des fichiers : le jeu essaie EVP0, EVP1… jusqu'au groupe qui l'a) ; un acte EVP ajouté n'a donc besoin que
  d'un numéro libre dans un paquet servi. Les fiches WCID ne mènent qu'aux actes UN00 (32xxx) ou à rien : 71 des 262
  fiches ont l'acte 0 (pas de scène ; autre effet, sans doute relation ou attribut). Les scènes EVP des saisons
  (Season*, RSC*) viennent donc d'un autre chemin, sans doute les histoires (STYT, liste d'actes de `sub_826ECE78`) ;
  aucune n'a été vue dans le test du 2026-11-13. Prochain test utile : jouer des semaines avec une rivalité, la sonde
  et le journal des fichiers allumés, jusqu'à une scène de saison (« Act=1xxx-4xxx » + `/EVPx/` lu) ; il dira quel
  chemin la lance et avec quels rôles.
- **Scènes EVP : qui les lance (étude du code, 2026-11-13, pas vérifié en jeu)** : l'Univers **ne joue jamais** de
  scène Season / RSC (probable). Season0-6 = cinématiques de Road to WrestleMania (1010, 1810 vues en RTWM), RSC0-3 = la
  bibliothèque de scènes de Create a Story (4000 = scène par défaut de `sub_8275A958`). Elles passent par la **table
  des demandes de cinématiques** de la préparation du match (sûr pour la forme) : `*(0x8317C84C) + 7984 + 960` =
  u32 nombre + 16 entrées de 144 octets {+0 genre (moment), +4 aux (souvent l'arène), +8 u32 scène[16], +72 castId[6]
  (0xC800 = personne), +96 [6] rôle, +120 [6] -1}. Aides : remise à zéro `sub_82694FC0`, +1 `sub_82694E28`, genre
  `sub_82694D58`, aux `sub_82694D78`, scène `sub_82694D98(table, i, n)`, catcheur `sub_82694DC0(table, i, id, rôle, x)`.
  Écrite par le Lua de RTWM (« CutScene » `sub_823D4960`, genre 9 ; « CutSceneLoad » `sub_823D62C8`), Create a Story
  (`sub_8275A958`, genre 1) et la tâche de flux 9 (`sub_82676CC0` : genre 9, puis `sub_828CBCF8` sur le gestionnaire de
  scènes `*0x8324DF2C`). Lue par `sub_828D2660(this, genre)` (genres 1, 8-11, 13) ; scripts chargés par `sub_828E2DC0`
  → `sub_825B85B8`. `sub_826ECE78` et STYT n'y touchent pas : les actes UN00 sont des mouvements posés par
  `sub_8247AD50(modèle, acte, sous-acte, piste)`, distribution = 6 u16 à slot+14 de `sub_826BE198()` (`sub_826C0570`).
- **Ce que ça donne** : une embuscade = ajouter une entrée (genre 9, une scène d'attaque RSC, distribution
  {interférant, cible}) dans cette table quand mgr+5052 est posé, si le gestionnaire de scènes tourne dans un match
  d'Univers (inconnu : l'Univers met ctx+12460 = 0, Create a Story teste 4) ; 8-15 h (+5-10 h s'il faut pousser une
  tâche de flux 9 entre la carte et le match). Une scène portée = la même chose avec un numéro libre servi dans une copie
  d'un RSC*.pac ; 15-25 h plus la vérification du format des `Universe*.pac` de WWE '13. **Plus petite expérience** :
  journal sur `sub_828D2660` (genre, nombre, scènes, catcheurs) et sur `sub_82694D98` / `sub_82694DC0` (appelant), puis
  une scène de Create a Story, une de RTWM et un match d'Univers ; ensuite une entrée imposée (scène 4000, {interférant,
  cible}) avant un match d'Univers : « scene script 4000 » + `/EVPx/4000` lu = la voie est bonne.
- **Expérience du 2026-11-13 (cvars de dev `wwe12_universe_scene_table_probe`, `wwe12_universe_scene_inject`)** : un
  match d'Univers ne lit que les genres 1, 8, 10, 11 de la table (jamais 9), et la table est vidée entre l'interférence
  et le match. Une entrée ajoutée juste avant la première lecture (genre 1, scène 4000, l'interférant en rôle 0) **est
  prise** : « scene script 4000 asked », et le jeu **trouve** `/EVPU/4000` et `/EVZU/4000` (RSC0 est monté) ; il ne
  trouve pas `/PGEN/4000`, `/GMEV/4000`, `/PCE6/4000` ni `/EVZU/65535`, puis **écran noir** (jeu figé, arrêté).
  **La voie marche jusqu'au chargement de la scène** ; le blocage vient de ce qui manque autour (son décor / plateau de
  Create a Story, un 2e rôle vide — la cible n'était pas donnée —, ou les scripts PGEN / GMEV). Ensuite : donner la
  cible en rôle 1, comparer avec l'entrée qu'écrit Create a Story pour la même scène (`sub_8275A958`, aux et rôles),
  et choisir une scène d'attaque qui se joue dans l'arène.
- **2e essai (2026-11-13)** : la demande remplie comme Create a Story (aux = l'arène du match, 6 rôles, catcheurs codés
  par `sub_82A342B0(id, 0, 1)` : 512 donne 0xC800, l'interférant en rôle 0). La scène se charge plus loin
  (`/ETEX/0200`, `/CUTR/MINI`, `/SOBJ/3574` et `/SOBJ/5002` trouvés, `/EVPU/4000`, `/EVZU/4000`), « scene script 4000 »,
  passage à 30 i/s, le jeu dessine encore (32 images/s) mais l'**écran reste noir** (jeu arrêté). Hypothèse : une scène
  de Create a Story a besoin de son propre lieu (coulisses : un autre plateau que l'arène du match) et de ses acteurs
  chargés ; à voir avec Mods et un journal de la préparation de Create a Story (quel `/STG/` et quels modèles elle
  charge). L'expérience reste coupée (cvars de dev à 0).
- **3e essai (2026-11-13, scène 4315 de RSC3, celle de la mallette, sur le ring)** : même résultat. L'entrée est lue
  (genre 1, aux 1, rôle 0 = 0x332E pour CM Punk 131, rôles 1-5 = 0xC800), tout se charge (`/EVPX/4315`, `/EVZX/4315`,
  objets 2281, 2053, 5002), « scene script 4315 », puis écran noir. Ce n'est donc pas (seulement) le lieu. Pistes
  restantes : (1) le joueur de scènes ne tourne peut-être qu'en mode Create a Story (`sub_8275A958` pose aussi l'objet
  `sub_8267CF38()` +321..+325, +331 et vide +6200..+6600 ; Create a Story teste ctx+12460 == 4, l'Univers le met à 0) ;
  (2) les rôles 1-5 vides alors que la scène en attend ; (3) le moment : le genre 1 est lu au tout début du match.
  Prochaine étape conseillée : un journal de ces champs pendant une scène de Create a Story jouée normalement, à
  comparer avec l'Univers. Expérience laissée coupée (cvars de dev).
- **4e essai (2026-11-13)** : une scène de Create a Story jouée normalement lit sa table avec la préparation du match
  (`sub_8267CF38()` = 0x8317C850) à +12456 = 2 et +12460 = 4 (puis 7 / 3 ensuite) ; l'Univers, lui, a 2 et 0 au même
  moment. Notre scène imposée avec +12456 = 2 et +12460 = 4 (`wwe12_universe_scene_inject_mode`) est lue, la scène 4000
  se charge (« scene script 4000 ») et le jeu ne fige plus, mais rien ne s'affiche (dit l'utilisateur) et **il enchaîne sur le calendrier de Create a Story**
  (le mode reste celui de Create a Story pour la suite du flux). Il faut donc remettre le mode Univers plus tôt
  (juste après le lancement de la scène, pas à la lecture suivante) ou repérer comment Create a Story revient à son menu.
  Note : avec `wwe12_dir_log`, le journal tourne à 5 Mo (`*.1.log`, `*.2.log`).
- **SvR 2011 (2026-11-13, corrigé : il a bien un Univers)** : ses scènes d'Univers sont dans `pac/evt/wunimot.pac`
  (19 Mo), groupe **`UNVS`**, 134 entrées nommées `%04d` = chiffre de liste + numéro (0001-0020, 1007-1043, 2001-2035,
  3001-3068, plus 9000 et 9100) : c'est exactement le format « UNVS/%1d%03d » encore présent dans l'exe de WWE '12,
  dont le `wunimot.pac` est presque vide (groupe `UNIV` vide). WWE '12 a déplacé ses scènes dans `m.pac` UN00 (117
  actes 32xxx = 32000 + liste × 100 + n, les listes décalées d'une unité). Contenants différents : SvR = PACH + BPE,
  WWE '12 = « ZLIB » (zlib). Aucune scène identique octet pour octet ; à comparer une fois décompressées (même
  contenu renuméroté ? lesquelles manquent dans WWE '12 ?). Si le contenu est le même format, des scènes de SvR 2011
  absentes de WWE '12 pourraient devenir de nouveaux actes UN00 (copie servie de `m.pac`) + de nouvelles fiches WCID
  (copie servie de `wuniData.pac`) : ce sont des scènes du système de WWE '12, donc sans le verrou des scènes EVP.
- **Comparaison (2026-11-13)** : une scène SvR 2011 (`wunimot.pac` UNVS/NNNN) = PACH {0 : « YMKs » (le jeu de mouvements,
  BPE en petit-boutiste : `yukes_bpe.expand(..., False)`, ≈ 64 Ko), 10 : « WCP » (192 octets, les réglages de la scène,
  comme une fiche WCID)}. Un acte de WWE '12 (`m.pac` UN00) = « ZLIB » + zlib → un autre format de mouvements (os
  nommés, « root »). Pas comparables tels quels : il faudrait convertir les mouvements YMK de SvR vers le format de
  WWE '12 (le Mod Maker convertit déjà des prises de SvR) ; on ne sait donc pas encore lesquelles des 134 scènes de
  SvR 2011 manquent dans les 117 de WWE '12.
- **WWE '13 / 2K** : `pac/evt/Universe00-03.pac` (WWE '13, 19 Mo en tout), `Universe00-09.pac` (2K14 : 01-03 vus ; 2K15),
  au format xcompressé EPK8 (signature 0F F5 12 ED, comme leurs Entrance / Winning) que le Mod Maker sait déjà ouvrir
  (`entrance13.h`, `svrfmt/xcompress`). 2K16 / 2K17 : une scène par paquet (`pac/evt/NNNNN.pac`). Ce sont des scènes
  EVP : pour les jouer dans l'Univers de WWE '12, il faut d'abord régler l'affichage des scènes EVP dans un match
  d'Univers (les 4 essais ci-dessus).
- **SvR 2011 contre WWE '12, scène par scène (2026-11-13, hors jeu)** : chaque scène UNVS de SvR porte dans sa banque
  YMKs (id des pistes) son **numéro d'acte**, à la même règle que WWE '12 (UNVS 0001 = acte 32100). Comparaison par
  acteurs (pistes 0-59 ; la caméra est 66 dans SvR, 60-62 dans WWE '12) et durée (2 × images à 30 Hz contre la
  dernière clé YANM à 60 Hz, ±4) :
  - **85 scènes identiques** (même acte, mêmes acteurs, même durée) : rien à gagner ;
  - **13 actes changés** (même numéro, autre scène dans WWE '12) : 0001, 0008, 1043, 2007, 2009, 2011, 2029, 3001,
    3009, 3027, 3030, 3039, 3042 ;
  - **34 scènes absentes de WWE '12** (acte retiré) : 0010 (5 acteurs, 20 s) ; **1019-1042** (20 scènes de liste 1,
    toutes de 10 s, 2 à 4 catcheurs) ; **2021-2035** (11 scènes courtes de liste 2, 3-7 s, 1 catcheur, parfois un objet
    6) ; 3024 (4 catcheurs, 20 s), 3044 (4, 8 s), 3051 (2, 8 s). Aucune n'est un acte de WWE '12 renuméroté.
  - WWE '12 a 30 actes que SvR n'a pas (32120-32127, 32200-32206, 32303-32304, 32407, 32421-32424, 32455-32468).
  Donc jusqu'à **47 scènes de SvR 2011** à porter. Ce qu'elles montrent reste à voir (le joueur les reconnaîtra).
  Pour en porter une : convertir sa banque YMKs en acte WWE '12 (en-tête + un bloc YANM par objet, caméra 66 → 60-62 ;
  le Mod Maker le fait déjà pour les entrées SvR, `svr11_entrance.h` BodyBlock / CameraBlock), l'ajouter à une copie
  servie de `m.pac` UN00 sous un numéro libre, et ajouter une fiche WCID (564 octets) faite d'après sa WCP (192 octets,
  autre format) dans une copie servie de `wuniData.pac`. Outils : `svrscn.py`, `durs.py` (dossier temporaire de la
  conversation, `yanm_decode.py` de Kaiko).
- **Chargement des actes UN00 (étude du code, 2026-11-13, pas vérifié en jeu)** : `sub_826EDAF0` (et `sub_822B6A70`)
  cherche « /ZMOT/UN00 » (chaîne 0x82005EE8, `sub_827D98D8`), crée un objet de lecture `sub_82486470(obj, gestionnaire
  de mouvements = sub_8246DF00(*(0x8317B870)), allocateur sub_8267D450(), genre 1)` (vtable 0x820189C0) puis lance la
  lecture (`sub_827DB078`). À la fin de la lecture, `sub_824868F8(obj)` parcourt l'arbre PACH et **inscrit chaque acte
  dans le gestionnaire** : case `sub_8246E8C8(gest, n°, r20, r22)`, fiche `sub_8246E000(case, n°)`, puis
  `sub_82486648(fiche, données décompressées, obj+48, obj+52)` (fiche +8 = données, +2 = nombre de blocs, +4 = table
  tirée des blocs). Le jeu ne relit donc pas le PACH ensuite : une scène ajoutée doit être **inscrite** de la même
  façon, juste après `sub_824868F8` (crochet), avec ses données dans la mémoire du jeu. Une demande d'acte :
  `sub_8247AD50(modèle, acte, sous-acte, piste)` → `sub_8247A7E8` ; le mouvement est cherché par un appel virtuel
  (+92) du gestionnaire (`sub_82475770`).
- **Coût estimé pour une 1re scène SvR jouée** : inscrire un acte (crochet, 1-2 jours, à vérifier en échangeant
  deux actes de WWE '12) ; convertir sa banque YMKs en acte (2-3 jours, d'après `svr11_entrance.h`) ; la fiche WCID qui
  la fait jouer (1 jour). Pas faisable proprement avant le 2026-11-19 ; à reprendre après.
- **Test du 2026-11-13 (`wwe12_universe_act_swap_from/_to`, journal du lecteur)** : le lecteur UN00 (genre 1) ne
  charge **que les actes choisis pour le match** (5 vus : 32411, 32432, 32323, 32209, 32124), inscrits par
  `sub_82486648(fiche, données décompressées)` ; les autres numéros n'existent pas dans le gestionnaire (d'où « act
  32121 not found »). Donc pour jouer une scène à nous : remplacer, dans `sub_82486648`, les données d'un acte choisi
  par les nôtres (en mémoire du jeu ; le jeu libère les siennes ensuite), ou faire choisir un numéro nouveau (fiche
  WCID + lecture d'un PACH servi). Forme d'un acte : un enregistrement (en-tête 0x50 + 0x28 × blocs, genre +0x20 = 3
  ou 149), un bloc par piste nommé `%04d%04d` (x, y) comme les entrées converties par `svr11_entrance.h` : y 0-59 = un
  rôle (catcheur, bloc YANM « modèle » mode 2), 60 / 61 / 62 = caméra (2-3 pistes chacun). SvR 2011 a 60, 61 et 66 :
  la correspondance caméra 62 ↔ 66 est à trouver. Les essais en jeu seront nombreux (chaque erreur de conversion se
  voit seulement à l'écran).
- **Scènes de SvR 2011 jouées dans WWE '12 (2026-11-13, vu en jeu par l'utilisateur)** : `wwe12_universe_more_scenes`
  (coupé par défaut) + `wwe12_universe_more_scenes_chance` (%). Les scènes converties sont des fichiers
  `<données>/universe_scenes/<acte>.bin` (enregistrement d'acte décompressé, fait par `tools/dev/svr_scene_convert.cpp`
  avec `svr11_entrance.h` : corps BodyBlock sur le modèle de l'entrée 100 de Nyujyo0.pac, caméras CameraBlock
  renommées « Camera<n> », caméra 66 de SvR → 62, caméras manquantes recopiées, en-tête de l'acte 32100). Quand le
  lecteur UN00 inscrit un acte du jeu (`sub_82486648`), ses données sont remplacées au hasard par une scène à nous de la
  même liste (centaine de l'acte) et **exactement les mêmes rôles** (blocs y < 60 ; les objets y ≥ 6 comptent).
  34 scènes converties (sur 47 : 9 avec des objets pas gérés, 4 laissées car leur objet 6 serait pris pour un corps).
  Test : l'acte 32456 a joué la scène SvR 32448, « c'était bien » ; dans un match TLC, les tables / échelles restaient
  sur le ring et les catcheurs les traversaient un peu. Les données du jeu ne partent pas dans le zip : pour les
  joueurs, la conversion devra se faire chez eux depuis leur SvR 2011 (Mod Maker), à faire.
- **Plus de scènes, suite (2026-11-13, pas encore vu en jeu)** : (1) une scène ajoutée remplace aussi un acte du jeu qui a
  des objets (y 6-59 : accessoires, arbitre…) : les blocs d'objets de l'acte du jeu sont ajoutés aux nôtres
  (`WithGameObjects`), seuls les rôles 0-5 doivent être les mêmes ; (2) les 13 scènes SvR à objets sont converties sans
  leurs objets (47 en tout) ; (3) **WWE '13** : `pac/evt/Universe00-03.pac` (xcompressés, `tools/dev/evt_dump.cpp`) =
  **106 scènes** EVP + EVZ (5000-5022 attaques, 5200-5213, 5400-5415 managers / trahisons, 5600-5661 après-match,
  chaises, ceintures, félicitations…), toutes **sur le ring ou autour**, avec des plans (blocs `%04d%04d` = plan × 5,
  sous-caméra) : `tools/dev/w13_scene_convert.cpp` en fait des actes WWE '12 (personnages → rôles 0-5 dans l'ordre du
  script, caméra 0-2 → 60-62, plans mis bout à bout : rotations gardées, positions refaites en absolu puis requantifiées,
  jambes IK cuites ; objets, cordes, objet global et événements laissés, sauf la fin de caméra 254). 106 / 106
  converties ; rangées par nom : félicitations / poignées de main / après-match → liste 3 (324xx), le reste → liste 0
  (321xx) (à vérifier : quelle liste = quel moment). Fichiers de test : `Documents/wwe12_test/universe_scenes` (153,
  28 Mo). 2K14-2K17 : pas encore regardés (formats proches pour 2K14 ; 2K15+ créneaux de 788 octets).
- **Arrêt le 2026-11-13 (décision de l'utilisateur : « autant laisser le jeu comme il est »)** : tout reste coupé par
  défaut (`wwe12_universe_more_scenes`, `wwe12_universe_always_scenes`, `wwe12_universe_more_scenes_only`) ; sans eux, le
  jeu est celui de base. Dernier état : nos scènes sont bien inscrites (données décompressées pour `sub_82486648`, copies
  emballées remplacées : « ZLIB » à blocs stockés pour la complète, BPE stocké pour la légère, mémoire du tas du jeu),
  mais le jeu **saute** la cinématique (« CutScene Start » puis aucun « Act=… », match aussitôt) ; l'action a quand même
  lieu (un catcheur au sol au début du match). La première « réussite » (acte 32456 → SvR 32448) n'en était pas une :
  le jeu avait joué un autre acte (32464). Prochain essai prévu, pas fait : scènes témoins (`*_w12ref.bin` = actes de
  WWE '12 eux-mêmes, `--wwe12_universe_more_scenes_only=w12ref`) dans un match de carte sans entrées (les matchs avec
  entrées ne chargent aucune scène) : s'ils sautent aussi, c'est le chemin (copie légère / table de `sub_82486648` /
  lecture à la demande), sinon la conversion. Une copie légère (« light », paire = BPE) est la même forme que la
  complète avec des blocs réduits (32100 : 3904 contre 34240 octets).

## 45. NXT, 4e show de la semaine (2026-11-13, `wwe12_universe_nxt`, coupé par défaut, pas fini)

- Le jeu a un show 3 caché « NXT » (fiche U + 27360 + 3 × 984 : marques 0 et 1, logo 3, matchup 3, modèles de match
  table 14 groupe 1 = vide). Mis un jour de semaine (U + 0xDE00), il a sa carte et son logo (vu en jeu).
- Avec le réglage : NXT dans EDIT CALENDAR, SCHEDULE (Y) et MATCHES PER SHOW (clé 3 de universe_shows.txt).
  Réglage coupé = exactement la 1.3.0 (les crochets passent la main au jeu).
- Le booker : la fabrique `sub_826EB218` donne aux shows 3-9 le booker de RAW, qui a « show 0 » écrit en dur à deux
  endroits : son constructeur `sub_826F1308(this, 0)` (titres du show) et sa carte `sub_826F1DA8` → `sub_826F1CF0(r6 = 0)`
  → `sub_826F15E8(.., show, vue)`. Nos crochets donnent 3 aux deux pour le booker de NXT (repéré à sa création, le
  même adresse est ensuite réutilisée par les autres bookers : remis à zéro à chaque création). La fiche de NXT reçoit
  la marque `wwe12_universe_nxt_brand` (2 = NXT, 13 catcheurs dans la copie) et les modèles de match de RAW (table 14
  vide : plantage vu, lecture d'un modèle NULL).
- Reste faux : la carte prend toujours des paires de catcheurs RAW / SmackDown (marques 0 / 1). La fiche de NXT est
  bien lue avec la marque 2 (sonde `sub_826CC0B8`, fiche 831C6410), mais le choix des catcheurs ne passe pas par elle :
  à chercher dans les étapes des modèles (`sub_826DC758`, `sub_826EFF28` / `sub_826EFDA8`, filtres vtable 0x8203E3A0
  marque +8 / 0x8203E3A8 show +8, `sub_829C9848` = poser le +8). Les journaux « NXT probe » / « NXT card » ne
  tournent qu'avec le réglage.

## 46. Étude « Univers ultime » (2026-11-13, lecture du code par 3 agents, rien d'essayé en jeu)

**Booking d'un show** (sûr sauf mention) :
- Job `sub_826EB510` : contexte de 45836 octets (`sub_826E1E30` : +0 libre / pris pour 373 catcheurs, +1492 classements
  des titres 964 octets × titre, 30 × 32 octets, nombre à +960 ; +23664 2e jeu, sans doute équipes), une entrée de
  travail de 48 octets par match (vtbl[4]), repos des catcheurs d'une carte des 7 derniers jours, matchs édités gardés
  (booker +11132), puis la **table de règles 0x8203E680** (25 × {mode, règle par match, règle de carte}), validité
  `sub_826EAAF8`. Fiches de 1320 octets à booker + 20 + i × 1320 (+0 type, +4 titre, places à +40 + k × 32).
- Modèles MTDT : 17 tables « WMT » pointées en **0x83231590** (`sub_826D6800`), groupes de 508 octets, fiches de 84 :
  +4 genre (titre par `sub_826EA830` ; **match de titre seulement pour les genres 9-15**, `sub_826EF8D8` : les shows de
  la semaine n'en ont jamais), +8 catégorie, +12 format (1 simple, 4 équipes, 8 triple, 9 fatal 4, 13 six, 15 Rumble),
  +20 dix créneaux {u8 code, u8, u16 param}. Tables 0-12 PPV, 13 semaine (32 × 4), 14 Superstars, 15 draft, 16 histoires.
- Le groupe de la semaine **n'est pas tiré au hasard** : `sub_826CC020` fait +902 += 1 (les 32 cartes dans l'ordre).
- Codes des créneaux : 0 champion / n-ième du classement, 1/2 vainqueur / perdant d'un match passé, 3/4 et 19/20 choix
  par relation, 5 catcheur fixe, 7-14 rangs des titres, 15 vainqueur du Rumble (probable), 21/22 même / autre camp
  (+29) à ±2 rangs au hasard, **23 adversaire mystère** (au hasard, pas de match depuis 28 jours, `sub_826EFDA8`),
  24 distribution d'histoire. Filtres chaînés (`sub_826E19E0`), choix uniforme `sub_826E1D68`.
- Stipulation : `sub_826DC758(cat, fmt)` ; cat 18-20 = au hasard dans la liste {pointeur, nombre} à 0x8203DC18 + fmt × 8 (simple : 0, 43, 49, 54,
  55, 59, 60, 67, 68, 72) ; rand = `sub_827E0268`, jet en % = `sub_826D28D0`.

**Rivalités, relations, scènes** :
- Pas d'objet « rivalité » : une **histoire** (16 places, `sub_826CCFA8(vue, i)`) + les relations. Départ chaque jour
  `sub_826C83D8` → `sub_826E9338` (au hasard parmi les possibles) → `sub_826E8010` ; suite après un match
  `sub_826E8CC0` (issue 0-3, acte suivant, news, 6 effets : relation ±1, octet +29 du catcheur = 0/1 (probable :
  gentil / méchant), former / casser une équipe) ; annulation `sub_826E8F60`.
- Relations : 180 fiches de 40 octets (5 alliés, 5 rivaux), valeur −5..+5 (`sub_826CBCE8`), changée pas à pas par
  `sub_826CD7F0` ; mise à jour hebdomadaire `sub_826C8690` (deltas des scènes jouées).
- Fiche WCID (564 octets) : +2 n°, +166 priorité, +192 + 24 × r rôles (+6 points de classement, +8 + 2k relation),
  +336 six conditions (`sub_826DA208`, codes 0-127), +408..+450 filtres de type de match (`sub_826CA5B8`), +456/+457
  rôles du tirage, **+458..+461 chance en % selon (+29 de A, +29 de B)** (`sub_826CA4E8`), +464..+466 fiche de
  remplacement, +468 acte. **Une scène par moment** (0 avant, 1 interférence, 2 juste après la cloche, 3/4 après ;
  0 et 1 s'excluent) : 4 au plus par match. Choix : `sub_826C1578` (histoires d'abord, interférence, puis scènes au
  hasard seulement si rien d'autre).

**Scènes ajoutées sautées : cause trouvée** — le n° d'acte est écrit DANS les données (+0x4C, texte) et sert de clé
à chaque bloc (`sub_82486648` → `sub_8246FC70`, recherche `sub_8246E900`) : nos données gardaient leur propre n°.
Corrigé (d3dae20) : le n° de l'acte remplacé est écrit ; copie légère laissée au jeu (décompressée sans contrôle de
taille, `sub_827E1428`). Pas encore revu en jeu.

**Leviers repérés (du moins risqué au plus risqué)** : chance des scènes × k (`sub_826CA4E8`, < 100) ; groupe de la
semaine au hasard (`sub_826CC020`) ; stipulations au hasard (après `sub_826DC758`, listes valides par format) ;
surprises / retours (comme le code 23) ; prétendants inattendus (décaler le rang, `sub_826E1E60`) ; plus d'histoires
en même temps (`sub_826C83D8`) ; retournements et trahisons après un match (+29, `sub_826CD7F0`) avec news ; 5 scènes
par match (exclusion 0/1, `sub_826DBA10`) ; scènes dans plus de types de match (`sub_826CA5B8`, risque d'objets).

**Fait (2026-11-13, pas encore vu en jeu) : « Univers imprévisible »** — ligne UNPREDICTABLE UNIVERSE / UNIVERS
IMPRÉVISIBLE de UNIVERSE OPTIONS (`wwe12_universe_chaos` 0 = le jeu (défaut), 1 un peu, 2 beaucoup, 3 folie ; réglages
fins `wwe12_universe_chaos_*`, -1 = celui du niveau). Chances par niveau (1 / 2 / 3) :
- ordre des cartes au hasard 35 / 70 / 100 % (`sub_826CC020`, groupe +902 tiré, ni le suivant ni le dernier) ;
- stipulation sur un match normal 10 / 20 / 35 % (après `sub_826DC758`, appel de `sub_826F15E8` seulement, pas pour
  un match d'histoire ; listes du jeu par format) ;
- prétendant inattendu 15 / 25 / 40 % par créneau de classement (`sub_826EF468` : param + 1..3, remis après) ;
- adversaire mystère « ??? » 6 / 12 / 20 % des simples sans titre ni histoire (place +28 = 1 avant `sub_826EAEB0`) ;
- retournement après un match 3 / 6 / 12 % (+29 inversé, valeur « gentil » = celle de John Cena ; news du jeu 9 Fan
  Favorite / 8 « Why %s Why? », par `FlushNews`, chemin `kNativeEvent`) ;
- trahison après un match par équipes perdu 10 / 20 / 35 % (relations −5 dans les deux sens, news 2 New Rivalry) ;
- scènes du jeu × 1,5 / 2 / 3 (`sub_826CA4E8`, plafond 99) ;
- 2e essai de départ d'histoire 15 / 30 / 50 % des jours (`sub_826C83D8`).
Avec 0, rien ne change (vérifié dans le code : chaque crochet appelle l'original et ne fait rien si la chance est 0 ;
scènes × 100 %).
**À vérifier en jeu (niveau 3, une sauvegarde de test)** : MATCH CARDS de 2-3 semaines (stipulations, « ??? », ordre
des cartes) ; news après une semaine simulée (retournements, nouvelles rivalités) ; un match joué (plus de scènes) ;
journal : lignes « [univers] chaos: ». Doutes : sens exact de +29 (gentil / méchant : pris de Cena) ; types de news
8 / 9 / 2 lus d'après l'ordre des textes ; le drapeau mystère sur un match déjà rempli (le jeu le pose d'ordinaire
avec un catcheur tiré par le code 23).
Relecture du code par un agent (2026-11-13), corrigée : copies des scènes ajoutées dans le tas système (le jeu ne les
libère pas : réutilisables d'un match à l'autre ; des copies dans le tas du jeu auraient été libérées avec lui), plus
de copie BPE ; fichiers de scène vérifiés au chargement ; prétendants seulement sur les créneaux de code 0 (un code 16
modifié restait vide), sous verrou (modèle partagé) ; valeur « gentil » de Cena gardée de la 1re lecture ; RETOUR dans
la liste des niveaux (4 lignes = 2 colonnes). Avec les réglages par défaut, aucun changement trouvé par la relecture.

## 47. L'Univers de WWE '13 et des 2K (2026-11-13, lecture de leurs données et textes par 2 agents, rien en jeu)

On ne lit pas le CODE de ces jeux (il faudrait les recompiler comme WWE '12) : seulement leurs fichiers, sur les disques
du joueur. Sorties et scripts dans le dossier temporaire de la conversation (`w13study/`, `k2study/`).

**WWE '13** (sûr pour les formats, petit-boutiste comme WWE '12) :
- `wuniData.pac` (EPK8 xcompressé, groupe WWEU) : UWBL, MTDT, STYT, STRE ; plus de WCID.
- **UWBL = WCID** : 171 fiches de 4628 octets dont les ~466 premiers octets ont la disposition de WCID (rôles +192,
  conditions +336, chances +458, acte +468). 137 fiches = les mêmes (liste, n°) que WWE '12, mêmes chances, **seul
  l'acte change : 32100 → scène EVP 5000, 32101 → 5001…** : les scènes de WWE '13 sont les **mêmes moments** que les
  actes de WWE '12, refaits en EVP (correspondance exacte : `w13study/wcid_w12_vs_uwbl_w13.txt`). Listes : 0 = 5000-5022,
  1 (interférence) = 5200-5213, 2 = 5400-5415, 3 (après) = 5600-5661. 34 fiches nouvelles, surtout vers des scènes WSD
  4xxx (bibliothèque Create a Story de WWE '13, pas converties). Les 106 scènes converties sont maintenant nommées
  d'après l'acte de WWE '12 qu'elles refont (fichiers de test `<acte>_w13_<scène>.bin`).
- **MTDT** : même fiche de 84 octets, groupes de 10 places (844 octets) ; semaine 20 groupes × 5 matchs (80 fiches
  nouvelles), PPV 3 × 7, 16 thèmes de PPV (tables 16-31) ; codes de place 25-42 nouveaux. +16 = en-tête de carte
  (27139 + valeur) probable.
- STYT : autre format (206 × 6584 octets), pas importable sans convertisseur.
- Textes : pas de nouveau genre de news ; nouveautés : STORY OPTIONS (histoires par genre), CONTENDERSHIP par catcheur,
  ALLIES / RIVALS (FEUD MANAGER), INJURIES, PPV personnalisés (thèmes INFERNO / ENDURANCE / OUTNUMBERED / BREAKING POINT,
  co-organisation, jour de diffusion), choix pendant une scène (« Shake his hand / Turn on him »).

**2K14-2K17** (textes, sûr ; ce que fait le moteur : deviné) :
- 2K14 : créateur de rivalités (durée, PPV final), pages rivalités en cours / passées, STORY OPTIONS, édition des shows,
  thèmes de PPV (King of the Ring…), en-têtes PRE-SHOW / HIGHLIGHT / RIVALRY MATCH, **~130 news de rivalité** (contre ~20).
- 2K15 : Story Collection (~880 histoires), rivalités spéciales (Rumble, Streak, Survivor Series), relations niveau 1-5,
  ~530 news.
- 2K16 : effets de statut (HOT / COLD STREAK, MOMENTUM, CONQUEROR…), traits de personnalité, blessures par partie du
  corps en 3 niveaux, news de blessure (champion / prétendant blessé, remplacé).
- 2K17 (360) : EDIT RIVALRY, news de classement ; pas de promos sur 360.
- Absent partout : notes / audiences des shows, budget, retraites.

**Classement pour WWE '12 (intérêt / effort, deviné)** : 1) news de rivalité hebdomadaires (8-14 h) ; 2) clause de
revanche et arc de titre (6-10 h) ; 3) retours surprise / débuts en « ??? » (6-10 h, s'appuie sur le mystère) ;
4) en-têtes HIGHLIGHT / RIVALRY MATCH (RESERVE_03-06 libres, 3-6 h) ; 5) séries chaudes / froides (10-20 h) ;
6) blessures graves avec semaines d'absence, champion blessé (15-25 h) ; 7) STORY OPTIONS (6-10 h) ; 8) thèmes de PPV
(8-12 h) ; 9) cartes de la semaine de WWE '13 en données (4-6 h + Mod Maker) ; plus tard : créateur de rivalités
(25-40 h), shows / rosters personnalisés (20 h+). Toute donnée d'un autre jeu doit être lue chez le joueur (Mod Maker).

**Fait ensuite (2026-11-13, pas vu en jeu), avec l'Univers imprévisible dès « un peu » (réglages propres :
`wwe12_universe_rivalry_news`, `_surprise_returns`, `_rematches`, `_rivalry_header`, -1 = suivre le niveau)** :
- news de rivalité, une par semaine au plus : deux rivaux (niveau 2+, fiche de relations +20..+36) qui se sont
  affrontés en simple depuis 28 jours (nouvelles lignes « vs a b gagnant jour » écrites après chaque simple) :
  DOMINATION (3 victoires ou plus sans défaite), LA REVANCHE (le dernier vainqueur avait perdu la fois d'avant), sinon
  LA GUERRE CONTINUE ;
- retour surprise : un blessé guéri (Universe +92 bit 31 effacé d'un jour à l'autre) remplace un des deux catcheurs
  d'un simple sans titre ni histoire de la prochaine carte de son show, caché en « ??? » ; news RETOUR SURPRISE quand
  le match est joué (28 jours pour trouver sa place) ;
- clause de revanche : un titre simple perdu depuis 21 jours au plus (lignes « title ») : l'ancien champion affronte
  le nouveau pour le titre sur la prochaine carte du show (un simple sans titre ni histoire repris), news CLAUSE DE
  REVANCHE, une fois (ligne « rematch titre ancien jour ») ;
- MATCH DE RIVALITÉ : en-tête de MATCH CARDS pour un simple entre rivaux (niveau 2+).
Relecture par un agent, corrigée : pas de « ??? » ajouté sur un match de revanche ou de retour ; lignes « vs »
écrites seulement si les news de rivalité sont actives (réglages coupés = rien d'écrit) ; MATCH DE RIVALITÉ seulement
à la place de MATCH #n / MAIN EVENT (entrée +6 1-9) et jamais sur un adversaire caché ; état oublié quand une autre
sauvegarde est chargée (jour qui recule ou saute de plus d'une semaine) ; une news de rivalité par rencontre (paire vue
cette semaine) ; pas de revanche sans fin (titre repris dans une revanche) ; news de retour quel que soit le résultat.
Les news de rivalité et les retours demandent `wwe12_universe_more_news` (actif par défaut).

**Test du 2026-11-13 au niveau « folie » (journal + captures de l'utilisateur)** : stipulations, ordre des cartes,
« ??? », prétendants, 2e histoire, news de rivalité : vus dans le journal, sans plantage. **Une scène ajoutée a
vraiment joué** (Act=32119 = WWE '13 5002 ; une 2e avec Undertaker), mais corps mal placés (Christian enfoncé dans le
ring, Undertaker qui flotte) : **l'ordre des personnages du script de WWE '13 n'est pas celui des rôles de WWE '12**
(5633 : nos rôles 0 / 1 = les 1 / 0 de l'acte 32432). Corrigé dans les fichiers de test en comparant la position de
départ de « Bip » de chaque rôle avec l'acte de WWE '12 que la scène refait (`reorder_roles.py`, dossier temporaire ;
49 scènes remises dans l'ordre, 54 déjà bonnes, 3 sans acte) ; à faire aussi dans le futur convertisseur du Mod Maker.
SmackDown à 2 matchs : deux créneaux de classement poussés sur le même rang (même catcheur deux fois, match jeté) :
corrigé (un créneau au plus, rang existant et libre, 052a38f).
Revu en jeu après la remise en ordre : catcheurs debout et bien orientés, mais **décalés** (WWE '13 5012, qui refait
l'acte 32115, jouée à la place de 32102 : Morrison frappe dans le vide loin de The Miz) : le jeu place les catcheurs au
départ de l'acte qu'il a choisi. Désormais une scène ajoutée ne remplace **que l'acte qu'elle refait** (numéro du
fichier) ; `wwe12_universe_more_scenes_any_act` (dev) rend l'ancienne façon. Conséquence : les scènes SvR 2011
absentes de WWE '12 (sans acte équivalent) ne passent plus ; les scènes de WWE '13 (106, toutes des remakes) et les 13
SvR « changées » (même numéro) restent.

## 48. Tournoi pour un titre vacant, booking, type d'intervention (2026-11-13, pas encore vus en jeu)

Avec l'Univers imprévisible (dès « un peu ») ou leurs réglages (`wwe12_universe_tournaments`,
`wwe12_universe_chaos_rivals`, `wwe12_universe_interference_choice`, -1 = suivre le niveau) :
- **Tournoi** : TITLE MANAGEMENT > X VACATE TITLE marche pour un titre simple d'un show s'il y a 4 prétendants libres
  (classement du titre, `sub_826D2508`) ; la place 0 qui devient « personne » (`sub_82A3A060`) lance le tournoi :
  demi-finales 1 c. 4 et 2 c. 3 sur la prochaine carte du show (en-tête TOURNOI : DEMI-FINALE), puis finale = match du
  titre ; news TOURNOI ANNONCÉ / FINALE DU TOURNOI. Pendant ce temps : la place « champion » des modèles (code 0,
  param 1) prend le 1er rang libre (dans le classement), les matchs de titre du jeu pour ce titre ne sont plus des
  matchs de titre. Abandonné après 42 jours : nouveau tournoi, ou le 1er du classement couronné (jamais vacant pour
  de bon). Lignes « tourney titre jour a b c d », « tourneysf titre jour vainqueur ».
- **Booking** : un simple sans titre ni histoire peut devenir un match entre rivaux (un rival libre du même show et du
  même genre, le plus fort d'abord, 30 / 50 / 70 %) ; un show ne remet pas le même simple que sur sa carte précédente
  (sauf rivaux : un autre catcheur libre du show et du genre au hasard).
- **Type d'intervention** : après OUI à « intervenir ? » (boîte oui / non du jeu, texte 27916), la même boîte demande
  « Attaquer les deux adversaires ? » (OUI = genre 0) sinon « Aider ton allié ? » (OUI = genre 2, NON = genre 1,
  distraire l'arbitre) ; le genre est imposé dans `sub_826BCD40` par ses deux lectures de relation (`sub_826CBCE8`),
  seulement pour l'intervenant choisi (mgr +5056) ; le jeu joue ses propres scènes et son comportement. Embuscade seule
  / attaque seulement après le match : pas faites (il faudrait couper l'intervenant pendant le match, inconnu).
Relu par un agent ; corrections faites (vacant jamais pour de bon, place « champion » bornée, genre d'intervention
lié à l'intervenant, pas de question répétée, rotation des paires par jour de carte).
Test du 2026-11-13 (niveau « beaucoup ») : UNIVERSE OPTIONS à 6 lignes s'affichait sur 2 colonnes qui se
chevauchent : remis à 5 lignes (RETOUR retiré, B revient). Le titre WWE rendu vacant : **le jeu vide le classement
du titre avec le champion**, le tournoi n'a trouvé personne (« 0 free contenders ») et RAW est resté avec un titre
vacant (1 seul match). Corrigé : les 4 têtes de série sont prises juste avant (`sub_82A3A060`, place 0 → personne,
tous les chemins : X VACATE TITLE et le vidage de TITLE MANAGEMENT `sub_82564DD0`) ; sans 4 prétendants, le titre
n'est pas rendu vacant. Reste : pendant le tournoi, le classement vide du titre laisse sans catcheur la place
« champion » des modèles (le match peut sauter).
2e test : **tournoi vu de bout en bout** (titre WWE vacant, demi-finales 322 c. 102 et 139 c. 53, finale 139 c. 102,
102 champion au jour 77). Retouches : en-têtes des matchs placés (MATCH #n, finale MAIN EVENT : la finale gardait
« #1 CONTENDER'S MATCH » du match repris), l'ancien champion n'est plus tête de série ; la boîte à choix en 2 colonnes
(notre `PlaceManyChoices`) réduit son texte quand les lignes sont longues (UNIVERSE OPTIONS se chevauchait encore).
**Titre vacant au choix (2026-11-13, demande de l'utilisateur : « pas obligé de faire un tournoi, comme dans les 2K »)** :
avec l'Univers imprévisible, VACATE TITLE marche pour un titre simple d'un show (même sans 4 prétendants) ; au retour
sur le menu de l'Univers (fin de TITLE MANAGEMENT), la boîte demande « Le titre est vacant. Comment désigner le
prochain champion ? » : TOURNOI À 4 ou LAISSER VACANT (moins de 4 prétendants : vacant, message). Vacant : le titre
se gagne dans un match de titre (PPV) ou se redonne dans EDIT TITLES ; les matchs de titre du jeu ne sont retirés
que pendant un tournoi ouvert. Tournoi abandonné (42 jours) : un nouveau si 4 sont libres, sinon « tourneyend » et le
titre reste vacant.

**Défauts 1.4 (2026-11-17, décision de l'utilisateur)** : news de rivalité, retours surprise et clause de revanche actifs dans le jeu de base (`wwe12_universe_rivalry_news`, `_surprise_returns`, `_rematches` = 1), sans l'Univers imprévisible ; le reste (en-tête RIVALRY MATCH, titre vacant / tournoi, choix de l'interférence, booking) suit toujours son niveau.

**Idée pour plus tard (utilisateur, 2026-11-20)** : choisir le mois de départ de l'Univers. Piste : question dans
EDIT UNIVERSE à la remise à zéro, compteur de jours U + 0xDDC4 mis à mois × 28 (mois = jour / 28 % 12) **avant** la
génération des cartes du premier mois (sinon celles de janvier restent) ; une partie en cours ne change pas. Pas commencé.

**SmackDown à 0-1 match (1.5, 2026-11-20, demandé par l'utilisateur)** : avec le nombre de matchs du jeu (MATCHES PER
SHOW non réglé), SmackDown avait souvent 0 à 2 matchs (journal 2.0 : RAW 4/4, Superstars 2-3, SmackDown absent ou
« 1/2 »). Cause : la règle de repos du jeu (§42, catcheurs d'une carte des 7 derniers jours) vide la petite équipe
SmackDown, et notre réparation (un reposé revient pour un match sur le point d'être jeté) n'était active qu'avec un
nombre réglé. Correctif : réparation pour toutes les cartes de la semaine, `wwe12_universe_rested_repair` (true ;
false = avant 1.5). Ligne de journal par carte « card of …: x of n valid » maintenant toujours écrite. Compilé
plus tard, pas encore vu en jeu.
Test du 2026-11-20 (copie wwe12_test) : la réparation ne suffit pas, SmackDown reste à 0-1 match sur 4 alors que ses
26 catcheurs ne sont presque pas au repos (les reposés de sa carte sont des catcheurs de RAW). Cause trouvée : dans
cette copie, le World Heavyweight (titre majeur de SmackDown) a été laissé vacant le 2026-11-17 (« title 1 left vacant
by the player », test du titre vacant) ; le jeu vide le classement d'un titre sans champion (déjà vu pour RAW au §48),
donc les modèles et la réparation de SmackDown ne trouvent personne. Le journal de chaque carte donne maintenant les
marques des reposés et de l'effectif (« resting: a/b/c RAW/SD/other; roster … »).
**LAISSER VACANT retiré (2026-11-20, décision de l'utilisateur)** : un titre de show n'est plus jamais laissé vacant.
VACATE TITLE sur un titre simple d'un show (Univers imprévisible) n'est accepté que si un tournoi à 4 est possible
(4 prétendants libres, sans le champion ; sinon le message « une émission utilise ce titre ») ; au retour sur le menu
de l'Univers, le tournoi est lancé directement avec le message « Le %s est vacant. Un tournoi à 4 désignera le
prochain champion. » (plus de question). `UltimateBeforeVacate` refuse aussi de vider le titre s'il y a moins de 4
prétendants. Reste : un tournoi abandonné (42 jours) sans 4 libres laisse encore le titre vacant (rare). La copie de
test garde son World Heavyweight vacant du 2026-11-17 : le redonner dans EDIT TITLES.
Vu le 2026-11-20 (copie de test) : World Heavyweight redonné dans EDIT TITLES (512 → 103) → SmackDown « 4 of 4 valid »
dès la semaine suivante (avant : 0 à 2 sur 4). Cause confirmée.

## Histoires d'une seule marque (1.6, issue #89, 2026-11-22, écrit, pas compilé)

Demande d'un joueur : plus de rivalités entre RAW et SmackDown. Une rivalité vient d'une histoire (STYT) et des
relations. Les rôles d'une histoire (CastA-F) sont donnés par `sub_826E86D0(this, rôle, conditions, cast)` : liste de
candidats par rôle (this + rôle × 1496, 374 au plus, nombre à +1492), pour chacun `sub_826E7808(this, id, conditions +
rôle × 8, cast)` (conditions de relation), `sub_826E7310` (déjà pris ?), `sub_826E7370` (placé), puis rôle suivant ;
128 distributions gardées au plus (this + 12048, 24 octets), une tirée par `sub_826E9338`. Rien ne lit la marque.
Réglage `wwe12_universe_same_brand_stories` (false par défaut) + 6e ligne de UNIVERSE OPTIONS (HISTOIRES D'UNE SEULE
MARQUE) : le crochet de `sub_826E7808` refuse un candidat RAW / SmackDown si un rôle déjà placé (cast : 6 × 4 octets,
u16, 512 = vide) est de l'autre marque ; les catcheurs sans marque restent permis. Journal : « same-brand stories: ».
À voir en jeu : la boîte à 6 lignes (deux colonnes de 3 ; les lignes longues en anglais peuvent se chevaucher), des
histoires qui démarrent encore. Plus tard (option séparée) : mélanger les listes de candidats (probable : les 128
premières distributions reprennent toujours les premiers de chaque liste, d'où « toujours les mêmes »).

Note #85 (sans priorité, la Main a vu que le mode d'images est juste à chaque match sur Android) : pistes gardées. (a)
une promo d'avant-match au 30 du jeu puis l'entrée sans « retour à 60 » entre les deux : `t_scene_script` n'est remis
qu'à `sub_82827B58`, l'entrée sauterait le passage à 30 alors que le jeu y est déjà. (b) une scène pendant le match
(moment 2) qui reviendrait par SetFrameRate(60) seul (pas +36 laissé à l'ancienne valeur).

## 2.0 : participants mystères du Royal Rumble, équipes minimum, options en groupes (2026-11-29)

- **PARTICIPANTS MYSTÈRES DU ROYAL RUMBLE** (`wwe12_universe_rumble_mystery`, 0-30, **0 = jeu d'origine**) :
  UNIVERSE OPTIONS > SUPERSTARS ET ROYAL RUMBLE. N entrants du Rumble encore à jouer s'affichent « ??? » (nom) et en
  silhouette « ? » (render) jusqu'au match. La composition est celle du jeu ; **rien n'est écrit dans les fiches ni dans
  la sauvegarde**. Validé en jeu (option à 30 : 30 silhouettes, « nickel »).
  - Choix : d'abord ceux d'aucun show, puis ordre fixe par année. Le choix est refait à l'écran du Rumble, car le jeu
    remplace une partie des entrants entre la carte et cet écran (19 sur 30 au test).
  - Renders : requêtes de sub_825721D0 → sub_828B0BF0 (appel 825723EC), {id, 2, 10} devient {373, 2, 1}, comme le jeu
    pour ses places mystère (sub_82555A38).
  - Liste CHANGE PARTICIPANTS (écran sub_825A9140) : noms par sub_82697120 (appels 825A81F4 / 825A9894) → « ??? » ; à 30,
    toutes les lignes.
  - Sélection : les 6 places de la sélection tenant un mystère reçoivent sub_828AAFC8(setup, place, 0) (silhouettes vues).
  - Rumble joué validé (2026-11-29, « ça marche nickel », entrants 1 et 2 vus, aucun souci).
  - Pas encore vérifié : liste CHANGE PARTICIPANTS dans le dernier build, Rumble simulé, sauvegarde après le Rumble.
  - Remplace l'essai « Légendes du Rumble » (abandonné le même jour : la composition ne change plus).
- **ÉQUIPES MINIMUM** (`wwe12_universe_min_teams`, 0-6, 0 = jeu d'origine) : voir `docs/etude_equipes_univers_2_0.md`.
  Les nouvelles équipes démarrent alliées (+3), sinon le jeu les dissout après un match (sub_826E4170). Validé au
  journal.
- **UNIVERSE OPTIONS en 3 groupes** (MATCHS ET TITRES / SUPERSTARS ET ROYAL RUMBLE / HISTOIRES) : une boîte de 7 lignes
  se chevauchait.
- **Mois de départ** au RESET UNIVERSE : validé (« marche nickel »).
- **Show d'une autre marque** (`wwe12_universe_third_brand`, active par défaut, validée en jeu le 2026-12-23) :
  CREATE A SHOW propose aussi NXT, WCW et les marques du joueur (ECW...) ; seuls leurs membres y combattent (8 au moins).
  Dans son SHOW EDIT, X sur CHAMPIONSHIPS vide une case de titre et RAW n'est plus montré (validé en jeu le
  2026-12-23). Détails : `docs/etude_3e_marque_et_arenes_story_2_0.md` § 2.7 et 2.8.
- **Titres des shows** (2.0, `wwe12_universe_title_setup`, active par défaut, validée en jeu le 2026-12-24 ; idées
  de BryanCisf ; étape A sur 3 : premier champion + titres par équipes séparés) :
  - 23 titres fixes ; par équipes : 12 Unified, 2 WWE Tag, 3 World Tag ; féminins : 7 Women's, 11 Divas ;
  - un titre d'un show sans champion valable (512, ou un catcheur absent de l'Univers : les légendes des vieux titres) :
    au menu de l'Univers, CHOISIR LE CHAMPION / LAISSER VACANT / TOURNOI (si actif et 4 prétendants) ; aussi pour un titre
    qu'aucun show n'avait, donné dans SHOW EDIT et tenu par quelqu'un d'une autre marque ; « titlevacant titre jour » ;
  - **pourquoi un titre vacant vidait le show** : `sub_826CFDA8` rend une liste vide si le champion n'est pas un catcheur
    en service (`sub_826D3218`, retour 0x826CFE94). On y répond oui pour « personne » : classement sans champion (l'écran RANKINGS garde la liste vide, il dessine le 1er en champion) ;
  - EDIT CALENDAR > TAG TEAM TITLES : un titre pour les deux, ou WWE Tag à RAW et World Tag à SmackDown (shows créés selon
    leur base) ; les champions Unified gardent le titre de leur marque, l'autre est demandé ;
  - le classement par équipes (`sub_826D18E8`) ne regarde jamais la marque : filtré quand le titre est à une seule marque ;
    (2.1, retour de Luis du 2026-12-28 : page vide) une marque sans prétendant à elle prend toutes les équipes, comme le jeu,
    sauf les champions des autres titres par équipes ; les champions du titre restent toujours en tête ;
  - titre par équipes vacant : RANKINGS dessinait les premiers prétendants comme champions (vu le 2026-12-28) ; une place vide
    est mise avant eux, seulement pour cet écran (`sub_826D2508`, retour 0x825530DC) ;
  - PPV : le booker prend les 4 titres de RAW ou de SmackDown un mois sur deux (`sub_826F1DC0`), genre 15 = titre par équipes
    (+12) ; presque toutes les cartes de PPV ne sont que des matchs de titre : un PPV des deux marques dont la carte a un
    genre 15 reçoit donc un match de plus (7, avant le main event), celui de l'autre titre par équipes (`sub_826F1EF8`,
    `sub_826EA960`, `sub_826EA830`) ; un PPV d'une marque a le sien ;
  - cartes des PPV (MTDT, 1re carte, la seule prise d'office) sans titre par équipes : Royal Rumble, Elimination Chamber,
    Capitol Punishment ; les autres en ont un ;
  - 1er essai (2026-12-23) : la séparation et la question marchent ; la sauvegarde n'avait qu'une équipe par marque, donc pas
    de prétendants. Ajoutés : GARDER LE CHAMPION, CRÉER UNE ÉQUIPE (`sub_826E7AD0`, relations à +3), avertissement sous
    2 équipes par marque ;
  - 2e essai (2026-12-24) : équipe créée et championne, SummerSlam à 7 matchs avec les deux titres (capture) ;
  - **étape B, titres vacants** (`wwe12_universe_vacant_titles`, active par défaut, validée en jeu le 2026-12-24) :
    TITLE MANAGEMENT > X libère aussi le titre d'un show, par équipes compris (refusé avant, ou tournoi imposé) ; de retour
    au menu, la question du champion est posée (choisir / équipe / tournoi / laisser vacant). Laissé vacant, sans tournoi et
    avec 2 prétendants : au prochain PPV de sa marque, 1er contre 2e du classement. Si la carte n'a pas ce titre, un match de
    plus (8 au plus, avant le main event, `sub_826F1EF8` / `sub_826EA960` / `sub_826EA830`) ; si elle l'a à plus de deux, le
    même match simple (sauf Elimination Chamber). Le jeu couronne déjà le gagnant d'un titre vacant (`sub_826D4030`) ;
  - **places d'un match pour un titre vacant** : la place du champion (code 0, rang 1) vient des détenteurs (règle 4 du
    booker, `sub_826EEC10`), et la règle 5 (`sub_826EF468`) saute le rang 1 : elle restait vide et la règle 22 en faisait un
    match ordinaire. Le crochet de la règle 4 remplit donc toutes les places du classement d'un titre vacant ;
  - LAISSER VACANT demande le match du prochain PPV : premier contre deuxième, ou COMPOSER LE MATCH (idée de
    l'utilisateur) : 2 à 6 Superstars (formats 1, 8, 9, 14, 13 ; par équipes : 2 équipes, format 4), un des types que le jeu
    permet à ce format (listes 0x8203DC18), les meilleurs du classement ou des catcheurs choisis. Ligne « vacantmatch
    titre format type jour n catcheurs » ; type posé après `sub_826DC758` (retour 0x826F1FA4) ; un catcheur choisi mais
    pris ou blessé est remplacé par le premier du classement qui est libre ;
  - **étape C, titres par marque et partagés** (validée en jeu le 2026-12-24 : WWE Championship à RAW et SmackDown, une seule
    fois sur la carte d'Elimination Chamber, plus un match de prétendants ; dès le partage, des Superstars de chaque marque
    luttent aussi dans l'autre show, champion compris : gardé, choix de l'utilisateur) : la page existe dans le jeu, SHOW EDIT >
    CHAMPIONSHIPS (A sur un genre, grille des 23 ceintures) ; elle ne retire jamais un titre à l'autre show (lu dans
    `sub_825883E0`), donc un titre peut être à RAW et à SmackDown, son classement prend alors les deux marques. Mais une carte
    de PPV a un match majeur et un mineur par marque (genres 9/12, 11/14) : même titre deux fois en jeu. Le premier des deux
    devient un match de prétendants (genre 1 ou 3 de la semaine, sans titre, rangs suivants du classement) ; pareil pour le
    2e match féminin de l'option WOMEN'S MATCHES quand le titre Divas est commun.
- **Titres d'une troisième marque** (2.0, `wwe12_universe_brand_titles`, active par défaut, validée en jeu le 2026-12-24 ;
  RANKINGS, titres aux PPV et news vus en jeu ; reste à essayer : le PPV d'une marque seule) : pour un show créé qui a sa propre marque (ECW, NXT...) :
  - `sub_826CFDA8` (classement d'un titre) ne regarde que les shows 0-3 : le titre d'un show créé n'avait personne. Filtre
    `sub_826E1968` (retour 0x826CFEF4) : les membres des marques du titre (`TitleBrands`) ;
  - RANKINGS n'a que 2 pages (R+2352, inversé par LB et RB, `sub_82553848`, cases 10 et 13 de la vtable 0x82023240). Les pages
    de plus gardent R+2352 = 1 et changent le show demandé (`sub_826CCB88` aux retours 0x82551F84 / 0x82552088 / 0x82553624,
    `sub_82551320` pour le logo) ;
    Une ligne sans titre montrait le catcheur 0 (le titre 23 est lu après la table) : vidée dans `sub_82552048` ;
  - **marques d'un PPV** : +929 + marque de sa fiche, **les 13 cochées d'origine** ; le joueur les choisit par
    HOST SHOW d'EDIT CALENDAR (RAW, SmackDown, les deux, chaque marque à lui, toutes) : SHOW EDIT grise ROSTERS et
    CHAMPIONSHIPS pour un PPV. Titres d'ECW en jeu
    (champion contre 1er, plus ancienne défense d'abord, 8 matchs au plus, `sub_826EEC10`) si ECW est cochée. Ni RAW ni
    SmackDown : c'est le PPV de la marque, carte refaite avec ses membres et tous ses titres (`RecastBrandNight`) ;
  - soirée de la marque : pas de défense obligatoire (choix de l'utilisateur) ; un titre seulement s'il n'a pas été
    défendu depuis 8 semaines, ou 4 si la marque n'est cochée sur aucun PPV (lu dans les résultats, lignes « match » d'universe_stats.txt) ;
  - carte refaite après chaque match : le jeu pose lui-même le champion, nous le prétendant (`sub_826EEC10`), jamais
    quelqu'un qui a déjà lutté ce jour, qui est sur un autre match de la carte ou qui tient un autre titre de la marque ;
  - **news « New Champion »** (type 7, titre en +4) : le jeu ne l'écrit que si un champion présent perd (MATCH CARDS +208,
    6 = aucun ; `sub_826D3418`, 5 participants au plus) : rien pour un titre vacant, quel que soit le titre. Écrite par nous
    dans ce cas, après `sub_826C8690` ;
    Match simulé : le titre change après `sub_826C8690`, donc annoncé au match suivant ou dans les menus (`AnnounceChampions`).
    Vu en jeu le 2026-12-24 (ECW et Hardcore à Elimination Chamber) ;
  - **piège** : le texte 27059 (notre NO TITLE de SHOW EDIT) est aussi celui des bandeaux de NEWS (« NEWS #%d ») : à nous
    seulement quand cette barre est affichée ;
  - question du champion : KEEP THE CHAMPION le fait entrer dans la marque (« KEEP THE CHAMPION (ECW) »), sinon son
    titre n'était jamais en jeu ; pas proposé s'il a un titre ailleurs ;
  - **piège** : le travail du planificateur (`sub_826EB510`) pose « fini » (+10580) à sa fin, et le jeu peut alors le
    détruire. Notre refonte passait après (cartes « 0 of 4 valid », objet 8203E7AC). Elle passe maintenant au début de sa
    dernière boucle (`sub_826EAAF8`, retour 0x826EBBE0) ;
  - fiche d'un Superstar (EDIT SUPERSTARS) : son show était cherché avec son numéro au lieu de sa marque (toujours RAW ou
    presque), corrigé, option coupée comprise.
- **Shows du Mod Maker** (page Show, `wwe12_universe_show_mods`, active par défaut, validée en jeu le
  2026-12-23) :
  - `mods\.svrmods\Shows\<id>\manifest.txt` : type=show, name= (31 lettres sans accent), base=, arena= (numéro de scène du
    jeu) ou arena_mod=, day= ; `show\logo.dds`, `show\banner.dds`. CREATE A SHOW les liste en premier (« (MOD) ») ; base et
    day ne sont que la première ligne des deux questions suivantes ;
  - images sans prendre de numéro : Mods les ajoute aux layouts sous leurs propres noms (`Wwe12ShowPictureName`), nous les
    donnons quand le jeu cherche l'image d'un numéro : `sub_82550D60` / `sub_82550C70` (logo, 1er et 2e nom),
    `sub_82550BE8` (bannière). Le show est celui dont le numéro vient d'être lu (`sub_826CBF18` / `sub_826CBF88`) ou celui
    de SHOW EDIT ; les grilles de choix gardent les images du jeu ;
  - vérifié dans le code : `sub_82550B68` prend toujours l'image dans la mise en page de la case 22 (+220 du gestionnaire
    0x8324DEF4), chargée à l'entrée de l'Univers par `sub_82891C98` : c'est USEI, la seule où Mods ajoute les images ;
  - `universe_show_mods.txt` à côté de la sauvegarde (« show n id logo bannière » ; `universe_shows.txt` est déjà pris par
    le nombre de matchs et les thèmes des PPV) : si la fiche change de numéro (SHOW EDIT),
    le choix du joueur gagne ; mod retiré : images du show de base ;
  - écran VS : hors de tout cela (MatchHD.pac, choisi par +897 ; 21-30 donne un numéro à part, `sub_828C2950`) ;
  - corrigé au passage : DELETE A SHOW laissait l'arène ajoutée du show à celui créé ensuite à sa place.
- **Plantage : jour en cours sans show** (2026-12-23, ECW supprimé le jour de sa soirée ; correction validée en jeu) :
  le jeu ne se trouve jamais sur un jour vide ; `sub_82558EA0` lit alors 8 matchs dont `sub_826D0930` rend l'adresse 0.
  Valait aussi pour déplacer ou retirer le show du jour (EDIT CALENDAR, SCHEDULE > Y, PPV compris). Désormais refusé,
  avec un message : jouer ou passer la journée d'abord (`TodayEmptied`).
- **CREATE A SHOW / DELETE A SHOW** (EDIT CALENDAR, 2.0, 2026-11-30, commit 9c76117 ; « pas trop mal » au 1er test,
  sauvegarde / rechargement pas encore confirmés) :
  - jusqu'à 6 émissions créées, dans les fiches cachées 4-9 du jeu (vides : nom '', +927 = 255, aucune marque) ;
  - nom dans une liste (ECW, WCW NITRO, MAIN EVENT, HEAT, VELOCITY, SATURDAY NIGHT'S MAIN EVENT, THUNDER, SUPERSTARS
    EXTRA), catcheurs de RAW / SmackDown / les deux, jour du lundi au samedi ;
  - la fiche de RAW, SmackDown ou Superstars est copiée entière (marques, titres, modèles +900/+902, logo +896,
    drapeaux +928), puis +927 = son numéro et +832 = son nom ;
  - booker : la fabrique `sub_826EB218` lit le show par `sub_826D0840(vue)` (0 et 3-9 RAW, 1 SmackDown, 2 Superstars,
    PPV si `sub_826D2830`) ; pendant cet appel, notre crochet de `sub_826D0840` répond le show de base ;
  - supprimer : retiré de la semaine type, fiche remise vide (+927 = 255, nom, marques, +928) ;
  - limites : le nombre de matchs et le logo sont ceux du show de base.
- **Thème des PPV** (codé et allumé depuis e042d769 : EDIT CALENDAR > PPV > THEME ; étude de départ :) : le booker des PPV (`sub_826F1F00`) ne prend les modèles de la fiche (+900 table,
  +902 groupe, `sub_826EA960` → `sub_826D6800` / `sub_826DC6E8`) que si +928 a le bit 0x40 (`sub_826CBE50`, posé par
  `sub_826CBE70`, « modifié par SHOW EDIT ») ; sinon ceux du mois. Un journal relève une fois par session les +900 /
  +902 / +928 des 23 fiches (« show records … »), pour choisir les bonnes valeurs avant de coder.

## 2.0 : idées de Kaiko (SvR 2011) pour l'Univers, SCHEDULE et UNIVERSE OPTIONS (2026-12-14, validé en jeu)

- **Survivor Series en 3 contre 3** (`wwe12_universe_survivor_teams`, **ON par défaut** depuis la validation) : les
  groupes 1 et 2 de la table 11 (PPV 21) ouvrent sur RAW contre SmackDown à 3 contre 3 (type 5, catégorie 16, format 7 :
  code 9 rangs 3-5 contre code 13 rangs 3-5) ; le groupe 0 ne l'a pas. Les fiches des PPV restent au groupe 0 (seules
  celles de la semaine avancent, `sub_826CC020`) : le jeu ne le faisait jamais. Le réglage donne le groupe 1 ou 2 (selon
  l'année) dans `sub_826EA960`, et ce match devient le **main event** (le match i de la carte prend le modèle i + 1, le
  dernier le modèle 0 ; souhait de l'utilisateur). Notre news « Teams Finalized » sort avec. Journal : « survivor: ».
- **PPV d'une seule marque** (`wwe12_universe_ppv_one_brand`, **ON par défaut**) : le HOST d'EDIT CALENDAR écrit
  +929 / +930 de la fiche du PPV, mais le jeu ne les lit que pour le Royal Rumble (règle 21, `sub_826EFBA0` →
  `sub_826D0598`) et les histoires (`sub_826E9338`). Pour un PPV d'une seule marque : `sub_826F1EF8` (nombre de matchs)
  ne garde que les modèles sans les titres de l'autre marque (types 9-11 RAW, 12-14 SmackDown) ni le type 5 (RAW contre
  SmackDown), et `sub_826EA960` donne au match i le i-ème gardé. Carte plus courte ; histoires et matchs spéciaux
  gardés ; le réglage des matchs de femmes ne s'y ajoute pas. Journal : « one brand: » (une fois par carte).
- **Adversaire mystère pour un titre** (`wwe12_universe_mystery_titles`, **0 = coupé**, retiré des notes 2.0) : **pas
  propre**. La place « ??? » (+28 = 1 du record) n'est pas un catcheur caché : c'est le mystère du jeu, **tiré au hasard
  au moment du match dans tout le roster** (test : 176 marqué, 101 a gagné le titre 5 ; un homme a pris le titre Divas),
  et la carte du PPV n'a pas montré de « ??? ». **Piste future** : trouver la fonction qui tire le mystère au moment du
  match et la limiter (même sexe, même marque que le champion), puis voir pourquoi MATCH CARDS n'affiche pas le « ??? »
  d'un match pour un titre.
- **UNIVERSE OPTIONS en pages** : une boîte de plus de 3 lignes passe dans notre mise en page à 2 colonnes, où les
  longues lignes se chevauchent (MATCHES AND TITLES à 4 réglages + BACK). Chaque groupe s'affiche maintenant par pages de
  3 lignes au plus : 2 réglages + MORE..., la dernière page jusqu'à 3 réglages.
- **SCHEDULE** :
  - changement de mois (`sub_8255B198` suivant, `sub_8255B278` précédent) : depuis un dimanche, il allait au prochain
    dimanche avec un PPV dans un autre mois, donc sautait un mois sans PPV (possible depuis MOVE / REMOVE). Notre réponse
    254 de `sub_826CE6C0` (jour vide où l'on s'arrête) vaut aussi pour 0x8255B198-0x8255B3C0 ;
  - cases vides : le jeu ne dessine une case que si son jour a un show et règle lui-même la visibilité (+180) après
    `sub_8255BFD8`. Une case vide gardait le logo de la même case du mois d'avant : après `sub_8255C0D8` (une case) et
    `sub_8255C408` (les 28), les images d'un jour vide (+0..+3 et l'image du jour choisi) sont cachées, et leur +180
    d'origine est remis quand le jour a un show ;
  - la bannière du haut montre le mois **actuel** de l'Univers (normal, ne pas y toucher).

## 2.0 : MATCH OPTIONS sur LB dans MATCH CARDS, mystère choisi par match (2026-12-14, validé en jeu)

- **LB sur un match à jouer** (hors Royal Rumble) ouvre MATCH OPTIONS : TITLE AT STAKE (notre choix du titre, avant seul
  sur LB) / MYSTERY / BACK. LB est lu par notre code à chaque image (`sub_824D20A0` → CardButtons, écran + 64 & 0x100),
  avant le jeu. Y = l'intervention du jeu (case +32 de la vtable 0x82023358), X = notre choix du vainqueur, RB = EDIT.
- **MYSTERY** : une ligne par catcheur du match (jusqu'à 6), « NOM » ou « NOM: ??? ». Le mystère = octet +6 de la place
  dans la carte (liste du jour `sub_826CCC38(vue, show)` + 4, 104 octets par match, places à +16 + 12 p), écrit aussi
  dans la copie de l'écran (C + 3248 + ligne × 104) pour la silhouette immédiate. Effets : silhouette dans MATCH CARDS
  (`sub_82555A38`), « ??? » à la sélection et au VS (`sub_826BE900` → `sub_828AAFC8(M, p, 0)`), révélé à l'entrée,
  nos news l'écartent. **Jamais** +28 (bit 0x40 : `sub_826E26A8` tire au hasard dans tout le roster) ni +12 (tirage au
  chargement). Gardé après EDIT > SAVE pour les catcheurs restés. Validé (« nickel », BATISTA VS. ???).
- **MYSTERY > « + RANDOM: ??? »** (2.2, issue #111, validé en jeu le 2027-01-02) : on choisit la place, un catcheur de la même
  marque et du même sexe, absent de la carte du jour (les deux moitiés d'un gros PPV), y est tiré par nous
  (`DrawRandomMystery`, wwe12_universe_mitb.h) et marqué +6. Son nom n'est pas montré : « RANDOM: ??? » dans la boîte
  (A dessus le révèle), « ??? » dans le choix du vainqueur (X). Ligne absente pour un match de titre, de prétendant, de
  qualification, d'histoire (+4 bit 8 ; +8 / +12 sont des scènes dont le 4e octet, jamais écrit par le jeu, vaut 0x60 :
  ne pas les tester en entier) ou de la route de WrestleMania (+4 bits 4-5). Ligne « mystrand <id> <jour> » dans
  universe_stats.txt. Limites : EDIT montre le nom (c'est l'écran du jeu) ; un enjeu déjà mis sur le match est perdu.
- **Barre de boutons** : MATCH CARDS demande le jeu 521 (513 si `sub_82555DD0`, 517 sans match à jouer, 6 joué) ;
  521 / 513 sont UN seul texte (45415 / 45413, toute la barre avec ses icônes), complété par « [LB] MATCH OPTIONS »
  (textes 27057 / 27058). Validé.
- `wwe12_universe_mystery_titles` (0) reste un forçage de dev : même +6, challenger du jeu.
- **Plus tard (détail)** : la boîte MATCH OPTIONS montre « EDIT UNIVERSE » au-dessus de son titre (en-tête de la boîte
  du jeu, comme nos autres boîtes) ; à retirer ou remplacer si c'est simple.

## 2.0 : MATCH OPTIONS > #1 CONTENDER, tous les titres, main event compris (2026-12-15, validé en jeu)

Suggestion d'un joueur (« #1 contender matches for any title, divas and tag team too »). Le jeu ne faisait des matchs
d'aspirant que pour le titre majeur (genre 8 des modèles de la semaine, `sub_826EA830`).
- **Mécanisme du jeu réutilisé** : un match d'aspirant = fiche de carte +6 = 10 (« #1 CONTENDER'S MATCH ») et +1 = le
  titre, sans drapeau de titre (+4 bit 0, `sub_826D4DC8`). Après le match, `sub_826C8690` (0x826C8A14) écrit lui-même
  les vainqueurs (place +5 = victoire) dans la table des aspirants U + 0xC750 (`sub_826CCB48` → `sub_826D5118`, 2 places
  par titre : une équipe = places 0 et 1). La table n'est écrite qu'après un match et à une blessure (`sub_826CEA88`),
  jamais recalculée chaque semaine. Notre news « X is officially the new #1 Contender » (ContenderWonNews) suit.
- **LB > MATCH OPTIONS > « #1 CONTENDER: <titre / NONE> »** : les titres du show qui vont au match (simples : un
  catcheur par camp, 2 à 4 camps ; équipes : 2 contre 2), puis NONE. TITLE AT STAKE et #1 CONTENDER s'excluent.
  Journal « [univers] contender match: show … match … -> title … ».
- **Main event** : l'en-tête 9 « MAIN EVENT » n'est qu'une étiquette (dessin `sub_825569B8` ; aucun code de l'Univers ne
  teste 9 ; le main event = le dernier match). Il passe à 10 ; NONE rend l'étiquette d'avant (gardée pendant la
  session, sinon 9 pour le dernier match de la carte, le numéro pour les autres).
- **EDIT > SAVE** (`sub_826C63D8`) garde +1 mais remet +6 au numéro du match : un match d'aspirant (le nôtre ou celui
  du jeu) perdait son statut. Notre crochet `sub_82548F80` remet +6 = 10 et le titre, sauf si l'édition en a fait un
  match de titre (« kept after SAVE »).


## 2.0 : menu Univers court et écran UNIVERSE OPTIONS (2026-12-20, validé en jeu ; Univers ensuite en pause)

- **Menu court** (`wwe12_universe_short_menu`, activé par défaut) : 6 lignes comme WWE '13 : MATCH CARDS, SCHEDULE,
  RANKINGS, NEWS, EDIT SUPERSTARS, EDIT UNIVERSE. Méthode de Kaiko (port SvR 2011, MIT, crédité) : après chaque mise à
  jour du menu, l'enregistrement qui le dessine (+112 liste de sprites, +76 nombre) pointe sur une copie plus longue de
  ses sprites ; on reporte ce que le jeu y écrit et on le remet **seulement avant la mise à jour du menu lui-même**
  (pas celle des autres écrans du layout, sinon la copie n'est jamais dessinée). Layout à [S+4]+0x184. La ligne 5
  reçoit le texte EDIT SUPERSTARS, la 6 le texte d'EDIT TEAM devenu EDIT UNIVERSE, la 7 (EDIT BRAND) est cachée et
  sautée (bas sur 6 → 0, haut sur 0 → 6). A sur 4 : action du jeu directe (éditeur). A sur 5 : boîte EDIT UNIVERSE
  (EDIT TEAM / EDIT BRAND = écrans du jeu via le curseur 5 / 6 et leur panneau, puis titres, calendrier, matchs,
  UNIVERSE OPTIONS, tournois, reset). Le panneau de droite sous EDIT UNIVERSE reste celui d'EDIT TEAM (accepté).
  Barres rouges : une ligne plus bas que leur texte. Couleur de texte : copiée d'une ligne du jeu (+184, 12 octets).
- **UNIVERSE OPTIONS** (`wwe12_universe_options_panel_v2`, activé ; à false, la boîte d'avant) : panneau RANKINGS
  avec notre tableau, 4 catégories (MATCHES AND TITLES, SUPERSTARS, TAG TEAMS, STORIES), une par page (LB / RB),
  haut / bas, gauche / droite ou A change la valeur (enregistrée tout de suite), B sort. Mise en page validée :
  logo de marque caché (éléments 894-896), titre 897 et sous-titre 898 à x 155 (colonne des noms), valeurs à x 337,
  y−11, taille 0,8, largeur de case +20 passée de 18 à 70 (sinon le texte est comprimé ; +20 ne déplace pas
  l'élément), « < valeur > » sur la ligne choisie, flèches 900 / 901 cachées ; tout est remis en sortant.
  Échelle mesurée : 1 unité ≈ 3,55 px sur un écran de 1920 (x 96 ≈ 555 px).
- **RIVALRIES** (`wwe12_universe_rivalries`, ON) : OFF fait rendre 0 à `sub_826E9338` (histoire du jour). Pas encore
  testé en vraie partie par l'utilisateur, comme TAG TEAM FORMATION / SPLITS.
- **Retiré** : la page RELATIONS (laide et redondante, selon l'utilisateur).
- **En réserve** : l'écran OPTIONS du jeu lui-même (il faudrait un dump de son layout) ; idées de BryanCisf et
  MITB / Chamber : voir docs/feuille_de_route_2_0.md, état au 2026-12-20.

## 49. Night of Champions, tous les titres (2.0, validé en jeu par l'utilisateur le 2026-12-24)

**Night of Champions** (`wwe12_universe_night_of_champions`, allumé par défaut) : quand la fiche du PPV a la table de cartes
8 (Night of Champions, ou un autre PPV avec ce THEME), chaque match est un match de titre.
- `ChampionsCard` : tous les titres des marques qui participent. 8 matchs au plus : les titres majeurs d'abord, puis ceux
  défendus il y a le plus longtemps. Les majeurs passent en dernier, le main event du jeu reste le dernier match.
- Un titre vacant est remis en jeu. Un champion de deux titres défend le plus important.
- La carte est refaite après chaque match : la même liste est gardée toute la soirée, même si un champion change.
- Un PPV d'une marque à nous seule (ni RAW ni SmackDown) garde l'ancienne façon.
- Journal : `[univers] night of champions: ... titles ...; left out: ...`.

**Nom d'un PPV** : le jeu le fait déjà. SCHEDULE > X EDIT > SHOW NAME ouvre son propre clavier à l'écran (20 lettres), puis SAVE
(vu par l'utilisateur le 2026-12-24). La lecture du code (`sub_825823A0`) avait fait croire à une ligne vide : une ligne NAME à nous
a été écrite puis retirée le même jour.

## 50. Le show ECW a son affiche et son arène (2.0, 2026-12-24 ; affiche validée en jeu ; écran VS et intro codés, à voir en jeu)

Option `wwe12_universe_ecw_show`, allumée par défaut (demande de l'utilisateur). Concerne un show créé dont le nom est ECW (ou
commence par « ECW »). Fonction `EcwLook`, appelée à la création et sur le menu Univers.
- **Logo** : celui d'ECW que le jeu a déjà (`PPV_ECW`, n° 21), si le show a encore le logo d'un show de la semaine.
- **Affiche (MATCH-UP SCREEN)** : le jeu n'en a pas pour ECW. Elle est faite au démarrage sur le PC du joueur
  (`wwe12_show_banner.h`), aucune image de jeu dans le dépôt :
  - arène ECW ajoutée : son image `arena\banner.dds` (pour SvR 2011 c'est `arena_ECW` de MatchHD.pac, MENU/MASI, 256 x 128,
    **choisie par l'utilisateur**), entière au milieu, ses deux bords prolongés jusqu'à 512 x 128 (`Widened`) ;
  - sinon : le logo pris dans le jeu du joueur sur un fond à nous (`Ecw`), gardé dans `menu_pictures\ecw_banner.dds`.
  Ajoutée aux menus sous le nom `PPVbg_ECW`. **Visible au démarrage suivant** la création du show.
- **Arène** : une arène ajoutée (Mod Maker) dont le dossier contient « ECW » : 2011, puis 2010, puis une autre, One Night Stand en
  dernier. Celle de SvR 2011 vient de `wwe12_ecw_arena` (`docs/donnees_autorisees.md`). Sans arène installée, celle du show reste.
- Un choix fait dans SHOW EDIT passe avant. L'état est dans `universe_show_mods.txt` : `*ECW`, puis `*ECW+` une fois l'arène réglée.
- Vérifié hors du jeu : l'image entre dans `MLYE/USEI`, en HD et en SD.

**Écran VS et intro du match** (2026-12-24, commit 5788f07d, **validé en jeu** : « nickel ! sauf la transition qui est encore NXT »). L'utilisateur avait l'écran VS de NXT (numéro
d'affiche 3 du show) et le titre + les pyros de Fatal 4-Way (scène 5, base de l'arène).
- `sub_826D2B58` / `sub_826D2B90` donnent, à partir du numéro d'affiche, l'écran (`MLYE/MBnn`, `LOAD/90nn`) et ses lettres
  (`MENU/MnnF`) : table 0x8203D8A8, 31 x 12 octets. Pour le match du show ECW dans son arène, on répond la base de l'arène, que le
  crochet du répertoire sert avec son propre écran.
- `LOAD/90nn` (avant le match) contient les mêmes fichiers que `MLYE/MBnn` : 2, 3, 4 = 7000, 7001, 7002 (identiques pour toutes les
  arènes sauf 12, 18 et 19, qui ont là l'écran général). Une arène ajoutée qui a un écran VS sans `load_hd.pac` en reçoit donc un fait avec
  lui au démarrage (`wwe12_prematch_card.h`). Cela vaut pour toutes les arènes ajoutées, pas seulement ECW.
- `sub_826D2BC8` donne le 3e nombre de la même table (0x8203D8A8, trois mots par affiche) : la scène dont la **transition**
  (`/MOVT/M0NN`) passe entre le match et ses ralentis ; `misc.pac` fait scène → vidéo (5 → 5, 200 → 21, le logo WWE). ECW : la
  sienne (`arena\transition.bik`), sinon la neutre. Son bruitage (`sub_8270B548`) : celui de la neutre. Journal du 2026-12-24 : `/MOVT/M005` répondu par celle de l'arène.
- L'intro aux pyros ne joue qu'avant le **premier match de la soirée** (`sub_826BB090`, demandé par `sub_826AC5A8` ; vu : match 0
  avec, match 1 sans). C'est la règle du jeu, pas un défaut.
- `sub_826BB500(…, show en r5)` choisit la vidéo d'intro d'après la scène (table dans la fonction ; 24 = arène créée, 51 = aucune) ;
  ses pyros = numéro + 23. Pour ECW : 24 et 47 (`loading_car`, `loading_car_pyro`), sans nom de show. La musique est peut-être restée
  celle de Fatal 4-Way : son choix n'est pas connu (`docs/etude_musique_pyro_2_0.md`).
- **La vraie ouverture d'ECW** existe dans SvR 2011 : scène 3D « Show-Intro_ECW » (`pac/evt/RSC2.pac`, EVPW, bibliothèque de Create a
  Story ; WWE '12 n'en a pas). En Univers le jeu ne joue que des vidéos à cet endroit, et les siennes sont déjà des enregistrements de ces
  scènes : on fait pareil (idée de l'utilisateur).
  1. Enregistrer la scène dans SvR 2011 (Win+Alt+R).
  2. `tools\dev\intro_bik.ps1 -Video <mp4> -Out <mod d'arène>\arena\intro.bik -Start <s> -Seconds <s, 23 au plus>`. Bink 1, 1024 x 512,
     30 images/s, sans son. L'encodeur (`tools/dev/intro_bik.c`) écrit aussi les blocs DCT, que celui du Mod Maker n'a pas : essai
     sur `loading_raw_pyro.bik`, 43 dB au lieu de 26 au même poids (26 Ko par image, 59 au plus).
  3. Le jeu sert `arena\intro.bik` sous `movies\season\intro_NN.bik` et le joue à la place de la vidéo 47 (`sub_821A9AC0`,
     `wwe12_intros.cpp`). Gardé quand l'arène fournie avec le jeu est mise à jour.
  Le fichier reste sur le PC du joueur, rien dans le dépôt. **Pas encore vu en jeu** (enregistrement à faire).
- **Arène 1.3** (8a6e1ad4, à voir en jeu), d'après deux photos de l'utilisateur :
  - ring blanc, foule rouge : les lumières de match de SvR 2011 inondent le ring. Jeux 10-14, 100 et 200-202 des banques 30000 /
    31010 repris de WWE '12. Sa carte `aud_lightmap` monte à 255, WWE '12 double la sienne (maximum 128) : ramenée à ce niveau, 40 % moins rouge ;
  - arc sombre au pied du minitron : un trou. Les bandes de faux reflet au sol (modèles 214, 234, 806, 807, presque transparentes)
    empêchaient sans doute le sol d'être dessiné dessous. Repliées ;
  - flashs blancs du minitron pendant l'entrée d'Evan Bourne : sa propre vidéo (`titantron/265.bik`), pas un défaut.

## 51. PPV du samedi (2.0, validé en jeu par l'utilisateur le 2026-12-24)

Option `wwe12_universe_ppv_saturday`, **activée** par défaut depuis la validation. Sans action du joueur, tous les PPV restent le dimanche, comme dans le jeu.
- **Pour le joueur** : SCHEDULE > Y sur un samedi propose « METTRE UN PPV ICI », ou « <PPV> : PASSER AU SAMEDI » si la semaine en a
  déjà un. Y sur un PPV, ou EDIT CALENDAR > PPV : ligne « PASSER AU SAMEDI » / « PASSER AU DIMANCHE ».
- **Principe** : le PPV garde sa semaine dans `U + 0xDDD0`, donc tout ce qui cherche « le PPV de la semaine » reste juste. Seul
  `sub_826CCCD8(vue, jour)` répond autrement : le PPV le samedi, rien le dimanche (le jeu saute seul un jour vide). La
  sauvegarde ne change pas : lignes `ppvday <ppv> 5` de `universe_shows.txt`, effacées par RESET UNIVERSE.
- **Limites** : un seul PPV par semaine (samedi ou dimanche). Une émission du samedi saute cette semaine-là. Le show du jour ne peut
  pas être échangé contre un PPV : il faut d'abord jouer ou passer la journée.
- **Piège évité** : ACCEPT de SHOW EDIT réécrit le show dans la semaine type (`sub_826CCFC8`, `U + 0xDE00` + jour). Sans danger le
  dimanche (octet jamais lu), mais un PPV modifié un samedi serait passé tous les samedis : il est écrit dans l'octet du dimanche.
- La case du samedi n'a que des éléments vides dans SCHEDULE : elle reçoit de vraies images, comme pour une émission.
- Vu au journal (test_titres17) : WrestleMania joué au jour 82 (un samedi), 8 matchs avec leurs titres, puis le RAW du lundi avec sa
  carte et la revanche. Matchs simulés : pas encore vu en le jouant. Le retour au dimanche et l'ACCEPT de SHOW EDIT un samedi non plus.

## 52. Matchs spéciaux des PPV, hommes et femmes, et mallettes (2.0, codé le 2026-12-25, pas encore vu en jeu)

Demandes de l'utilisateur des 2026-12-24 et 25. Page **MATCHS SPÉCIAUX** de UNIVERSE OPTIONS, tout au réglage du jeu par défaut. Une clé
n'entre dans `wwe12.toml` que lorsqu'on change la valeur.

| Ligne | Clé | Valeurs |
|---|---|---|
| Money in the Bank, hommes / femmes | `wwe12_universe_mitb_briefcases` / `_mitb_women` | 0-2 / 0-2 |
| Elimination Chamber, hommes / femmes | `_chamber_men` / `_chamber_women` | jeu, 0-4 / 0-4 |
| Royal Rumble, hommes / femmes | `_rumble_men` / `_rumble_women` | 0-1 / 0-1 |
| Mallette encaissée sur | `wwe12_universe_cash_in_all` | titres mondiaux / tous les titres |

Au moins 1 match, 4 au plus (2 pour le Rumble) : le panneau ne propose que les valeurs permises par l'autre ligne (`ModelOf`).
- **Carte** (`MakeSpecialMatches`, au match 0 du hook de `sub_826EAEB0`) : chaque match en plus copie la fiche de celui du jeu. Il prend un
  match ajouté pour lui (`sub_826F1EF8`) tant que la carte en a moins de 8. Sinon il remplace un match ordinaire, jamais ceux des titres WWE et World
  Heavyweight. Moins de matchs masculins que le jeu : la place va aux femmes, sinon elle devient un match simple.
- **Money in the Bank** : 6 participants. La gagnante tient une mallette **blanche** (lignes `wmitb` / `wmitbclear`). `U + 51004` reste au
  porteur masculin. Les copies blanches (`wwe12_arena_pages.cpp`) sont faites au démarrage : relancer le jeu après avoir réglé les femmes.
- **Elimination Chamber** (type 39) : un titre en jeu, sa championne ou son champion contre les 5 premiers libres du classement. Remplace le
  match de ce titre s'il est sur la carte. Plus de titre disponible : Chamber sans titre.
- **Royal Rumble féminin** : 30, 20 ou 10 femmes (types 22 / 21 / 20) selon l'effectif. La gagnante ne va pas dans `U + 51000` (hook de
  `sub_826CCA20`) : ligne `wrumble`, une nouvelle, et un match pour un titre féminin au WrestleMania suivant (250 jours au plus).
- **Encaissement** : `sub_82554460` demande au jeu pour chaque porteur, puis `HolderMayCashIn` (un ou deux participants, champion du même
  sexe, titre simple utilisé par un show). Un NON passe au porteur suivant (`g_offers`).
- **Piège** : après le OUI, `sub_826C9128` recherche le champion parmi les seuls titres 0, 1, 5 et 4 pour créer le match. Pour un autre
  titre, sa première recherche (`sub_82A39FC8`, retour 0x826C9220) et `sub_826EB3B0` reçoivent le titre proposé.
- Pas de scène de victoire du King of the Ring (choix de l'utilisateur).
- **Noms** : « INTERPROMOTIONAL MATCH » (en-tête 13 de la fiche) devient « MONEY IN THE BANK », « WOMEN'S MONEY IN THE BANK », « RAW /
  SMACKDOWN MONEY IN THE BANK »... sur MATCH CARDS (`sub_825569B8`) et avant le match (`sub_824FF9A0`). Un match de titre garde le nom du titre.
- **Premier essai (test_titres19, 2026-12-25)** : carte avec les 2 matchs masculins et 1 féminin. Le 2e féminin manquait parce que les titres
  d'ECW avaient pris les 2 dernières places : les matchs spéciaux passent maintenant avant eux. Les trois mallettes ont été attribuées.
- Un seul match masculin : « MEN'S MONEY IN THE BANK » si les femmes ont aussi le leur, sinon le nom seul (idem Chamber, Rumble).
- **News** : celles du jeu pour un Royal Rumble / Money in the Bank gagné (types 11 / 12, textes 27083-27086) sont écrites pour un homme :
  `WomanNewsText` les met au féminin pendant le dessin. Encaissement féminin vu en jeu (mallette blanche, titre 11, test_titres19).
- **2e essai (test_titres20)** : Royal Rumble de 10 femmes (13 disponibles) et Chamber féminine pour le titre 11 faits en jeu, les masculins aussi.
  La gagnante du Rumble n'avait pas son match à WrestleMania : le titre féminin y était à trois, seul un match à deux était accepté. Corrigé
  (elle prend la place d'une aspirante) ; pas encore revu en jeu.
- « 10-WOMAN ROYAL RUMBLE » sous l'image de MATCH CARDS (le jeu écrit « 10-MAN » dans toutes les langues).
- **RANKINGS, une barre par marque** (demande du 2026-12-25) : la mise en page (`MnLayHD.pac`, bloc YXMLBIN 0x58A82C) a deux barres « tab »
  (éléments 827 / 828). Les suivantes (deux au plus) empruntent les éléments 835 / 836 (listes de prétendants, cachées sur cette page) et sont
  rendues avant chaque passage de `sub_82551CB8`, seule à les montrer. RB (829) et le nom (830) sont décalés.
- Lire une mise en page hors du jeu : bloc zlib « YXMLBIN VER0003 », +16 groupes, éléments, images (petit-boutiste) ; images de 76 octets dès +48 ;
  puis éléments de 132 octets (type, x, y, échelle x / y, largeur, hauteur ; +76 image, +92 nom), 4 octets devant chaque groupe ; l'élément 0 est « Zero ».
- **3e essai (test_titres21, 2026-12-25)** : la gagnante du Rumble (62) est dans le match à trois du titre 11 à WrestleMania ; 3e barre posée dans
  RANKINGS sur les 3 pages. Les deux confirmés à l'écran par l'utilisateur (photos).
- **Défauts (décision de l'utilisateur, 2026-12-25)** : tout reste comme le jeu d'origine ; chacun active ce qu'il veut dans SPECIAL MATCHES.

## 53. Booking des PPV : fini les 4-way ladder à répétition (2.0, codé le 2026-12-25, pas encore vu en jeu)

Remarque de l'utilisateur : deux 4-WAY LADDER au même Elimination Chamber.
- **Cause (sûre, lue dans le code)** : aucun modèle de PPV du jeu n'a de 4-way ladder. Quand un match du modèle n'a plus ses catcheurs (les deux
  Chambers prennent les meilleurs de chaque marque), il est invalide et la règle 22 (`sub_826F09D0`) le refait. En PPV (`sub_826D2830`), elle tire
  le type au hasard, à chances égales, parmi 7 : 0 simple, 43 Falls Count Anywhere, 59 Last Man Standing, 13 Triple Threat, 62 triple Steel Cage,
  58 4-WAY LADDER, 34 battle royal. Ni le thème du PPV ni le reste de la carte ne comptent. En semaine : toujours un simple.
- **`wwe12_universe_smart_booking`** (false = le jeu) : `SmartRepair` refait ce match à la place. Rivaux libres d'abord (niveau 2 ou plus, le plus
  fort), avec une stipulation du thème du PPV ; sinon simple normal 45 %, une stipulation 20 %, match à trois ou quatre 15 %, par équipes 20 %.
  Jamais deux fois le même genre de stipulation sur une carte, un seul match à trois ou quatre, une seule stipulation sans titre (hors rivaux),
  plutôt pas celles du dernier PPV, plutôt pas un simple déjà vu en 4 semaines, gentil contre méchant si possible, la marque qui a le moins de
  matchs d'abord. Rien de possible : la réparation du jeu. Les échelles ne restent qu'aux thèmes Extreme Rules et TLC (`ThemeFamilies`).
- En semaine, les stipulations de l'Univers imprévisible ne donnent plus deux fois le même genre sur une carte (même réglage).
- Fiche d'un match par équipes : +4 de chaque place = équipe (0, 0, 1, 1) ; table 0x8203DC98 (96 octets par format, 16 par place).
- Modèles MTDT hors du jeu : dans `wuniData.pac` non compressé, « WMT », nombre de groupes, puis groupes de 508 octets (+2 nombre, fiches dès +4).
- Journal : « smart booking: ».

## 54. Nombre de matchs PPV par PPV (2.0, codé le 2026-12-25, pas encore vu en jeu)

Demande de l'utilisateur : choisir le nombre de matchs de chaque PPV, « entre 6 et 14 comme sur les nouveaux 2K ».
- **1 à 8** : EDIT CALENDAR > PPV > un PPV (ou Y sur un PPV dans SCHEDULE) > NOMBRE DE MATCHS ; MATCHES PER SHOW > UN SEUL PPV ; Y dans SHOW EDIT
  sur un PPV. Gardé dans `universe_shows.txt` (« ppvmatches <ppv> <n> »). Sans choix : le nombre de TOUS LES PPV, sinon celui du jeu (6, plus nos titres).
- Le nombre choisi est celui de **toute la carte** (avant, nos matchs de titre s'ajoutaient en plus). Moins que le modèle (`PpvCount`) : restent le main
  event, les matchs spéciaux du PPV, les titres majeurs, puis les autres titres (avant, les derniers modèles sautaient, donc le main event). Plus :
  nos titres et matchs spéciaux, puis des simples sans titre (`PlainMatchTemplate`, rangs 3 et suivants des titres mineurs, RAW et SmackDown en alternance).
  Night of Champions : que des titres, donc moins de matchs s'il n'y a pas assez de titres.
- **Limite de 8 (sûre, lue dans le code)** : la fiche d'un show (984 octets, dans la sauvegarde) contient 8 entrées de carte de 104 octets, puis le nom à
  +832. Le booker a aussi 8 fiches de 1320 octets, et `sub_826CB8B0` refuse le n° 8 et plus. Agrandir la carte n'est donc pas possible sans changer
  la sauvegarde et des dizaines de fonctions.
- **9 à 14 matchs (codé le 2026-12-25 ; Extreme Rules à 14 sur un soir (test 23) et le PPV
  suivant sur samedi + dimanche, 7 + 7 (test 24), joués en entier)** : la carte est faite de deux moitiés. Le booking du jeu et le nôtre, inchangés, font la
  principale (main event, titres, matchs spéciaux). Une fois écrite (`sub_826C8120`), `MakeOpening` fait l'ouverture (1 à 6 matchs sans titre : rivaux,
  équipes, femmes, un contre un, trois ou quatre) avec ceux qui ne sont ni sur l'autre moitié, ni champions, ni blessés ;
  les équipes et les matchs à trois ou quatre des PPV des six dernières semaines passent après les autres, et deux rivaux pas plus de deux fois en quatre semaines. Une moitié est dans la fiche du
  show, l'autre chez nous et dans `universe_big_ppv.txt` ; après un rechargement, la carte est comparée aux deux moitiés pour savoir laquelle c'est.
  - **Fin de soirée** : `sub_826D1078` (jour suivant) met l'autre moitié à la place tant qu'elle a des matchs à jouer. Au choix par PPV quand le nombre
    dépasse 8 : **le même soir** (les numéros continuent, MATCH #7...) ou **samedi + dimanche** (« ppvnights <ppv> 2 », 0 = tous les PPV) : deux
    soirs de même taille, l'autre titre majeur en main event du samedi ; `sub_826CCCD8` répond alors le PPV les deux jours.
  - **MATCH CARDS** : gauche / droite montre l'autre moitié (barre du bas : « < > AUTRES MATCHS »). `sub_82555190` laisse l'état du panneau
    (carte + 4164) à 7, ce qui le ferme (`sub_825572C8`) : le remettre à 0. B remet l'ouverture en premier.
  - Le planificateur n'écrit plus sur une carte en deux moitiés (`sub_826CD4C0` répond 0), sauf si tout est refait avant le premier match. Titre
    changé de mains entre les deux : le nouveau champion prend la place de l'ancien. News de l'ouverture gardées (`sub_826C4778`), pas de perte de
    momentum pour ceux de l'ouverture (`sub_826E3160`).
  - Night of Champions au-delà de 8 : l'ouverture est faite de matchs sans titre.
- Fiche du booker, match par équipes : places 0 et 1 = équipe 0, places 2 et 3 = équipe 1 (+4), puis l'entrée de carte les alterne.

## 55. Encyclopédie de l'Univers (2.0, codé le 2026-12-25 ; toutes les pages ouvertes en jeu, version avec images à voir)

Demande de l'utilisateur (image « UNIVERSE ENCYCLOPEDIA »). Tout est dans les tableaux de statistiques existants, sans nouvel écran :
CLASSEMENTS > Y, et la fiche d'un catcheur > STATISTIQUES. Le calcul est dans `port/src/native/wwe12_universe_history.h` (aucun appel au
jeu), le branchement dans `wwe12_universe.cpp` (`LoadHistory`, `BuildGlobal`, `GlobalStatsButtons`, `AppendLastMatches`, `HistoryWeek`).

- **Ligne ENCYCLOPÉDIE du menu Univers** (`wwe12_universe_encyclopedia`, activée depuis sa validation du 2026-12-25 ; demandée par
  l'utilisateur le 2026-12-25) : c'est la 7e ligne du jeu (EDIT BRAND), cachée par le menu court ; le jeu y gère lui-même son curseur et sa barre
  rouge. Panneau de droite = notre tableau (`OptionsPanel`), boutons lus sur le menu Univers (`EncyclopediaButtons`). Trois catégories avec
  LB / RB : SHOWS, TITRES, CATCHEURS (dont FICHE D'UN CATCHEUR, au choix). A entre dans la liste puis ouvre la page, B revient d'un niveau.
  Fermer notre panneau **avant** que le jeu déplace son curseur, sinon il cache le mauvais panneau. Retour de l'écran EDIT BRAND : curseur 6,
  renvoyé sur EDIT UNIVERSE (`g_enc.brand`). CLASSEMENTS > Y ouvre toujours les mêmes pages.
- **Pages avec images** (choix de l'utilisateur le 2026-12-25, « Panneau avec images » ; même option `wwe12_universe_encyclopedia`, sans elle
  les pages restent en lignes) : un **bandeau** (portraits, ceinture ou logo du show) au-dessus des lignes, ou un bandeau et **quatre cartes**,
  comme la page des prétendants du jeu. `g_pages.art` (numéro de page → images), rempli par `AddCards` / `AddRowsUnder` avec les `Item` de
  `wwe12_universe_history.h` ; `ShowArt` donne les numéros au jeu à chaque page, `ApplyArt` place tout à chaque image.
  - Portraits : R+8848 = un titre par équipe, dix numéros à R+8900 + 4 i (512 = personne) ; le jeu les charge tout seul un par un. Éléments
    922 et 925 (bandeau), 963 + 6 k et 960 + 6 k (cartes), trois éléments chacun ; le jeu affiche celui qui est chargé.
  - Ceintures et logos : objets image du panneau, R+640 (bandeau) et R+976 + k * 336 (les ceintures de la vue d'ensemble, que le jeu remet
    seul). Référence par `sub_82550E60` (ceinture), `sub_82550D60` (logo par numéro), `sub_82550F58` (logo dessiné par le joueur, 40),
    `sub_82550B68` (par nom, logo d'un mod), posée par `sub_828366A8` ; un élément la montre par son +204.
  - Un élément est coupé d'avance (rectangle en pixels de l'image) : 925 montre tout le portrait (bon pour une personne seule), 922 est coupé à
    droite (bord du cadre), 960 montre toute l'image (logos), 932 et 963 perdent 14 pixels de chaque côté.
  - Mesures sur une photo 1920 x 1080 : 1 unité = 3 pixels. Un texte ancré à gauche a son milieu 10,6 unités x échelle sous son y ; un texte
    centré l'a sur son y. Une lettre fait 7,5 unités (police des noms) ou 9,5. +20 = largeur de la boîte, un texte plus long est écrasé.
  - Tout est gardé et remis en quittant une page (`Keep` garde aussi +204 ; les dix numéros et R+8848 par `RestoreTableLayout`).
- **Fiche d'un catcheur** : les titres étaient vides quand elle était ouverte depuis l'ENCYCLOPÉDIE (ceux de son show n'étaient pas lus) ; ils
  le sont, et tout autre titre qu'il a tenu est ajouté.
- **CLASSEMENTS > Y, 14 pages** (LB / RB ; X = aller à une page) :
  - ANCIENS SHOWS (remplace DERNIERS MATCHS) : une carte complète par page, 40 shows à la fois. A : tous / PPV / un show, puis jusqu'à quel mois.
  - LES GRANDES NEWS : les 60 derniers événements (titres, cash-in, Rumble, MITB, roi, fin de série de 8 ou plus, règne record, titre vacant).
  - HISTORIQUE DES TITRES (remplace ANCIENS CHAMPIONS) : tous les règnes, avec le show, la date, les jours et les défenses.
  - RECORDS : neuf top 10 après les records d'avant.
  - FACE À FACE : les duels les plus fréquents ; A : choisir deux catcheurs (B : retour).
  - SLAMMY AWARDS : 8 prix par année, l'année en cours « en tête pour l'instant ». A sur une année finie : le joueur choisit le gagnant.
- **Fiche du catcheur > STATISTIQUES** : séries, carrière, place dans les classements et historique, règnes, tous ses matchs, tous ses
  adversaires. A : un adversaire, leurs matchs (B : retour).
- **Lignes ajoutées à `universe_stats.txt`** : « rank <titre> <jour> <ids> » (10 premiers, au plus une fois par semaine et si le classement a
  changé : l'historique commence avec cette version) et « slammy <année> <prix> <a> <b> <jour> » (choix du joueur). News des Slammy dans les
  quatre premières semaines de l'année suivante (« news slammy... »).
- **Sauvegarde rechargée** : le fichier garde les lignes du futur abandonné. Une ligne « match » d'un jour plus ancien efface ce qui vient après
  (10 retours en arrière dans la partie d'essai). `LoadReigns`, utilisé pour les cartes, n'a pas changé.
- **Gel en fermant la fenêtre** (essai du 2026-12-25) : ce n'était pas l'encyclopédie mais le SDK (clavier et fenêtre s'attendaient),
  prouvé par `hang_trace.txt`, corrigé par Rendu (7a42e4b3).
- **Limites** : seul le vainqueur d'un Royal Rumble est connu ; rien avant le début des statistiques ; l'écran « My WWE » du jeu n'est pas
  refait, ces chiffres sont dans la fiche du catcheur.
- **Vérifié hors du jeu** avec `tools/dev/universe_history_test.cpp` sur la partie d'essai (1169 matchs, 66 règnes) : 5 langues, 6 dates, fichier
  vide, aucune ligne trop longue ; duels, rivalités et main events recomptés à part, mêmes chiffres.

## 56. Plus de façons de jouer (2.0, image « 06 MORE WAYS TO PLAY » du 2026-12-25)

Code : `port/src/native/wwe12_universe_extras.h` (inclus à la fin de `wwe12_universe.cpp`). Option `wwe12_universe_extras`, **activée par défaut**
depuis le 2026-12-25 (accord de l'utilisateur après l'essai 27), et `wwe12_universe_fatigue` (0 par défaut), réglable dans UNIVERSE OPTIONS > SUPERSTARS.

**Déjà faits avant** : blessures du jeu (ON / OFF), mois de départ (RESET UNIVERSE). **Pas faits** : « Own launcher » (refusé par
l'utilisateur, le Mod Maker a déjà ces réglages), entrées enregistrées des annonceurs (il faudrait des voix, que l'on ne peut pas livrer ;
plutôt le sujet du Mod Maker), matchs à 8 et 10 (en pause, branche `huit-catcheurs`).

- **Enjeux** (MATCH CARDS > LB > STAKES), pour deux camps face à face seulement, choix du joueur (l'IA n'en met jamais) :
  - le perdant change de marque (`sub_826CEC60`, comme le Draft) ; le perdant s'en va ou titre contre carrière (marque 6 = FREE AGENT, là où
    EDIT BRAND met un catcheur retiré, `sub_826D3DC0` ; EDIT BRAND peut le faire revenir) ;
  - le gagnant prend tout (deux champions : les titres du perdant vont au gagnant) ; dernière chance (le challenger battu n'est plus classé pour
    ce titre tant que ce champion le tient, crochet de `sub_82A39EF8`) ; l'équipe perdante se sépare (`sub_826E7B88`).
  - Un champion d'un autre titre que celui du match, ou un détenteur de mallette, ne peut pas partir : l'enjeu n'est pas proposé.
  - Ligne « stake <jour> <genre> <catcheurs> » : liée aux catcheurs du match et au jour. Changer les catcheurs annule l'enjeu.
  - Les effets passent après `sub_826C8690`. **Ordre du jeu pour un match simulé** (`sub_826C9050`) : résultat (`sub_826CEF28`), puis
    `sub_826C8690`, puis seulement le changement de champion (`sub_826C44E0` -> `sub_826D4030`). À ce moment l'ancien champion a donc encore son
    titre.
  - L'enjeu remplace l'en-tête du match (liste de MATCH CARDS, carte, écran d'avant match).
- **Défi ouvert** (LB > OPEN CHALLENGE, match à deux) : le champion choisi prend la première place, la seconde va à un catcheur libre au hasard de
  la même marque, affiché ??? ; match pour le titre. L'ancienne scène et la rivalité du match sont enlevées (+8, +12, bits 1, 4, 5, 8 de +4).
- **Trois Univers** (EDIT UNIVERSE > UNIVERSE SLOTS) : `Documents\wwe12\universe_slots\slot<n>\` = `universe.bin` (bloc U de 0x100FC octets,
  table des champions, 70 équipes = bloc 1 + 0x168DC, octets +24 à +27 de chaque catcheur), nos fichiers texte et `info.txt`. L'Univers en cours
  reste dans la sauvegarde ; son dossier est écrit au moment de changer (l'ancien devient `slot<n>_before`, comme un Univers supprimé). Copie
  de la sauvegarde avant chaque changement (page SAVES du launcher). Les catcheurs créés sont communs. `ExtrasUniverseChanged` vide tout ce que
  nous gardons en mémoire : **y ajouter toute nouvelle valeur gardée par Univers**. Restaurer une vieille copie depuis le launcher ne change
  pas le numéro d'Univers en cours (`current.txt`).
- **Année de départ** : demandée après le mois (RESET UNIVERSE ou nouvel Univers), ANNÉE 1 ou une vraie année (« startyear 2012 »). Une
  étiquette seulement : SCHEDULE (`sub_8255B4C8`, `sub_8255B5E8`, table des mois 0x82023954) et nos pages (`hist::YearNum`).
- **Fatigue** : matchs des quatre dernières semaines (lignes « match »). À partir de 10 / 8 / 6 (RARE / NORMAL / OFTEN), 10 % de risque par match,
  +10 % par match de plus, 40 % au plus ; 2 à 4 semaines d'absence. Une blessure de n semaines = une blessure du jeu commencée il y a
  168 - 7 n jours : le jeu fait revenir le catcheur lui-même (`sub_826C3388`, 168 jours). Jamais un champion, un détenteur de mallette, un
  catcheur en tournoi, dans un match de rivalité ou encore au programme du soir, ni quand sa marque manque de monde.

Vu en jeu le 2026-12-25 (essai 27) : LOSER LEAVES TOWN (match simulé, news, catcheur devenu agent libre), défi ouvert (carte et news),
nouvel Univers en 2 puis retour à l'Univers 1 (même jour, mêmes champions, mêmes effectifs ; les deux dossiers sont bien séparés). Pas encore vus :
les autres enjeux, un défi ouvert joué, une vraie année de départ (l'essai a pris ANNÉE 1), une blessure de fatigue.
Un enjeu refusé dit maintenant qui bloque et quel titre mettre en jeu (Eve était Divas Champion et le message ne le disait pas).

## 57. Money in the Bank, Elimination Chamber et tournois au choix (2.0, liste du 2026-12-25)

Code : `port/src/native/wwe12_universe_mitb.h` (inclus à la fin de `wwe12_universe.cpp`, après les extras) ; mallette violette dans
`wwe12_arena_pages.cpp`. Idées du mod Univers de BryanCisf pour SvR 2011, avec son accord ; code écrit pour WWE '12, rien repris de ses fichiers.
**Tournoi en poules (essai 28) et encaissement avant un match (essai 29) vus en jeu ; le reste compilé, pas encore vu.** Options :

| Option | Effet | Où |
|---|---|---|
| `wwe12_universe_events` (true depuis le 2026-12-26, décision de l'utilisateur) | lignes de MATCH OPTIONS et tournois en plus | pas de ligne de menu |
| `wwe12_universe_cash_in_ai` (false) | l'IA encaisse seule | UNIVERSE OPTIONS > SPECIAL MATCHES |
| `wwe12_universe_chamber_shot` (false) | enjeu de la Chamber : un match de titre à WrestleMania | UNIVERSE OPTIONS > SPECIAL MATCHES |
| `wwe12_universe_mitb_briefcases` = 3 | une mallette par marque, la 3e marque comprise | UNIVERSE OPTIONS > SPECIAL MATCHES |

**Déjà là avant** : une ou deux mallettes, mallette sur tous les titres ou seulement les titres mondiaux, encaissement après un match, nombre de
Chambers, titre en jeu quand le champion est dans le match, titre vacant en jeu, deux ceintures en jeu (WINNER TAKES ALL).

- **Matchs de qualification choisis** (MATCH CARDS > LB > QUALIFYING MATCH, match simple sans titre, tant que le PPV de l'année est à venir) :
  pour quel événement, puis les deux catcheurs du match ou deux autres au choix. Mêmes lignes que les qualifications automatiques
  (« qualifier », « qualdone », « qualified »), plus « qualcancel » quand le joueur change d'avis ou modifie le match (EDIT > SAVE : la
  qualification suit les nouveaux catcheurs). Hommes et femmes. `PlaceQualified` place les qualifiés du sexe du match ; une seule Chamber sur
  la carte prend les qualifiés de toutes les marques.
- **Page QUALIFYING MATCHES** (encyclopédie, page 14) : par événement, qualifiés, matchs à venir, éliminés.
- **Encaisser avant un match** (LB > CASH IN, quand un champion du match peut être visé par un détenteur) : un match de titre est ajouté juste avant
  (copie de ce que fait `sub_826EB3B0` ; il faut la 8e place libre), ou le détenteur entre dans le match de titre (type 13, Triple Threat). Ligne
  « cashplan ». Le résultat vide la mallette (`UseBriefcase`) et, si le titre change, le match de titre suivant de la carte prend le nouveau champion.
- **L'IA encaisse** : après un match de MATCH CARDS, 20 % de chance quand quelqu'un le peut (`sub_82554460`) ; la boîte devient une annonce
  (`sub_82554670`), et sa fermeture vaut OUI (type de boîte 2, +72 = 0). Émissions simulées depuis le calendrier : 6 % par match, 80 % de réussite.
- **Chamber pour WrestleMania** : l'en-tête 10 (#1 CONTENDER) sur une Chamber à 84 jours au plus de WrestleMania ; le champion en sort et défend son
  titre dans un match simple. Lignes « chambershot » / « chambershotdone ». À WrestleMania, le vainqueur prend la place du challenger ; si c'est celle
  du vainqueur du Royal Rumble, le match devient un Triple Threat. Un vainqueur de tournoi ne prend pas ces places-là (`ManiaChallenger`).
- **Tournois** (EDIT UNIVERSE > TOURNAMENTS) : TITLE SHOT (genre 2, le vainqueur a un match pour le titre choisi, ligne « kotrshot »), titre vacant
  (genre 0), PRESTIGE CUP (genre 3, ligne « cup », page TOURNOIS). 4, 8 ou 16, hommes ou femmes, les mieux classés, au hasard ou au choix ; tours sur
  une émission au choix. **Une émission créée est faite par le « booker » de sa base** : `CardShow` / `CardHasTitle` retrouvent la vraie émission,
  et `BrandNightBracket` place ces matchs sur la soirée d'une marque.
- **Tournoi en poules** (ROUND ROBIN, genre 4, `Bracket::League` ; idée de TheCreature sur Discord, 2026-12-23, comme le G1 Climax ou le
  Continental Classic) : une poule de 4 ou 6, ou deux poules de 4 ou 6. Chacun affronte une fois toute sa poule : 2 points par victoire, 1 par match
  nul. Égalité : le match entre les deux si exactement deux sont à égalité, puis les victoires, puis l'ordre de départ. Finale : les deux vainqueurs
  de poule, ou les deux premiers d'une poule unique. Le vainqueur gagne la gloire ou un match pour un titre (« kotrshot »).
  - Lignes : « bracket <jour> 4 ... » comme les autres, puis « rwin <jour> 4 <a> <b> <vainqueur, 512 = nul> <1 = finale> ».
  - Un match est prêt quand c'est le premier restant des deux catcheurs : jamais deux fois le même sur une carte, et une carte qui manque de
    place ne bloque pas les autres. La finale peut opposer deux catcheurs déjà rencontrés : son « bdue » est noté avec 512 ajouté à chaque numéro.
  - 6 par poule : abandon après 24 semaines au lieu de 16 (`LastDay`) ; un match prêt depuis 5 semaines (3 pour les autres
    tournois) est décidé au hasard. Logique vérifiée hors du jeu (8000 tournois simulés).
  - Vu en jeu le 2026-12-25 (essai 28, « tout marche ») : une poule de 4 sur SmackDown, 6 matchs, finale et vainqueur en 4 semaines, tous simulés.
    Les points étaient écrasés : la colonne de droite des pages (`kRowHeld`) fait 18 de large, pour un nombre. `WidenValue` l'élargit vers la
    gauche pour tout texte de 5 lettres ou plus, dans toutes les pages.
- **Finale en PPV** : seuls les PPV avant la limite du tournoi sont proposés (avant, on pouvait en choisir un trop loin, et le tournoi
  s'arrêtait sans finale ; King of the Ring compris).
- **Limite connue** : l'arbre d'un tournoi est reconnu par son jour et son genre, donc jamais deux du même genre créés le même jour.

- **Partie quittée sans sauvegarder** (essais 28 et 29) : `universe_stats.txt` n'est jamais raccourci, il garde donc un futur qui n'a pas eu
  lieu. `LiveStats(jour)` / `LiveLines` le laissent de côté : les lignes d'un jour à venir sont cachées, et un match d'un jour plus ancien que le
  précédent efface ce qui était noté pour après. **À utiliser à la place de `std::ifstream f(StatsFile())`** ; fait pour les mallettes, tournois,
  matchs pour un titre gagnés, qualifications et page MONEY IN THE BANK ; les autres lecteurs restent comme avant. « bwin », « rwin » et « bend »
  finissent maintenant par le jour. Limite : le même jour rejoué garde ce qui était noté.
- **Encaissement avant un match vu en jeu** (essai 29 : Kane bat le champion, titre 1). Corrigé après : le nouveau champion restait dans le match
  pour devenir challenger n°1 de son propre titre ; l'ancien champion y prend sa place (`EventsResult`). La page montre tous les détenteurs.

- **Encaisser pendant le match** (2026-12-25, pas encore vu en jeu) : LB > CASH IN sur le match de titre du champion à un contre un, puis DURING
  THE MATCH: LB + BACK (au moment voulu) ou BY SURPRISE (entre 45 et 120 s, dès que le champion est au sol, sinon 90 s plus tard).
  - Le match est un Triple Threat (type 13) dès le départ, mais la 3e place est mise en genre 3 (`sub_82A36150`), « attend son entrée », comme le
    jeu le fait pour un intervenant de l'Univers (`sub_826C1578`) et pour les cabines de l'Elimination Chamber (`sub_828AD3A0`, règle 38).
  - **La tâche d'entrée `sub_823FA310` amène un catcheur de rôle 3 dans toutes les règles** (en gauntlet seulement, elle regarde +998) : il part
    quand l'horloge du match dépasse son temps d'entrée (fiche du participant +36, en secondes ; 0 = jamais). Nous mettons 1 au bon moment,
    puis rôle 0 et +998 = 0 dès que +3140 passe à 1 : c'est un combattant comme les autres.
  - **Piège** : hors Royal Rumble, `sub_82386168` en fait un intervenant (+998 = 3, +2205 = 1) que `sub_8297B8C0` fait repartir « battu »
    (+999 = 8, +998 = 4), et son équipe (+2508) n'est pas remise. Nous faisons comme pour les entrants du Rumble : +998, rôle et +2205 à 0,
    et l'équipe notée avant.
  - Avant son arrivée, un tombé finit le match (`sub_82263440` compte ceux dont +998 vaut 0). La carte redevient alors un match à deux avant que le
    résultat soit noté (`LateCashResult`) : il garde sa mallette et n'a pas de défaite.
  - Match simulé : compté comme un Triple Threat, la mallette est utilisée. Ligne « cashlate <détenteur> <titre> <comment> <type> <jour> ».
  - Le match perd sa stipulation, et les règles du Triple Threat valent dès le début.
- **La scène d'encaissement du mod** : UNVS 1097 et 1098 sont l'acte 32239 (573 et 352 images, rôles 0 à 3 = champion, détenteur, challenger, arbitre,
  objets 6 et 16, caméra 66). `tools/dev/svr_scene_convert.cpp` les convertit (sans leurs objets). Reste à trouver comment lancer un acte en
  plein match.

- **Case MITB ENTRANCE** (2026-12-26, vu en jeu à l'essai 30 : choix enregistrés, Goldust entre avec sa mallette ; `wwe12_universe_mitb_entrance.h`, option `wwe12_universe_mitb_entrance`, allumée
  par défaut depuis le 2026-12-26, accord de l'utilisateur) : une 7e ligne dans CREATE AN ENTRANCE (EASY), entre MULTI-TITLE ENTRANCE et MOVIE, pour les Superstars (pas les équipes).
  - Choix : AUTOMATIC, affiché « AUTO: <son nom> » (celle à son nom, sinon une générique femme / méchant / gentil), USUAL ENTRANCE, puis les entrées installées dont le nom
    contient « MITB ». Gardé par nom dans `mitb_entrances.txt`, à côté de la sauvegarde, jamais dedans.
  - Au début d'un match de l'Univers (`sub_828C7EC0`), tout détenteur d'une mallette prend cette entrée ; aucune installée = la sienne.
  - Écran : valeur sous le curseur à screen + 92 (0 MOTION à 5 SAVE, 6 la nôtre) ; place et valeur sont indépendantes. Une 7e ligne tient parce
    que les éléments de l'écran des équipes (enregistrement 56, 179-193) suivent en mémoire ceux des Superstars (55, 156-178) : le
    compte de 55 est agrandi, un cadre, un curseur, un nom et une valeur de 56 deviennent la ligne, les suivantes descendent de 40. Tout est
    remis quand l'écran se ferme. Position d'un élément : x à +4, y à +8 (240 octets par élément).

**Les 17 entrées sont dans l'exe** (2026-12-26, ressource 104, `port/res/mitb_2k25.bin`, `tools/pack_mitb_entrances.py`) : `InstallMitbEntrances`
(`wwe12_arena_pages.cpp`) les écrit une fois dans `mods\.svrmods\Entrances`, compressées, sous des numéros de 373 à 393 (libres, au-dessus de ceux des catcheurs), ou un autre libre si un mod l'a déjà
(les mods prennent 499 et en descendant). Supprimée par le joueur, une entrée ne revient pas (`default_entrances.txt`). Vérifié au démarrage :
17 écrites, rien au 2e lancement, numéro pris, entrée supprimée. Pas sur Android (ressource absente, comme l'arène ECW).

**CASH IN dans le menu pause et sa scène** (2026-12-26, **la ligne et la reprise vues en jeu** : « ca marche nickel », essai 33 ; début de la scène et fin du match validés à l'essai 34 ; caméra dans le ring, mallette et sa couleur corrigées après l'essai 35, scène validée à l'essai 37, `wwe12_universe_cash_pause.h`, avec `wwe12_universe_events`).
D'après le mod de BryanCisf : la ligne apparaît dans un match de titre en un contre un quand un détenteur de mallette peut viser ce titre. OUI arrête
le match, qui est rejoué aussitôt en Triple Threat ; sa scène (UNVS 1097) passe au début, puis chacun reste où elle le laisse.
  - Menu pause : lignes de la page à page + 1012 (`sub_82528690`), textes dans le tableau page + 40 (20 octets par ligne, texte à + 16, + 4 = cachée),
    compte à page + 44 et [page + 36] + 32. La ligne 9 (NEXT MOMENT) sert ; confirmation = celle de NEXT MATCH (`sub_825119B8`, textes 27910-27912).
  - Rejouer le match : manager = [0x83231548] ; + 5048 (match suivant) caché pendant `sub_826C95E0`, sinon le match arrêté est simulé ; `sub_826BAF28` rend le même match.
  - Un match changé par EDIT puis joué n'est pas écrit dans la carte avant sa fin (essai 31, ligne absente) : le vrai match se lit dans
    ses réglages (`*0x8324E3A4` : +0 combattants, +4 = 1 titre en jeu, +12 type, place de 2244 octets : +680 manette, +688 = 1 ordinateur, +716 et
    +717 titre apporté, +724 catcheur ;
    pas avec `sub_826C1C38`, qui lit le résultat, vide avant la fin). La tâche entre deux matchs (`sub_82546700`) simule celui qu'on quitte s'il n'est pas noté
    (`sub_826C9050`, sautée) et charge le suivant (`sub_826BFFB0(manager, n°, 1)` ; 0 = ce match-là, utilisé ici).
  - Scène : celle du jeu (WCID liste 1 n 42, acte 32239) demandée par manager + 5020 = 1 pendant `sub_826C1578` seulement ; distribution et 4e rôle
    (l'adversaire, à terre) à nous ; mouvements remplacés à la lecture de l'acte (ressource 105) ; mallette et cordes du jeu, recalées sur 1146 images.
    État après la scène = 2e octet du rôle (2 à terre, 8 champion affaibli), posé par le jeu (`sub_826E9ED8`).
  - Caméra « trop haute » (essai 33) : le premier plan, sur la rampe (images 0-251) :
    la caméra passait 1,70 m trop haut (le toit seul à l'image à la fin du plan), et le porteur marchait 30 cm trop bas (chevilles à y 120 ; 90 dans l'acte
    d'origine). Reconverti avec `svr_scene_convert <1097> <Nyujyo0.pac> 32239 <sortie> "" ramp=126,170,2,30` ; les autres plans sont inchangés.
    Vérifié hors du jeu en plaçant les têtes avec un vrai squelette : le porteur reste au centre, comme dans la scène d'origine.
  - Caméra encore trop haute dans le ring (essai 34, d'environ 1,70 m) : dans une arène à rampe surélevée (RAW : 1,80 m), le jeu relève la caméra des scènes
    sur la rampe (`sub_826D2968` : -180 au-delà de z 2380, 0 avant 900). La commande **338** des blocs caméra le fait à chaque changement de plan
    (`sub_824B1C18` : caméra + 1220 = -10 x la valeur ; 18 sur la rampe, 0 dans le ring) ; tous les actes du jeu l'ont, pas ceux que nous convertissons,
    et la hauteur de la rampe restait dans le ring. Notre crochet de `sub_8236CEC8` laisse le plan de la rampe tel quel et met les autres à la hauteur du
    ring (y -120). Le journal écrit les deux hauteurs. D'autres scènes converties pourraient avoir le même défaut dans ces arènes.
  - Retour de l'essai 35 (caméra « à peu près bien », mallette de Kane rouge, arbitre qui la garde à la fin), corrigé d'après une vidéo de WWE 2K25 fournie
    par l'utilisateur : squelettes de la scène superposés à la vidéo, plan par plan.
    - Caméra : gros plan du champion 13 cm plus bas et 8 cm à droite, entrée dans le ring 8 cm plus bas et 22 cm à droite, arbitre qui brandit la mallette
      11 cm à droite. Les autres plans collaient déjà.
    - Mallette : l'animation du jeu ne suivait pas ces gestes. `tools/dev/cash_in_case.py` calcule sa pose toutes les 2 images à partir des mains
      (`tools/dev/act_hands.cpp`) : au poing, poussée devant lui, à plat sur le tapis (images 484-536), au poing, donnée (600-630), tenue par les côtés par
      l'arbitre, retirée à l'image 880 (il l'a passée par-dessus les cordes, hors champ). Dans un bloc YANM, les clés d'échelle sont en images absolues.
    - Couleur : elle dépendait du nombre de mallettes réglé (remis à 1). Elle suit maintenant celle gagnée : plusieurs lignes `mitb` du même jour = une par
      marque (`g_mitb_several`), et c'est le détenteur de la scène ou du match qui compte. Copies bleue et violette faites dès que
      `wwe12_universe_events` est allumé (`Wwe12MitbCopies`).
  - Retour de l'essai 36 (mallette à côté de la main de l'arbitre, encore là au dernier plan, pyros du show rejoués avant la scène) ; corrigé et validé en jeu le
    2026-12-26 (essai 37, « ca marche nickel ») :
    - **Dans une scène (un acte), un objet tenu suit les axes propres de l'os de la main**, sans le demi-tour autour de x des entrées
      (`svr11_entrance.h`). Preuve : l'acte 32239 du jeu met ainsi les deux mains de l'arbitre sur les côtés de la mallette.
    - **Dans une scène, le jeu ne lit pas l'échelle d'un objet tenu** : la mallette reste à sa taille (56 cm) et une échelle 0 ne la cache pas. Elle
      passe donc 9 m sous le sol à partir de l'image 880.
    - Chez 2K25 elle fait 80 % de la nôtre : `cash_in_case.py` ouvre les bras de l'arbitre depuis les épaules (poignets à 60 cm au lieu de 48), sinon
      ses mains entraient dans la mallette. Ses mains gardent leur orientation.
    - L'ouverture du show (vidéo et pyros, environ 8 s) passe avant le premier match de la soirée : `sub_826BB090` rend 1 si aucun match n'est joué et
      que c'est le match 0. Un premier match rejoué pour l'encaissement la relançait ; notre crochet rend 0 dans ce cas.
    - Le jeu écarte les personnages plus que l'acte (essai 37 : le détenteur jusqu'à 1 m plus loin en z, l'arbitre 0,8 m) ; cause non cherchée, l'utilisateur
      trouve la scène bonne.
  - Essai 37 : « P2 » au-dessus du champion, et la manette 1 sans personne dans le match rejoué. +717 était lu comme la manette alors que c'est le titre
    (titre 1 = manette 2). La manette vient maintenant des catcheurs eux-mêmes (+1760), sinon de +680. À voir en jeu.
    - Conversion : une première fois `svr_scene_convert <1097> <Nyujyo0.pac> 32239 <acte> "" ramp=126,170,2,30 case=2,315,1` (la pose de départ), puis
      `act_hands <acte> ch100.pac 00000060 2 > mains.txt`, `cash_in_case.py mains.txt poses.txt bras.txt`, et enfin `svr_scene_convert <1097>
      <Nyujyo0.pac> 32239 <sortie> "" ramp=126,170,2,30 case=2,315,1,poses.txt arms=1,bras.txt shot=126,217,8,13 shot=217,283,22,8 shot=353,441,11,0`.
  - Quitter avant la fin : le match redevient un contre un, la mallette est gardée.
  - À voir en jeu : si les entrées passent avant ou après la scène.
