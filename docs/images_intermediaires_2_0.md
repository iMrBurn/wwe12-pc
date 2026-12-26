# Images intermédiaires : 120 / 180 / 240 images par seconde (2.0, Rendu, 2026-12-22)

État : **validé en match par l'utilisateur le 2026-12-23** en mode 1 (« c'était fluide », ~118 affichées par seconde,
585 images sur 599 avec intermédiaire). 180 et 240 pas essayés. Coupé par défaut (`wwe12_frame_interp`, pas de clé toml).

## Ce que c'est
Le jeu reste à 60 (vitesse, animations, commandes, 3 modes de cadence inchangés). Entre deux images du jeu, le rendu
en dessine 1, 2 ou 3 de plus, à mi-chemin. Utile seulement sur un écran de 120 Hz et plus. Prix : jusqu'à 2 à 4 fois
plus de travail pour la carte graphique, et une image affichée jusqu'à 1/60 s plus tard.

`wwe12_frame_interp` : 0 coupé, 1 selon l'écran, 2 = 120, 3 = 180, 4 = 240. Avec la V-sync, jamais plus que l'écran.
Matchs à 60 seulement (ni entrées, ni menus, ni mode 30). Vulkan et DirectX 12 ; rien en DirectX 11 ni sur Android.

## Chez Kaiko, et ce qu'on en a repris (sa source 2.2.9, lue le 2026-12-22 avec l'accord de l'utilisateur)
Même principe que le nôtre (enregistrer, associer, rejouer). Il l'a essayé en jeu ; ses corrections valent pour nous :
- copies d'un même objet associées à la plus proche (30 unités, 0,25 de rotation), vue par la même caméra, et non dans
  l'ordre ; caméra en miroir (moitié des gradins) jamais associée à la normale ;
- effets (mélangés sans écrire la profondeur) associés seulement s'ils sont tout près ; catcheur estompé reconnu à son
  premier passage ;
- os qui tourne de plus de 0,5 : pris tel quel ; matrice dont une ligne saute : prise tel quel en entier ;
- coupe de caméra au-delà de 15 % ; rien quand l'image est figée ; seulement quand l'horloge du match tourne ;
- table des matrices par shader (`tools/gen_interp_shaders.py`). Clé = XXH3 du `.xsc`, pas le nom du fichier.

Gardé à notre façon : la peau des catcheurs (processeur chez nous, os dans les constantes chez lui), le fil d'affichage,
et l'écran de 120 Hz accepté en mode 1 (chez lui il faut 123 Hz). Ses seuils viennent de SvR 2011 : à confirmer en jeu.
Encore ouvert chez lui : un flash de la foule parfois visible seulement dans l'image intermédiaire.

## Chez nous (`port/src/native/wwe12_frame_interp.cpp`)
1. En match, la liste de commandes de l'image est remplacée par un enregistreur ; rien ne part avant Present.
2. Chaque dessin est associé au même dessin de l'image d'avant (le plus proche s'il y en a plusieurs).
3. Present rejoue l'enregistrement par image intermédiaire, avec les constantes mélangées (caméra c56-59, matrices et
   os c76 et suivants), puis une fois telle quelle.
4. Différence avec SvR 2011 : WWE '12 calcule la peau des catcheurs sur le processeur. Les tampons de sommets
   qui changent sont donc mélangés aussi (positions et normales).
5. Un fil à part possède l'écran pendant ce temps et montre les images à intervalles réguliers.

Une image du jeu passe sans intermédiaire : coupe de caméra, relecture vers la mémoire du jeu, texture nouvelle.
Textures gardées d'une image à l'autre (peau 1024×512, peinte à partir de son état précédent, `g_mSampPrevMap`) : peintes
une seule fois, par la vraie image ; les intermédiaires n'y touchent pas. Le premier essai refusait toute l'image, et
prenait aussi pour « gardées » les cibles que le jeu efface **après** usage (relevés F9 : dessin, resolve, clear) et la
scène elle-même (1280×736, pas tout à fait 16:9). Sous 55 images du jeu par seconde : coupé 10 s, puis
deux fois plus longtemps à chaque fois.

## Limites connues
- Affichage 2D (HUD), particules et sommets donnés directement par le jeu : à 60, mais vus par la caméra mélangée.
- Un objet sans paire suit seulement la caméra.
- Le compteur d'images du jeu continue d'afficher 60 ; le vrai nombre affiché est dans le journal.

## Essai
`tools\dev\lancer_test_120fps.bat`, un match simple. Lignes `[interp]` toutes les 10 s : images affichées par seconde,
part des dessins associés, raisons des images sans intermédiaire, coût en ms.
