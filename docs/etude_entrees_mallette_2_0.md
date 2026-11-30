# Entrées avec mallette (Money in the Bank), comme sur 2K18 : étude (2.0)

Demande d'iMrBurn (via la Main, 2026-11-29) : un catcheur qui a la mallette fait son entrée avec, comme un champion
fait la sienne avec sa ceinture ; un choix « mallette : oui / non » dans CREATE AN ENTRANCE. Étude en lecture seule
(code généré, nos notes, nos outils), **rien n'est codé ni compilé**. [PROUVÉ] = lu ou vu en jeu ; [PROBABLE] /
[À TROUVER] sinon.

## Résumé

- **Le modèle est déjà dans WWE '12** : la mallette est l'objet `evtobj.pac` SOBJ **2557** (textures mib_case_a / b),
  avec 2560 à côté ; nous en servons déjà une copie bleue pour SmackDown (1.4). Pas de port de modèle à faire. [PROUVÉ]
- **Le mécanisme « avec titre » existe** : chaque catcheur a une entrée normale et deux entrées de champion dans sa
  fiche ; l'entrée de champion montre le titre avec l'objet **5009** (objet 7 des entrées), pris en main par la
  commande 29 et rendu par la 30. [PROUVÉ, `docs/savoir_acquis.md`, Mod Maker]
- **Nous savons déjà fabriquer et servir une copie d'entrée ou de scène avec un autre objet** (copie bleue des scènes
  MitB, `HideTitleUnderOwnBelts`, entrées ajoutées du Mod Maker). [PROUVÉ]
- **Ce qui manque** : la fonction du jeu qui choisit l'entrée de champion au lieu de l'entrée normale. Elle ne lit pas
  la fiche directement (aucun lecteur simple de +0x1E6 / +0x1E8 dans le code). Une sonde la trouvera en un essai (§6, palier 0).
- **Recommandation** : d'abord automatique en Univers pour le détenteur (aucun menu, aucun stockage), puis le choix
  par catcheur (fichier à côté de la sauvegarde), puis la ligne dans CREATE AN ENTRANCE.

## (a) Comment le jeu fait l'entrée avec ceinture

- **Fiche du catcheur** (CHAR / PRO, petit-boutiste) : bloc d'entrée de 12 octets à +0x1D4, répété à +0x1E0 (le jeu
  lit le second) : u16 musique, vidéo, entrée, **entrée de champion 1 (+0x1DA / +0x1E6)**, **entrée de champion 2
  (+0x1DC / +0x1E8)**, +0x1DE / +0x1EA inconnu. Cena : 139, 139, 139, 602, 602. Entrées de champion de WWE '12 : 600-6xx
  (Nyujyo9). [PROUVÉ]
- Le jeu écrit aussi +0x292 / +0x296 = 1 quand une entrée est choisie dans l'éditeur (`wwe12_superstar_mods.cpp`). [PROUVÉ]
- **Dans l'entrée** (pistes YAT2 / EVP) : le titre est l'objet 5009, un accessoire avec squelette (type 0x100, piste
  25007), objet 7, commande 165 ; le jeu y met le modèle du titre que le catcheur détient. Commande 29 = prend en main,
  30 = remet (The Miz 218, images 0 / 714). Chaque bloc d'accessoire commence par 179 + 180. [PROUVÉ]
- **Qui choisit l'entrée de champion** : [À TROUVER]. Le test « détient un titre » existe (`sub_82A39FC8(titre, 0, 1)`
  = le champion d'un titre ; `sub_82216038` = « l'acteur est le champion du titre en jeu »), mais l'endroit qui en tire
  le numéro d'entrée n'est pas trouvé en lecture : la fiche est petit-boutiste et n'est pas lue par des `lhz` simples.
