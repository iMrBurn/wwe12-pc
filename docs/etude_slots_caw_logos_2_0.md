# Plus de places de CAW et de logos (étude 2.0, 2026-12-15)

Demande de l'utilisateur, relayée par la Main : « faut regarder sur le recomp de Jarrod et Kaiko concernant les slots
de logo et caw à augmenter ». **Lecture seule** : rien n'a été codé, compilé ou téléchargé. Les dépôts ont été lus en
ligne avec `gh api`.

## 1. Kaiko (SvR 2011 PC, MIT, KaikoClanworth1/wwe-svr2011-pc)

### Logos : 20 → 200 en « pages » (fait, testé en jeu, sorti en 2.0 chez lui)

Source : `docs/PAINT_TOOL_PAGES_PLAN.md`, `port/src/paint_pages.{h,cpp}`.

- **Plafond d'origine : 20.** `00PaintTool.pt` fait 7 888 892 octets et contient toujours 20 places de 0x604CC
  octets. Le fichier est vérifié au chargement (version 3, une somme par place, une somme finale).
- Le nombre 20 est écrit en dur dans environ 15 boucles, ainsi que dans des tableaux à 20 cases. La grille est fixe :
  4 × 5 cases.
- **Il a refusé d'agrandir le fichier** : environ 45 endroits à changer, 3 copies de 7,9 Mo en mémoire, et 77 Mo
  pour 200 logos. La compatibilité avec le format d'origine et le jeu en ligne serait aussi cassée.
- **Sa solution : 10 pages de 20, soit 200 logos (plafond fixe).** Le jeu ne voit jamais qu'un `.pt` normal de 20
  places.
  - La page 1 est le vrai `00PaintTool.pt`, inchangé.
  - Les pages 2 à 10 sont dans `Saves\.paint\pNN_sMM.bin`, un fichier par logo utilisé.
  - Crochets sur l'ouverture, la lecture, l'écriture et la fermeture du fichier : pour les pages 2 à 10, le vrai
    fichier n'est jamais touché.
  - LB / RB changent de page dans la grille et dans le choix des logos du CAW. Un texte « LB PAGE n / 10 RB » est
    affiché par-dessus.
- **Point clé prouvé en jeu : aucune sauvegarde ne garde un numéro de place de logo.** Un CAW garde un identifiant
  (somme du contenu) et une copie des pixels. Un CAW dont les logos ne sont pas dans la page chargée les garde
  quand même, y compris après une sauvegarde.
- **Risque pour les sauvegardes : nul.**
  - Le fichier d'origine reste lisible par l'ancien exe, qui voit la page 1.
  - Les logos des autres pages restent sur les CAW (copie des pixels).
- Il a aussi étendu la liste de téléchargement de Community Creations (1/2 → 1/20) et la page Paint Tool de son
  launcher.
- Logos par CAW : il est aussi passé de 2 à 10 logos HD par CAW (`caw_logos.cpp`, fichiers à part dans
  `Saves\.logos`). Le format du `.cas` n'est pas changé.

### CAW : pas augmentés

- SvR 2011 garde **50 CAW**. Ils sont stockés dans le bloc A de la sauvegarde (50 × 0x6BC à +0x13F9C), au milieu
  d'autres tables fixes : roster, équipes, Univers.
- Son étude `port/docs/UNLIMITED_MOD_SLOTS.md` le dit : « la sauvegarde EST le roster », c'est-à-dire deux blocs
  fixes écrits en entier, avec une somme sur tout le fichier.
  - Aller plus loin demanderait de sortir les fiches de ces blocs et d'inventer un nouveau format de sauvegarde.
  - Il ne l'a pas fait, ni pour les CAW ni pour les mods. Ses 72 places de mods réutilisent des numéros vides du
    jeu.
  - Il propose `00mods.dat` à part, avec une migration unique des anciennes sauvegardes, jugée « risquée ».

## 2. Jarrod (WWE 2K14 recomp, BSD-3, Jarrodfeng/wwe2k14-recomp)

### Logos : 20 → 100 en AGRANDISSANT le fichier (sorti en v0.5.x)

Source : `src/logo_slots.h`, `logo_slots_file.h`, `logo_slots_pages.h`, `docs/release/CHANGELOG*.md`,
`KNOWN_ISSUES.md`.

- **Plafond d'origine : 20** (place de 0x50468 octets ; blob de 0x64582C octets en 4 blocs ZLIB).
- **Nouveau plafond : 100**, le défaut (choix de Jarrod : « une vraie amélioration pour les joueurs »).
  - Il a dû toucher environ 45 fonctions réparties en 5 familles : fichier et gestionnaire de sauvegarde, Paint Tool
    et grille, choix du logo, Create a Superstar, autres chargeurs.
  - Il faut aussi plus de mémoire (+26 Mo et +5,3 Mo dans deux tas du jeu), d'où son option `mem_unbound`.
- **Le nombre suit le fichier** : 100 dès qu'un fichier sur le disque en a plus de 20.
  - Règle de sécurité : « une famille à 100 et une autre à 20 = mémoire corrompue ».
  - Avant la 1re écriture agrandie, le jeu lui-même copie l'ancien fichier dans `logo_backups\`.
- **Risque noté par lui** : un exe plus ancien qui lit un fichier agrandi déborde. Il faut alors revenir à la copie.
- Il a ensuite fait suivre les 100 logos partout : choix de logos de l'Univers, panneaux du public, Create a
  Championship et Create an Arena.
  - Les logos en trop vivent dans un petit fichier à côté (« sidecar »).
  - Ouvert avec une ancienne version, ou sans ce fichier, un CAW ne garde que les logos d'origine (`KNOWN_ISSUES.md`).

