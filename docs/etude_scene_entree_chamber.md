# Entrer dans l'Elimination Chamber par sa porte (étude, 2026-12-29)

Demande de l'utilisateur : la rampe, un plan large de la cage, une courte scène où le catcheur entre dans la cage, puis la fin de son entrée
dans le ring, comme les jeux 2K et le mod SvR 2008 de TheViper12. Étude seule : **rien codé**. À faire : son accord, puis un essai avec un seul
catcheur. Suite de `etude_entrees_chamber_et_tenues.md` (les entrées en Chamber, option `wwe12_chamber_entrances`).

**Conclusion : faisable**, sans nouveau modèle et avec les mouvements de WWE '12. Un seul geste n'a pas été trouvé : pousser la porte.

## Le modèle : la vidéo du mod SvR 2008 (Orton et Punk, même découpage)

Marche vers la cage (3 s), plan large de la cage à la grue (4-7 s), gros plan du catcheur devant elle (3-4 s), il franchit la porte **vu de dos à
partir de la taille** (4-5 s), gros plan contre les cordes, il passe entre elles (3-7 s), puis sa fin d'entrée habituelle. On ne voit
jamais ses pieds près de la porte : ni marches ni contact à régler.

## Ce que le jeu contient [lu dans les fichiers]

- **Une entrée = des morceaux séparés** (`Nyujyo*.pac`, blocs nommés par morceau, le même numéro pour le corps, les caméras et les cordes) :
  0 et 5 la scène, 10 la rampe, 15 l'arrivée au ring et le passage des cordes, 20 les poses dans le ring. 227 des 247 entrées ont ces cinq-là,
  certaines avec un morceau de plus (6, 11, 16...). La durée est dans les pistes, pas dans le script. On peut donc **remplacer le seul morceau 15**.
- **Pourquoi c'est laid aujourd'hui** : le morceau 15 est fait pour un ring sans cage. Le catcheur monte au coin (x 395, z 465), où se trouve une
  cabine, après avoir traversé le mur (rayon 705). Ses caméras sont à moins de 70 cm du mur 18 % du temps et dans une cabine 7 % du temps.
  Morceau 20 : 11 % et 4 %, et 33 % du temps dehors, à travers les chaînes, ce qui reste joli (le mod fait pareil).
- **La cage du match n'a pas de porte** : `bgEtc.pac` CHAI, un poteau tombe presque en face de la rampe. **La cage des scènes en a une** :
  objet 2555 (`evtobj.pac`), même taille, pièce `bone01`, x -120 à 135, z 693 à 708, hauteur 5,4 m, son axe à x -120, face à la rampe. Elle sert
  aux 8 scènes « EC » du Road to WrestleMania (1140, 1610, 2180 à 2210, 2960, 2970). Aucune ne l'ouvre : ouverture à écrire, une rotation.
- **Les cordes** : 139 entrées les passent par le côté qui fait face à la porte, 64 par la droite, 10 par la gauche. Sheamus (279) les passe au
  milieu (x 33, images 693 à 992 du morceau), debout, sans accessoire.
- **Une caméra large de la cage** existe : les intros de show « Elimination Chamber » (4241, 3833).
- **Le sol** : le plancher de la cage est à 1,19 m, la rampe finit à z 941, la porte est à z 705. Il manque des marches. Hors de l'image dans la
  scène ; à ajouter seulement si on veut un plan des pieds.

## Proposition (morceau 15 remplacé, environ 15 s ; de 2 à 51 s aujourd’hui, 14 s pour la moitié)

1. Sa rampe, inchangée.
2. Plan large de la cage (4 s).
3. Gros plan devant la porte (3 s).
4. La porte s'ouvre, il la franchit, vu de dos (4 s) : une marche du jeu, posée à la hauteur du plancher.
5. Il passe les cordes (4 s) : son propre mouvement s'il les passe par ce côté, sinon celui d'une entrée générale.
6. Un plan du public, puis sa fin d'entrée, inchangée.

Pendant les entrées, la cage dessinée est la 2555 et celle du match est cachée ; celle du match revient après. Cela devrait aussi remplacer nos
corrections d'image de la 2.1 (métal redessiné, mur enlevé près de la caméra). Tout est fait en mémoire depuis les fichiers du joueur :
aucune donnée du jeu dans le dépôt. Derrière une option à part, éteinte.