- Ce que l'entrée fait de l'objet : elle le montre, le prend en main, le lève, le pose à l'épaule ou à la taille selon
  les segments (la pose dépend de l'entrée). Pour une mallette, seuls les segments « en main » ont un sens : une
  mallette à la taille ou sur l'épaule serait fausse. Les segments où l'objet n'est pas en main se reconnaissent
  (comme `HideTitleUnderOwnBelts`, qui cache déjà 5009 par segment).

## (b) Le menu CREATE AN ENTRANCE

- C'est un écran du jeu, pas un menu Lua d'options : ses listes (MOVIE, MUSIC, MOTION, CHAMPION ENTRANCE, TAG
  TEAM…) sont remplies par `sub_829F9F90(liste, ?, table, genre, premier)` → `sub_829FEB48` pour chaque ligne. Nous le
  crochetons déjà (`wwe12_arena_pages.cpp`) pour y ajouter les entrées des mods. [PROUVÉ]
- **Ajouter une vraie ligne « MONEY IN THE BANK : YES / NO »** : il faudrait ajouter un champ à l'écran de l'éditeur
  (comme GRAPHICS, mais sur un écran sans page d'options toute faite) : long, risqué (navigation de l'écran). [PROBABLE]
- **Plus simple, avec ce qui marche déjà** : ajouter dans la liste MOTION (entrées) une ligne « <NOM> + BRIEFCASE » par
  entrée, avec un numéro d'entrée libre que notre code sert comme une copie de l'entrée avec la mallette. C'est
  exactement ce que fait déjà le Mod Maker pour les entrées ajoutées. Le choix s'enregistre alors dans le champ
  « entrée » existant de la fiche : **aucun changement du format de sauvegarde**.
  Limite : sans le portage (ou avec la clé coupée), ce numéro est inconnu du jeu ; l'éditeur montre alors la première
  ligne de la liste (vu en 1.1 avec une entrée de mod retirée). Il faudra retomber proprement sur l'entrée de base.

## (c) Où stocker le choix

| Où | Pour | Contre |
|---|---|---|
| Rien (Univers : le détenteur de la mallette) | aucun stockage, déjà connu (U+51004 et nos deux mallettes) | Univers seulement |
| Numéro d'entrée virtuel dans la fiche (§b) | dans le menu du jeu, par catcheur, sauvegardé avec le reste | numéro inconnu si la clé est coupée ou le portage retiré (repli à écrire) |
| Fichier à côté de la sauvegarde (`mitb_entrances.txt`, id → oui) | sûr, comme `universe_stats.txt` | choix fait hors du jeu (launcher / Mod Maker) |
| Champ libre de la fiche (+0x1DE ?) | dans la sauvegarde | sens inconnu, **touche au format** : à éviter |

## (d) Le modèle de la mallette

- **SOBJ 2557** de WWE '12 (et 2560), déjà demandés tels quels par le match d'encaissement et les scènes Season1
  1360 / 1370 / 1380, Season4 2570 ; **copie bleue** déjà faite pour SmackDown. [PROUVÉ]
- Les scènes MitB de WWE '12 montrent un catcheur qui **tient** la mallette : leurs pistes donnent la bonne prise en
  main (os, position) à reprendre pour l'objet de l'entrée. [PROBABLE, à lire]
- Modèles d'autres jeux (2K14-2K17) : inutiles pour commencer ; ceux de 2K18+ ne sont pas lisibles par nos outils.

## (e) Effort, risques, paliers

0. **Sonde (1 courte séance, 1 essai à jouer)** : un piège d'écriture/lecture (`wwe12_pin_trap` + `wwe12_watch_addr`,
   déjà utilisés pour les 8 catcheurs) sur +0x1E6 de la fiche d'un champion pendant le chargement de son entrée, et le
   journal des entrées chargées. But : la fonction qui choisit l'entrée de champion.
1. **Univers, automatique (2-3 séances)** : quand le catcheur qui entre détient une mallette (le jeu ou notre 2e
   détenteur) et pas de titre, servir son entrée de champion (ou son entrée normale) en copie, avec la mallette
   (2557, bleue pour SmackDown) à la place de 5009, cachée dans les segments où elle n'est pas en main. Clé à valider
   par iMrBurn (proposée : `wwe12_mitb_entrance`, défaut à décider).
2. **Choix par catcheur hors Univers (1-2 séances)** : fichier `mitb_entrances.txt`, ou case dans le Mod Maker /
   launcher.
3. **Dans CREATE AN ENTRANCE (2-4 séances)** : lignes « + BRIEFCASE » dans la liste des entrées (§b), avec un repli
   propre sur l'entrée de base.

Risques : la pose (une entrée de champion met souvent la ceinture à l'épaule ou à la taille : avec une mallette,
seuls les moments en main iront ; sinon il faut reprendre les mouvements de bras des scènes MitB, plus long) ; les
entrées des mods / d'autres jeux, qui ont leurs propres accessoires (2009 / 3009) ; les entrées en équipe ; un
champion qui a aussi la mallette (garder le titre). Aucun risque pour la sauvegarde aux paliers 0-2.