### CAW : pas de places en plus, mais des « save slots »

- Pas d'augmentation du nombre de CAW trouvée (2K14 en a déjà plus que les anciens jeux).
- **v0.5.4 : jusqu'à 10 sauvegardes complètes** (`src/launcher/save_slots_core.h`, `<racine>\slots\NN\`).
  - Chacune a ses propres CAW, arènes, logos et progression.
  - Le launcher les crée, les renomme, les duplique, et les exporte / importe en zip.
  - Le jeu reçoit simplement un autre dossier de données (`--user_data_root`).
- **Ce qui a posé problème** (v0.5.4.1 à .3) : le déplacement de l'ancienne sauvegarde dans la place 1. Windows
  refusait de déplacer le dossier (« Access denied ») ; corrigé en copiant, vérifiant octet par octet, puis
  effaçant. Il y avait aussi la limite de longueur des chemins de Windows.

## 3. WWE '12 chez nous

- **CAW : 50 places.**
  - Leur fiche est dans `SaveData.dat` à 0x1B9E8 + place × 0x6E4 (`port/src/modmaker/caw_page.h`), avec un `.cas`
    par CAW (`NNCreateSuperStar.cas`, 1 357 028 octets).
  - En mémoire, la zone CAW passe par `sub_82684910`, avec une fiche de 1 832 octets (`docs/limit_breaking.md`).
  - Les numéros de catcheur 0-49 sont les CAW : ils sont mêlés aux tables par numéro du roster, comme chez Kaiko.
  - `SaveData.dat` (5 701 624 octets dans `wwe12_test`) est un seul bloc vérifié par une somme ; les CAW sont au
    milieu.
  - « 0x6E4 × 50 » est encore **à vérifier avec un 2e CAW** (`docs/mod_maker.md`).
- **Logos : probablement 20**, comme SvR 2011 et 2K14 (fichier `00PaintTool.pt`).
  - **À mesurer** : la taille d'une place et du fichier, et les fonctions du Paint Tool. Aucun `.pt` dans
    `wwe12_test` aujourd'hui, et nous n'avons pas encore de code sur le Paint Tool.
  - WWE '12 est entre SvR 2011 et 2K14 : le fonctionnement de Kaiko devrait être très proche, avec des adresses
    différentes.

## 4. Plan proposé

### Logos : 20 → 200 en pages, à la manière de Kaiko (recommandé)

- **Faisable, risque faible pour les sauvegardes.**
  - Le vrai `00PaintTool.pt` reste intact ; les pages 2 à 10 sont dans des fichiers à part.
  - Un ancien exe voit la page 1 ; une sauvegarde partagée reste normale.
- La façon de Jarrod (agrandir le fichier) est plus lourde : environ 45 fonctions, plus de mémoire dans un jeu
  déjà près de ses 512 Mo, et un fichier illisible par une ancienne version.
- Étapes :
  1. Trouver dans WWE '12 les équivalents des fonctions de Kaiko : les 4 tâches de fichier, la mise à jour de la
     grille, le choix du logo du CAW. Il faut aussi vérifier en jeu qu'un CAW garde un logo absent de la page
     chargée (son test n° 2). Une séance de lecture et un test.
  2. Grille et choix avec LB / RB : une ou deux séances. Le texte de page peut être un vrai texte du jeu plutôt
     qu'ImGui (règle « menus du jeu d'abord »), à voir.
  3. Plus tard : Community Creations hors ligne n'existe pas chez nous ; la page Paint Tool du launcher ou du Mod
     Maker est à voir avec Launcher / Mods.