## Étapes

- **A. Un catcheur, Sheamus** : la scène complète. Avant l'essai, contrôle hors du jeu : squelette, porte et caméras dessinés image par image (méthode
  de la mallette, `univers.md`).
- **B. Tout le monde en simple**, avec les ceintures, les objets tenus, les catcheuses et les très grands.
- **C. Cas à part** : équipes, trios, véhicules (Cena et Tony, Palumbo), entrées créées ou ajoutées. En attendant, elles gardent l'entrée actuelle.

## Pas encore prouvé

- que la 2555 s'affiche bien comme objet d'une entrée (elle le fait dans les scènes ; mémoire à 6 catcheurs à regarder) ;
- la hauteur de la caméra dans l'arène 21 (rampe à 1,80 m : la commande 338, voir la scène d'encaissement) ;
- l'éclairage dans la cage, et la musique si la scène est plus courte ou plus longue que le morceau d'origine.

Une vidéo de WWE 2K19 aide pour le rythme et les cadrages : référence visuelle seulement, aucune donnée reprise.

## Étape A codée (2026-12-29, accord de l'utilisateur), pas encore vue en jeu

Option `wwe12_chamber_door`, éteinte, avec `wwe12_chamber_entrances`. Essai : `tools/dev/lancer_test_porte_chamber.bat`.

- **La scène** : `port/src/native/wwe12_chamber_door.h` la fabrique au démarrage depuis les fichiers du joueur. Morceau 15 de Sheamus : images 0 à 270
  plan large, 270 à 440 gros plan, 440 à 733 la porte ; à partir de 733, son passage des cordes d'origine, aux mêmes images. La marche est
  celle de son morceau 10. La cage 2555 est un objet de plus du script, dans les cinq morceaux.
- **Hauteurs** : dans une arène à rampe surélevée, le jeu ajoute aux gens et à la caméra 0 avant z 900, jusqu'à -180 à z 2380 (`sub_828D8EB8`,
  `sub_828D9BA0`), chacun selon son propre z. À la porte (z 705) c'est donc 0.
- **Servie** seulement dans un match de Chamber (`wwe12_arena_pages.cpp`, `g_chamber_door`). La cage du match n'est pas dessinée pendant que cette
  entrée joue (numéro : `sub_828C2208`), et seulement si la 2555 a été trouvée.
- **Contrôlé hors du jeu** : squelette du vrai Sheamus et vraie cage dessinés par les caméras de la scène ; les autres morceaux donnent les mêmes poses qu'avant.

### Retours de l'utilisateur (2026-12-29)

- **La cage trop haute de 1,20 m et sa porte fermée** (deux essais, vidéo) : même cause. Le jeu retrouve l'animation d'un objet
  par son nom, le texte « 25000 + numéro de l'objet » à 0x4c de l'enregistrement ; celui de la cage gardait le nom de l'accessoire copié
  (« 25007 » au lieu de « 25014 »), donc ni la hauteur ni la porte n'étaient jouées. Corrigé dans `wwe12_chamber_door.h` ;
  `wwe12_chamber_door_drop` revient à 0. Hauteur en direct pour l'essai : `wwe12_chamber_door_adjust` (Page suivante / précédente).
- « Sheamus traverse la cage » aux cordes : venait de la hauteur (calcul sur le squelette, hors du jeu).
- Porte ouverte tout au long de la scène (elle s'ouvrait à l'image 450).
- **Vitres des cabines opaques** : la cage des scènes dessine les siennes avec les accessoires, avec un reflet, et elles cachent le public. Elles
  ne sont plus dessinées ; à la place, celles du match (modèles 5 et 6 de la structure), dessinées en dernier. Vu en jeu : transparentes.
  Le premier filtre (nombre d'indices, 216 / 217) enlevait aussi un morceau du torse de Sheamus (217) ; les vitres sont maintenant
  reconnues à leur premier point. Correction compilée, pas encore vue en jeu.
- Le damier à l'avant de la scène est un décor du jeu (`elc_tile_core`, carreaux animés), pas un défaut.
- **Écrans géants** (`wwe12_chamber_screens`, coupé, vu en jeu : « les trons marche ») : l'arène 21 a la même scène que la 14 (l'arène du PPV), au même
  endroit, sans ses écrans 801, 803, 804, 806-809 ; ses caches 230-234 et 288 y sont dessinés tout le temps (dans la 14 : « g », en match
  seulement). Une copie de `bg21.pac` est faite au démarrage avec les fichiers du joueur : écrans de la 14 et « g » sur ces caches.

