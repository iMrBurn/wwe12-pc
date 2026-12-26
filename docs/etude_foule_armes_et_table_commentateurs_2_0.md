# Étude : spectateurs qui donnent une arme, monter sur la table des commentateurs (2.0)

Demande de l'utilisateur (via la Main, 2026-12-08). Étude seulement : rien n'est codé, aucun essai en jeu, aucune
donnée du jeu dans le dépôt. Session Gameplay.

Légende : **prouvé** = lu dans les fichiers ou le code ; *supposé* = probable, à confirmer à l'étape 0.

## Ce que WWE '12 a déjà

**La table des commentateurs**
- **Prouvé** : l'IA connaît une zone « table des commentateurs ». Les noms d'états de l'IA (com.pac) contiennent
  `AreaAnnouncerT`, à côté de `AreaEntranceT`, `AreaUpperT` et `AreaLowerT`. Le jeu sait donc où elle est et s'en
  sert pour déplacer les catcheurs autour du ring.
- **Prouvé (SvR 2011, même moteur ; notes de Kaiko, `docs/OTHER_GAMES.md`)** : la liste des armes (`bgEtc.pac`,
  STG/WPON, réglages 0x9C40, 58 modèles) contient des **tables de commentateurs** comme objets d'arme. Le type 11 =
  table. La table normale, elle, se monte : poser la table, monter dessus, plonger. Ce sont des mouvements et des états
  du jeu.
- *Supposé* : la table des commentateurs du décor est une arme de type table posée près du ring, pas un simple décor.
  Si c'est le cas, monter dessus réutiliserait la montée de la table normale. Sinon (décor fixe), il faut une zone de
  montée à nous.
- **Prouvé** : WWE '12 n'a ni prise ni montée sur la table des commentateurs dans ses menus et ses listes de prises.

**La foule et les armes**
- **Prouvé (même moteur)** : les spectateurs sont des modèles 3D animés (squelette de 17 os, deux blocs de poids,
  fichiers de sièges ; entrées 0x4E20 à 0x52FF des arènes). Ils jouent un petit nombre d'animations en boucle (encourager,
  applaudir). Aucune animation « tendre un objet » n'est connue.
- **Prouvé (SvR 2011)** : les textes de placement des armes (0xAFC8-0xAFCF, 0xC350-0xC354) donnent, pour chaque arme,
  son modèle, sa position, sa rotation, son mouvement de départ et **sa place : ring, extérieur ou foule**. Le moteur
  sait donc déjà poser une arme « dans la foule ».
- **Prouvé** : l'IA a des états `GetWeaponRing`, `TakeWeapon`, `DumpWeaponOut`, `AtkChair`… Prendre une arme posée par
  terre ou sous le ring est un geste du jeu, avec ses mouvements.
- **Pas vérifié dans WWE '12** : ses textes d'armes sont compressés dans `bgEtc.pac` (aucun texte lisible au premier
  passage). Ils sont à décompresser avec les outils du Mod Maker (étape 0).

## Ce que les autres jeux ont (selon ce qu'on sait, à vérifier sur les disques du joueur)

- **SvR 2010 / 2011** : les mêmes 58 armes, tables de commentateurs comprises ; pas de spectateur qui tend une arme
  connu.
- **WWE '13** : les armes et ceintures sont lisibles (format déjà lu par le Mod Maker, `wwe13.cpp`).
- **2K14 / 2K15 / 2K16** : prises sur la table des commentateurs (« announce table » ; montée et plongeon *supposés*
  dans 2K15+). Leurs animations sont dans le format 2K que le Mod Maker lit déjà pour les prises : on pourrait reprendre
  une montée et un plongeon depuis la table, comme les autres prises 2K portées.
- Spectateur qui tend une arme : rien de connu dans ces jeux non plus. Ce serait de l'animation de foule neuve.

## Difficulté et voies

### 1. Monter sur la table des commentateurs — **moyen** (3 à 5 séances), si l'étape 0 confirme le *supposé*

