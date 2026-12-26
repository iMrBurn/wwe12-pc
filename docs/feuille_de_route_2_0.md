# Feuille de route 2.0 (brouillon, 2026-11-21)

Source : le bloc-notes de iMrBurn (liste « 2.0 » du 2026-11-21) + les idées de la 1.6 et les étapes de la régénération.
Efforts et risques : estimations de la Main, pas des mesures. Rien n'est promis, pas de date : la 2.0 se fait sans se presser,
par paliers mesurés et testés avant de passer au suivant.

## La liste de l'utilisateur, triée

| # | Idée | Ce qu'on sait déjà | Effort (estim.) | Risque | Session |
|---|---|---|---|---|---|
| 1 | **Plus de 6 catcheurs sur le ring** | Étude faite (`docs/etude_plus_de_6_catcheurs.md`) : le 6 est à 3 endroits (liste de 9 cases lue par 969 fonctions, fiches de règles à 6 places, tests « < 6 »). Palier 0 = 8 catcheurs en test de dev. | Gros (paliers 0 à 3) | Élevé | Gameplay |
| 2 | **Régénération du code** | Palier 3 : −14 % de calcul en match, exe 100,5 → 84,4 Mo, 4 crochets prouvés en jeu. Reste : validation en jeu, retirer `volatile`, palier 2 (66 fonctions), gros test de 1 h 30 à 2 h. | Moyen à gros | Moyen (mesuré à chaque palier) | 2.0 Régénération |
| 3 | **Le jeu « full natif », sans émulation** | La régénération en est la première moitié. Retirer la couche D3D/PM4 du jeu : mesuré inutile pour les fps (`docs/rendu_2_0.md`). Donc « full natif » = surtout code régénéré + moins d'émulation autour. | Gros, long | Moyen | 2.0 Régénération + Rendu |
| 4 | **100 / 200 places de CAW et de logos** | `docs/limit_breaking.md` : format de sauvegarde et mémoire du jeu à étudier (probablement 2.0). | Gros | Élevé (sauvegardes) | à créer (Limit breaking) |
| 5 | **Choix de la caméra de match** | Rien d'étudié. À regarder : où le jeu choisit sa caméra, tables de caméras existantes. | Moyen | Moyen | Gameplay / Rendu |
| 6 | **GM Mode ?** | Rien d'étudié. Très gros : un mode entier (budget, drafts, rivalités). S'appuierait sur l'Univers (`docs/univers.md`). À cadrer avant de décider. | Très gros | Élevé | Univers (étude d'abord) |
| 7 | **Plus d'arènes** | Le Mod Maker porte déjà des arènes d'autres jeux. Reste : nombre de places, sélection, menus. | Moyen | Moyen | Mod Maker / Rendu |
| 8 | **Physique des armes de SvR 2011** | À étudier (code de Kaiko, SvR 2011 : relecture de la licence et accord avant de s'en inspirer). | Moyen à gros | Moyen | Gameplay |
| 9 | **Entrées avec mallettes (Money in the Bank) comme sur 2K18** | Rien d'étudié ; touche les entrées, modèles et animations. | Moyen | Moyen | Mods / Gameplay |
| 10 | **Cinématiques de WWE '13 et 2K14 dans WWE '12 (Create a Story)** | Étude faite (`docs/etude_story_designer_univers.md`) ; reprise prévue vers janvier 2027 à l'étape A. Écran noir = le lecteur de scènes demande le mode 3. | Gros | Moyen | Univers / Story Designer |
| 11 | **Liberté du calendrier Univers, comme 2K14** | Dans `docs/suggestions_joueurs.md` (« moyen ») : créer / déplacer / supprimer des émissions, PPV n'importe quel dimanche. | Moyen | Moyen | Univers |

## Les idées techniques de la 1.6 (à faire avant ou pendant la 2.0)

| Idée | Effort | Remarque |
|---|---|---|
| Lecture manette synchrone (si #81 confirmé) | Petit | ~15 lignes SDK ; garder PlayStation et manettes génériques |
| Réglages textures, ombres, plafond de résolution | Moyen | vu chez d'autres créateurs |
| Bon GPU sur portable + message si le pilote plante | Petit | piège classique |
| Option « manettes = joueur 1 » | Petit | |
| Priorités des fils et copie de textures plus économe | Moyen | gain estimé 1-1,5 ms par image |
| Profil « petit PC » dans le launcher | Moyen | |
| Idées Univers rapides (saignement des catcheuses, challengers, Légendes du Rumble) | Petit à moyen | |
| Retirer `volatile` ; palier 2 avec les 66 fonctions contrôlées | Moyen | étapes de la régénération |

## Ordre proposé

1. **Valider le palier 3** en vrai match (test de l'utilisateur) : c'est la porte de toute la régénération.
2. **Palier 0 des 8 catcheurs** (réglage de dev, test mesurable) : il dira si le rêve est réaliste.
3. En parallèle, côté Rendu : priorités des fils, textures, réglages de qualité, bon GPU (petites victoires, utiles tout de suite).
4. **Retirer `volatile`, puis palier 2** avec les 66 fonctions contrôlées, puis le gros test de l'utilisateur.
5. Ensuite seulement, selon ce que les paliers 1 et 2 ont montré : caméras, armes, mallettes, arènes, 100/200 CAW.
6. GM Mode et cinématiques de 13/2K14 : études d'abord, décision après.

## Règles de travail

- Une étape = ce qui est mesuré avant et après, et vu en jeu par l'utilisateur.
- Pas de régénération publiée sans un essai complet de tous les modes (menus, entrées, match, Univers, jukebox, Mod Maker).
- Une compile ou un jeu à la fois ; la Main prévient les sessions.
- Données de jeu jamais dans le dépôt ni dans le zip ; DLC jamais cité publiquement.

## Décisions en attente de l'utilisateur

1. Quel thème d'abord : « plus de 6 catcheurs » ou « régénération » (ou les deux en parallèle, comme proposé) ?
2. GM Mode : on cadre une étude, ou on le laisse pour une version ultérieure ?
3. Un nom pour la 2.0 (par exemple « Régénération » ou « Full natif »).

## Décisions de l'utilisateur du 2026-11-27

Gardés pour la 2.0 : **choix de la caméra de match** et **caméra libre pendant un match** (réclamées par des joueurs ; Kaiko et Jarrod
les ont dans leurs recomps), l'Univers (calendrier libre, rivalités d'une marque, tournois, statistiques), le **support de la souris dans les
menus**, le contenu (plus d'arènes, plus de places CAW, armes SvR 2011, mallettes) et le technique (régénération, jeu natif).
En réflexion : un menu de réglages complet dans le jeu (touche F1, comme les portages SvR de nefariousjosiah) en plus de OPTIONS > GRAPHICS.
Étude demandée à Rendu : caméra libre / choix de la caméra (code du jeu + ce que font Kaiko et Jarrod, sans copier de code).

## État au 2026-11-27 (soir)

### Liste du 3 novembre
| Idée | État |
|---|---|
| Plus de 6 superstars | Partiel : 8 apparaissent en test, ils ne bougent pas (IA des cases 7-8 à faire). Garder arbitre et commentateurs au-delà de 8 : pas fait (long). |
| 100 / 200 slots CAW et logos | **Décidé le 2026-12-15** (étude `docs/etude_slots_caw_logos_2_0.md`) : LOGOS 20 → 200 en 10 pages de 20 (fichiers à nous, le vrai `.pt` jamais touché ; prouvé : un CAW garde une COPIE des pixels de ses logos, test du 2026-12-15) + import de vrais logos (page LOGOS du Mod Maker). CAW > 50 : pas de nouveau format, plus tard des sauvegardes multiples (launcher, idée de Jarrod). En cours : Gameplay (jeu), Mod Maker (page LOGOS). |
| Jeu full natif | Partiel : régénération avancée ; retrait de la couche D3D/PM4 mesuré inutile. |
| Choix de caméra de match | Fait en test : normale, rampe (réglée, nette), caméra libre. Reste : choix dans le launcher. |
| GM Mode | Pas étudié. |
| Plus d'arènes | Pas commencé (le Mod Maker en porte déjà). |
| Physique des armes SvR 2011 | Pas commencé. |
| Régénération du code | Paliers 1, 3, 4 (plus de `volatile`) et 2b validés. Reste : gros test de 1 h 30 à 2 h, fusion. |
| Mallettes comme 2K18 | Pas commencé. |
| Cinés de 13 et 2K14 | Étude faite, reprise vers janvier 2027. |
| Calendrier Univers libre | Pas fait (seul le mois de départ au RESET UNIVERSE est fait). |

### Liste du 21 novembre
| Idée | État |
|---|---|
| Manette synchrone (#81) | Pas fait, on attend le joueur. |
| Réglages textures, ombres, plafond de résolution | Pas fait. |
| Bon GPU sur portable + message | Pas fait. |
| Option « manettes = joueur 1 » | Pas fait. |
| Priorités des fils, copie de textures | Mesuré, aucun gain : abandonné. |
| Profil « petit PC » | Pas fait. |
| Idées Univers rapides | Partiel : #89 et mois de départ faits ; saignement, challengers, Légendes du Rumble non. |
| Retirer `volatile` | Fait, validé (palier 4). |
| Palier 2, 66 fonctions | Fait, validé (palier 2b). |

### Hors bloc-notes
- Fait : vue rampe (réglages de l'essai C2), caméra libre (vol, figée pour jouer, F7 interface, F8 pause), flou de profondeur coupé en rampe, tri des objets avec notre champ de vision, écran géant : image miroir retirée (`wwe12_live_screen`) et logo de l'émission à la place (`wwe12_titantron_logo`, en test).
- À ajouter : support de la souris dans les menus, menu de réglages F1 (en réflexion), rivalités par marque / tournois / statistiques Univers, idées de Kaiko et Jarrod.
- Autres : Android 1.6 ou 2.0 (USB et manette #87, APK 1.5.0 non testé sur téléphone), issues ouvertes (#69, #74, #82 à #87, #92), iOS en pause, page ROSTERS du launcher, chaos de l'Univers (0 à 3).

## Ajouts de l'utilisateur du 2026-11-28 (efforts : estimations de la Main)

### Nouvelles idées 2.0
| Idée | Effort | Session probable |
|---|---|---|
| Option pour désactiver le replay d'après match | petit | Gameplay |
| Changer de catcheur en plein match (touche dédiée, sans pause) | gros | Gameplay |
| Jukebox : activer / couper des chansons, playlist perso en musique du menu principal (comme le portage SvR 2011) | petit à moyen | Univers (jukebox) |
| Importer des images dans le Mod Maker | moyen | Mod Maker |
| Outils d'arènes personnalisées (plus de scènes, tailles, calques, extérieur) | gros | Mod Maker / Rendu |
| Ceintures personnalisées (éditeur de titres / Create a Championship) | gros | Mod Maker / Univers |
| Grandes émissions / PPV personnalisés dans l'Univers | moyen | Univers |
| Créations de la communauté (partage en ligne : CAW, arènes, logos, histoires, entrées, finishers, Match Creator) | très gros (serveur, modération, sécurité) | à cadrer |

### Idées de matchs et de gameplay (liste « Match Types » collée par l'utilisateur)
- Types de matchs : 2 vs 2 vs 2 (de SvR 2008), 6-Man Tornado Tag (+ Elimination, + Hardcore Triple Threat), King of the Ring, Beat the Clock Sprint,
  2 vs 2 Elimination Table / Extreme Rules Tornado Tag, 2 vs 3 Tornado Tag, Slobber Knocker, 3 Stages of Hell, Gauntlet Turmoil (sous-menu du nombre d'adversaires).
  **Fait et validé (2026-12-08)** : PLAY > HANDICAP > GAUNTLET ▶ (sous-menu) : GAUNTLET TURMOIL (3 à 6), GAUNTLET ELIMINATOR (4 à 6), GAUNTLET (1 contre 1 successifs, 4 à 6), activés par défaut (`wwe12_gauntlet_turmoil` / `_eliminator` / `_1v1`, sans clé toml) ; idée de Kaiko (crédit THIRD_PARTY). 8 à 30 participants : étude Royal Rumble faite, pas commencé.
- Règles libres pour n'importe quel match (ex. 2 sur 3 Last Man Standing, HIAC / Inferno) + option du launcher « configurations sans restriction » (avec avertissement : le match peut planter).
- Gameplay : déclencher une interférence avec un bouton, spectateurs qui donnent des armes, monter sur les tables des commentateurs, afficher les commandes de chaque catcheur à l'écran, chronomètre visible dans tous les types de matchs.

### Liste courte du 1.x (rappel)
Lecture manette synchrone (#81), profil « petit PC », saignement des catcheuses, idées Univers (challengers, Légendes du Rumble, mois de départ : fait).

## État au 2026-12-05 (soir) — liste de l'utilisateur confirmée

Liste validée par l'utilisateur le 2026-12-05 (inchangée). États :
- **Jeu full natif (Régénération)** : fait côté code. Fusionné dans main (8cceb63), compilé, 6 passes sur 7 identiques au 22/11 (la 7e était une fenêtre réduite, pas un gel). **Pas encore poussé** (go de l'utilisateur à demander). Android/iOS restent sur l'ancien code généré (`port/generated_android`, hors dépôt) jusqu'à un test sur téléphone.
- **Tournois et statistiques de l'Univers (en cours)** : palier 1 (SHOWS, fiche, thème PPV) à valider par l'utilisateur ; palier 2 (DERNIERS MATCHS, FACE À FACE) codé et compilé, **pas encore vu** par l'utilisateur (a788612) ; palier 3 (moteur de tournoi 8/16, King of the Ring sur un show entier) lancé.
- **Entrées avec mallette** : étude faite ; choix A (mallette WWE '12) / B (animations 2K19) à trancher.
- **Cinés de 13 / 2K14 (Create a Story)** : reprise janvier 2027, étape A.
- **Import d'images (Mod Maker)** : codé, test de l'utilisateur en attente.
- **Saignement des catcheuses** : essai 1 codé (option dev coupée par défaut, 53e7880) ; l'utilisateur ne s'en occupe pas pour le moment.
- **Limite de 512 Mo / plus de 6 catcheurs** : débloqué par la fin de la Régénération ; étude de faisabilité lancée (docs/etude_limite_512mo_2_0.md).
- **Types de match et fonctions de match** : étude de coût lancée (docs/etude_types_de_match_2_0.md).
- **GM Mode** : non décidé. **SvR 2011 Weapons physics** : rien d'étudié. **100/200 slots CAW** : dépend du format de sauvegarde ; on ne sait pas si un logo suit le CAW dans l'export (#94).
- **Communauté (#94)** : étape 1 acceptée (archive CAWchive de Python840, vide pour l'instant) ; navigateur dans le Mod Maker = 2.0.
- **Sang Android (#78)** : correctif `svr_geometry_sample_min = 32768` poussé (a40f0d5), non confirmé sur téléphone. Option fine (échantillon sauf textures de peau) notée dans docs/rendu_2_0.md, reprise si le sang est confirmé et si un petit PC montre un gain (≥ 6 passes par réglage).
- **Manettes USB Android (#87)** : étapes 1 et 2 codées (base SDL, journal des joysticks sans mapping) ; l'écran de mappage reste à faire.

## État au 2026-12-06 — liste de l'utilisateur (copie du bloc-notes Discord)

**Fait (coché par l'utilisateur)** : choix du bon GPU sur portable ; option « manettes = joueur 1 » (reste à tester) ; priorités des fils et copie de textures plus économe ; retirer volatile ; palier 2 (66 fonctions contrôlées) ; choix de caméra de match ; régénération du code (natif) ; souris dans les menus ; LOWM dans le Mod Maker (codé, test en jeu à faire) ; jukebox liste ; profil « petit PC » du launcher (codé, non vérifié sur un vrai petit PC) ; option pour désactiver le replay d'après match ; chrono qui monte (option du launcher `wwe12_match_timer`, coupée par défaut) ; Match Creator sans restriction (option du launcher `wwe12_mc_unrestricted`, coupée par défaut ; « 2 sur 3 » et « Last Man Standing » ne se combinent pas, ce sont deux conditions de victoire de la même ligne) ; Univers : mois de départ, apparitions surprises au Royal Rumble, rivalités par marque, meilleur calendrier, tournois (King of the Ring, choix des participants) et statistiques (DERNIERS MATCHS, FACE À FACE) ; match types : 6-Man Tornado Tag, 6-Man Elimination Tornado Tag, 2 vs 2 Elimination Table Tornado Tag, 2 vs 2 Extreme Rules Tornado Tag, 2 vs 3 Tornado Tag (actifs par défaut, `wwe12_tornado`).
Les deux cases du launcher (chrono, sans restriction) ne sont pas encore vues à l'écran ; l'écriture dans le fichier de config n'est pas vérifiée.

**Reste à faire pour la 2.0**
- 100 / 200 slots CAW et logos (dépend du format de sauvegarde ; on ne sait pas si un logo suit le CAW dans l'export, voir #94).
- Jeu en full natif : fait côté code (fusionné et poussé le 2026-12-06), à valider sur plus de parties ; Android/iOS restent sur l'ancien code généré (`port/generated_android`).
- Ajouter plus d'arènes.
- Cinés de WWE '13 et 2K14 sur WWE '12 (Create a Story) : reprise en janvier 2027.
- Changer de personnage en plein match (touche dédiée, sans pause) : **fait et validé le 2026-12-07** (BACK / Tab, `wwe12_tag_switch`, activé par défaut ; docs/etude_changer_de_catcheur_2_0.md).
- Créations de la communauté (partage en ligne) : étape 1 = archive CAWchive de Python840 (#94) ; navigateur dans le Mod Maker = 2.0.
- Outils d'arènes personnalisées (plus de scènes, tailles, calques, extérieur).
- Ceintures personnalisées (éditeur de titres / Create a Championship).
- Grandes émissions / PPV personnalisés dans l'Univers : shows créés et thème PPV faits ; à cocher après vérification.
- Importer des images dans le Mod Maker (codé ; test en attente).
- Saignement des catcheuses (essai 1 codé, option dev coupée).
- Plus de 6 superstars sur le ring : remplace « enlever la limite de 512 Mo » (étude du 2026-12-05 : dépasser 512 Mo de mémoire physique n'est pas faisable raisonnablement, et ce n'est pas le mur ; le blocage est l'objet du match et les tables à 6 places).

**Tests avant 2.0 (en jeu, par l'utilisateur)**
- Calques de l'éditeur 3D du Mod Maker (entrée seulement / match seulement, groupes nommés) : codés (b296e64), vérifiés hors jeu seulement, dans aucune version.
- Import d'images et glisser-déposer du Mod Maker (8144762) : test en attente.
- Changer de catcheur (BACK / Tab) avec 2 manettes humaines : on ne doit jamais prendre le catcheur de l'autre joueur, et chaque repère P1 / P2 doit suivre le bon catcheur.

**Match types restants** : 6-Man Hardcore Triple Threat Tornado Tag ; 2 vs 2 vs 2 (de SvR 2008) ; King of the Ring comme type de match (le tournoi de l'Univers existe, y compris « tout en un show » à étudier) ; Beat the Clock Sprint ; Slobber Knocker ; 3 Stages of Hell ; Gauntlet Turmoil (sous-menu du nombre d'adversaires, limité à 5 par les 6 places). Slobber Knocker, Gauntlet et 3 Stages of Hell sont inspirés du travail de Kaiko sur SvR 2011 : redemander son accord et le créditer.
**Fonctions de match restantes** : interférence au bouton ; spectateurs qui donnent des armes ; monter sur les tables des commentateurs ; touches de chaque catcheur affichées à l'écran.

**Plus tard peut-être** : GM Mode.
**Retiré** : entrées avec mallettes (étude archivée dans docs/etude_entrees_mallette_2_0.md). « Weapons physics de SvR 2011 » n'est plus sur la liste.

## État au 2026-12-20 — Univers en pause (choix de l'utilisateur)

L'utilisateur met le codage de l'Univers en pause après la validation du menu court et de UNIVERSE OPTIONS (build du
2026-12-20 11:55, commits locaux jusqu'à 50578f9, rien poussé). Détails : docs/univers.md, section « 2.0 : menu
Univers court et écran UNIVERSE OPTIONS ».
- **Validé** : menu Univers court à 6 lignes (activé par défaut) ; EDIT SUPERSTARS ouvre l'éditeur directement ; EDIT
  UNIVERSE ouvre la boîte (EDIT TEAM, EDIT BRAND, titres, calendrier, matchs, UNIVERSE OPTIONS, tournois, reset) ;
  écran UNIVERSE OPTIONS (une catégorie par page, valeurs changées sur place) ; tenues sur Y.
- **Pas testé par l'utilisateur** : RIVALRIES ON/OFF en vraie partie ; TAG TEAM FORMATION / SPLITS.
- **Retiré** : la page RELATIONS (jugée laide et redondante).
- **Crédit** : la méthode de la ligne ajoutée au menu (copie plus longue des sprites, remise avant la mise à jour du
  menu) vient du port SvR 2011 de Kaiko (licence MIT).
- **Idées gardées en tête (rien de décidé)** : l'écran OPTIONS du jeu lui-même pour UNIVERSE OPTIONS (en réserve) ;
  idées du mod Univers de BryanCisf pour SvR 2011 (Beta 0.8) : cartes de 7 à 12 matchs, 3e marque, shows
  personnalisés, gestionnaire de rivalités, draft ; Money in the Bank (cash-in avant / pendant avec passage en Triple
  Threat / après, cash-in de l'IA, mallette pour un titre midcard, entrées avec mallette pour le porteur) et enjeu de
  l'Elimination Chamber (match de titre ou chance au titre à WrestleMania), demandés par l'utilisateur le 2026-12-20.
  Le code de Bryan est dans des binaires fermés (rien à reprendre) ; ses entrées / sa scène viennent de 2K25 au format
  SvR 2011 : jamais dans le dépôt, et il faudrait son accord.

## Phrases prêtes pour les notes de version 2.0 (anglais)
- Switch the wrestler you control mid-match with BACK / Tab, any wrestler in the ring, or nobody; a small P1 marker shows who you control.
- New GAUNTLET menu in HANDICAP: GAUNTLET TURMOIL (you against a team, one at a time, 3 to 6 superstars), GAUNTLET ELIMINATOR (two start, one more every minute, a pin or submission eliminates, last one standing wins) and GAUNTLET (one on one in turn: the winner stays and faces the next), 4 to 6 superstars. Thanks to Kaiko for the Gauntlet Eliminator idea from his SvR 2011 PC port.
- Mod Maker: trio entrances from WWE '13 / WWE 2K14-2K17 (The Shield, The New Day...) now come as trios, with both partners, in the trios' list of Create an Entrance (pick a 3-member team, then TRIO). Thanks to Jay for the suggestion.
- Known limit: a 3-member team can't edit its 2-man (TAG) entrance in Create an Entrance: the game goes back to the menu. Remove the 3rd member while you edit it, then add them back.
- New SPECIALTY menu in PLAY: SLOBBER KNOCKER 5 / 10 / 15 MINUTES: your superstar against an endless line of 5 opponents (a beaten one goes back in the line); beat as many as you can before TIME UP; if you're still standing when the time runs out, you win.
- SPECIALTY > 3 STAGES OF HELL: one on one, the first to win two falls wins, each fall under another stipulation (NORMAL / FALLS COUNT ANYWHERE / LAST MAN STANDING, or NORMAL / LAST MAN STANDING / SUBMISSION); health and damage carry over. Thanks to Kaiko for the idea and the method from his SvR 2011 PC port.
- Universe: new WOMEN'S MATCHES PER SHOW line in UNIVERSE OPTIONS (1-3 women's matches on each RAW / SmackDown card; on PPVs a Divas title match, or both Divas titles). Off (the game's cards) until you change it.
- Universe: Survivor Series now ends with a RAW vs SmackDown 3-on-3 elimination match as its main event (the game had it in its data but never booked it). Thanks to Kaiko for the idea (SvR 2011 PC port).
- Universe: a PPV hosted by one brand only (EDIT CALENDAR > HOST) now only books that brand's titles, the tag titles and its special matches: a shorter card with no superstar of the other brand. Thanks to Kaiko for the idea (SvR 2011 PC port).
- Universe: UNIVERSE OPTIONS > MATCHES AND TITLES is readable again (pages of 3 lines with MORE...).
- Universe: SCHEDULE no longer skips a month without a PPV, and its empty days no longer show another month's logo.
- Universe: on MATCH CARDS, LB opens MATCH OPTIONS: choose the title at stake, hide any Superstar as a mystery opponent (??? until the entrance), or make any match, main event included, a #1 contender's match for any title of the show (Divas and tag team titles too): its winner becomes the #1 contender. A #1 contender's match now stays one after EDIT > SAVE. Thanks to a player for the idea.
- Paint Tool: 200 logo slots in 10 pages of 20. Press LB / RB in the Paint Tool's logo grid to change page (LB / RB stay UNDO / REDO while drawing). Page 1 is the game's own logo file: when you leave it with changes, it is saved first, with a backup copy in SaveBackups. Pages 2-10 are kept beside your save. The Mod Maker's new LOGOS page imports your own pictures into any page. Page idea: Kaiko (SvR 2011 PC port, MIT); image import idea: Kaiko and Jarrodfeng.
- New 6-MAN rows: 2 ON 2 ON 2 and 2 ON 2 ON 2 HARDCORE (three teams of two, from SvR 2008); on the choice screen the two superstars on the same row are a team.
- Announcers' table: press LB next to it to climb onto it (LB again to get down), up to two superstars at once; moves on the table and the table breaking work as in the game. The climb motions come from WWE '13, built into the game, no mod needed.
- Announcers' table: a grapple from the floor on a superstar standing on the table, or blows that drive him to its edge, knock him off it (WWE '13's falls, built into the game); a grapple that would carry both off the top in mid-air sets them down on the floor instead. The computer can climb onto the table too.
- Royal Rumble: SELECT ARENA lets you play it in any arena (an arena mod too). Thanks to Kaiko for the idea (SvR 2011 PC port).
- MYSTERY OPPONENT stipulation: pick it in any PLAY list, then press RANDOM on any slot to hide that opponent until the match (1 to 5 mystery slots; slots picked by hand stay visible, a slot played with a controller is never drawn). Idea after Kaiko's SvR 2011 PC port mystery opponents.
- Skip the instant replay after matches (launcher option, off by default on Windows): now works in every mode, Universe included (as MATCH CREATOR's POST MATCH REPLAY = OFF; the save is not changed). On Mac / Linux through CrossOver or Wine it is on automatically, which fixes the freeze after the bell (#104); `--wwe12_wine_replay=true` brings the replay back there.
- Universe: on MATCH CARDS, LB opens MATCH OPTIONS: TITLE AT STAKE, or MYSTERY to hide any superstar of a match as ??? until the entrance (shown in the button bar).
- Memory: the game's 184 MB of working memory now lives outside the console's 512 MB limit (method from Jarrodfeng's WWE 2K14 recomp, credited), so the graphics side gets much more room: big mod superstars (tested: a 3.6 MB body and 5 MB of hair), bigger hair and many more added superstars no longer crash the game, and the Universe's own memory no longer shrinks when mods ask for bigger heaps (Windows; Android keeps the old layout for now).
- Android: new MUSIC page in the launcher: add your own entrance songs from the phone (mp3, m4a, aac, wav, flac, ogg), then pick them in Create an Entrance, USER PLAYLIST. User songs now play on Android (they were silent before). Thanks to Kaiko for the idea (SvR 2011 PC port). (À essayer sur un téléphone avant de l'annoncer.)
- Universe: a shorter main menu, as in WWE '13: MATCH CARDS, SCHEDULE, RANKINGS, NEWS, EDIT SUPERSTARS (straight to the editor) and EDIT UNIVERSE (EDIT TEAM, EDIT BRAND, titles, calendar, matches, UNIVERSE OPTIONS, tournaments, reset). Thanks to Kaiko (SvR 2011 PC port) for the way to add menu lines.
- Universe: UNIVERSE OPTIONS is now a real options screen: one category a page (LB / RB), change a value in place with left / right, saved at once.
- Universe: new RIVALRIES option (ON by default): OFF stops the game from starting new stories between superstars.
- Pick the same superstar more than once in exhibition matches: John Cena vs John Cena, or one superstar in two of his attires. Not in Universe mode or the Royal Rumble. If two copies win a tag team title, the old champions keep it. Thanks to Kaiko for the idea (SvR 2011 PC port).
- SUPERSTAR LOOKS (WWE CREATIONS > SUPERSTAR): dress the game's superstars with Create a Superstar clothes, attire by attire: 17 kinds of parts, each model shown in a picture, a color, and the superstar's own entrance hat and glasses kept or removed. Save, then restart the game to see it. The superstars' files and the game save are not changed.
- Updating a superstar or moves mod keeps the moves and entrance you changed in the game: only what you didn't touch comes from the new version. Attributes are not covered. Thanks to Kaiko for the idea (SvR 2011 PC port).
- Fixed: a random endless loading or black screen between two segments of Road to WrestleMania. Thanks to quinoesteban555 for the analysis and the first fix (#108).
- Fixed: CUSTOM MOVE-SET showed the old moves of a modded superstar until you had been to a match's select screen.
- Universe: shows for a third brand. Make your brand and its roster in EDIT BRAND (ECW, NXT, WCW... 8 members or more), then CREATE A SHOW for it: only its members wrestle there. In SHOW EDIT > CHAMPIONSHIPS, X leaves a title empty. Thanks to Kaiko (SvR 2011 PC port) and BryanCisf for the idea.
- Universe: make your own shows in the Mod Maker (UNIVERSE SHOWS page): name, logo, match-up picture and arena, added arenas included. In the game, CREATE A SHOW lists them first, then you choose the brand and the day. The VS screen before a match stays the base show's. Thanks to Kaiko for the idea (SvR 2011 PC port).
- Fixed: the game crashed when today's show was deleted, moved or taken off the Universe calendar. It now says to play or skip the day first.
- Universe: a show's title without a champion now asks you for its first one: pick a Superstar or a team, make a new tag team, start a tournament, or leave it vacant. EDIT CALENDAR > TAG TEAM TITLES gives RAW and SmackDown one tag team title each, and both are defended at the PPVs that have a tag team title match. Thanks to BryanCisf for the ideas (SvR 2011 Universe mod).
- Universe: vacate any title of a show in EDIT TITLES (X), tag team titles too, then choose the new champion, start a tournament, or leave it vacant for the next PPV: first against second of the ranking, or your own match (2 to 6 superstars, the match type, who is in it). The winner is the new champion. Thanks to BryanCisf for the idea (SvR 2011 Universe mod).
- Universe: RAW and SmackDown can share a title (SHOW EDIT > CHAMPIONSHIPS): it is defended once per PPV, and the other match becomes a #1 contender's match.