## Les scènes de WWE 2K19 (étude du 2026-12-29, lecture seule, pas de code)

Demande de l'utilisateur : il manque un escalier pour monter dans la cage, donc reprendre plutôt les scènes des nouveaux 2K.

- **56 scènes** dans `pac/evt` de 2K19 PC : 25000-25005 (hommes, à pied ou en courant), 25100-25103 (femmes), 25200-25203 et 25300-25303 (avec un
  titre), 25400-25452 (à un catcheur). Pas de scène propre à Sheamus : il prendrait une générique.
- **Format** : conteneur petit-boutiste, compression BPE et ZLIB seulement (pas Oodle) ; le script et les animations (YANM) sont en gros-boutiste,
  comme WWE '12 (`scene.py` les lit sans changement). Les os portent d'autres noms (3 en commun sur 70) : à passer par une conversion comme celle
  des entrées de 2K17, à vérifier.
- **25000** : 1292 images (la porte), puis 570 (les cordes). Départ à z 1115 ; devant la porte à z 704 (la nôtre est à 705) ; il monte de 107 cm
  entre z 700 et 583 ; sur le plancher à la hauteur du ring ensuite. La cage de 2K19 est posée à 107, la nôtre à 120.
- **La cage et l'escalier** (objet 2755) sont compressés en Oodle, avec des matières d'un autre genre : on garderait la cage de WWE '12, et il faut un
  escalier, à trouver dans WWE '12 ou à faire. Chez 2K19 on monte derrière la porte ; chez nous le plancher y est déjà : décaler la montée devant.
- **Données de 2K19** : jamais dans le dépôt sans l'accord de l'utilisateur sur le risque de DMCA ; sinon, seulement depuis le jeu du joueur.
- À regarder aussi : le plancher autour du ring se voit mal pendant la scène (retour de l'utilisateur).

## La scène 25000 de WWE 2K19 convertie pour Sheamus (29/12/2026, vue en jeu : « nickel », escalier à retourner)

- Rien de 2K19 n'est dans le dépôt ni dans l'exe : la conversion écrit `chamber_scene_279.bin` dans le dossier du joueur
  (ici `Documents\wwe12_test`), que `chamber_door::ReadScene` lit au démarrage. Sans ce fichier, l'ancienne scène reste.
  Outils (non versionnés) : `work/chamber_2k19` (`k19/conv.py`, `k19/ret.py`, `k19/pose.py`).
- Rotations 0x0004 de 2K19 : 20 octets par clé, s16 `{durée, x y z, contrôle avant x y z, contrôle après x y z}`, courbe
  de Bézier, angles /32768 de demi-tour. Deux écritures du même angle peuvent se suivre (x+180, 180-y, z+180) : prendre la
  plus proche, et une rotation progressive si l'écart reste grand.
- Correspondance des os : tirée de l'entrée 115, présente dans les deux jeux avec le même mouvement (écart médian d'environ
  2 degrés, bras droit et doigts 5 à 12). Une rotation fixe par os, en orientation du monde.
- Montage : images 27 à 759 de 2K19 (plan large, puis caméra à côté des marches), et à leur coupe suivante la fin de
  l'entrée de Sheamus à partir de son image 733. Tout avance de 152 cm, car le sol de notre cage commence à la porte.
