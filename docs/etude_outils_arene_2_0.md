# Étude : outils d'arène personnalisée (2.0)

Demande de l'utilisateur relayée par la Main le 2026-12-06 : « des outils d'arène personnalisée mis à jour : plus de
stages, tailles de salle, calques (layers), options extérieur, personnalisation complète ». La formule vient d'une
liste (source inconnue) ; elle n'est pas dans les notes de version de Kaiko. **Étude en lecture seule** : rien de codé,
de compilé ni de lancé. Fichiers du jeu lus sur place (`port/assets`, rien de copié), docs de Kaiko lues sur GitHub
(`KaikoClanworth1/wwe-svr2011-pc`, rien de téléchargé).

## 0. En bref

- **Le Create-an-Arena de WWE '12 ne change que des images** : 15 parties, et pour chacune une liste d'images à
  choisir, posées sur un **décor fixe** (`bg200` / `bg201`). Pas de choix de forme, de taille, d'éclairage ni
  d'extérieur dans les fichiers.
- **Nos arènes du Mod Maker vont déjà bien plus loin** : retouche des images, couleurs du ring, éditeur 3D (déplacer,
  copier, cacher, ajouter un objet OBJ / FBX), arènes portées de 11 autres jeux, jusqu'à 35 arènes ajoutées. Tout ça sans code
  du jeu.
- **Le plus rentable :** (1) **calques** dans l'éditeur 3D (le jeu a déjà « entrée seulement / match seulement ») ;
  (2) **images des choix du Create-an-Arena** remplaçables (page REGARDER, déjà faite pour le reste) ; (3) **aller-retour
  Blender** de toute l'arène (comme Kaiko). Ensuite : plus de choix dans le Create-an-Arena (code du jeu), extérieur
  (modèle d'arène). **Non :** ring à 6 côtés ou ring plus grand (Kaiko : impossible sans des mois de travail).

## 1. Le Create-an-Arena de WWE '12 aujourd'hui

Ce qu'on voit dans les fichiers (lus le 2026-12-06 avec le lecteur d'archives du Mod Maker) :

| Fichier | Contenu |
|---|---|
| `pac/car/car00.pac` … `car14.pac` | **15 parties** (groupes `CR00` à `CR14`). Chaque entrée `Tnnn` est **un choix** : un petit paquet d'images (DDS) aux numéros 1000-1044 (`CR00` : 1000-1001, `CR01` : 1002-1004, ... `CR08` : 1043-1044), ou des listes d'images (`CR09`-`CR14` : 30 images par choix, sans doute des écrans / logos / animations). |
| nombre de choix par partie | `CR00` 42, `CR01` 43, `CR02` 1, `CR03` 18, `CR04` 18, `CR05` 1, `CR06` 25, `CR07` 31, `CR08` 13, `CR09` 3, `CR10` 6, `CR11` 2, `CR12` 7, `CR13` 3, `CR14` 3 |
| `pac/car/carThumb.pac` | les vignettes du menu (`CART/0000`… : 13 listes, une par partie qui a plus d'un choix) |
| `pac/car/car.pac` | `CART/TEXP` (72 Ko, sans doute la table des parties / images) et `CART/CAME` (caméras du menu « Create a Ring », `docs/camera.md`) |
| `pac/bg/bg200.pac`, `bg201.pac` | **les décors** des arènes créées (un seul `STG`, comme une arène normale ; 9,1 et 7,2 Mo). Deux décors : sans doute deux formes de salle (à vérifier dans le menu) |
| sauvegarde `NNCreateARing.car` | une arène créée = sans doute les numéros des choix, son nom et ses logos (Paint Tool) ; **format non lu** |
| Univers | scènes 200-249 = arènes créées (`Uni_arena_CAR`, `docs/univers.md`) : **50 places** au plus |

**Relevé du 2026-12-06 (en codant) :**
- Les images des choix ne sont **pas des DDS** : chaque image est un format à palette de Yuke's (en-tête de 18 octets :
  `00 01 01 00`, profondeur de la palette à +7 = 0x20 RGBA ou 0x18 RGB, largeur et hauteur en u16 gros-boutiste à +12 /
  +14, puis 256 couleurs, puis un octet par pixel). Exemple : `CR00/T000/1000` = 1024 × 256. Les vignettes de
  `carThumb.pac` sont des DDS ordinaires (812, 256 × 128 DXT1).