## (f) Précisions d'iMrBurn (2026-11-29) : pas d'entrée MITB avant 2K18, on la construit

- 2K14-2K17 n'ont pas d'entrée avec mallette (iMrBurn) ; 2K18+ (Xbox One / PC) a un autre moteur : on ne porte rien,
  des captures vidéo de 2K18 peuvent servir de référence visuelle (pas de données).
- **Où est le modèle** : `pac\evt\evtobj.pac`, SOBJ 2557 « 2557_briefcase » (+ 2560 « mibhl »), textures DXT5
  mib_case_a / b. Déjà demandé tel quel par le match d'encaissement (avec `/MOT/WEAP` et la scène `/EVPD/9000`) et
  posé dans les scènes Season1.pac EVP7 1360 / 1370 / 1380 (« O_Cut_MitB_2 »…) et Season4.pac EVPJ 2570. [PROUVÉ]
- **Comment une entrée accroche un objet** (ce que nos outils lisent déjà, `entrance13.h`, `svr_scenes.h`) : le script
  EVP (« 0FOP ») a une table d'objets de 32 octets (+4 le modèle, +8 le genre, 0x100 = accessoire ; +24 le nombre de
  segments, +28 leurs fiches) et une fiche de 212 octets par segment : +0 bits 8-15 = montré, **+208 moitié haute =
  l'objet parent** (son numéro dans la table, 9999 = aucun ; le catcheur = objet 0). Un objet tenu suit la main de son
  parent : sa place est donnée par ses pistes, la piste « root » (0x0100) = le décalage dans la main, la piste « base »
  (0x0004) = la rotation. [PROUVÉ : le micro de 2K16 / 2K17 a été posé ainsi dans la main en 2026-11-15, réglé en dix
  essais dans l'aperçu de CREATE AN ENTRANCE]
- L'os exact de la main n'est pas un champ que nous avons lu : il vient du parent et de la piste « root » (le micro
  change de main selon le signe de sa rotation). [PROBABLE]
- **À vérifier au palier 0** : nos notes ne sont pas d'accord sur l'objet 5009. `savoir_acquis.md` et `belt12.h` en
  font le titre porté, mais `entrance13.h` en fait l'annonceur (accessoire avec squelette, qui tient le micro 2038). Il
  faut lire la table d'objets d'une entrée de champion (Cena 602) pour savoir quel objet est vraiment la ceinture.

### Ce que coûterait le remplacement de la ceinture par la mallette

1. **Changer le modèle** dans une copie de l'entrée de champion : une écriture (+4 de l'objet : 2557 au lieu de la
   ceinture), comme `Mic12`. Très peu de code. [PROUVÉ pour le micro]
2. **Le placer dans la main** : la ceinture est tenue par son milieu, la mallette par sa poignée ; avec les pistes de la
   ceinture, la mallette sera mal placée. La bonne place se lit dans les scènes MitB de WWE '12, où un catcheur tient
   2557 : reprendre ses pistes « root » / « base » (comme `PropDonors12` le fait déjà pour les accessoires des entrées
   SvR). Sinon, régler à la main dans l'aperçu (environ 10 essais, comme le micro).
3. **Cacher la mallette** dans les segments où la ceinture est à la taille ou sur l'épaule (le mécanisme de
   `HideTitleUnderOwnBelts`, segment par segment).