- Escalier : cinq blocs du jeu (objet 2646) redimensionnés par leur piste d'échelle, marches de 24 cm sous ses pas. Ce bloc
  est déjà un petit escalier de deux marches avec une encoche derrière : il faut le tourner de 180 degrés (premier essai :
  « à l'envers »), et doubler les blocs pour boucher les encoches.
- Sol autour du ring : grillage à trous dont les faces regardent vers le bas dans la cage des scènes, donc très sombre ; le
  grillage du match (modèle 1) est dessiné en plus.

## Toutes les entrées solo, et ceux déjà entrés (2026-12-29, à voir en jeu)

- Règle commune : chaque entrée (100 à 599) rejoint la scène à son image J, ramenée à 733 : debout au bord du ring pour
  de bon (hauteur < 12), 72 images avant que les cordes bougent. Tous les objets de son segment 15 (cordes, caméra,
  accessoires, événements) sont décalés d'autant. 142 entrées sur 143 passent (563 : quelqu'un marche avec lui). Écart
  avec l'original après J : 0,06 cm et 0,8 degré au plus. Un accessoire qui avance seul le long du trajet est caché
  pendant la scène ; un masque ou une cape sur tout le corps suit la scène.
- Les entrées 600 à 659 sont celles des champions (pas des équipes) : voir plus bas.
- Escalier : la taille demandée par une piste n'est pas appliquée (tous les blocs restaient à 49 cm). Blocs empilés à leur
  taille : marches à 25, 49, 73 et 97 cm.
- Ceux déjà entrés : chaque script d'entrée a cinq objets (1 à 5) pour eux, remplis par `sub_828CF1A0` depuis la liste de
  la place (+44), que `sub_82A3F2B0` ne prépare que jusqu'à 4 participants. À 6, on les remplit après `sub_828D11A0` :
  les quatre premiers dans les cabines (437, 437), le cinquième sur le ring. Pose : animation 25001 du fichier commun 100.

## Une scène pour chacun (2026-12-29, à voir en jeu)

- Demande de l'utilisateur : une scène de transition propre à certains, comme les entrées à la mallette. 2K19 a 40 scènes
  à un seul catcheur ; le modèle de l'objet 0 du script (numéro x 100) dit à qui. Neuf existent dans WWE '12 : The Rock 100
  (25422), Stone Cold 101 (25441), Triple H 102 (25424), Undertaker 103 (25428 ; aussi 25423), Randy Orton 161 (25418),
  Daniel Bryan 324 (25400), Arn Anderson 334 (25419), Vader 337 (25429), Brock Lesnar 343 (25405).
- Les autres se partagent six scènes d'hommes (25000 à 25005) et quatre de femmes (25100 à 25103), toujours la même pour un
  catcheur. Femme : octet 238 de sa fiche CHAR/DAT = 1 ; dans les entrées, modèles 164 174 182 224 228 290 291 292 (174 :
  la DIVA créée, 104 : le SUPERSTAR créé).
- Fichiers `chamber_scene_<numéro | men_2-6 | women_1-4>.bin` dans le dossier du joueur ; 279 sert aussi de scène commune.
  Chaque scène a sa longueur (5 à 48 s) : elle s'arrête à la première coupe de caméra une fois sur le plancher de la cage.
- Une partie des fichiers est compressée en Oodle : lue avec la DLL du 2K19 du joueur, sur place (`k19/ood.py`).
- Contrôles hors du jeu : 142 entrées, 0,51 degré et 0,06 cm d'écart au plus après la scène ; pieds sur les marches ;
  catcheur à l'image d'un bout à l'autre (sauf le dernier quart de seconde du plan large de 25004).

Essai du 29/12/2026 (20:20) : « tout le reste c'est pas mal » ; Randy Orton champion (604) n'avait pas la scène.

- **Entrées de champion (600 à 659)** : un seul catcheur, avec des segments en plus (6, 8, 9, 11, 12 avant la scène, 16
  après). La cage et l'escalier sont ajoutés dans tous ses segments. Dans 601, 605, 620, 621, 643 et 645, le segment 15
  finit encore au sol et le 16 monte sur le ring : la scène est coupée en deux à sa première coupe de caméra.
- Ceinture et accessoires tenus : visible / caché (148 / 149) et attache (161, 166, 167, 179, 180) sont mis dès le début
  de la scène comme ils sont à l'image J. Quelqu'un qui l'accompagne (563, 616, 637, 651) n'apparaît qu'après la scène.
- Les entrées de champion génériques ont le corps d'Orton ou de Big Show : elles prennent une scène commune. 179 entrées
  faites sur 179.