- **Le nombre de choix est une donnée** : `car.pac` `CART/TEXP` a une liste par partie (enfants 0-14 et 1000-1014) qui
  commence par ce nombre (42, 43, 1, 18, 18, 1, 25, 31, 13, 78, 167, 44, 209, 62, 62). « Plus de choix » pourrait donc se
  faire **sans code du jeu** (allonger ces listes, ajouter des `Tnnn` et des vignettes), à vérifier.
- **Vérification du « plus de choix » (lecture du code, 2026-12-06, rien lancé) :**
  - Chargeur de `CART/TEXP` : objet construit par `sub_82651D90`, rempli par `sub_82653DA8` (table virtuelle à
    0x82034628). Il prend **66 places de partie** (enfants 0-65 → tableau de 66 × 16 octets à +56 ; enfants 1000-1065,
    base 1000 lue à 0x83072318 → tableau de 66 × 8 octets à +1112). Seules 15 sont utilisées : 66 est une limite de
    **parties**, pas de choix.
  - Par partie, `sub_82653D10` lit six u16 petit-boutistes (le nombre de choix en tête), puis parcourt **autant de
    fiches de 60 octets que le nombre lu** (`sub_82653820` pour chacune) : **pas de tableau fixe par choix** dans le
    chargeur, le nombre est un u16. Les enfants 1000+ : u16 nombre + u16, puis des fiches de 28 octets (couleurs par
    défaut de chaque choix : `5f 8f bf ff`...).
  - Les images d'un choix sont cherchées par nom `/CR%d/` + `T%03x` (chaînes à 0x82034608) : le numéro est en
    **hexadécimal sur 3 chiffres**, donc jusqu'à 4095 choix possibles par ce nom (les noms actuels T000-T02A sont déjà
    de l'hexadécimal). Les vignettes : `/CART/%04X` (`sub_8265F108`), même idée.
  - **Pas encore vérifié** : la liste du menu (sa taille maximum à l'écran ou en mémoire), la largeur du numéro de
    choix dans la sauvegarde `.car` (un octet limiterait à 256 ; `CR12` en a déjà 209), et la mémoire du jeu si on
    ajoute de grosses images. Ces trois points demandent soit de suivre le code du menu (1-2 j), soit un essai en jeu :
    une partie avec **un seul choix ajouté** (copie d'un choix existant, nombre + 1 dans `TEXP`, `T0xx` et vignette en
    plus), sans rien d'autre.
  - **Conclusion :** rien dans le chargeur n'empêche d'ajouter des choix ; c'est très probablement faisable sans code
    du jeu, mais les fichiers modifiés (`car.pac`, `carNN.pac`, `carThumb.pac`) sont des fichiers du jeu : usage
    personnel seulement (comme le point précédent), sauf si on les sert depuis le code au démarrage à partir des seules
    images du joueur (voie des arènes ajoutées, `wwe12_arena_pages.cpp` : plus de travail, mais partageable).
- Remplacer ces images par une image du joueur : la voie « pack de textures » dépend de la forme que le jeu donne à
  l'image en mémoire (inconnue) ; la voie sûre est de réécrire le `carNN.pac` à sa place (même taille : on remet une
  palette de 256 couleurs), mais le mod contient alors tout le fichier du jeu (à garder pour soi, pas à partager).

