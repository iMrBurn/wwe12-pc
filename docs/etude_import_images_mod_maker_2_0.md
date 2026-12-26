# Étude : importer ses propres images dans le Mod Maker (2.0)

Demande d'un joueur, relayée par la Main le 2026-11-28 : importer ses propres images (logos, affiches, plaques
d'arène, images de catcheurs...) pour faire des mods. **Étude seulement, rien n'est codé.** Aucune donnée du jeu dans
le dépôt. Pas de nouvelle clé toml prévue.

**Fait le 2026-11-28 (feu vert d'iMrBurn via la Main) : le cas 1 et le glisser-déposer dans REGARDER.** Onglet
« Images du jeu » : grille à gauche, à droite l'image choisie (le jeu / la vôtre), « Remplacer par mon image... »,
« Remettre celle du jeu », forme (remplir / tout montrer / étirer), avertissement si l'image est petite, puis le pack
(liste avec « Retirer », nom, auteur, version, « Créer le pack et l'installer... », mod `type=textures`). Un fichier
déposé sur une image de la grille, ou sur le panneau de droite, la remplace (`file_drop.h`, `WM_DROPFILES` dans
`modmaker.cpp`). Toujours en DXT5 avec mipmaps, à la taille du jeu, comme CEINTURES ET ARMES. Les remplacements restent
quand on change de catégorie. Les doubles SD (MnLaySD...) ne sont pas touchés. Compilé ; **pas encore essayé dans la
fenêtre ni en jeu** (test d'iMrBurn). Le glisser-déposer des autres pages n'est pas fait.

**2026-12-07 :** test hors jeu du cas 1 réussi (PNG → pack, toutes les catégories) ; **glisser-déposer fait sur les
autres pages** (boutons d'image, voir `docs/mod_maker.md`) ; **icônes de la grille faites** (MENU/SSFD de `menuHD.pac`,
catégorie de REGARDER, même voie des packs ; à voir en jeu : on ne sait pas encore quel écran de WWE '12 les montre) ;
**TIMG n'est pas les logos des shows** (fonds de l'historique des titres) : les logos des shows passent déjà par IMAGES
DE L'UNIVERS (USEI). Logos du Paint Tool : hors sujet (Communauté, palier 2).

## 0. En bref

**Le Mod Maker importe déjà des images dans presque tous les cas utiles**, page par page (PNG / JPG / BMP / GIF /
TIFF par Windows, `wic_image.h`, converties en DDS à la bonne taille, `svrfmt::DdsEncode`). Ce qui manque au
joueur :

1. **un seul endroit** pour « remplacer cette image du jeu par la mienne » : aujourd'hui il faut savoir quelle page
   fait quoi ;
2. **le glisser-déposer** : aucune page ne l'accepte, il faut passer par « Choisir... » ;
3. quelques images **sans import** : petites icônes de la grille de choix des catcheurs, logos des shows du menu
   (TIMG), et **les logos de CAW (Paint Tool)**, à étudier à part.

**Cas proposé en premier :** dans la page REGARDER, qui liste déjà les images du jeu par catégorie (lecture seule,
export PNG), ajouter **« Remplacer par mon image... »** sur chaque image, avec le **glisser-déposer** d'un fichier sur
l'image. Ça passe par les **packs de textures** (`textures/<nom>_<empreinte>.dds`, déjà lus par le jeu) : **aucun code
du jeu à changer**, et la même voie sert déjà aux écrans de chargement et aux ceintures (page CEINTURES ET ARMES ; packs de textures vus en jeu, ces images-là pas encore).
Environ **1 jour et demi**, risque faible.

## 1. Les images du jeu et ce qui s'importe déjà

Toutes les images 2D du jeu sont des DDS PC (DXT1 / DXT3 / DXT5 ou A8R8G8B8, mipmaps), rangées dans des `.pac`
(EPAC, PACH, paquets de textures `BundleRead`, parfois en ZLIB). Le jeu reconnaît une texture à son **empreinte** (XXH3
de son premier niveau, `wwe12_texture_packs.cpp`). Calculée hors du jeu depuis le DDS du disque, elle est la même que
celle des dumps (`objects_page.h` `GameHash`, vérifié sur les dumps du menu le 2026-10-30) : un pack se fait sans
dump.

| Image | Où dans le jeu | Taille / format | Import aujourd'hui | Vu en jeu (d'après `mod_maker.md`) |
|---|---|---|---|---|
| Portraits des catcheurs (rendus) | `menu\menuHD.pac`, `DLC_HD.pac` SSFA / SSFB / SSFC | HD + SD | **Oui** : page MÉDIA (`type=media`), NOUVEAU CATCHEUR | oui |
| Image d'un CAW dans les listes | sauvegarde `.cas`, 256 × 512 DXT5 + vignette 128 × 128 | — | **Oui** : page CAW | non noté |
| Pancartes du public | `audience.pac` AUDE/BORD | 128 × 64 DXT1 | **Oui** : PANCARTES (`type=signs`) | oui |
| Catcheur du menu principal / écran titre | `MnLayHD.pac` MLYE/EM00 | 1024 × 1024 / 512 × 1024 | **Oui** : FONDS DU MENU (`type=background`) | oui |
| Logos de shows / marques, écrans d'affiche, photos d'arène (Univers) | `MnLayHD.pac` / `MnLaySD.pac` (USEI, UMSI, CHRM...) | 256 × 128, 512 × 128, 256 × 64 | **Oui** : IMAGES DE L'UNIVERS (`type=menupics`) | non noté |
| Textures d'une arène (tapis, tabliers, rampe, écrans, pancartes) | `pac/bg/bgNN.pac` | variable | **Oui** : ARÈNES > Retoucher (`arena_edit.h`) | non noté |
| Plaque / bannière d'une arène | `MatchHD.pac` MLYE/MUPA | 256 × 128 DXT5 | **Oui** : ARÈNES (nouvelle arène) | non noté |
| Ruban et mur d'entrée d'un catcheur ajouté | `evtmov.pac` MVSB / MVSW | vidéo Bink 1 | **Oui** : image fixe → vidéo (`entrance_screens.h`) | non noté |
| Ceintures et armes (modèles 3D) | `evtobj.pac` SOBJ, `bgEtc.pac` WPON | variable | **Oui** : CEINTURES ET ARMES, pack de textures | pas encore sur une ceinture |
| Ceintures dans les menus (belt_ / BG_ / sts_) | `MnLayHD.pac` BELT, USEI, CHRM, TIMG | 256 × 128, 128 × 64 | **Oui** : même page, pack de textures | pas encore |
| Écrans de chargement | `LoadHD.pac` LOAD/*SC | plein écran | **Oui** : même page, pack de textures | à vérifier |
| N'importe quelle autre texture | partout | — | **Oui, à la main** : page TEXTURES (dump, nom à empreinte) | oui |
| Logos des shows (menu, TIMG) | `MnLayHD.pac` MLYE/TIMG | — | REGARDER seulement (pas d'import direct) | — |
| Petites icônes de la grille des catcheurs | `MENU/SSFD` (d'après Kaiko) | — | **Non** (`docs/mod_maker.md` § 12) | — |
| Logos du Paint Tool (CAW, arènes, shows) | sauvegarde, 20 fiches de 0x50468 octets (`docs/univers.md`) | inconnu | **Non** | — |

## 2. Ce qui est utile aux joueurs, et dans quel ordre

1. **Remplacer n'importe quelle image vue dans REGARDER** (portraits, bannières d'arène, écrans de chargement,
   pancartes, ceintures du menu, logos des shows). C'est la demande telle qu'elle est posée (« mes images pour mes
   mods »), et elle couvre d'un coup les logos TIMG et tout ce qui n'a pas de page à lui. **Faisable tout de suite.**
2. **Glisser-déposer partout** où on choisit déjà une image (une dizaine d'endroits : MÉDIA, PANCARTES, FONDS, IMAGES
   DE L'UNIVERS, ARÈNES, CAW, CEINTURES ET ARMES, NOUVEAU CATCHEUR). **Faisable tout de suite.**
3. **Petites icônes de la grille** : la seule image de catcheur visible partout qui manque. Il faut d'abord trouver
   leur fichier dans WWE '12 (MENU/SSFD est le nom chez Kaiko pour SvR 2011). Si ce sont des textures 2D ordinaires,
   le cas 1 les couvre déjà sans travail de plus.
4. **Logos de CAW depuis une image (Paint Tool)** : sans doute **le plus demandé** (les jeux 2K ont l'« Image
   Uploader »), mais **inconnu** : une fiche fait 0x50468 octets (328 808), assez pour garder une image en plus des
   calques. Ça reste une piste, pas une preuve. Il faut une sauvegarde avec un logo créé en jeu (le dossier de test
   n'en a pas) pour lire le format. **Risque : la sauvegarde** (somme de contrôle, comme pour les CAW). C'est une étude
   à part, d'environ 2 jours, à faire après les cas 1 et 2.

## 3. Interface proposée (cas 1 et 2)

- **REGARDER** : sous l'image choisie, à côté de « Enregistrer en PNG... », un bouton **« Remplacer par mon
  image... »** (PNG / JPG / BMP / GIF / TIFF), et la même chose si on **dépose un fichier** sur l'image.
- **Conversion automatique** : l'image est mise à la taille de l'image du jeu. Si les proportions diffèrent, le joueur
  choisit **« Remplir (couper les bords) »** ou **« Tout montrer (bandes transparentes) »**. Le format est celui du jeu
  (DXT1 sans transparence, DXT5 avec), avec les mipmaps. `wic_image::Load`, puis la mise à l'échelle déjà faite par les
  pages de pancartes et de fonds, puis `svrfmt::DdsEncode`.
- **Aperçu** : avant / après côte à côte (vignettes `arena_page::Thumb`, déjà utilisées par REGARDER). Si l'image est
  petite (moins de la moitié de la taille du jeu), un avertissement : « Image petite : elle sera floue ».
- **Enregistrer** : un mod `type=textures` (dossier choisi par le joueur, nom et auteur comme les autres), avec
  `textures/<nom>_<empreinte>.dds`. Plusieurs images remplacées peuvent aller dans **le même mod** (une liste « Dans ce
  mod : 3 images », avec un bouton pour en retirer une). Installé comme les autres, visible dans VÉRIFIER LES MODS.
- **Glisser-déposer** : `DragAcceptFiles` sur la fenêtre et `WM_DROPFILES` dans `WndProc` (`modmaker.cpp`). Le
  fichier déposé va à la zone d'image sous la souris ; chaque endroit qui a déjà « Choisir... » accepte aussi un
  dépôt (une petite fonction commune). Un fichier qui n'est pas une image : message clair, rien ne change.

Pas de nouvelle clé toml : le jeu lit déjà les packs de textures.

## 4. Effort et risques

| Étape | Effort | Risque |
|---|---|---|
| REGARDER : « Remplacer par mon image... », conversion, aperçu, mod `type=textures` (code repris de `objects_page.h`) | ~1 jour | faible : pas de code du jeu, voie déjà vue en jeu |
| Glisser-déposer (fenêtre + les ~10 endroits) | ~½ jour | faible |
| Test en jeu (une image de chaque catégorie, dossier `wwe12_test`) | ~½ jour, par l'utilisateur | — |
| Icônes de la grille : trouver le fichier | ~2 h | faible |
| Logos de CAW : lire le format sur une sauvegarde avec un logo, puis écrire | ~2 jours d'étude | **élevé** (sauvegardes) |

Risques à vérifier :
- **Images servies hors des packs de textures.** Une image que le jeu ne passe pas par le miroir de textures 2D
  (`Build2DMirror` : DXT1/3/5 et 8:8:8:8 seulement) n'est pas remplacée. Pour celles-là, on garde les pages qui les
  servent elles-mêmes (fonds du menu, images de l'Univers). On teste une image de chaque catégorie de REGARDER avant
  de livrer.
- **Même image à plusieurs endroits** : la même empreinte veut dire la même image, donc elle est remplacée partout où
  elle est montrée. C'est en général ce qu'on veut ; le dire dans l'aide.
- **Images en double** (HD / SD, MnLayHD / MnLaySD) : on remplace les deux d'un coup, chacune à sa taille, comme le
  fait déjà `menu_pictures.h`.
- **Deux mods sur la même image** : VÉRIFIER LES MODS le signale déjà pour les fichiers ; à étendre aux empreintes.
- **Nom ou image d'une vraie marque** apporté par le joueur : c'est son mod, comme aujourd'hui. On n'en livre aucun.

## 5. Proposition

Faire d'abord les cas 1 et 2 (environ 1 jour et demi, plus le test en jeu de l'utilisateur), puis chercher les
icônes de la grille. Les logos de CAW restent une étude à part, seulement si l'utilisateur la veut et donne une
sauvegarde avec un logo. Rien n'est codé avant son feu vert.