- Durée : 3 à 4 séances. Option : un cvar à ON par défaut (il ne change rien tant qu'on reste sur la page 1).
- Crédit : idée et méthode de Kaiko (MIT). Si du code est repris presque tel quel, l'ajouter dans `THIRD_PARTY.md`
  (MIT : garder sa notice). Sinon, citer l'idée dans les notes.

### CAW : 50 → 100 / 200 places : déconseillé tel quel

- Les CAW sont des numéros de catcheur 0-49, et les numéros suivants sont des vrais catcheurs. Toutes les tables par
  numéro du jeu (roster, Univers, équipes, histoires, sauvegarde) les supposent.
- Agrandir demanderait de renuméroter ou de déplacer ces fiches, et d'inventer un nouveau format de `SaveData.dat`
  avec migration.
  - Ni Kaiko ni Jarrod ne l'ont fait.
  - Risque élevé de casser les sauvegardes, plusieurs semaines de travail, et un résultat incertain.
- **Alternative proposée : des « sauvegardes multiples » comme Jarrod.**
  - Par exemple 10 sauvegardes de 50 CAW chacune, choisies dans le launcher. Le jeu reçoit un autre dossier de
    sauvegarde, sans aucun changement du format.
  - Travail surtout côté Launcher : la page SAVES, la copie de l'ancienne sauvegarde vérifiée octet par octet,
    l'export et l'import.
  - À retenir des soucis de Jarrod : copier plutôt que déplacer, et faire attention aux chemins trop longs.
  - À voir avec la Main et Launcher : le dossier passé au jeu (notre profil fixe `B13EBABEBABEBABE` sous
    `Documents\wwe12`), et les sauvegardes automatiques `SaveBackups`.
  - Aucun code repris tel quel : idée de Jarrod (BSD-3), à citer dans les notes.
- Si l'utilisateur veut quand même plus de 50 CAW dans UNE sauvegarde : il faut d'abord une étude dédiée, une
  lecture des tables par numéro comme celle de Kaiko (`UNLIMITED_MOD_SLOTS.md`), avant toute promesse.

## Résumé

| | Kaiko (SvR 2011) | Jarrod (2K14) | WWE '12 (proposé) |
|---|---|---|---|
| Logos | 20 → 200, pages, fichier intact | 20 → 100, fichier agrandi, copie avant | 20 → 200 en pages (3-4 séances, risque faible) |
| CAW | 50, pas touché | pas touché ; 10 sauvegardes complètes | 50 ; sauvegardes multiples via le launcher |

## 5. Décisions (2026-12-15) et lecture WWE '12, 1re partie

- Feu vert de l'utilisateur pour les **logos 20 → 200 en pages** (méthode de Kaiko), lecture d'abord.
- **CAW > 50 : on ne touche pas au format.** Les sauvegardes multiples (à la Jarrod) iront plus tard à la session
  **Launcher**.

Lu dans le code de WWE '12 :
- Fichier `%02dPaintTool.pt` (table des noms de sauvegarde à 0x83072E5F, une entrée tous les 0xAA octets :
  ScriptShow.sas, CreateSuperStar.cas, PaintTool.pt, CreateARing.car).
- **Même format que WWE 2K14** : blob de 0x64582C octets = en-tête 8 + **20 places × 0x50468** + 4.
  - Les numéros de fonctions de Jarrod ne valent pas pour nous ; ses tailles et sa disposition, si.
  - Taille utilisée par environ 20 fonctions : sub_82586160, sub_825E0A98, sub_825E2940, sub_825E9FE8,
    sub_82628448 / 530 / 5B8 / 5D8, sub_8265FCD0, sub_82911170 / 1C8 / BE0, sub_82930340, sub_829E8FE0, sub_82A42490,
    sub_82A44910, sub_82A44C40, sub_82A5E1F8, sub_82A5E600, sub_82DEE888.
- Accès à une place (base + 8 + n × 0x50468) : sub_829305D8, 829305F0 (copie), 82930630, 829306D8 (adresse),
  829306F0 (copie d'une place à une autre), 82930718, 82934AA0. Ils sont appelés seulement par le code du Paint Tool
  (0x82904-0x8292E). Les objets de la grille calculent la place = ligne × 5 + colonne (829050F8, 829051B8).
- Mise à zéro des 20 places : sub_82586070 (boucle de 20). Somme de contrôle d'une place : sub_82A57078, appelée
  par sub_82628530 / sub_826285D8.
- **Pas encore prouvé : ce qu'un CAW garde d'un logo** (numéro de place, ou identifiant + copie des pixels comme
  dans SvR 2011 et 2K14).
  - Les fonctions qui touchent aux places ne sont appelées que par le Paint Tool : c'est bon signe.
  - Le chargeur côté CAW (sub_82A44C40 ← 82A44F50, sub_82A42490 ← 82A42690, sub_82A5E600 ← 828F3128 / 828F71B8)
    reste à lire.

## 6. Lecture du chargeur côté CAW (2026-12-15, 2e partie) : état pour reprendre

- sub_82A44C40 (← 82A44F50), sub_82A42490 (← 82A42690) et sub_82A5E600 (← 828F3128 / 828F71B8) **ne sont pas le CAW**.
  - Ce sont de petites fonctions qui préparent des sauvegardes neuves : elles appellent sub_82586070, qui vide les
    20 places, et des fonctions d'écriture génériques (sub_827D2950 / 827D2548 / 827D3600).
  - Elles ne lisent aucune place de logo pour un CAW. Cette piste est fermée.
- **Le `.cas` (lu dans `wwe12_test`, lecture seule)** : avant les 4 tenues (à partir de 755 044), il y a 4 zones qui
  se répètent tous les 0x2E000 octets (188 416). Chacune a des morceaux de 16 Ko (= une image 128 × 128 DXT5) et de
  4 Ko.
  - C'est la même chose que la « réserve de logos du catcheur, 189 564 octets » que Jarrod décrit dans le `.cas` de
    2K14, où le CAW garde **une copie des pixels** de ses logos.
  - Le CAW de test n'a peut-être aucun logo : ces morceaux peuvent être des valeurs par défaut.
- **Conclusion de la lecture : très probable, pas prouvé.**
  - Le CAW garde ses logos dans son propre `.cas`, comme SvR 2011 et 2K14.
  - Aucune fonction côté CAW n'appelle les accès aux places du `.pt`.
  - Le numéro de place n'apparaît nulle part dans ce qui a été lu.
- **Test proposé pour trancher**, à la Kaiko, dans `wwe12_test` seulement : créer un CAW avec un logo du Paint Tool,
  sauvegarder, vider la place de ce logo dans le Paint Tool, puis rouvrir le CAW et le voir en match. Si le logo est
  toujours là, les pages ne risquent rien pour les CAW.
- Suite si c'est OK (plan, pas de code avant le feu vert) :
  - crochets sur la lecture et l'écriture du `.pt` (sub_82911170 / 829111C8 / 82911BE0, à lire) pour servir la page
    n ;
  - LB / RB dans la grille (objets 829050F8 / 829051B8) et dans le choix des logos du CAW (pas encore trouvé) ;
  - pages 2 à 10 dans des fichiers à part, à côté de la sauvegarde.

## 7. Importer de vrais logos (image du joueur → place du Paint Tool), étude 2026-12-15

Demande de l'utilisateur : « j'aimerais aussi que l'on puisse IMPORTER DE VRAIS LOGOS ». Lecture seule, rien codé.

### Format d'une place (lu dans sub_82A57078, la somme d'une place)

Une place fait 0x50468 octets, à `.pt` + 8 + n × 0x50468. Les nombres sont en big-endian.

| Décalage | Taille | Contenu | Dans la somme |
|---|---|---|---|
| +0 | 72 | En-tête : mots +0..+36, +64, +68 ; octets signés +56..+63 (+8 = état de la place, 3 écrit par sub_82930630) | mots + octets signés |
| +72 (0x48) | 262 144 | Toile 256 × 256 ARGB 32 bits | en mots de 32 bits |
| +0x40048 | 18 + 2 | En-tête TGA (octets et demi-mots, comme un en-tête TGA) | oui |
| +0x4005C (env.) | 1 024 | Palette de 256 couleurs | en mots |
| +0x4045C | 65 536 | Image TGA 8 bits (un octet par pixel, index dans la palette) | en octets |
| +0x5045C | 8 | Date (demi-mot année, puis octets) | oui |
| +0x50464 | 4 | **Somme de la place** = son identifiant | — |

- **Pas de DXT5 dans WWE '12** : contrairement à SvR 2011, le jeu fabrique ses textures à partir de la toile et de la
  TGA.
- Comme dans SvR 2011 (`pt_tool.py` de Kaiko : « l'id d'une place est sa somme »), le CAW désigne sans doute un logo
  par cette somme, pas par le numéro de place. Le test en cours le confirmera.
- Le fichier `.pt` entier : en-tête de 8 octets, 20 places, puis un mot final (une somme du fichier, à vérifier).
- Sur le disque, `00PaintTool.pt\SaveData.Dat` est peut-être compressé en 4 blocs « ZLIB » comme dans 2K14 (Jarrod).
  **À vérifier sur le `.pt` que le test de l'utilisateur va créer dans `wwe12_test`.**
- Les sommes exactes sont à recopier ligne à ligne de sub_82A57078 au moment du code ; un outil de vérification
  (comme `pt_tool.py info`) d'abord.

### Ce que font Kaiko et Jarrod

- **Kaiko (MIT)** : un onglet Paint Tool dans le launcher (et sur Android) importe n'importe quelle image et exporte
  en PNG.
  - Il écrit directement dans `00PaintTool.pt` (par un fichier temporaire), avec la somme de chaque place et du
    fichier.
  - Les pages 2 à 10 sont dans ses propres fichiers (`.paint\pNN_sMM.bin`). Il a aussi un import en ligne de
    commande `--paint-import <fichier> <place 1-200>`.
- **Jarrod (BSD-3)** : une page Mods → Logos dans le launcher (et le launcher du téléphone).
  - « Les images sont écrites directement dans la sauvegarde, sans lancer le jeu » (`src/launcher/logo_write.h`,
    `logo_save_core.h`) : il décompresse les 4 blocs ZLIB, écrit, recompresse.
  - Il fait une copie de sauvegarde datée avant chaque écriture (les 10 dernières sont gardées) et peut la remettre
    avec une vérification octet par octet.

### Où le mettre chez nous

- **Mod Maker, nouvelle page LOGOS** (recommandé). Le Mod Maker a déjà le choix d'image (`wic_image.h`), les
  aperçus, et l'écriture d'un CAW dans la sauvegarde avec copie dans `SaveBackups` (`caw_page.h` : même façon de
  faire).
  - Étapes : choisir une image → la mettre en 256 × 256 → toile ARGB → réduire à 256 couleurs (palette + TGA 8 bits)
    → date → sommes → écrire dans la place choisie.
  - Le jeu doit être fermé, comme pour l'import de CAW.
- Le launcher serait possible aussi, mais le Mod Maker est déjà notre outil d'édition de la sauvegarde.

### Lien avec les pages 20 → 200

- Une fois les pages faites, la page LOGOS écrira de préférence **dans une page à nous** (pages 2 à 10, nos propres
  fichiers), sans toucher au `.pt` de la sauvegarde.
  - C'est plus simple : pas de compression, pas de somme de fichier.
  - C'est aussi plus sûr : la vraie sauvegarde n'est jamais écrite.
- La page 1 (le vrai `.pt`) pourra aussi être écrite, avec copie avant, comme le CAW.
- L'import ne dépend pas des pages : on peut le faire avant, sur le vrai `.pt` seulement.

### Plan court (pas de code avant le feu vert)

1. Lire le `.pt` créé par le test : compression ou non, en-tête du fichier, mot final, octets d'en-tête d'une place
   utilisée. Faire un petit outil de lecture qui recalcule les sommes et doit trouver celles du jeu. Une séance.
2. Page LOGOS du Mod Maker : liste des 20 places avec leur aperçu (la toile), « Importer une image » dans une place,
   « Exporter en PNG », « Vider ».
   - Copie dans `SaveBackups` avant chaque écriture.
   - Une ou deux séances, avec la session Mod Maker (c'est son dossier) ou par elle.
3. Avec les pages : la même page choisit la page 1 à 10.

- **Risque :**
  - faible si les sommes sont vérifiées avant d'écrire : l'outil de lecture doit retrouver les sommes du jeu sur un
    `.pt` réel ;
  - en cas d'erreur, le jeu dit « fichier endommagé », et la copie dans `SaveBackups` répare.
- **Crédit** : idée de Kaiko (MIT) et de Jarrod (BSD-3) ; à citer dans les notes. Le code serait le nôtre, sauf
  reprise, et dans ce cas `THIRD_PARTY.md`.

## 8. Résultats du test et du `.pt` réel (2026-12-15) : PROUVÉ

- **Test de l'utilisateur** (`wwe12_test`) : un CAW porte le logo « THE CORRE » sur le torse. Après avoir vidé la
  place de ce logo dans le Paint Tool, **le CAW montre toujours le logo**. Le CAW garde donc une copie des pixels :
  les pages ne risquent rien pour les CAW.
- **Le `.pt` réel** (`00PaintTool.pt\SaveData.Dat`, 6 576 172 octets = 0x64582C) :
  - **pas compressé** : contrairement aux blocs ZLIB de 2K14, c'est le blob tel quel ;
  - en-tête `02A78E9A 00000003` : même nombre magique que 2K14, version 3 ;
  - **somme de chaque place : formule de la section 7 vérifiée sur les 20 places** (toutes justes) ;
  - **mot final = 0x02A78E9A + 3 + somme des 20 sommes de place** (vérifié) ;
  - en-tête d'une place : +8 = 3 ; une place utilisée a +0 = 1 et +4 = 1 ;
  - date à +0x5045C : année sur 2 octets (0x07EA = 2026), mois, jour, heure, minute, seconde, jour de la semaine.
- Outil de lecture : `tools/dev/pt_check.py` (lecture seule ; recalcule et compare toutes les sommes).

## 9. Plan complet : pages 20 → 200 + import de logos

**Ordre** : fixer d'abord le format de nos pages (étape 0). Ensuite, le jeu (A) et le Mod Maker (B) peuvent
avancer en parallèle, chacun dans ses fichiers.

0. **Format des pages (Gameplay, 15 min, dans cette étude)** : pages 2 à 10 =
   `Documents\wwe12\B13EBABEBABEBABE\54510890\paint\pNN_sMM.bin`. C'est une place brute de 0x50468 octets, avec ses
   sommes justes ; une place vide n'a pas de fichier (comme Kaiko). La page 1 reste le vrai `00PaintTool.pt`.
   À valider avec Mods.
1. **A. Jeu (Gameplay), 3 à 4 séances + 1 test :**
   - A1, lecture : les 4 tâches de fichier du `.pt` (ouvrir / lire / écrire / fermer ; pistes sub_82911170 / 1C8 /
     BE0), la mise à jour du menu de la grille, le choix des logos du CAW.
   - A2, code : pour les pages 2 à 10, la lecture remplit le blob avec la page (sommes recalculées) et l'écriture
     range les places utilisées dans `paint\` ; le vrai `.pt` n'est jamais touché. LB / RB dans la grille (avec
     enregistrement de la page si elle a changé) et dans le choix des logos du CAW. Texte « PAGE n / 10 » : un vrai
     texte du jeu si possible.
   - A3, test dans `wwe12_test` : un logo en page 2, redémarrage, logo appliqué à un CAW, match ; le `.pt` doit
     rester identique octet par octet.
   - Option : un cvar à ON par défaut (sur la page 1, rien ne change).
2. **B. Mod Maker (session Mods, ou Gameplay avec son accord), 1 à 2 séances :** page LOGOS.
   - Choix de la page 1 à 10, grille des 20 places avec aperçus (toile ARGB).
   - **Importer une image** (PNG / JPG / BMP / WebP par `wic_image.h`) : mise en 256 × 256 → toile ARGB → 256
     couleurs (palette + TGA 8 bits) → date → sommes → écriture.
   - **Exporter en PNG**, **Vider**.
   - Page 1 : écrit le `.pt` après une copie dans `SaveBackups` (comme l'import de CAW), avec la somme du fichier.
     Pages 2 à 10 : nos fichiers.
   - Vérification après écriture : les mêmes sommes que `pt_check.py`.
   - Point à vérifier en B : la conversion 256 couleurs (qualité) et l'en-tête TGA exact, à recopier d'une place
     faite par le jeu.
3. **Notes et crédits (Main)** : idée des pages de Kaiko (MIT) ; import dans le launcher chez Kaiko et Jarrod
   (BSD-3) ; `THIRD_PARTY.md` seulement si du code est repris tel quel (pas prévu).

**Risque** : faible.
- Le CAW garde ses logos (prouvé) et le vrai `.pt` reste lisible par les anciennes versions.
- Les sommes sont connues et vérifiées.
- L'import en page 1 fait une copie d'abord.

**Total** : 4 à 6 séances, dont 1 test en jeu.

## Format des pages 2-10 (décidé 2026-12-15, à valider avec Mods)

- **Page 1** = le vrai `00PaintTool.pt\SaveData.Dat` du jeu, inchangé. Seuls le jeu et la page LOGOS du Mod Maker
  l'écrivent, et le Mod Maker fait d'abord une copie dans `SaveBackups`.
- **Pages 2 à 10** = un fichier par place utilisée :
  `Documents\wwe12\B13EBABEBABEBABE\54510890\paint\pNN_sMM.bin`.
  - `NN` = page 02-10, `MM` = place 01-20 (sur deux chiffres, à partir de 1, comme à l'écran).
  - Pour le dossier de test : `Documents\wwe12_test\…\54510890\paint\`, c'est-à-dire toujours à côté du dossier
    `00000001` de la sauvegarde utilisée.
- **Contenu d'un fichier** : exactement une place de **0x50468 octets** (329 832), telle qu'elle est dans le `.pt`
  (de `.pt` + 8 + n × 0x50468), en big-endian. Sa somme à +0x50464 doit être juste (formule de la section 7,
  `tools/dev/pt_check.py`).
  - En-tête d'une place utilisée : +0 = 1, +4 = 1, +8 = 3.
  - En-tête d'une place vide : 0, 0, 3.
- **Place vide = pas de fichier.** Vider une place = effacer son fichier. Un fichier de la mauvaise taille ou avec une
  mauvaise somme est ignoré (le jeu le montre vide) et signalé dans le journal.
- **Le jeu, pour une page n ≥ 2** : il fabrique un `.pt` de 20 places en mémoire (en-tête `02A78E9A 00000003`, les
  places lues, les places vides comme le jeu les fait, mot final = magique + 3 + somme des sommes). À
  l'enregistrement, il réécrit les fichiers de la page et efface ceux des places devenues vides. Le vrai `.pt` n'est
  jamais ouvert pour les pages 2 à 10.
- **Écriture sûre** (jeu et Mod Maker) : écrire dans `pNN_sMM.bin.tmp`, puis renommer.
- Pas de fichier d'index : la liste des pages est simplement le contenu du dossier `paint\`.

## 10. A1 : lecture des accès au fichier `.pt` (2026-12-15) : état pour reprendre

**Trouvé, sûr** : quatre « tâches » sur un objet de stockage. Elles ne sont appelées qu'avec la taille du `.pt`
(0x64582C) et le genre r4 = 1 (une seule exception, r4 = 0, dans sub_82A44910). Ce sont les quatre points d'accroche
de la méthode de Kaiko :

| Tâche | Fonction | Appel virtuel | Appelants |
|---|---|---|---|
| ouvrir / créer (r6 = 1 créer, r8 = taille) | sub_82584FA0(obj, 1, 0, r6, r7, r8) | vt +212 | 82911BE0 (×4), 826285B8, 82628420, 82628510, 82A5E1F8, 825E9FE8, 82DEE888, 829E8FE0, 8265FCD0, 82586160, 82A44910 |
| lire | sub_825850E8(obj, 1, buffer, 0x64582C) | vt +224 | 82911BE0, 82628448, 82A5E1F8, 825E9FE8, 82DEE888, 829E8FE0, 8265FCD0, 82586160, 82A44910 |
| écrire | sub_826280E8(obj, 1, buffer, 0x64582C) | vt +220 | 82911170, 829111C8 (Paint Tool), 82628530, 826285D8 (écran 0x8262…, objet +284, blob en +272) |
| fermer | sub_82585048(obj, 1) | vt +216 | 82911BE0 (après lecture / écriture) |

- **Champs de l'objet** :
  - chaque tâche remet +44 = 0, puis +32 / +36 / +40 = 0 avant l'appel virtuel ;
  - sans support de stockage (sub_82A27208() == 0), la tâche se termine tout de suite : +32 = 1, +52 = 0, +36 = +40
    = 0 (et +48 = 1 dans un cas).
- **Ce que l'appelant interroge** : le Paint Tool (sub_82911BE0, une machine à 38 états, état en +28) appelle
  obj→vt+8 (fini ?), puis vt+12 (réussi ?), vt+16 et vt+20, puis ferme (82585048).
  - Exemple : après la lecture, état 29 ; si c'est réussi, état 30 ; sinon, état 1 avec +60 = 1 et +68 = 1.
- Objet du Paint Tool : créé par sub_82933500 (308 octets) dans sub_8290C388, rangé en PTM+40. Son constructeur
  écrit la table virtuelle 0x82062320 et une 2e en +28 (0x82062298).

**Pas encore sûr** : quelles fonctions sont en vt+8 / +12 et quels champs elles lisent, donc ce qu'il faut écrire
pour qu'une tâche « servie par nous » passe pour finie ET réussie.
- La copie mémoire lue (`work/tu_study/patched.bin`) donne des tables qui se chevauchent : elle n'est peut-être pas
  à la bonne adresse.
- **Prochaine étape** : relire le constructeur sub_82933500 et chercher dans le code généré les fonctions qui lisent
  +32 / +36 / +40 de cet objet, ou sinon lire la table dans `default.xex` décompressé.
- Chez Kaiko (SvR 2011, même famille de code) : fini = +32 = 1, réussi = +36 = 1, erreur = +44. C'est à confirmer
  pour WWE '12 avant de coder.

**Plan de code A2, inchangé** :
- crochets sur ces 4 fonctions quand r4 == 1, la taille vaut 0x64582C (ou r8 == 0 pour l'ouverture) et la page
  vaut ≥ 2 :
  - ouvrir / fermer : rien, la tâche est finie et réussie ;
  - lire : le buffer est rempli avec la page (places de `paint\pNN_sMM.bin`, places vides comme le jeu, sommes et
    mot final) ;
  - écrire : les places utilisées vont dans les fichiers de la page, les vides sont effacées ;
- le vrai `.pt` n'est jamais ouvert pour les pages 2 à 10.
- Grille : LB / RB dans le menu de la grille (objets 829050F8 / 829051B8, à trouver : la fonction de mise à jour qui
  lit les boutons). Après le changement de page, on relance la lecture du Paint Tool (état de sub_82911BE0 à
  trouver) pour que le jeu reconstruise ses vignettes.

## 11. A1 : « chargement fini et réussi » PROUVÉ (2026-12-15)

- Attention : `work/tu_study/patched.bin` n'est PAS l'image du jeu aux bonnes adresses (ses tables étaient
  fausses). **La bonne image est `image.bin` à la racine du dépôt** : décalage = adresse − 0x82000000.
- Gestionnaire du Paint Tool :
  - constructeur sub_82911388, table virtuelle 0x8205FEF8 (destructeur 82911638, sa mise à jour 82911BE0 à +64) ;
  - son objet de stockage en +40 : 33 720 octets, constructeur **sub_828955A0** (la classe de stockage commune aux
    sauvegardes), **table virtuelle 0x8205C280**.
- Table virtuelle 0x8205C280, lue dans `image.bin` et dans le code généré :
  - vt+8 = 828D5AC8 = `lwz r3,32(r3)` : **fini = +32** ;
  - vt+12 = 82A27068 = `lwz r3,36(r3)` : **réussi = +36** ;
  - vt+16 = 828D5AD8 = `lwz r3,40(r3)` : +40 ;
  - vt+20 = 828D5AE0 = `lwz r3,44(r3)` : **erreur = +44** ;
  - vt+212 = 82895FC0 (ouvrir : tâche 51 / 52 en +60) ;
  - vt+216 = 82894DD8 (fermer : tâche 53, +32424 = genre) ;
  - vt+220 = 82894DF0 (écrire : tâche 54, +32280 = buffer, +32284 = taille, +32424 = genre) ;
  - vt+224 = 82894E10 (lire : tâche 55, mêmes champs).
  - Le travail réel est fait plus tard par la machine à états de l'objet, d'après +60. Ce sont les mêmes numéros de
    tâche que chez Kaiko (54 écrire, 55 lire).
- **Une tâche servie par nous** (page ≥ 2), dans le crochet de sub_82584FA0 / 825850E8 / 826280E8 / 82585048, sans
  appeler l'original :
  - +44 = 0, **+32 = 1 (fini)**, **+36 = 1 (réussi)**, +40 = 0 ;
  - +60 et +64 non touchés (aucune tâche lancée : la machine à états reste au repos) ;
  - pour la lecture, le buffer r5 (0x64582C octets) est rempli avant de rendre la main.
  - L'appelant (82911BE0) lit alors vt+8 = 1, puis vt+12 = 1 : succès, exactement comme après une vraie tâche.
  - Le chemin « pas de support » du jeu met +36 = 0, ce que l'appelant prend pour un échec : il ne faut donc pas
    l'imiter.
- **Il reste à lire pour A2** :
  - la mise à jour de la grille, avec les boutons, et l'endroit où relancer la lecture après un changement de page ;
  - le choix des logos du CAW ;
  - le texte de page.

## 12. A1 : machine à états du Paint Tool (sub_82911BE0, état en PTM+28), lue 2026-12-15

- Table des états à 0x82911C3C (38 entrées, état − 1).
- **Chargement** :
  - 27 = ouvrir (82584FA0) → 28 ;
  - 28 = attendre l'ouverture, puis lire (825850E8 dans le buffer `PTM+104` → 823F8270 = le blob) → 29 ;
  - 29 = attendre la lecture, puis fermer (82585048) → 30 ;
  - 30 = vérifier le blob (sub_82930EE8 : magique 0x02A78E9A, version 3, mot final), message « endommagé » 50656 →
    37 sinon → 31 / 0.
- **Vignettes** :
  - **34 = sub_82910D28** : reconstruit les 20 vignettes (82910B20 par place, textures en PTM+108 + 4 × place) →
    35 ;
  - **35** : attend que les 20 soient prêtes (8290FFF0) → **0 (repos)**.
  - C'est l'équivalent de l'état 34 de Kaiko.
- **Changer de page = au repos (PTM+28 == 0)** :
  1. enregistrer la page quittée si elle a changé ;
  2. copier l'image de la nouvelle page dans le blob ;
  3. PTM+28 = 34.
  - Le jeu refait lui-même les vignettes. C'est la méthode de Kaiko, sans passer par le stockage.
- Gestionnaire : constructeur sub_82911388, table virtuelle 0x8205FEF8 ; sa mise à jour 82911BE0 tourne tant que le
  Paint Tool est ouvert. La grille (méthodes 829050F8 / 829051B8) a une table virtuelle vers 0x8205F4xx (à lire).
- **Page 1 modifiée puis quittée par LB / RB** : le jeu n'enregistre le `.pt` qu'en sortant du Paint Tool. Il faut
  donc soit l'écrire nous-mêmes (sommes connues, copie dans `SaveBackups` avant, `.tmp` puis renommer, comme
  Kaiko), soit refuser LB / RB tant que la page 1 a des changements non enregistrés. **Décision à prendre** ; je
  propose d'écrire nous-mêmes, avec copie.

## 13. Décision page 1 et point ouvert sur la grille (2026-12-15)

- **Décision de l'utilisateur, via la Main : (a).** Si la page 1 a des changements non enregistrés et que le joueur
  fait LB / RB, le port écrit lui-même le vrai `.pt` :
  1. copie datée dans `SaveBackups` ;
  2. sommes vérifiées avant et après (20 places et mot final) ;
  3. écriture dans un `.tmp`, puis renommage, comme `port/src/modmaker/logos.h` (PlaceSum, Book) du Mod Maker ;
  4. si la vérification échoue : **pas de changement de page, rien n'est touché**, et une ligne claire dans le
     journal.
- **Point encore ouvert : savoir quand la GRILLE est l'écran actif** (et pas l'éditeur de dessin d'un logo, qui
  travaille sur une copie de la place : changer de page sous lui mettrait le dessin dans la mauvaise page).
  - Candidats lus :
    - table virtuelle 0x8205F408 (+64 = 82919868, un dessin de 20 cases) ;
    - méthodes 829050F8 / 829051B8 (case = ligne × 5 + colonne), à +0xEC / +0xC4 d'une table voisine ;
    - le sous-menu courant du gestionnaire en PTM+84 (appels 828A0E40 / 828A0650 / 828A06E0).
  - Pas encore tranché par la lecture. Il manque aussi : LB / RB servent-ils déjà dans la grille ou dans l'éditeur ?

## 14. Grille ou éditeur ? (2026-12-18)

- **Passage de l'utilisateur** :
  - dans la GRILLE, LB / RB ne font rien (barre : A SELECT / B BACK / X DELETE / Y COPY) ;
  - dans l'ÉDITEUR d'un logo, **LB / RB = ANNULER / REFAIRE**. Il ne faut jamais les prendre là.
- **Journal de la 1re sonde** : l'état du Paint Tool (0) et son sous-menu (PTM+84, vt 0x8205C408) sont identiques
  dans la grille et dans l'éditeur : ce ne sont pas des critères. 829050F8 n'est appelée qu'une fois, en ouvrant un
  logo (A). 82919868 et 829051B8 ne sont jamais appelées.
- **Lu ensuite** : la grille a sa propre mise à jour, **sub_82905738** (table virtuelle à 0x8205F540).
  - Elle lance l'état de la grille en +284 (table à 0x82905778) : 1 supprimer (829052E0 → 829101D8), 3 (82905628),
    5 copier (829053A8 → 82910A40), etc. ; 0 et 4 = rien.
  - Elle garde la case en +56 (ligne) et +72 (colonne) : case = ligne × 5 + colonne.
- **Critère proposé** : LB / RB seulement quand sub_82905738 a tourné à l'image d'avant (et pas l'éditeur), avec
  l'état de la grille au repos et le Paint Tool à l'état 0.
  - 2e sonde compilée (commit local) : une ligne « GRILLE » / « PAS LA GRILLE » à chaque changement, l'état de la
    grille, et l'âge de sa mise à jour à chaque bouton.
  - **À confirmer par un passage** avant de coder A2.

## 15. A2 codé (2026-12-18) : `port/src/native/wwe12_paint_pages.cpp`

- Cvar `wwe12_paint_pages` à ON par défaut. Commit local, pas encore testé en jeu.
- **Crochets sur les 4 tâches** de stockage du `.pt` (genre 1) : sur les pages 2 à 10, ce sont les nôtres (fin + succès
  : +32 = 1, +36 = 1). La lecture construit la page depuis `paint\` ; l'écriture range les places utilisées et efface
  les vides.
- **LB / RB** : pris seulement si la mise à jour de la grille (sub_82905738) a tourné il y a moins de 0,1 s. Dans le
  gestionnaire (82911BE0), il faut aussi l'état 0 et la grille à l'état 0 ou 4 (0 vu au repos dans le journal de la
  sonde 2). Les boutons ne sont jamais cachés au jeu.
- **Changement de page** :
  1. la page quittée est enregistrée (page 1 : seulement si elle a changé ; copie dans
     `SaveBackups\paint_page1_<date>`, sommes vérifiées, `.tmp` renommé, puis relecture vérifiée) ;
  2. la nouvelle page est copiée dans le blob (PTM+104) ;
  3. PTM+28 = 34.
  - En cas d'échec, la page ne change pas.
- **Texte « LB PAGE n / 10 RB »** affiché en haut de l'écran tant que la grille est à l'écran (comme pour le choix des
  arènes).
- La sonde (`wwe12_paint_probe`, OFF) passe maintenant par ce fichier (`Wwe12PaintGrid` / `Wwe12PaintManager`).
- Lanceur de test : `tools/dev/lancer_test_paint_pages.bat` (journal `test_paint_pages.log`).

## 16. Statut (2026-12-18) : codé et validé

- **Validé par l'utilisateur** (« tout est bon je pense »), contrôlé par la Main :
  - page 1 = le dragon seul ;
  - page 2 = le logo Corre en place 7 (`paint\p02_s06.bin`, 0x50468 octets) ;
  - le vrai `.pt` est propre (sommes OK, mot final identique à la copie d'avant).
- **Corrections après le premier test :**
  - 0aba0f3 : vignettes blanches ou celles d'une autre page. Après l'état 34, on appelle sub_829086C0(écran, 1, 0)
    comme DELETE ; écran = +8 de *0x8324DF54. Toutes les remarques du premier test venaient de là.
  - 8012bb0 : une ligne de journal quand le jeu enregistre lui-même la page 1.
- **Reste à vérifier par l'utilisateur :**
  - après un redémarrage du jeu, le logo de la page 2 est toujours là ;
  - un CAW avec un logo d'une page 2-10 : la liste des logos du CAW montre la dernière page affichée dans le Paint
    Tool, et le logo se voit en match.

## 17. Liste des logos du CAW : toutes les pages (2026-12-18)

- **Demande** : ne plus devoir afficher la bonne page dans le Paint Tool avant de choisir un logo dans le CAW.
- **Choix** : pas de LB / RB dans le CAW. Sa liste montre à la suite les logos utilisés des 10 pages (page 1
  d'abord), comme la version finale de Kaiko (SvR 2011, même liste). Il n'y a plus de page à choisir ni d'état
  partagé avec le Paint Tool.
- **La liste du jeu** est la même que dans SvR 2011, avec les mêmes décalages :
  - adresse : *(0x8324E5A0)+56 ; constructeur sub_82A5DF50 ; chargement sub_82A5E1F8 (+16 étape, 7 = fini) ;
  - +28 nombre ; +32 types ; +112 / +192 textures ; +272 images de 0x10414 octets ; +0x1452A0 places ;
    +0x1452F0 ids ; +0x145340 en-têtes de 56 octets ;
  - fonctions de lecture : 82A5DCD8 type, 82A5DD08 / 82A5DD60 texture, 82A5DDE8 image, 82A5DE00 id, 82A5DE30 place,
    82A5DE60 / 82A5DE78 en-tête.
- **Fonctionnement** : quand le chargement finit, un index de toutes les pages est fait et +28 = leur nombre. Les
  fonctions de lecture répondent depuis cet index. Les 20 emplacements d'images servent de fenêtre : le logo n va à
  l'emplacement n % 20, et sa texture est remplie à nouveau par sub_82A56E18, seulement si aucun envoi n'est en
  attente (+20 == 0).
- **Exception** : deux écrans gardent un tableau par numéro de place (8293CE00 et 829584C0, listes du Paint Tool).
  Ils voient seulement la page affichée dans le Paint Tool, sinon ils mélangeraient les pages. Ils sont reconnus par
  l'adresse de retour (lr), ainsi que le nombre rendu par sub_828D5450.
- À l'ouverture du choix (82952790), la liste est refaite si les fichiers ont changé depuis son chargement.
- **À tester** : nombre > 20 dans le choix des logos du CAW, défilement, logo appliqué et vu en match.