Donc :
- **Choisi par le joueur :** une image par partie, parmi une liste fixe (les noms des parties dans le menu restent à
  relier aux groupes `CR00`-`CR14` : rampe, écrans, tablier, barrières, tapis, poteaux... à vérifier en jeu).
- **Codé en dur / fixe :** les modèles 3D (décor `bg200` / `bg201`), la taille de la salle, le ring, la foule,
  l'éclairage (jeux de lumières de l'arène de base), le nombre de choix (dans les fichiers ; on ne sait pas encore si le
  code le lit dans l'archive ou dans une table), 50 arènes créées.
- **Pas d'option extérieur** ni de calques.

## 2. Ce qu'on sait déjà faire (Mod Maker, sans code du jeu sauf les pages d'arènes)

D'après `docs/mod_maker.md` § 7 :
- **Retoucher une arène du jeu** : toutes ses images (export PNG, remplacer), **couleurs du ring** (cordes, coins,
  poteaux ; vu en jeu). Le fichier garde sa taille (`Arena::Fit` réduit les plus grosses images).
- **Éditeur 3D** (`arena_edit.h`) : déplacer, tourner, cacher, dupliquer un objet ; **ajouter un objet 3D (OBJ, FBX)**
  (pas encore vu en jeu) ; exporter un objet en OBJ. Vu en jeu : barrière soulevée, copiée.
- **Vue 3D** (`arena_view.h`) avec les drapeaux de la table 50001 : `e` (entrée seulement), `g` (match seulement),
  `r` (miroir), `a` (additif), `m(n)` (bougé par une animation).
- **Nouvelles arènes** sans remplacer : jusqu'à **35**, pages LB / RB dans le choix d'arène (vu en jeu), place de
  **12,5 Mo** par arène (limite du tas du jeu).
- **Arènes portées** de SvR 2007-2011, Legends of WrestleMania, WWE '13 et 2K14-2K17 (assistant « Nouvelle arène »).
- **Images des menus** : bannière, écran VS, photo d'Univers.

Pas fait : collisions refaites (un objet déplacé loin garde sa collision d'origine), foule modifiable, éclairage
modifiable, aller-retour complet avec Blender.

## 3. Ce que Kaiko a (SvR 2011 PC) et ce qui passe dans WWE '12

Lu dans ses docs (`ARENA_MOD_MAKER_PLAN.md`, `ARENA_PORT_RESULTS.md`, `ARENA_SIX_SIDES_REPORT.md`,
`STAGE_SPOTLIGHTS_RESEARCH.md`, `ARENA_ROPE_GAMEPLAY.md`, `MOD_MAKER_MANUAL.md`, `BACKSTAGE_MODS.md`) :

| Chez Kaiko | État chez lui | Chez nous | Transposable ? |
|---|---|---|---|
| Éditeur 3D (choisir, déplacer, tourner, **mettre à l'échelle**, aimant, annuler, dupliquer, cacher, supprimer, changer une image, ajouter boîte / OBJ / FBX) | vu en jeu | presque tout ; **pas** l'échelle, l'aimant, l'annulation | **oui**, Mod Maker seul, ~2 j |
| **Aller-retour Blender** (`svrmod export` → FBX de Blender → `svrmod import`, modèles non touchés gardés à l'octet près) | vu en jeu (cube, image, cordes rouges) | export d'un objet en OBJ seulement | **oui**, Mod Maker, ~4-6 j (avec crédit) |
| Ring Kit : couleur / image par corde, coins et protections on / off, hauteur et écart des cordes | vu en jeu | couleurs seulement | images par corde : oui (Mod Maker) ; hauteur des cordes : code du jeu, à étudier |
| Ring sans cordes (rebond coupé) | vu en jeu d'après son plan | non | code du jeu (`sub_823091A0`... chez SvR 2011 ; adresses à retrouver dans WWE '12) ; hors demande |
| Bibliothèque : prendre un modèle de n'importe quelle arène ; « arène vide » (ring, sol, bords du ring) | vu en jeu | Dupliquer dans une même arène ; portage d'arènes entières | **oui**, Mod Maker, ~2 j |
| Foule : cacher, garder N rangées, teinte | dans son code | non | **oui**, Mod Maker, ~1-2 j |
| Projecteurs (taches de couleur au sol) : une « carte des taches » 512 × 512 vue de dessus, jusqu'à 10 sprites, positions et couleurs du jeu de lumières 20 | étude seulement | non | à étudier dans WWE '12 (sans doute le même moteur) |
| Salles des coulisses (bg78 : refaire une salle ou en ajouter) | vu en jeu, puis **coupé** chez lui (29 oct.) | non | pas prioritaire |
| Ring à 6 côtés | **NO-GO** (~396 fonctions supposent 4 côtés, cordes Havok à 4 côtés, animations de coin) | — | **non** |
| Ring plus grand | **NO-GO** (tailles 30 / 32 / 55,3 en dur) | — | **non** |
| Arène plus grosse en mémoire | échec (tas de 20 Mo, même en l'agrandissant) | 12,5 Mo par arène ajoutée | non sans étude du tas |

## 4. La demande, point par point (classé par valeur / effort)

| # | Demande | Faisable ? | Où | Effort | Note |
|---|---|---|---|---|---|
| 1 | **Calques (layers)** : grouper les objets d'une arène, montrer / cacher un groupe, « entrée seulement » / « match seulement » | **oui** | Mod Maker (drapeaux `e` / `g` de la table 50001 déjà lus) | **1-2 j** | Le plus rentable : le jeu le gère déjà |
| 2 | **Images des choix du Create-an-Arena** remplacées par celles du joueur | **oui** | Mod Maker : ajouter les parties `CR00`-`CR14` à REGARDER (packs de textures) | **½-1 j** | Change le choix pour toutes les arènes créées qui l'utilisent ; à vérifier en jeu |
| 3 | **Personnalisation complète** : aller-retour Blender de toute l'arène, échelle, annulation, bibliothèque de modèles, arène vide | **oui** | Mod Maker | **6-10 j** (en plusieurs fois) | Collisions non refaites : un objet déplacé de plus de ~50 cm garde l'ancienne |
| 4 | **Plus de stages** (plus de choix dans le Create-an-Arena) | **probable** | **code du jeu** + Mod Maker (ajouter des entrées `Tnnn` à `carNN.pac` et des vignettes à `carThumb.pac`) | **3-5 j** dont 1-2 j d'étude | Il faut trouver où le jeu prend le nombre de choix ; une arène créée avec un choix ajouté ne marche pas chez un joueur qui ne l'a pas |
| 5 | **Extérieur** (ciel, sans toit) | **en partie** | Mod Maker : une arène modèle avec un ciel (objet importé), toit caché | **3-5 j** | Pas de météo ni de jour / nuit ; éclairage = celui de l'arène de base ; à mesurer pour les fps |
| 6 | **Tailles de salle** | **en partie** | Mod Maker : choisir une base de la bonne taille (petite salle, stade), déplacer / mettre à l'échelle le décor | inclus dans 3 | Le **ring** ne change pas de taille (NO-GO chez Kaiko) ; la caméra et la foule suivent la base ; limite 12,5 Mo |
| 7 | Projecteurs / éclairage de la scène | à étudier | code du jeu ou images (carte des taches) | 2-3 j d'étude | Recherche de Kaiko comme point de départ |
| — | Ring à 6 côtés, ring plus grand | **non** | — | — | Mois de travail, risque élevé (Kaiko) |

**Ordre conseillé :** 1 → 2 → 3 (avant la 2.0 si l'utilisateur le veut) ; 4 et 5 après une étude courte ; 7 plus tard.

## 5. Lien avec les créations de la communauté

Palier « arènes créées » de `docs/etude_creations_communaute_2_0.md` (fichier `NNCreateARing.car`) :
- Une arène créée n'est sans doute qu'une **liste de numéros de choix** (plus nom et logos) : l'exporter / importer
  serait petit, une fois le format lu (même méthode que les CAW, ~3-4 j). Ses logos dépendent du palier « logos Paint
  Tool ».
- Si on ajoute des choix (point 4), une arène créée qui les utilise **ne marche que chez un joueur qui a le même mod** :
  l'index de l'archive devra le dire (champ « nécessite »), et l'import refuser ou prévenir.
- Idée en plus : **transformer une arène créée en arène du Mod Maker** (décor `bg200` / `bg201` + ses images choisies
  → un `.svrmod` complet), pour la retoucher ensuite dans l'éditeur 3D. Demande le format du `.car` (~2 j de plus).

## 6. Questions pour l'utilisateur

1. Par quoi commencer : calques (1), images du Create-an-Arena (2), ou aller-retour Blender (3) ?
2. « Plus de stages » : tu veux dire plus de choix dans le Create-an-Arena du jeu, ou plus d'arènes ajoutées (déjà 35) ?
3. Peux-tu créer, dans le dossier de test, une arène dans Create-an-Arena, pour qu'on lise le fichier `.car` ?

## 7. Relevé final en lecture seule (2026-12-07)

Pas d'arène de test, pas d'essai en jeu (choix de l'utilisateur). Ce qui est prouvé par la lecture du code et des
fichiers, et ce qui ne l'est pas :

| Question | Réponse | Preuve |
|---|---|---|
| Taille de la liste du menu Create-an-Arena | **Pas de tableau fixe par choix trouvé.** Le chargeur de `CART/TEXP` (`sub_82653D10`) boucle sur le nombre lu dans le fichier (u16). Les 66 cases fixes (`sub_82653DA8`) sont des **parties** de l'arène, pas des choix. Les noms `T%03x` ont 3 chiffres hexa : 4096 noms au plus. | Code lu ; la fonction qui remplit la liste à l'écran (`sub_82653F68`) n'est **pas** lue en entier : une limite d'affichage reste possible. |
| Largeur du numéro de choix dans le `.car` | **Non prouvée.** L'indice « octet, 255 = vide » vu dans `sub_82653998` ne concerne pas les choix : cette fonction échange 2 des **30 cases d'images posées** (enregistrements de 1092 octets : octet +0 = sorte, octet +1 = groupe < 15, u16 en +30 / +32 = taille, pointeur en +1064). | Code lu. Le code de sauvegarde du `.car` n'est pas trouvé par son nom de fichier (chaîne prise par une table, pas en direct). Aucun `.car` sur ce PC. |
| Mémoire | Par choix ajouté : une vignette 256x128 DXT1 = **16 Kio** dans `carThumb.pac`, plus son image (8 bits + palette de 1 Kio ; ex. 256x256 ≈ 65 Kio). Si le jeu ne charge que les choix posés, le coût en match ne bouge pas ; s'il charge tout un groupe dans le menu, il monte avec le nombre. | Tailles lues dans les fichiers ; ce que le menu charge en même temps n'est **pas** prouvé. |

**Conclusion :** « plus de choix » reste **probable mais non prouvé**. Rien dans le code lu ne bloque à 255 ; CR12 a
déjà 209 choix. Pour conclure il faut soit un fichier `.car` créé par l'utilisateur (une action en jeu, refusée pour
l'instant), soit 1-2 j de plus pour lire `sub_82653F68` et trouver le code de sauvegarde. **Rien n'est codé** ; la
réécriture de `carNN.pac` reste refusée (fichiers du jeu, usage perso).

Les **calques** de l'éditeur 3D (point 1) sont codés (b296e64), vérifiés hors jeu seulement, dans **aucune version** :
ils sont sur la liste « Tests avant 2.0 » de `docs/feuille_de_route_2_0.md`.