- **Voie A (préférée)** : si la table du décor est une arme de type table, on lui donne la montée de la table normale
  (même type, mêmes états). Le travail : trouver où le jeu refuse la montée pour cet objet, puis vérifier la hauteur
  (la table des commentateurs est plus haute et plus large) et les prises depuis le dessus (plongeon, sortie).
- **Voie B** : si elle est un décor fixe, poser une table normale invisible à sa place et à sa hauteur, que le catcheur
  « monte ». C'est plus fragile (collisions, caméra, la table invisible qui casse).
- **Phase 2** : les prises sur la table (la casser en y projetant quelqu'un) avec des mouvements 2K14-2K16 portés, si
  l'utilisateur le veut.

### 2. Un spectateur qui donne une arme — **faisable** en version simple (2 séances), **dur** en vraie version

- **Version simple (proposée)** : près de la barrière, une touche (ex. la provocation dos à la foule) fait apparaître
  une arme dans la foule juste derrière la barrière (la place « foule » du moteur), et le catcheur la prend avec le
  geste du jeu (`TakeWeapon`). On voit l'arme venir de la foule, mais aucun spectateur ne bouge.
- **Vraie version (dure, 6 séances ou plus, risquée)** : un spectateur près de la barrière tend l'arme. Il faut une
  animation de foule neuve (squelette de 17 os, pas celui d'un catcheur), choisir le siège le plus proche, synchroniser
  le geste et la prise. Aucun jeu WWE connu n'a cette animation à reprendre. À ne faire que si la version simple plaît.

## Plan par phases

0. **Lecture (1 séance, sans compile)** :
   - décompresser `bgEtc.pac` de WWE '12 et lire 0x9C40 et les placements (place « foule », table des commentateurs) ;
   - trouver les lecteurs de `AreaAnnouncerT` ;
   - savoir si la table du décor est un objet d'arme (table des objets du match, son type).
   - Résultat : voie A ou B pour la table, et la place « foule » confirmée ou non.
1. **Arme venue de la foule, version simple** (2 séances : une de code, un essai). Réglage coupé par défaut, ON après
   validation.
2. **Monter sur la table des commentateurs** (3 à 5 séances, voie A ou B, un essai par étape vérifiée dans le code).
3. **Plus tard, si demandé** : prises 2K sur la table (phase 2 de la table), spectateur animé (vraie version).

Crédits : la carte des armes de SvR 2011 vient des notes de Kaiko (dépôt MIT, accord du 2026-12-07), à citer dans
THIRD_PARTY.md si on s'en sert dans le code.

## Étape 0 faite (2026-12-08, lecture seule, rien du jeu copié dans le dépôt)

`pac/bg/bgEtc.pac` de WWE '12 : 251 blocs BPE (décompressés avec `tools/yukes_bpe.py` dans un dossier temporaire). Les
textes sont en Shift-JIS, d'où « aucun texte lisible » au premier passage.

**Texte de réglage des armes (« 凶器設定テキスト », 4 copies identiques + 1 variante)** : `{mdl, type, son coup, son
chute, hp (0 = incassable), poids (0 léger, 1 moyen, 2 lourd, 3 impossible à porter), dégâts, jusqu'à 5 sphères de
choc}`. Lignes utiles :
- table normale (長机) : modèles 50 et 52, **type 11**, hp 4, poids 2, 5 sphères de choc (modèle 50) ;
- **table des commentateurs (実況席)** : modèle 60, **type 12**, hp 0, poids 3, **aucune sphère de choc** ; version
  surélevée (高床式実況席) : modèle 20, type 12 ;
- pièces de la table des commentateurs : dessus (フタ) modèle 70 type 38, câbles 80 type 39 et 1000 type 100, moniteur
  670 type 40 (tous incassables, impossibles à porter) ;
- armes « bagarre dans le public » (観客席バトル) : bouteille de bière 680 (type 20) et néon 700 (type 36) ;
- chaise 40 type 3, échelle 110 type 6, poubelle 630, extincteur 650, batte 1110, etc.

**Textes de placement par arène (« ステージ依存凶器配置情報 »)** : `{modèle, X, Y, Z, rotations, mouvement de départ,
place}` avec **place 0 = ring, 1 = extérieur, 11 = public (観客席)**. Dans WWE '12, des arènes s'en servent : un fichier
pose 14 objets en place 11 (mouvements de départ 15010 / 15011). Un autre pose un modèle 60 en place 1 (extérieur), avec
une rotation de 180° : *supposé* être une table des commentateurs, à confirmer (les numéros de modèle de ces fichiers ne
sont pas encore reliés avec certitude à ceux du réglage).

**Ce que ça change**
- La table des commentateurs **est un objet du jeu** (arme), mais d'un **type à part (12)**, sans sphère de choc et
  impossible à porter. Ce n'est pas une table normale (11) : la voie A « même type » ne marche pas telle quelle.
- Le code ne compare pas le type d'objet (+80) à 11 ou 12 directement : la recherche ne trouve que du bruit. Le
  comportement par type passe sans doute par une table de propriétés. Pour voir ce que le jeu fait de la table des
  commentateurs pendant un match, il faut **une lecture en jeu** : un journal des 72 objets de 0x83113630 (type, position,
  état), à faire avec l'accord de la Main.
- **Voie retenue pour la table : B+**. On met sur le dessus de la table des commentateurs une table normale (type 11)
  invisible et incassable, à la hauteur du dessus (lue en jeu). La montée et le plongeon de la table normale servent tels
  quels. Il faut vérifier qu'elle ne bouge pas (poids) et qu'on ne peut pas la ramasser.
- **Arme donnée par la foule** : la place « public » existe dans WWE '12 (11). Pour faire apparaître une arme près de la
  barrière, le code du I Quit montre déjà comment remettre en jeu un objet garé (sub_82254518, `wwe12_iquit.cpp`). Une
  chaise (type 3) est en général déjà chargée. Faisable sans nouvelle donnée.

**Prochaine étape proposée** : une compile qui ne fait qu'écrire un journal des objets d'un match normal (aucun
changement de jeu), un lancement par la Main, puis le code de la voie B+.

## Comparaison avec WWE 2K14 (2026-12-08, lecture seule)

Dans 2K14, on peut monter sur la table des commentateurs (info de l'utilisateur). Son `pac/bg/bgEtc.pac` est
compressé en entier en LZX (xcompress). Il a été décodé par un petit outil local : le décodeur du Mod Maker, compilé à
part, hors du dépôt. Résultats :
- **Le texte de réglage des armes est identique octet pour octet** à celui de WWE '12 (même empreinte MD5). Dans les
  deux jeux, la table des commentateurs est le modèle 60, **type 12**, incassable, impossible à porter, sans sphère de
  choc ; la table normale est le type 11.
- Les placements par arène (`;***`) : 2K14 en a 295 différents, WWE '12 173, dont 102 en commun. Dans les deux jeux, le
  modèle 60 n'apparaît que dans un seul placement, le même. La table des commentateurs du bord du ring n'est donc pas
  posée par ces textes, ni dans l'un ni dans l'autre.
- Le bloc binaire `WADD` (non décodé) diffère entre les deux jeux. C'est le seul endroit de ces données où 2K14 a
  pu changer quelque chose pour la table.

**Conclusion** : 2K14 ne fait pas de la table des commentateurs une table normale. Elle garde son type 12, et la
montée vient de **son code** (peut-être aussi du bloc `WADD`), pas d'un changement de type dans les données. Reprendre
« la logique de 2K14 » voudrait dire lire le code de 2K14 (le portage de Jarrod, qui n'est pas sur ce PC) : c'est un
gros travail. La voie B+ (une table normale posée sur la table des commentateurs) reste la plus courte. Si l'on veut une
voie plus propre plus tard : décoder `WADD` dans les deux jeux, puis trouver dans 2K14 le code qui lit le type 12.

**Portage 2K14 de Jarrod (installé sur ce PC, lu en lecture seule le 2026-12-08)** : rien sur la montée sur la table des
commentateurs (le CHANGELOG ne parle que de son dessin). Indice pour la foule : en Extreme Rules, 2K14 assoit **16 fans
au premier rang qui tiennent des « armes de concession »** (CHANGELOG de Jarrod). Une foule qui tend des armes existe
donc d'origine dans 2K14. Ce n'est pas dans les textes de placement : dans les deux jeux, il n'y a qu'un seul placement
« public », identique. C'est donc dans le code de 2K14 ou dans d'autres données : piste pour la vraie version.

## Les fans qui tiennent des armes : WWE '12 les a déjà (recherche du 2026-12-11, lecture seule)

Demande de l'utilisateur : « de souvenir c'est que dans les matchs Extreme Rules […] voir dans le code de SvR 2011 ».
Résultat : **le système existe d'origine dans WWE '12** (comme dans SvR 2011 et 2K14), seulement en **Extreme Rules**.
Il n'y a rien à porter. Aucun de nos crochets ne touche ce chemin.

- **Données** : chaque arène (`bgNN.pac`, STG/20000 et 20010) a deux textes de sièges du public : 21100 (normal) et 21101
  (le même, avec **16 sièges marqués `(w)`** : M03-M12 et p05-p10). Vu dans bg00, 03, 05, 10, 20. SvR 2011 n'en a que 8.
- **Code (adresses WWE '12)** :
  - `sub_821E5A18` charge 21101 au lieu de 21100 quand l'option Extreme Rules est mise (octet +56 du match, 0x8317C850) ;
  - `sub_821EC218` lit les sièges `(w)` et en fait des fans à arme (table des sièges ER à 0x8302B410, 16 entrées) ;
  - `sub_822E7738` compte 120 images, puis choisit une arme au hasard avec `sub_822DD498` (ER : béquille 60, ceinture
    réplique 15, panneaux 40-45, 87, 89 (guitare selon Kaiko), chaise 4) ;
  - `sub_822E30A8` : si aucun catcheur n'est à moins de 200, le fan reçoit une **vraie arme du match**
    (`sub_822DD668`, dans la table des 72 objets) et joue le mouvement 15211 (supposé : il la lève) ;
  - `sub_821E57F0` libère l'arme ; en ER, elle reste en jeu (`sub_82250258`).
- **Pas encore prouvé** : comment le catcheur la prend (dans la main du fan, ou le fan la lâche), si le mouvement 15211
  est bien « lever l'arme », et surtout **si notre rendu dessine ces fans et leurs armes**. 2K14 avait justement ce
  défaut d'affichage dans le portage de Jarrod (fans absents, armes qui flottent).
- **Arènes portées** : les sièges `(w)` hors de M03-M12 / p05-p10 ne servent pas. Le Mod Maker devrait les écrire sur
  ces sièges-là.

**Suite proposée** : un match Extreme Rules dans une arène d'origine, avec un journal (fans à arme, objets 0x83113630
tenus par un fan). Si les armes existent mais ne se voient pas, on corrige le rendu. L'essai « arme aux pieds »
(`wwe12_crowd_weapons`) : **retiré le 2026-12-11**, le vrai système a été vu en jeu par l'utilisateur (fans qui donnent des objets, rendu OK).

## Monter sur la table des commentateurs : le code est là, l'animation manque (2026-12-11, lecture seule)

Comparaison avec 2K16 (agent, lecture du code recompilé des deux jeux) :
- WWE '12 a **déjà tout le chemin de 2K16** : enlever le dessus (`sub_8229ED00` → `sub_8221D658`, animations 31017 / 31018,
  état 2 dans 0x8317B7C8), le gestionnaire de la table (`sub_82363F08`, état 2 = « on peut monter ») et la commande
  `sub_82365EB0` qui joue **l'animation 1571** (variante = +1764 de la table), avec la famille 1571-1583 gérée dans
  `sub_82280DF0` (debout, plongeon, descente).
- Ce qui bloque : quand le dessus est enlevé, la collision n'écrit plus la case de la table, donc la commande 1571 n'est
  jamais atteinte. 2K16 a ajouté d'autres chemins (cas 255, drapeau +1064, deux côtés). Point d'accroche possible chez
  nous : `sub_8229ED00` à 0x8229EF1C (table de genre 6, dessus enlevé, LB près d'elle → bloc 1571 de `sub_82365EB0`).
- **Mais** : les animations **1571 à 1583 n'existent pas dans `m.pac` de WWE '12** (5 464 animations lues dans tous les
  groupes : 1569 puis 1670, rien entre). 31017 / 31018 / 28500 / 664 y sont. Le code de montée est un reste sans données :
  le lancer tel quel gèlerait le catcheur (animation inconnue).
- 2K14 : mes lectures de `mot00-02.pac` n'ont trouvé ni 1571 ni le reste (lecture partielle : 644 animations, mon outil ne
  lit pas tout le format 2K14). 2K16 / 2K17 pas encore regardés côté données.

**Conclusion** : pour monter sur la table, il faut **amener les animations 1571-1583 d'un autre jeu** (2K14 ou 2K16),
comme on l'a fait pour le I Quit de WWE '13 (animations dans m3 / ZLIB), puis brancher le crochet. C'est un vrai
chantier (données du jeu → mod, pas dans le dépôt), à décider par l'utilisateur.

### Correction (même jour, lecture du code + des fichiers d'animations)
- Les animations 1571-1583 n'existent dans **aucun** jeu lu (WWE '12 m.pac, 2K14 mot00-08, 2K15 mot00-08, 2K16 mot00-09) :
  rien à importer. Le bloc 1571 de `sub_82365EB0` exige `+1894 == 1` = « le catcheur subit une prise » (posé par
  `sub_821D1100` / `sub_8229BAA0`, la manette n'est pas lue dans cet état) : c'est une **victime jetée sur la table**, pas
  une montée du joueur.
- 28500 = la victime **allongée sur la table** (variantes 0/1), puis qui en descend (variante 2, `sub_82340BF0`), avec
  le dessus encore en place. Ce n'est pas une montée non plus.
- 36005 (2K14/2K16, absente de WWE '12) : animation courte, choisie par 2K16 à côté de la table : pas une montée.
- Un joueur libre qui touche la table passe par `sub_823647C8` → `sub_82364070` → `sub_82362D08` : il se cogne (50 v2 /
  36070). **WWE '12 n'a aucune touche pour monter sur la table des commentateurs.**
- Pour une montée « à la 2K14 », il faudrait donc une animation de montée sur un objet. Celle du jeu qui existe déjà est
  la montée sur une **table ordinaire** (genre 5, animation 15347 et suite). Piste : LB près de la table **sans dessus**
  (état 2) → on joue la montée de table ordinaire à la hauteur de la table des commentateurs. Hauteur et suite (debout,
  plongeon, descente) à vérifier. Rien de codé.

### Montée sur une table ordinaire : n'existe pas non plus (2026-12-11, lecture du code)
- WWE '12 n'a **aucune montée d'un joueur libre sur une table** (genre 5) : 664 = rebond de collision, 15347 = « courir
  dans une table », 28500 = courir dans le milieu de la table des commentateurs et s'y retrouver allongé. Les animations
  de table (15300-15396) sont des prises à deux. Seule animation qui monte sur une table : 27054 / 27055 / 27056
  (`sub_823666F0`, sauter sur un adversaire allongé sur la table), hauteur de table codée en dur (~100, la table des
  commentateurs ~48). Toutes les fonctions de table exigent le genre 5/9 et l'état 15001-15003.
- Accroche possible pour « LB près de la table sans dessus » : `sub_8229ED00` à 0x8229EF1C / 0x8229F390 (appelée par
  l'action ramasser `sub_822A8360`, seulement quand LB est fait).
- **Piste pour l'import** : 2K14 a des animations de la famille « table des commentateurs » (284xx-285xx dans WWE '12)
  que WWE '12 n'a pas : **28900-28909**. Candidates pour la montée de 2K14, à identifier (taille, une ou deux personnes).

## Monter sur la table : WWE '13 le fait (vidéo de l'utilisateur, 2026-12-11) — étape 1 de l'import

Vidéo de l'utilisateur dans WWE '13 : près de la table, « LB » s'affiche ; LB = le catcheur monte, reste debout dessus,
puis saute au sol. Le dessus n'est pas retiré avant. Lecture du code recompilé de WWE '13 (`work/wwe13/wwe13-recomp`,
jamais poussé) et de ses animations (`WWE 13/pac/mot0*.pac`) :
- **Les animations de la montée sont 1400 / 1401 / 1403** (une personne ; deux variantes de gabarit, blocs
  `00000000` / `00010000`), dans `mot01.pac` ZMOT/CA06 : 1400 monter, 1403 debout sur la table (boucle), 1401 descendre
  (variante = côté). En plus : 1405 (soulever l'adversaire sur la table puis monter, deux personnes), 1410 / 1411
  (attaque depuis la table sur un adversaire allongé dessus, deux personnes). 28900-28909 = prises à deux sur la table
  (pas utiles pour monter) ; 36005 = réaction d'Irish whip près de la table.
- **Piège de numéro** : WWE '12 a déjà une animation **1400**, mais c'est une autre (groupe CA90/900, 6 880 octets,
  aussi présente dans WWE '13 en CA90). La montée de WWE '13 est le 1400 de CA06. À l'import, vérifier quel 1400 le
  match lit (CA90 est peut-être une banque hors match) ou prendre un autre numéro libre et changer l'appel.
- Code WWE '13 (adresses WWE '13) : `sub_826979E0` = test « peut monter » (sol, joueur humain, au repos ou en
  marche, moins de 2 personnes dessus, personne allongé dessus, zone codée en dur x ±165 / z -830…-670, distance) ;
  `sub_82698428` = la montée (1400, tourné vers la table) ; `sub_82697D90` = descendre (1401). L'état « sur la table »
  vient d'**événements des animations** (25 = sur la table, 26 = au sol) qui passent l'octet de zone de l'acteur à 9.
  WWE '12 ignore les événements 25-27 sans planter. Les appels viennent de scripts Lua de WWE '13 (pas retrouvés).
- Équivalents WWE '12 : jouer une animation `sub_8247AD18` (= `sub_82374768` de WWE '13), zone de l'acteur +996
  (WWE '13 +160), icône de bouton +2861 (WWE '13 +2325 ; posée par `sub_8234FD30`, dessinée par `sub_824EDC40`),
  liste « peut bouger » `sub_821FA0D8` (WWE '13 y ajoute 1403).
- **Plan (étape 2, après accord)** : ajouter 1400/1401/1403 de WWE '13 (méthode du I Quit) ; crochet sur
  `sub_8234FD30` pour l'icône LB près de la table ; crochet sur l'action LB (`sub_822A8360` / `sub_8229ED00`) qui lance
  1400 au lieu de retirer le dessus quand on est dans la zone ; notre propre drapeau « sur la table » (pas de zone 9
  dans WWE '12) ; 1403 en boucle ; LB au bord = 1401. Le plongeon depuis la table = une étape à part. Option OFF.
- **Pas prouvé** : la hauteur (doit venir de la racine des animations), marcher sur la table, la collision de la table
  qui pourrait pousser le catcheur, l'icône LB dans WWE '12, l'IA.

### Montée « comme WWE '13 » : faisabilité (2026-12-12, lecture du code)
- Tests 6 à 8 : écrire la position à chaque tick pose le catcheur, mais il reste un catcheur « au sol » pour le jeu.
  Il se retrouve coincé dans la table et frappe tout seul. L'utilisateur : « c'est bugué, ça me plaît pas ».
- La montée de WWE '13 (`sub_82698428`) fait peu de choses elle-même :
  - elle vérifie la zone (+160 = 1, le sol), les mains et moins de 2 personnes dessus (`sub_826977B0`) ;
  - elle calcule la place sur la table (`sub_82697840`) ;
  - elle joue 1400, avec un demi-tour si besoin (`sub_826A6C10`) ;
  - elle appelle `sub_825237F8(a, 5)` et `sub_82377F90(a, 8, 0, 54, f)`.
  C'est ensuite **la zone 9** (« sur la table »), posée par l'événement 25 de l'animation, qui fait tout le reste.
- Zones comparées par le code (lbz +996 dans WWE '12, +160 dans WWE '13) : WWE '12 a les zones 0 à 8 et 16.
  **WWE '13 ajoute la zone 9 : 68 tests dans 48 fonctions** (hauteur du sol, collisions, coups permis, IA, chutes,
  caméra, nombre de gens dessus…), et une zone 13 (10 tests).
- Conclusion : un portage propre demanderait de reproduire ces 48 endroits dans WWE '12, sans leurs données. Ce serait
  plusieurs séances, avec beaucoup de risques de nouveaux bugs. **Montée arrêtée** : l'option `wwe12_announcer_climb`
  reste OFF, et les animations restent un mod hors dépôt.

### Version « bien » demandée par l'utilisateur (2026-12-12) : bouger sur la table et sauter sur quelqu'un
- Le test 8 a confirmé deux choses. D'une part, la tenue en hauteur marche : y entre -48 et -53, x/z à ±10 autour
  du centre. D'autre part, -48.25 est trop bas : il est « à moitié dans la table ». La vraie hauteur doit venir de la
  boîte de la table, que WWE '13 lit avec `sub_824F6560(objet, boîte)` dans `sub_82697840`, la fonction qui dit si on
  est sur la table et où.
- Dans WWE '13, la zone 9 est traitée de deux façons :
  - comme le sol (zone 1) quand il s'agit de compter qui est dehors (`sub_823DA890` : 1 ou 9) ;
  - comme les places en hauteur 4 / 5 (sur le poteau) dans le code de saut et d'IA (`sub_8256EA90`… : 9, 4 ou 5).
  Le saut depuis la table reprend donc sans doute le système du saut depuis le poteau. Piste pour WWE '12 : réutiliser
  ce système, qui y existe (zone 4).
- 1410 / 1411 (`sub_825F7A20`) : le catcheur debout sur la table se fait frapper depuis le sol et tombe. Ce n'est pas
  un saut.
- Plan :
  1. hauteur réelle (boîte de la table) ;
  2. marcher sur la table : le jeu fait la marche, nous tenons la hauteur et les bords, et les coups sont bloqués ;
  3. descente propre, et chute si on le frappe (1410 / 1411 à reprendre) ;
  4. saut sur un adversaire en bas, par le système du poteau.
  Option OFF jusqu'à validation.

### Debout sur la table : WWE '12 sait déjà le faire (2026-12-12, lecture du code)
- L'état de la table est l'octet `0x8317B7C8`, écrit par `sub_8246D458(index, valeur)` :
  - 1 = dessus retiré (`sub_823F10F0`) ;
  - 2 = table cassée (avec 31018).
- Quand l'état vaut 1, un acteur au-dessus de y -5 dans la boîte z ≤ -670, |x| ≤ 150 est « sur la table »
  (`sub_82202840`, via `sub_82205A40` / `sub_82205A10`). Une quinzaine de fonctions le testent, dont le choix des
  prises `sub_822936C0`.
- Son sol vaut alors -100 (`sub_823B0EF8` : -120 sur le ring, 0 dehors, la pente de la rampe, -100 sur la table) ; la
  correction des pieds `sub_823B1318` utilise -94. La hauteur -48.25 était fausse.
- Montée 9 : on pose le catcheur à -100 à la fin de 1402, puis c'est le jeu qui le porte. On le garde seulement dans
  la boîte du dessus (celle du jeu n'a pas de bord arrière) et on note chaque correction de hauteur.

### Inventaire « tout ce que fait la table dans WWE '13 » (2026-12-12, lecture du code)
- Le code de WWE '13 ne cite directement que :
  - 1400 (monter), 1401 (descendre), 1403 (pose debout) ;
  - 1410 / 1411 (`sub_825F7A20` : le catcheur debout sur la table est frappé depuis le sol et en tombe ; 28501 si
    la table est pleine) ;
  - 27050 / 27054-27056 (sauter sur un adversaire allongé sur une table) ;
  - 31010 / 31017 / 31018 (dessus retiré, table cassée).
  Le reste (prises et finishers sur la table, sauts) passe par les tables de prises et la zone 9 : c'est 48 fonctions,
  dont un groupe partagé avec le poteau (zones 4 / 5).
- WWE '12 a déjà :
  - 28500 (courir dans la table et s'y retrouver allongé) ;
  - 28900-28909 (prises à deux sur la table) ;
  - 31017 / 31018, l'état de la table (1 = dessus retiré, 2 = cassée) ;
  - le sol à -100 sur la table et le choix des prises qui teste « sur la table » (`sub_822936C0`).
- Limite de WWE '13 : 2 personnes sur la table au plus (`sub_826977B0`).

### A4, sauter depuis la table avec X : lecture du 2026-12-14 (pas tranché, mis de côté)
- Les « 27050 / 27054-27056 » de WWE '13 ne sont pas ce saut : WWE '12 a le même code (`sub_823666F0` = `sub_82679AF8`).
- Prise d'une fiche pendant le match : `sub_8221CE88(acteur, case)` rend le numéro de la prise (= numéro de motion), via
  `sub_8221AF00`. La case 14 revient partout (finisher ?). Le calcul case = (octet de la fiche - 0x0A) / 2 est une
  supposition : il mettrait les Plongeons en 165-169, le Tablier en 170-181, les Plongeons à l'extérieur en 206-209.
- `sub_822237F0(acteur)` choisit une prise contre l'adversaire d'acteur + 2984. Il utilise les cases 168 / 169 ou
  170 / 171 (+1 si + 2968 ≠ -1), 45040 / 45041, et 28460-28462 si la place + 996 vaut 4. Les 2846x sont des prises de
  la table : la place 4 n'est donc peut-être pas « sur le poteau », comme on le croyait d'après WWE '13. Pas tranché.
- Une prise à deux se lance par `sub_8221F9F8(attaquant, receveur, motion)`, mais le placement d'un plongeon (distance,
  sens) passe sans doute par la grosse fonction `sub_82220020`, qui n'a pas été lue.
- Décision (utilisateur, via la Main) : pas de relevé en jeu, pas de chaîne de tests. Ce n'est pas tranché, donc le saut
  est mis de côté. Le journal de diagnostic `wwe12_dive_trace` (OFF) reste dans le code pour une reprise.

## État final pour la 2.0 (2026-12-14)
- Dans le jeu par défaut (animations de WWE '13 dans `port/res/iquit13.bin`) :
  - la montée sur la table et la descente avec LB (A1), deux catcheurs dessus au plus ;
  - la chute quand on reçoit une prise depuis le sol (A3), ou quand des coups poussent au bord (`wwe12_announcer_climb` et `wwe12_announcer_knockoff`, tous deux ON) ;
  - les prises et finishers sur la table, gardés sur le dessus (RKO vu par l'utilisateur) ;
  - une prise recalée à côté de la table pose les catcheurs au sol ; quand la table casse, c'est le jeu qui fait tout.
- Mis de côté : A4, le saut depuis la table avec X. La lecture n'a pas tranché, le journal `wwe12_dive_trace` (OFF) est gardé pour une reprise.
- Option OFF, non validée : A6, l'ordinateur qui monte (`wwe12_announcer_cpu_climb`). L'utilisateur ne la teste pas.