4. **Faire choisir l'entrée de champion** au détenteur : de préférence en servant directement son numéro d'entrée de
   champion au chargeur d'entrée (fonction à trouver au palier 0), **pas** en faisant croire au jeu qu'il a un titre
   (cela changerait aussi les annonces, l'écran de présentation, le titre affiché).

Coût estimé : palier 0 (lecture des tables d'objets d'une entrée de champion et de la scène 1360 hors jeu, puis la sonde
du choix d'entrée) 1-2 séances ; remplacement + placement + segments cachés 2-3 séances, plus les essais dans l'aperçu.
Une ceinture de rechange (un autre titre) à la place de la mallette serait plus facile (même forme, mêmes pistes),
mais ce ne serait plus une mallette. Pas de données du jeu dans le dépôt : les copies sont faites au démarrage depuis
les fichiers du joueur, comme la mallette bleue.

## (g) WWE 2K19 PC (installé par iMrBurn, `D:\SteamLibrary\steamapps\common\WWE 2K19`, lu le 2026-11-30, rien modifié ni copié)

1. **Archives** : 49 Go, `pac\<genre>\…\NNNN.pac` (22 661 fichiers : `evt` 4 394, `prop` 495, `arena`, `ch`, `menu`…), plus
   `Chunk0.arc/.def`, sons `.pck`, vidéos `.bk2` (Bink 2). Chaque `.pac` est un **HSPC** (en-tête « HSPC », version
   0x7DA, blocs de 0x800) qui tient une **SHDC** : le même conteneur que 2K17, déjà lu par le Mod Maker
   (`svrfmt`, `entrance13.h`, `belt_port.h`). **Différences** : en-têtes en **petit-boutiste** (PC x64 ; 2K17 Xbox 360 en
   grand-boutiste), et des enfants compressés en **Oodle Kraken** (« OODL » … « KRKN »), à côté de BPE et de ZLIB,
   que nous lisons déjà. Le jeu fournit `oo2core_6_win64.dll` (la DLL Oodle de RAD) : notre code pourrait l'appeler
   **dans le dossier du joueur**, sans la livrer (comme on lit ses disques). Outil public connu : `ooz` (décodeur
   Kraken libre). Rien n'est téléchargé sans l'accord d'iMrBurn.
2. **Mallette et entrées MITB** (noms en clair dans les fichiers) :
   - entrées MITB : `pac\evt\26000.pac` à `26016.pac` (17) : `26000_Gen_MitB_Face`, `26001_Gen_MitB_Heel`,
     `26007_GEN_Female_MITB_V1`, `26008/9/10_GEN_Male_V1/V2/V3_MiTB`, et des entrées propres (Baron Corbin, Carmella,
     Daniel Bryan, Dean Ambrose, Edge, Kane, Randy Orton, Seth Rollins, Sheamus, The Miz, John Cena) ;
   - mallette : `pac\prop\0120.pac` et `0160.pac` (textures « mib_case »), `6006.pac` (« MitB ») ; échelle + mallette
     `pac\evt\08102.pac` (`8102_Ladder_Briefcase_1`), match `01003.pac` (`1003_John_Cena_MiTB_Match`).
   - **Les entrées génériques (Face / Heel / Female / Male V1-V3) sont le meilleur modèle** : c'est ce que 2K19 donne
     à un catcheur quelconque qui a la mallette.
3. **Squelette et animations** : les noms de blocs (0FOP = script EVP, YAT2 = commandes, YANM = pistes, BPE) sont ceux
   de la famille Yuke's que nous convertissons déjà de 2K16 / 2K17 vers WWE '12 (`Evp788To212`, accessoires, micro de
   2K17 réglé en jeu, entrées de 2K17 jouées dans WWE '12). Mais tout est en **petit-boutiste** : chaque champ de chaque
   format serait à retourner (pistes, scripts, modèles, textures PC en BCn non tuilées) ; nos convertisseurs supposent
   des données Xbox 360. **Lire** les pistes de la main qui tient la mallette (objet, parent, décalage « root ») est
   faisable après Oodle ; **porter** une entrée 2K19 complète est un gros chantier (2K19 n'a pas été lu du tout).
4. **Effort / risques** :
   - lecture seule de 2K19 (Oodle via la DLL du joueur + lecteur petit-boutiste des HSPC / SHDC / EVP / YANM) :
     **3-5 séances**, juste pour lire ;
   - port d'une entrée MITB générique : **+5-10 séances**, risque élevé (formats plus récents que 2K17, squelette des
     catcheurs 2K19, poses mal placées), et les données restent celles de 2K19 (jamais dans le dépôt ni le zip :
     produites depuis les fichiers du joueur, comme nos autres ports).
   - **Recommandation : continuer la voie A** (mallette de WWE '12, entrée de champion de WWE '12, pose prise dans les
     scènes MitB de WWE '12) ; se servir de 2K19 **comme référence visuelle** (iMrBurn joue `26000_Gen_MitB_Face` et
     filme : quand la mallette est levée, tenue, posée). Un port depuis 2K19 ne vaut le coût que si la voie A donne une
     pose vraiment fausse, et seulement pour 1-2 entrées génériques.
