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
  ne sont plus dessinées ; à la place, celles du match (modèles 5 et 6 de la structure), dessinées en dernier. Pas encore vu en jeu.
- Le damier à l'avant de la scène est un décor du jeu (`elc_tile_core`, carreaux animés), pas un défaut.
- **Écrans géants** (`wwe12_chamber_screens`, coupé, vu en jeu : « les trons marche ») : l'arène 21 a la même scène que la 14 (l'arène du PPV), au même
  endroit, sans ses écrans 801, 803, 804, 806-809 ; ses caches 230-234 et 288 y sont dessinés tout le temps (dans la 14 : « g », en match
  seulement). Une copie de `bg21.pac` est faite au démarrage avec les fichiers du joueur : écrans de la 14 et « g » sur ces caches.