## Ordre des entrées (2027-01-01, vu en jeu : « ça marche »)

- `sub_82A37CE8` range les participants dans l'ordre du menu (ou le tire au sort, valeur 6) avant le match : les participants 0 et 1
  commencent sur le ring, 2 à 5 dans les cabines (G+294 à G+297 = ordre de sortie).
- L'ordre des entrées venait des places du menu. Crochet de `sub_82A3F828` : mêmes rangs, mais les participants 0 et 1 passent en
  dernier (5e et 6e entrées). Actif avec `wwe12_chamber_entrances`.
- Cabines du jeu : table `0x830699E0` (±450). Cabine i = participant i + 2, confirmé par la ligne `places` du journal (essai de 21:09 :
  participants 2 à 5 en (-369, -369), (-369, 369), (369, 369), (369, -369)).

## La ceinture sur l'épaule des champions (2027-01-01, validé en jeu le 2027-01-02)

- Essai du 01/01/2027 : Randy Orton champion (604) avait l'avant-bras droit en travers du torse pendant la scène.
- Cause : sa ceinture est attachée à l'épaule droite (161, valeur 9 ; 5 = la gauche), et l'événement 289 du corps tire la main
  vers un point de la ceinture (1 = gauche, 2 = droite ; 290 la lâche). La scène jouait le bras de 2K19, avec la ceinture placée
  comme à l'image J et le 289 du début toujours actif : la main était tirée au mauvais endroit.
- Correction : pendant la scène, une ceinture attachée au début du segment, et le bras qui la tient (clavicule à doigts), restent
  comme à la première image du segment. Leurs changements (visible, attache, main tirée ou lâchée) sont faits d'un coup à la fin
  de la scène, sur la coupe de caméra.
- Concerne les entrées 600 à 652 avec une ceinture ; les entrées 100 à 599 n'ont pas de tels événements au début du segment 15.

## Tout le monde entre par l'avant du ring (2027-01-01, validé en jeu le 2027-01-02)

- Essai du 01/01/2027 : à la fin de la scène, Orton (et « pas mal d'entrées ») réapparaissait sur un autre côté du ring. La scène
  finit devant, près de la porte ; 62 entrées sur 179 montent par un côté ou par l'arrière. Les cabines remplissent les quatre coins :
  personne ne peut faire le tour du ring.
- Correction, hors des fichiers du jeu (`Quarter`, `Spin`, `SpinCamera`, `SpinSlot`) : la fin de ces entrées est tournée d'un
  quart de tour (54 à droite, 7 à gauche) ou d'un demi-tour (1) autour du centre du ring : le corps, les caméras, les cordes et
  les coins (piste `base` et fiche du script : position, hauteur, z et image, 24 octets à partir de 16).
- Une caméra tournée qui tomberait dans le public est avancée le long de son regard, avec un champ plus large d'autant.
- Entre la scène et le ring, une marche courte (`Walk`) : un pas de la scène répété, filmé depuis le ring, jusqu'au bord avant.
  Pas de marche sous 1,10 m (182, 290, 642, 650 : simple coupe).
- Vérifié hors jeu sur les 179 : trajet du corps, cadrage d'origine conservé, 930 cordes et coins à leur place.
- Effet attendu : le décor derrière lui change dans les plans du ring des entrées tournées.

## Les scènes dans l'exe (2027-01-02, décision de l'utilisateur ; à voir en jeu)

- Les 19 scènes sont dans l'exe (ressource 106, `port/res/chamber_2k19.bin`, `tools/pack_chamber_scenes.py`, +2 Mo) ; voir
  `docs/donnees_autorisees.md`. Un `chamber_scene_*.bin` du dossier utilisateur passe avant celui de l'exe.
- `wwe12_chamber_entrances`, `wwe12_chamber_door` et `wwe12_chamber_screens` sont actives par défaut. La case « Elimination Chamber
  entrances » du launcher (PC et Android) coupe tout.
- Place chez le joueur : environ 200 Mo dans `entrance_slots` (les `Nyujyo*.pac` refaits au premier lancement, puis réutilisés).
- Pas encore compilé ni mesuré sur Android.
