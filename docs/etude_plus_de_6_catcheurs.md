# Plus de 6 catcheurs sur le ring : état des lieux (étude, 2026-11-21)

Demande de Main (rêve d'iMrBurn), pour **après la 1.5**. Étude en lecture seule : rien compilé, rien lancé.
Sources : le code recompilé (`port/generated`), `image.bin`, la table des règles de `misc.pac` (lue sur la copie
locale du jeu, rien copié), nos notes (`docs/limit_breaking.md`, `docs/arbitre_special.md`, `docs/squash.md`) et une
recherche sur le web (rien téléchargé).

## En bref

- Le « 6 » n'est pas un seul réglage. Il est dans **trois endroits solides** : la liste des personnages du match
  (9 cases), la table des règles (6 places par fiche) et des centaines de boucles et de tests écrits pour 6.
- La mémoire n'est sans doute **pas** le premier mur sur PC : on sait déjà agrandir les tas du jeu.
- Personne n'a fait plus de 6 dans un jeu de la série SvR 2008 → WWE '13 (rien trouvé de public). Le seul exemple
  prouvé est un patch de **Here Comes the Pain** (PS2) qui monte à **8**, en prenant la place de l'arbitre.
- Première piste réaliste : **8 catcheurs** en réutilisant les **cases 7 et 8** de la liste (aujourd'hui deux
  personnages hors du ring), sans agrandir la liste. Premier test petit et mesurable : voir plus bas.

## 1. Où est gravé le « 6 »

| Endroit | Ce qu'on a vu | Ce que ça veut dire |
|---|---|---|
| **Liste des personnages du match** `0x8317B770` | 9 pointeurs : cases 0-5 = catcheurs, 6 = arbitre (rôle 1), 7-8 = deux personnages de rôle 4 (hors du ring). La variable suivante du jeu commence juste après (`0x8317B794`) | **969 fonctions** lisent cette liste. 169 la parcourent jusqu'à 9, 125 comparent avec 6. On ne peut pas l'allonger sur place |
| **Table des règles** (`misc.pac`, bloc `RUL`, 119 fiches de 108 octets, lecteur `sub_82A30590`) | Nombre de personnes à +0, puis **6 places de 3 octets** {numéro, équipe, genre}. 21 règles ont 6 personnes, aucune n'en a plus | Le format lui-même s'arrête à 6. Pour 8, il faut une fiche plus longue (lue par notre code), pas juste un chiffre changé |
| **Écran de sélection** | Les déplacements des manettes entre les places viennent de la fiche de règles + 24 (tables pour 1/3/5/7/8 personnes), la mise en page de + 52, les managers de + 79 (essais de l'arbitre spécial) | Il faudra des cases en plus à l'écran, ou choisir les catcheurs 7-8 ailleurs (notre menu, réglage) |
| **Manettes** | L'affectation des manettes (`sub_826E09D8`, `sub_826E0B18`) saute les rôles 1 et 3. La vibration connaît 8 manettes (`0x83248BD8[pad]`, pad < 8) | 4 manettes de joueurs suffisent. Les catcheurs en plus seraient à l'ordinateur |
| **Royal Rumble** | 30 entrants, mais le ring utilise les mêmes cases : un éliminé est remplacé par le suivant (entrée `'RREn'`, `sub_823317D8`, depuis `sub_82386168`, qui parcourt les 9 cases) | Le Rumble est donc lui aussi à **6 en même temps**. Il montera avec le reste, pas avant |
| **Arbitre** | Le travail d'arbitre (compter les tombés, DQ) va à **un seul** arbitre, la case 6 (vu avec l'arbitre spécial) | Ne pas toucher à la case 6 : notre version garde l'arbitre, contrairement à HCTP |
| **Caméra, IA, collisions, barres de vie, fin de match** | Pas encore regardé un par un : ce sont les 125 fonctions qui comparent avec 6 et les 169 boucles jusqu'à 9 | C'est le gros du travail : chaque test « < 6 » oublie les catcheurs en plus |

Petit outil d'étude (scratchpad, pas dans le dépôt) : un script qui liste toutes les fonctions qui utilisent la
liste `0x8317B770` et leurs tests avec 6 ou 9. Il se refait en quelques minutes si besoin.

## 2. Ce qu'il faudrait agrandir

1. **Rien à agrandir pour 8, si on prend les cases 7 et 8.** Les boucles « jusqu'à 9 » (collisions, positions,
   mises à jour, Royal Rumble) voient déjà ces cases. Il faut seulement que ces deux personnages soient des
   catcheurs (rôle 0, modèle, prises, IA) au lieu de leur rôle 4.
2. **Les tests « < 6 »** (125 fonctions) : il faut les trouver un par un et leur faire voir les cases 7-8. Avec un
   crochet par fonction, ou mieux, par un petit changement au moment de la génération du code.
3. **Plus de 8** (10 et plus) : déplacer la liste ailleurs dans la mémoire (une nouvelle liste plus longue) et
   changer ses 1 098 adresses dans le code. C'est faisable mécaniquement dans un portage recompilé (le code est du
   C++ généré), mais tous les « case 6 = arbitre » et « cases 7-8 » codés en dur seraient alors à revoir. C'est un
   chantier long, pour une 2.x.
4. **Fiche de règles** : une fiche « 8 personnes » à nous, lue par notre crochet (comme pour l'arbitre spécial).
5. **Écran de sélection et barres de vie** : des cases en plus. Dans HCTP, les plaques des barres de vie n'avaient
   que 6 places : l'auteur a dû leur ajouter une zone à part.

## 3. Mémoire

- La 360 n'avait que 512 Mo, d'où les plafonds. Sur PC, on agrandit déjà les tas du jeu (`wwe12_heap_grow`, tas
  12 de +16 Mo et 15 de +4 Mo, pour 50 catcheurs ajoutés) et on sait voir ce qui manque (`wwe12_heap_probe` écrit
  « PhysicalHeap::Alloc / heap N failed » ; `wwe12_heap_watermark` montre le remplissage).
- Ce que coûte un catcheur de plus sur le ring (modèle, textures, motions) n'est **pas mesuré**. Ce sera la première
  mesure : remplissage des tas avec 6 catcheurs, puis avec 8.
- Le répertoire des motions (`sub_8246E3B0`) est rempli pour les catcheurs du match. Plus de catcheurs = plus de
  motions chargées. Ce bloc a déjà cassé une fois (crash du Royal Rumble, 1.4.1) : à surveiller.

## 4. Ce que d'autres ont fait (web, rien téléchargé)

- **SvR 2008 PS2 avec 8 ou 10 catcheurs : rien trouvé** (Smacktalks, YouTube, GameFAQs, forums PCSX2, codes
  pnach). Le jeu d'origine a un Royal Rumble « 10 hommes » (10 entrants, 6 sur le ring au plus) : c'est peut-être
  de là que vient le « 10 ». Une seule question sans réponse sur Smacktalks (« 2 catcheurs de plus, pour en avoir
  8 ? »). Compte X du moddeur donné par l'utilisateur : `https://x.com/a050651`. **Illisible sans être connecté**
  (X demande un compte, aucun miroir ni moteur de recherche ne le montre) : rien de confirmé. Pour avancer :
  l'utilisateur ouvre le compte connecté et copie les messages ou vidéos utiles, ou demande au moddeur quelle
  version du jeu et quelle méthode (patch de l'exécutable, codes pnach, fichiers modifiés).
- **Le seul exemple prouvé : Here Comes the Pain (PS2), 8 catcheurs**, projet « smackdown-hctp-8player » de
  TahirrMirza sur GitHub (licence MIT, octobre-novembre 2026, d'après ses propres documents) :
  - le jeu avait déjà 8 cases de personnages et de manettes ; le plafond était dans les menus et dans environ
    **80 limites 5 / 6 / 7 écrites en dur** ;
  - il a réutilisé deux fiches de match inutilisées (bataille royale à 8, échelle à 4 équipes de 2) et monté les
    boucles de 6-7 à 8 (chargement des personnages, mémoire, textures) ;
  - ce qui a cassé : une case vide dans un tableau de 7 (lecture de 192 Ko par-dessus la mémoire du système), un
    numéro de catcheur invalide (boucle infinie), la boucle des finishers, les revanches (objets d'affichage
    périmés), les plaques des barres de vie (6 seulement) ;
  - ce qui reste : **plus d'arbitre** (sa case est devenue un catcheur), seulement 2 modes à 8 (Royal Rumble, tag,
    Elimination Chamber restent à 6), zoom de la caméra à revoir ;
  - la mémoire n'était pas la limite (environ 17 Mo de libres).
- SvR 2009 / 2010 / 2011, WWE '12, WWE '13 : aucun mod à plus de 6 trouvé. Le 8 officiel n'arrive qu'avec WWE 2K18.

## 5. Plan par paliers

**Palier 0, premier test petit et mesurable (1 séance, rien de visible pour les joueurs).**
Un réglage de développement : dans un match à 6 (6-man tag ou Elimination Chamber), donner aux cases 7 et 8 deux
catcheurs du roster au lieu de leurs personnages de rôle 4. On mesure :
1. le jeu tient-il (pas de plantage au chargement ni dans la première minute) ;
2. les deux catcheurs en plus sont-ils dessinés, bougent-ils, peuvent-ils être frappés ;
3. le remplissage des tas (`wwe12_heap_watermark`) et les images par seconde (benchmark), avec 6 puis 8.

Avant de demander ce test : lire `sub_822CDF78` (création des personnages) et ce que deviennent les cases 7-8
(qui sont-elles, qui les crée, qui les remet à leur rôle), pour que le test ait une vraie chance de marcher.

**Palier 0 : préparé le 2026-11-22 (ordre de la 2.0 validé par iMrBurn), pas encore compilé ni lancé.**
- Ce qu'on a lu dans le code :
  - `sub_822D23A0(chargeur, case, fiche)` demande chacun des 9 personnages du match. La fiche fait 80 octets :
    - +0 = catcheur × 100 + tenue ;
    - +4 = la personne (0-5 les catcheurs, 40 l'arbitre, 41-42 les deux en plus) ;
    - +5 = la case ;
    - +6 = le rôle (0 catcheur, 1 arbitre, 3 arrivée en cours de match, 4 en plus) ;
    - +8 = 1 pour les catcheurs et l'arbitre, 0 pour les deux en plus ;
    - +16 = la classe (1 = humain pour les 9) ;
    - +20 = le tas mémoire (30 + case) ;
    - +32 à +63 = la position de départ.
  - `sub_822D0618` fabrique le personnage. Avec le rôle 4, il laisse de côté presque toutes les pièces d'un
    lutteur (prises, IA, dégâts…). Avec le rôle 0, il les met toutes. La classe et la taille restent les mêmes.
  - `sub_822CE4A0` remplit la liste `0x8317B770` à partir des mêmes fiches.
  - Les tas mémoire (table `0x83073260`) : 30-35 = 1 152 Ko (cases 0-5), 36 = 544 Ko (arbitre), 37-38 = 492 Ko
    (cases 7-8). Ce ne sont que les tas propres à chaque case. Les tas 18-23 (6 × 1 088 Ko) et 27-29 servent peut-être
    aussi aux personnages : à surveiller dans les « [heaps] ».
  - Les cases 6-8 sont créées au premier match puis gardées. Le test doit donc être le **premier match** après
    le lancement.
- Le réglage : `wwe12_dev_eight_wrestlers` (coupé par défaut), dans `port/src/native/wwe12_dev_eight_wrestlers.cpp`,
  appelé par une ligne du crochet de `sub_822D23A0` (`wwe12_discord.cpp`). Il ne touche que les fiches des cases
  7-8 encore au rôle 4 :
  - +0 = un catcheur de `wwe12_dev_eight_ids` (« 12302,13902 » par défaut) ;
  - +6 = 0 ;
  - +8 et +9 recopiés de la case 1.
- Lanceur : `tools/dev/lancer_test_8catcheurs.bat` (données `wwe12_test`, journal `test_8catcheurs.log`). Il
  agrandit les tas 37 et 38 de 660 Ko et suit le remplissage des tas. Faire un 6-MAN TAG ou un ELIMINATION
  CHAMBER en premier match, jouer 2 minutes, quitter.
- Ce qu'on lit dans le journal :
  - `[eight] slot N` : chaque fiche avant / après ;
  - `[eight] list` toutes les 10 s : les 9 personnages, leur rôle (+3428) et leur position ;
  - `[eight] heaps` : le tas de chaque case ;
  - `[perf]` toutes les 10 s : les images par seconde ;
  - `[heaps] … failed` : la mémoire qui manque.
- Ce qui peut arriver, et ce qu'on en apprend :
  - plantage au chargement : il manque de la mémoire ou une case dans un tableau à 6 (voir `[heaps]` et la trace
    de plantage) ;
  - les deux catcheurs restent hors du ring ou figés : leur position de départ et leur comportement « en plus »
    viennent d'ailleurs (la personne 41-42, le rôle remis à 4 : voir `[eight] list`) ;
  - ils se battent : le palier 1 peut commencer.

**Test 1 du palier 0 (2026-11-22, joué par iMrBurn, 3 contre 3 en premier match, 2 min) : rien de visible.**
- Journal : les fiches 7-8 ont bien été changées quand le jeu les a demandées. Elles se suivent bien, à 80 octets
  l'une de l'autre : la 7 est 480 octets (6 × 80) après la case 1. Les tas 37-38 ont été agrandis à 1 152 Ko.
- Mais les deux personnages sont restés au **rôle 4**, sur le sol hors du ring (y 0, z -880, les catcheurs sont à
  y -120), et ne bougent pas.
- Les 446 lignes « PhysicalHeap::Alloc unable to alloc » sont **normales** : elles viennent toutes du démarrage
  (10:31:26, 80 s avant le match), et on trouve le même nombre (446 ou 892) dans les autres journaux de test.
- Images : environ 600 présentées en 10 s (60 / s), comme d'habitude (seulement 6 catcheurs à l'écran).
- Ce que dit le code :
  - Avec le rôle 4, le jeu fabrique une variante du lutteur (`sub_823A3310` appelle le constructeur
    `sub_82213DB0`, puis change sa table de fonctions). Avec le rôle 0, il fabrique le lutteur normal, et
    +3428 = rôle de la fiche = 0.
  - `sub_826DD2C0` cache les personnages au rôle 4 (+1736 / +1752 = 1) et leur redonne le rôle de la table des
    participants du jeu (`[0x8322DD44]` + 528 + case × 80). Mais il ne s'occupe que de ceux qui sont **déjà** au
    rôle 4.
  - Donc nos deux personnages ont été fabriqués au rôle 4 : la fiche lue au moment de la fabrication n'était plus
    la nôtre, ou la fabrication s'est faite à partir d'une autre copie.
- Pas suivant (prêt à compiler) :
  - un crochet sur `sub_822D0618` (la fabrication elle-même) remet la fiche des cases 7-8 au rôle 0 juste avant ;
  - la même chose dans l'entrée de la table des participants, si c'est une autre fiche ;
  - le journal dit ce qui a été fabriqué : `[eight] making / made`, avec la classe, le rôle et « caché » ;
  - réglage `wwe12_dev_eight_place` (activé) : les deux catcheurs partent de la place des cases 2 / 3, décalés de
    60, au lieu du sol hors du ring.

**Test 2 (2026-11-22, même match) : toujours rien de visible, mais on avance.**
- Les cases 7-8 sont **fabriquées au rôle 0**, avec la classe des catcheurs (82004220, comme les cases 0-5).
- 10 s plus tard, elles sont **de nouveau au rôle 4**, à leur place hors du ring. Et c'est bien le même personnage :
  la classe est restée celle d'un catcheur.
- La fiche est l'entrée de la table des participants du jeu (même adresse). Le jeu remet son octet +6 à 4 après
  la fabrication, probablement en recopiant la table d'un bloc. Puis `sub_826DDC30` / `sub_826DD2C0` recopient ce
  rôle dans le personnage (+3428), et le code du rôle 4 le replace hors du ring. Aucune écriture d'un seul octet ne
  le fait (cherché dans le code) : il faut donc prendre le coupable sur le fait.
- « +1736 / +1752 = 1 » ne veut pas dire « caché » : l'arbitre, bien visible, a la même valeur.

**Essai 3 (prêt à compiler)** :
- toutes les 100 ms, la fiche 7-8 et le personnage sont remis au rôle 0 s'ils sont repassés à 4 (`[eight] force`) ;
- le piège matériel `wwe12_pin_trap` (registre DR2, sur `wwe12_watch_addr`, réglé tout seul sur la fiche 7)
  donne le code du jeu qui réécrit la fiche (`[compte] adresse surveillee … wwe12.exe+X`) ;
- la liste des 10 s dit si le personnage de la case est bien celui qu'on a fabriqué.

**Essai 3 (2026-11-22, capture d'iMrBurn) : les deux personnages sont dans le ring !**
- Ce sont **les deux commentateurs** (la case 7-8 = la table des commentateurs). Remis au rôle 0 toutes les
  100 ms, ils sont restés dans le ring à la place prévue, mais avec leur apparence de commentateurs et sans bouger.
  La table des commentateurs est restée vide.
- Le piège DR2 a trouvé le coupable : `sub_828C38E0`, une étape de mise en place du match (appelée par
  `sub_828E5C08` / `sub_828E5DA0`). Environ 150 ms après la fabrication des personnages, elle vide l'entrée
  (`sub_824C0F90`) puis la remplit à nouveau à partir des personnes 41-42 : numéro 15006 / 15306, rôle 4.
- Images : 60 / s, comme d'habitude.

**Essai 4 (prêt à compiler)** :
- crochet sur `sub_8268B380`, la fonction par laquelle le jeu lit une entrée de la table (84 appels). Chaque
  lecture des entrées 7-8 les retrouve en catcheurs (numéro, rôle 0, place). Le modèle et ce qui suit devraient
  donc suivre ;
- réglage `wwe12_dev_eight_persons` (vide par défaut) : changer la « personne » des cases 7-8 sans recompiler, si
  l'IA dépend de la personne (les commentateurs n'ont sans doute pas d'IA de lutteur).

**Essai 4 (2026-11-22) : gel au chargement du match.**
- Le « premier match » était le **match de démonstration de l'écran-titre** (un 1 contre 1 : cases 0, 1, 6, 7, 8).
  Il a été modifié lui aussi : les cases 7-8 y ont été refabriquées 3 fois de suite.
- Pendant la préparation du vrai match (règle 4), le crochet de lecture a de nouveau changé les entrées 7-8 avec
  les fiches de la démo. Juste après, le chargement s'est figé : plus d'image pendant 1 minute, puis la fenêtre a
  été fermée (`hang_trace.txt`).

**Essai 5 (prêt à compiler)** :
- seulement dans un match où les cases 2 à 5 sont demandées aussi (6 catcheurs) : la démo et les 1 contre 1 ne
  sont pas touchés ;
- tout est oublié quand un match demande la case 0 (nouveau match) ;
- le crochet de lecture, la refabrication et la remise à 0 n'agissent que pour ce match, et la lecture seulement
  dans les 10 s qui suivent la fabrication des cases 7-8 (le temps des reconstructions de la mise en place).

**Essai 5 (2026-11-22) : pas de gel, mais toujours les deux commentateurs, immobiles.**
- Le numéro de catcheur dans la fiche ne suffit pas. L'apparence et le comportement viennent de la **personne** du
  match.
- La table des personnes (`sub_8267CD30` → `sub_82686058` : `[0x8317C84C]` + 132 + n × 48) a **43 places**. Une
  personne contient : +16 = catcheur × 100 + tenue (51200 = vide), +8 = la case, puis +21 / +22 / +23 / +45.
- `sub_828C38E0` reconstruit les fiches à partir des personnes.
- La correspondance case → personne vient de `sub_8268B218` (15 appelants) : cases 0-5 = personnes 0-5, case 6 =
  40 (arbitre), 7-8 = 41-42 (les commentateurs). Les personnes 6 à 39 servent aux entrants du Royal Rumble.

**Essai 6 (prêt à compiler)** :
- crochet sur `sub_8268B218` : cases 7-8 → personnes 6-7 (réglage `wwe12_dev_eight_persons_map`, activé) ;
- les personnes 6-7 sont remplies en copiant les personnes 2 et 5 (une de chaque côté : un 3 contre 3 devient un
  4 contre 4), avec les catcheurs de `wwe12_dev_eight_ids` et leur propre case (+8).

**Essai 6 (2026-11-22) : plantage au chargement du match.**
- Les personnes 6-7 ont bien été remplies (copies des personnes 2 et 5, catcheurs 123 / 139), et les cases 7-8
  pointaient bien vers elles (`sub_8268B218`, appelée depuis `sub_82A38C94`, puis `sub_823DEB04`).
- Puis, pendant le chargement : « PhysicalHeap::Alloc unable to alloc » et une lecture à l'adresse 0x18
  (`crash_trace.txt`).
- La fonction en cause est `sub_82837EC8`, dans la chaîne `sub_823BD9A8` → `sub_823BD730` → `sub_823BD528` →
  `sub_823BBFA8` → `sub_82839848` → `sub_82837EC8`. C'est le chargement du modèle 3D d'un personnage. Elle demande
  de la mémoire physique (`sub_82A9C000`) pour une taille = nombre × pas, lue dans une table de fiches de 184 octets
  par index (r25 = 9 au moment du plantage). La demande est refusée et le résultat vide est utilisé.
- Lecture : c'est le mur attendu, une table du chargeur de modèles prévue pour les personnes habituelles (6 catcheurs,
  l'arbitre, les 2 commentateurs). Pour les personnes 6-7, l'entrée n'existe pas ou est vide, ou alors la mémoire est
  trop juste. À noter aussi : le lanceur de test prend 20 Mo de plus pour les tas 12 et 15 (`--wwe12_heap_grow_from=0`),
  ce qui ne sert à rien ici.
- **Prochaine étape : une étude sans test** de ce chargeur (`sub_823BD528` / `sub_823BBFA8` / `sub_82839848` : qui
  remplit la table de 184 octets, combien d'entrées, à partir de quoi). Le but est de trouver comment le Royal Rumble
  charge ses entrants (personnes 6-39) et de faire pareil. Plus d'essai à l'aveugle avant cela.

**Étude du chargeur de modèles (2026-11-22, lecture seule, demande de Main)**
- `sub_82839848` ne gère pas des cases : il **lit un fichier de modèle 3D** (1 919 lignes). La table de 184 octets
  est la liste des morceaux du modèle, et son nombre vient du fichier. r25 = 9 était le **n° du morceau**, pas une
  case. Ce n'est donc pas un tableau à 6.
- La mémoire des morceaux vient de `sub_82A9C000` → `sub_821AC5E8(taille, étiquette)`, l'allocateur du jeu par
  catégories (mémoire physique, comme `XMemAlloc` sur Xbox). C'est lui qui a été refusé.
- **Cause la plus probable du plantage** : nos deux catcheurs par défaut (12302, 13902) étaient **déjà dans le
  match** (cases 3 et 1). L'écran de sélection interdit de prendre deux fois le même catcheur, donc le chargeur n'est
  sans doute pas fait pour charger deux fois le même modèle.
- Royal Rumble : il garde les mêmes 6 cases. Les personnes 6-39 sont la file des entrants, chargés à la place d'un
  éliminé (entrée `'RREn'`, `sub_82386168`). Il ne charge donc jamais plus de 6 catcheurs à la fois. Il n'y a pas de
  recette toute faite pour 8, mais la place pour 43 personnes existe.
- Ce qu'il faut pour 4 contre 4 / fatal 8-way, d'après les essais :
  - cases 7-8 = personnes 6-7 (`sub_8268B218`), remplies en vrais catcheurs, **jamais en double** ;
  - plus de commentateurs à la table (leurs cases sont prises) ;
  - tas 37-38 agrandis ;
  - la mémoire physique à surveiller (`[heaps]`, « PhysicalHeap ») ;
  - puis les tests « < 6 » (IA, caméra, barres de vie, fin du match).

**Essai 7 (prêt, petit et ciblé)** :
- les cases 7-8 prennent les deux premiers catcheurs de `wwe12_dev_eight_ids` qui ne sont **pas déjà dans le
  match** (liste de 10 numéros vus dans les journaux) ;
- le lanceur n'agrandit plus les tas 12 / 15 (20 Mo inutiles).
- S'il plante encore au même endroit, la cause est la mémoire physique, et il faudra la mesurer.

**Essai 7 (2026-11-22) : même plantage**, alors que les catcheurs ajoutés n'étaient pas en double (102 et 107).
Ce n'était donc pas le doublon. C'est bien une demande de **mémoire physique** refusée pendant le chargement du
modèle de la case 7.
- La mémoire « physique » du jeu est celle de la console : **512 Mo**, simulés par le SDK
  (`recomp/rexglue-sdk/src/system/xmemory.cpp`). Les tas du jeu, faits au démarrage, et ses demandes de mémoire
  physique (`sub_821AC5E8`) se la partagent.
- Le PC a bien plus de mémoire, mais le jeu ne voit que ces 512 Mo, découpés comme sur la Xbox (adresses sur 32 bits).
- Pistes, une fois la taille et le genre de mémoire connus :
  - redécouper les 512 Mo (les tas du jeu en gardent beaucoup, souvent à moitié vides : voir `[heaps]`) ;
  - sortir de ces 512 Mo des choses à nous.

**Essai 8 (prêt)** : crochet de journal sur `sub_821AC5E8`, seulement pendant le match à 8. Il note la taille
refusée, ses attributs, l'appelant et ce qu'il reste de mémoire physique (pages de 4 Ko / 64 Ko / 16 Mo). Il ne change
rien au jeu : il sert à choisir la bonne piste.

**Essai 8b (2026-11-22) : la mesure.** « [eight] memory refused: 50016 bytes (48 KB), attributes B2800000 |
4K pages 106041 of 130304 free; 64K pages 4556 of 8192 free; 16384K pages 31 of 32 free ».
- Ces compteurs sont ceux de trois « vues » qui se partagent les **mêmes** 512 Mo : environ 227 + 95 + 16 = 338 Mo
  pris, donc environ 170 Mo libres. Refuser 48 Ko n'est donc pas un manque de mémoire en général.
- Cause probable : le jeu demande sa mémoire physique avec une **plage d'adresses** (min / max) dans
  `MmAllocatePhysicalMemoryEx` (SDK, `xboxkrnl_memory.cpp`), et cette plage est pleine. Sur Xbox, c'est une
  contrainte du matériel ; sur PC, elle ne sert à rien.

**Essai 9 (prêt, demande une compile du SDK)** :
- patch `port/patches/rexglue-sdk-physical-any-range.patch` :
  - le refus donne maintenant la taille, la plage et les pages vraiment libres des 512 Mo ;
  - avec le réglage `physical_alloc_any_range` (coupé par défaut), une demande refusée dans sa plage est
    réessayée sur toute la mémoire ;
- notre code n'allume ce réglage qu'une fois les cases 7-8 reliées, jamais au démarrage. Au démarrage, le jeu
  sonde la mémoire jusqu'au refus : ce sont les 446 refus de chaque lancement.

**Essai 9 (2026-11-22) : RÉUSSI, 8 catcheurs dans le ring** (capture d'iMrBurn : Triple H, Kane, Sheamus,
Cena, Orton, Alberto Del Rio, Christian, Rey Mysterio et l'arbitre), plus de plantage, 60 images / s. Plusieurs
demandes ont été placées hors de leur plage (« given at … (any range) »). Il reste deux défauts :
- les cases 7-8 ne bougent pas, en 6-man tag comme dans un match à l'échelle à 6 (sans équipes) : ce n'est donc pas
  la règle du partenaire qui attend ;
- en tag, le match a fini en DQ : il y avait trop d'hommes de chaque équipe dans le ring.

**Essai 10 (prêt)** :
- le cerveau d'un personnage (`sub_8232E3B0`, `[cerveau+32]` = le personnage) n'agit que si +1044 ≠ 0 et
  (+1096 = 0 ou motion libre 1350). C'est le piège de l'arbitre spécial ;
- crochet, pour les cases 7-8 seulement : leurs champs notés toutes les 5 s ; après 2 s hors de la motion 1350 avec
  +1096 actif, Free (`sub_8247C670`) et +1096 = 0 ;
- la liste des 10 s compte les mises à jour du cerveau de chaque case. Zéro pour 7-8 voudrait dire que leur
  cerveau n'est jamais lancé : il faudra alors chercher ailleurs.

**Essai 10 (2026-11-22, échelle à 6)** : « le match bug au début, puis ils se téléportent sur le ring et ne bougent
pas ».
- Le cerveau des cases 7-8 tourne bien (545 et 490 mises à jour en 10 s), mais elles restent dans la motion 20150
  (pose d'attente des personnages hors match, celle de l'arbitre), avec +1096 = 1, et y retombent juste après
  chaque Free.
- La cause : `sub_823B8028(obj)`, appelée en premier par la mise en place du match `sub_823B83B8`, parcourt la
  liste des personnages **hors match** de cet objet (+8 + 4 × i, nombre à +120). Pour chacun : place (+752..760),
  pose 20150, et une pièce de comportement 'YaFH' qui le garde dans cette pose. Les cases 7-8 réutilisent les objets
  des commentateurs : elles étaient encore dans cette liste.

**Essai 11 (prêt)** : crochet sur `sub_823B8028`. Pendant l'appel seulement, les personnages des cases 7-8 sont
retirés de la liste ; elle est remise telle quelle après. Journal : « [eight] outside-the-match list … ».

**Essai 11 (2026-11-22)** : toujours immobiles. Pire, les cases 2 et 5 sont parties hors du ring : la liste de
`sub_823B8028` contient tous les personnages placés au début du match (8 dans une échelle à 6 + 2), pas seulement
ceux hors match. **Essai 11 annulé.**

**Essai 12 (prêt)** :
- `sub_826DDC30` lance, case par case (0 à 8), `sub_826DD3F0(obj, case)`. Elle « active » un personnage si son
  rôle convient au mode (+12 : mode 1 = rôles 0-3) : +1736 = +1752 = 0, `[+1028]` = 0 (les drapeaux « hors match »),
  sa case, sa personne, son équipe, sa place dans la liste, et le départ de sa motion.
- Quand elle passait sur les cases 7-8, le jeu venait de remettre leur rôle à 4 (reconstruction de la table) :
  elles étaient sautées, et restaient figées dans la pose 20150.
- Crochet : juste avant `sub_826DD3F0` pour les cases 7-8, leur rôle repasse à 0. C'est le jeu lui-même qui les
  active comme des catcheurs.

**Essai 12 (2026-11-22)** : toujours figés, et aucune ligne « activating » : `sub_826DD3F0` ne sert pas dans ce
type de match. L'activation des catcheurs passe ailleurs.

**Idée d'iMrBurn : cloner un catcheur de l'ordinateur.** Elle ne règle pas le fond :
- un clone doit lui aussi occuper une case de la liste des 9, et les seules libres sont 7-8, celles que le jeu traite
  comme « hors match » ;
- copier l'objet d'un catcheur (4 640 octets) partagerait ses pièces (cerveau, motions, modèle), qui sont des
  pointeurs inscrits dans les gestionnaires du jeu.
Le vrai mur reste le code qui veut dire « cases 0-5 = catcheurs ».

**Essai 13 (prêt, mesure)** : 20 s après la fabrication, une fois par match, l'objet de la case 7 est comparé mot à
mot à celui de la case 4 (un catcheur de l'ordinateur). Les mots qui diffèrent et qui ressemblent à des drapeaux ou à
des états sont notés (« [eight] slot 4 vs slot 7 »). Ils montreront ce qui marque encore la case 7 comme hors match.

**Essai 13 (2026-11-22, mesure)** : 55 mots diffèrent entre la case 4 (catcheur de l'ordinateur) et la case 7. Le
plus parlant : **+3468 = 4 / 7**. C'est le champ que vérifie `sub_8295C618`, qui distribue les programmes de
comportement du match : seulement si +3468 < 7 (une table de 7 places). +3468 vient de l'octet +7 de la fiche, ou de
la case quand cet octet vaut FF (le cas de tout le monde ici). Les cases 7-8 avaient donc 7 et 8 : aucun programme.
(Autres différences, à revoir si besoin : pointeurs propres +2336 / +3044 / +3400 à 0, FFFFFFFF à +1924 / +2180 /
+2536 / +2988, compteurs +3028..+3040 à 7.)

**Essai 14 (prêt)** : octet +7 de la fiche des cases 7-8 = 6, et +3468 du personnage = 6 (remis toutes les 100 ms).
Les deux sont alliés entre eux pour cette table.

**Essai 14 (2026-11-22)** : « Triple H (case 7) ne bouge pas, Kane (case 8) bouge mais ne fait rien ». La case 8
sort enfin de la pose 20150 (motion 219, +1096 = 2), puis y revient. Lecture : la table des programmes a **une place
par valeur** de +3468. Les deux cases avaient 6, et la 8, réglée après la 7, a pris la place. Avec les cases 0-5 sur
0-5, il ne reste que la place 6. Cette table limite donc à **7 catcheurs avec IA**, sauf à l'agrandir.
(Dans la comparaison, le pointeur +3400 est rempli pour la case 4 et vide pour la 7 ; il est écrit par
`sub_821E3238` / `sub_821E1D80` / `sub_821E2B98` : à suivre.)

**Essai 15 (prêt, vérification)** : seule la case 7 reçoit la place 6, la case 8 garde 8. Attendu : la case 7 bouge
comme Kane, et la 8 reste figée.

**Essai 15 (2026-11-22) : hypothèse confirmée.** « Triple H (case 7) a fait comme Kane à l'essai d'avant ». La table
des programmes a bien une place par valeur de +3468, et la place 6 est la seule libre.

**Pour 8 catcheurs avec IA : agrandir la table des programmes (étude à faire, sans test).**
- Elle est dans le gestionnaire `[0x8322E1B4]` + 8, aux places `[+ (12 + n) × 4]`, n < 7 (+48 à +72). Les champs
  suivants (+76…) sont pris : on ne peut pas l'agrandir sur place.
- Une dizaine d'**accesseurs** vérifient « n < 7 » puis lisent cette place (`sub_8295BE88`, `sub_8295BEB0`,
  `sub_8295C7F0`, `sub_8295C618`, `sub_8295D1C0`, `sub_8295C358`, `sub_8295BEE8`, `sub_8295D5D8`, `sub_8295C558`,
  `sub_82958020`, `sub_8295C0F0`, `sub_82956420`…).
- Plan :
  1. trouver qui crée les 7 objets de la table, et avec quelle fonction ;
  2. en créer 2 de plus de la même façon, à nous ;
  3. faire accepter 7 et 8 à chaque accesseur et les renvoyer vers ces 2 objets (crochets) ;
  4. remettre +3468 = 7 et 8 pour les cases 7-8.
  Environ 1 séance d'étude, puis 1 ou 2 essais.
- « Bouge mais ne fait rien » : avec la place 6, le personnage sort de la pose d'attente, mais il ne se bat pas.
  Il lui manque sans doute le choix d'une cible (des boucles « < 6 ») ou une autre pièce (le pointeur +3400, vide pour
  la case 7). À regarder après la table.

**Étude de la table des programmes (2026-11-22, lecture seule)**
- `[0x8322E1B4]` → objet de `sub_8295BA68`. Son +8 est le gestionnaire (76 octets, `sub_8295D6A0`) ; ses 7 derniers
  mots (+48 à +72) sont les places.
- Au chargement du match, `sub_8295C470` (appelé par `sub_8295BCF8`) met dans ces places 7 objets de 16 octets,
  faits par `sub_8295FC10(objet, [[gestionnaire+44]+8], [gestionnaire+40])` dans le tas `[gestionnaire+40]`.
- La place d'un personnage = son +3468. Tous les lecteurs vérifient « n < 7 » :
  - n dans r4 : `sub_8295BE88`, `sub_8295BEB0`, `sub_8295BEE8`, `sub_8295C0F0`, `sub_8295C358`, `sub_8295C558`,
    `sub_8295C7F0` ;
  - n = octet [r4+4] : `sub_8295D5D8` ; n = mot [r4+4] : `sub_8295D1C0` ;
  - n = +3468 du personnage du cerveau : `sub_8295DBE0` (à la création d'un cerveau : sa place, programmes 50 / 51).

**Essai 16 (prêt)** :
- après `sub_8295C470`, 2 objets de plus, faits de la même façon, dans le même tas (places 7 et 8, gardées par nous) ;
- chaque lecteur appelé avec n = 7 ou 8 tourne avec n = 6, pendant que la place 6 (libre : les cases 0-5 sont sur
  0-5) contient notre objet ; place 6 et n sont remis ensuite ;
- les cases 7-8 gardent +3468 = 7 / 8.
- Journal : « [eight] program table … places 7 and 8 made » et « program place N lent place 6 ».
- Reste ensuite le combat lui-même (choix de cible, pointeur +3400), si le programme ne suffit pas.

**Évaluation : garder l'arbitre ET les commentateurs, et ajouter des cases 9, 10… (exigence d'iMrBurn, 2026-11-22)**

Le palier 0 (cases 7-8 prises aux commentateurs) n'est qu'un banc d'essai. Le vrai but est de garder les 9 cases
(6 catcheurs + arbitre + 2 commentateurs) et d'en ajouter. Ce qu'il faut agrandir, et comment :

| Élément | Taille | Accès | Agrandir ? |
|---|---|---|---|
| Liste des personnages `0x8317B770` | 9 cases, la variable suivante juste derrière | **dans le code même** : 1 098 lectures dans 969 fonctions, sans fonction commune | Pas de crochet commun possible. Il faut transformer le code généré : déplacer la liste vers un tableau plus grand (toutes les adresses) et changer les boucles « < 9 » qui la parcourent. Faisable au moment de la génération du code, avec un outil à écrire ; la 2.0 Régénération y touche déjà |
| Table des participants (`[0x8322DD44]` + 528 + n × 80) | 9 fiches, d'autres champs derrière | par une fonction (`sub_8268B380`, 84 appels) | **Oui, par crochet** : fiches 9+ prises dans un tableau à nous |
| Correspondance case → personne (`sub_8268B218`) | 9 mots dans des tableaux **sur la pile** de 15 appelants | 15 fonctions | Difficile : chaque appelant n'a que 36 octets. Il faut un crochet par appelant, ou passer par la transformation du code |
| Table des personnes | 43 places, 6 à 39 libres hors Royal Rumble | par une fonction | **Déjà assez grande** |
| Tableaux du chargeur, par case (`[0x8317434C]` : n° à (36 + case) × 2, personnages à (case + 23) × 4…) | 9 cases | dans le code | Même problème que la liste : transformation du code |
| Tas par case (30-38) | table des tailles à 45 places, toutes prises | `[fiche+20]` | Les cases 9+ peuvent prendre un grand tas existant (12 ou 15, agrandis) au lieu d'un tas à elles. À vérifier |
| Table des programmes (IA) | 7 places | 10 fonctions | **Fait** (essai 16, par prêt de la place 6) ; extensible à 9, 10 |
| Mémoire physique | 512 Mo | SDK | **Fait** (patch du SDK, essai 9) |
| Boucles « < 6 » (IA, cibles, caméra, barres de vie, tag, fin du match) | 125 fonctions | dans le code | À voir une par une, ou par la même transformation du code |

**Verdict honnête**
- **Faisable, mais c'est un gros chantier** : il passe par une **transformation du code généré** (adresses de la
  liste et de quelques tableaux par case, bornes de boucles), pas par des crochets seuls. Estimation : **10 à 20
  séances**, risque élevé (plantages subtils dans des modes peu joués). C'est un travail de 2.x, après la 2.0
  Régénération, avec qui il faut s'accorder : elle refait justement le code généré.
- **Étape intermédiaire recommandée** : 8 catcheurs **avec l'arbitre**, sans les modèles des commentateurs (les cases
  7-8, ce qu'on fait déjà). À vérifier en jeu : leurs **voix** continuent sans doute, car le commentaire audio ne
  dépend probablement pas de leurs modèles à la table. Cette étape rend jouables des matchs à 8 bien plus tôt, et
  presque tout ce qu'elle demande (IA, mémoire, barres de vie, fin du match) resservira au grand chantier.
- 10 catcheurs : même chantier que 9, une fois la liste agrandie.

**Le mod « SvR 08 Ultimate PS2 Edition » de a050651** (son Discord, salon changelog, lu le 2026-11-22 dans le
navigateur d'iMrBurn) annonce « 7-Man + 8-Man Battle Royals with HUD for all 8 », six types de match à 5 et WarGames.
La méthode n'est pas expliquée : il ne publie que des codes PCSX2 (pnach), et son mod tourne sur PS2. On en retient que
8 catcheurs est faisable dans un jeu Yuke's de cette famille, et que l'affichage (barres de vie) doit être refait aussi.
À faire : lui demander sa méthode (les cases du match, la mémoire, l'affichage). Rien de ce mod ne va dans le dépôt.

**Idée d'iMrBurn (2026-11-22) : de vrais types de match à 8** (4 contre 4, combat à 8, etc.). C'est le palier 1, à
faire dès que l'essai 6 montre deux vrais catcheurs qui bougent :
- 8-MAN TAG (4 contre 4) = la règle du 6-man tag (3 contre 3) + 2 personnes de plus, une par équipe (ce que fait
  l'essai 6) ;
- FATAL 8-WAY = la règle du 6-pack challenge + 2 personnes de plus, chacun dans sa propre équipe ;
- menu : de nouvelles lignes, ajoutées comme celles d'I QUIT et de SPECIAL REFEREE (`wwe12_match_modes.cpp`) ;
- choix des 2 catcheurs en plus : l'écran de sélection n'a que 6 places (sa mise en page). Première version : ils
  se choisissent ailleurs (réglage, notre page, ou au hasard). Ensuite, voir si l'écran peut avoir 8 places.

**Plan des risques (pour le palier 1)**

| Partie | Risque | Ce qu'on fera |
|---|---|---|
| Arbitre | Faible : on garde la case 6. Mais il ne regarde peut-être que les cases 0-5 (tombés, soumissions, DQ, sorties du ring) | Tester un tombé sur un catcheur des cases 7-8 ; si l'arbitre ne compte pas, trouver ses boucles « < 6 » |
| Caméra | Moyen : le cadrage suit les catcheurs. Elle peut ignorer les cases 7-8 (catcheurs hors de l'image) ou mal calculer son zoom (HCTP a dû revoir le sien) | Regarder les captures ; chercher les lecteurs de la liste dans le code de la caméra |
| IA | Moyen : les catcheurs à l'ordinateur choisissent une cible parmi les cases 0-5. Les deux en plus ne seraient alors jamais visés | Journal des cibles ; corriger les boucles de choix de cible |
| Barres de vie / noms | Moyen : l'affichage a sans doute 6 places, comme dans HCTP (6 plaques) | Pas de barre pour les cases 7-8 au début. Ensuite, ajouter des places |
| Fin du match / résultat | Élevé : le gagnant et l'écran de résultat ne connaissent sans doute que 6 places | Ne pas faire gagner les cases 7-8 au palier 1, puis corriger |
| Mémoire | Moyen : d'autres tas que 37-38 peuvent manquer | `[heaps]` ; agrandir au besoin (le PC a de la marge) |
| Entrées / sorties | Faible : les cases 7-8 n'ont pas d'entrée, elles sont déjà là | Rien au palier 0 ; plus tard, une entrée ou une arrivée en cours de match (rôle 3) |
| Univers, sauvegardes | Nul : rien n'est écrit | — |

**Palier 1, « match libre à 8 » (3 à 6 séances).** Fiche de règles à 8 lue par notre crochet, choix des catcheurs
7-8 (réglage ou notre menu avant le match), IA des catcheurs en plus, puis les tests « < 6 » qui comptent pour un
match libre : cible de l'IA, fin du match (tombé, soumission), barres de vie, caméra. Ce qui peut casser : la fin du
match qui ignore les cases 7-8, l'écran de résultat, les prises à plusieurs, les entrées (le jeu ne fait entrer que
6 catcheurs), la mémoire des motions.

**Palier 2, Royal Rumble à 8 en même temps (2 à 4 séances, après le palier 1).** `sub_82386168` et l'entrée
`'RREn'` parcourent déjà les 9 cases. Il faut que le remplaçant d'un éliminé puisse aussi aller en case 7-8, et que
le décompte des entrants les connaisse.

**Palier 3, plus de 8 (long, 2.x).** Liste déplacée et agrandie (1 098 adresses), « case 6 = arbitre » revu
partout, écran de sélection refait. Seulement si le palier 1 tient bien.

**Risques.** Élevé pour la stabilité tant que les tests « < 6 » ne sont pas tous vus : prévoir un réglage coupé
par défaut, comme pour l'arbitre spécial. Univers et sauvegardes non concernés tant qu'on ne touche qu'au match.

## Lecture du 2026-11-29 : la chaîne qui donne son programme d'IA à un personnage (lecture seule)

- **Gestionnaire** `[0x83175724]` (fait par `sub_822ECFE8(…, 12)` depuis `sub_821EF5F8`) : **12 objets de chargement** de
  48 octets (`sub_823BC030`, classe 0x8200BC14, mise à jour = `sub_823BD9E8`), 12 de 176 et 12 de 56 octets. Les cases
  7-8 ont donc bien leurs objets. [PROUVÉ]
- **Demande** : `sub_822ED298(gest, case, fiche, r6, r7, r8)` ; appelée par `sub_8268C3D0`, `sub_8268C578`,
  `sub_8268CA10`, toutes avec r7 = r8 = 0 et la fiche = `sub_8268B380` (notre getter réécrit). Si l'id de la fiche est
  ≤ 4999 (`sub_82A33158`), un autre chargeur (`sub_823BB078`, objets de 56 octets) ; sinon notre objet de 48 octets
  (`sub_823BB8D0` : +20 la fiche, +24, +16, +36 = r7, +40 = r8, état 1). `sub_8268C3D0` ne demande la case que si
  `[gest + (case + 21) × 4] ≠ 0` et `[[0x8317434C] + (case + 51) × 4] == 0`. [PROUVÉ]
- **Automate `sub_823BD9E8`** (état à +28 ; **correction** de la lecture précédente, qui avait le test de +108 à l'envers) :
  1 → `sub_823BD8A0` : met `[[obj+44]+108] = 0` ; avec +36 = 0 (toujours ici), rend 1 → état 2. Avec +36 ≠ 0, chargement
  à part (`sub_823BD730`) → état 3 → 6, **sans programme d'IA** (aucune demande du jeu ne le fait ici).
  2 → attend `[[obj+44]+16] ≠ 0` ; puis **+108 = 0 → état 4**, sinon 6.
  4 → crée le programme (`sub_8295D0E0` / `sub_8295D1C0`) → 5 ; 5 → attend `sub_8295BE88(gest IA, octet [fiche+4])`, la
  personne de la fiche (lecteur qui veut n < 7) → 6 → 7 → 8 (mise en place finale, `sub_823B4A70` ou `sub_8268BA30`) → 10.
- **Conséquence pour l'essai 16** (aucun « prêté » vu) : soit la demande des cases 7-8 n'est jamais faite (drapeaux de
  `sub_8268C3D0`), soit l'automate reste bloqué en 1 ou 2 (`sub_822ECAF8`, `[[obj+44]+16]`). La personne de la case 8
  (7, notre carte) ferait de toute façon échouer `sub_8295BE88` (n < 7) : le prêt de la place 6 la couvre déjà.
- **Essai suivant proposé (journal seulement)** : crochets de lecture sur `sub_822ED298` (cases demandées) et sur
  `sub_823BD9E8` (case = octet +5 de la fiche +20, état, `[[obj+44]+16]`, +108, à chaque changement). Un match à 6
  de 2 minutes suffit à voir où les cases 7-8 s'arrêtent.

### Essai 17 (2026-11-30, journal seulement, joué par iMrBurn) : le chargement n'est PAS le blocage

- Match à 6 : les cases 7 et 8 sont demandées (`sub_822ED298`, fiche de 44 octets de `sub_8268B370` à
  0xAEECBA10 + case × 44 : id 10202 / 10702, octet +4 = 7 / 8) et leur automate fait **2 → 4 → 5 → 6 → 7 → 8 → 10**, comme
  les cases 0-5 : le programme d'IA est créé (état 4 réussi) et sa place est prête (état 5, places 7 et 8 que nous
  créons depuis l'essai 16). [PROUVÉ]
- Ce qui reste différent : le « cerveau » des cases 7-8 repart sans cesse dans le mouvement 20150 (attente des
  personnages hors match) avec +1096 = 1 ; notre Free le remet à 0 toutes les 2 s et il y revient. Quelqu'un remet
  donc l'acteur « hors match » à chaque fois.
- Essai suivant proposé (18, journal) : le piège matériel DR2 (`wwe12_pin_trap`) sur +1096 de l'acteur de la case 7 une
  fois fait, pour attraper la fonction qui le remet à 1 (adresse + pile) ; sans rien changer d'autre.

### Essai 18 (2026-11-30, journal seulement, joué par iMrBurn) : qui remet la case 7 « hors match »

- Le piège DR2 sur +1096 de l'acteur de la case 7 : écrit à 0 pendant la mise en place (`sub_82A76590`, depuis
  `sub_8247BEB8`), puis **à 1 en boucle (environ 3 fois par image) par `sub_823C6BC0`** (wwe12.exe+4019AC1, `stw r4,68(r3)` :
  le réglage d'attente du composant de l'acteur à +1028, donc +1096). Ses appelants qui y mettent 1 : `sub_8232CEC8`
  (cerveau), `sub_82215C50` (méthode de la classe des catcheurs 0x82004220 et de celle des commentateurs 0x8200B4A0),
  `sub_82671840`, `sub_823A7438` (méthode d'un composant créé pour tous par `sub_822D0618`, qui teste `[acteur+3428]`). La pile
  n'a pas pu être remontée (la fonction est une feuille).
- **La vraie différence trouvée dans le même journal** : les cases 7 et 8 sont **faites avec le rôle 7 et 8**
  (« making slot 7: … role 7 », acteur +3428 = 7 / 8), alors que les catcheurs ont le rôle 0, l'arbitre 1 et les
  commentateurs 4. La remise en place du jeu (`sub_828C38E0`, depuis les personnes) écrit cet octet +6 ; notre code ne le
  remettait à 0 que s'il valait 4. Un rôle inconnu (7 / 8) fait sans doute traiter ces acteurs comme hors match.
- Essai suivant proposé (19) : remettre le rôle à 0 pour les cases 7-8 quelle que soit sa valeur (fiche +6 à la
  fabrication et dans Force, acteur +3428), avec le journal et le piège de l'essai 18 gardés.

### Essai 19 (2026-11-30, joué par iMrBurn) : le rôle n'était pas la cause

- Le rôle des cases 7-8 a bien été remis à 0 (fiche à la fabrication, acteur +3428 ; la fiche repasse à 7 / 8 deux fois
  puis reste à 0), mais rien ne change : mouvement 20150, +1096 = 1 réécrit en boucle par `sub_823C6BC0` (120 fois
  vues, même adresse). Le rôle 7 / 8 n'est donc pas ce qui les tient hors match.
- Essai suivant proposé (20) : un crochet sur `sub_823C6BC0` lui-même, qui note l'adresse de retour (l'appelant exact,
  `ctx.lr`) quand il écrit 1 pour les acteurs des cases 7-8 ; et, en option de test (cvar dev, coupée par défaut),
  refuser ce 1 pour ces deux acteurs, pour voir s'ils se battent alors.

### Essai 20 (2026-11-30, joué par iMrBurn) : bloquer l'attente ne suffit pas

- Appelants qui écrivent 1 pour la case 7 : **0x823A7488** (dans `sub_823A7438`, méthode du composant « Navi » de
  l'acteur, `sub_823A6C70`, étiquette 0x4E617669 : il met l'attente quand l'état `[[composant+52]+128]` vaut 4) et
  **0x8232CFE8** (dans `sub_8232CEC8`, le cerveau). Avec le 1 refusé, +1096 reste à 0 (vérifié) mais les deux restent
  dans le mouvement 20150 et ne bougent pas (iMrBurn : « rien n'a changé », pas de plantage).
- Lecture : +1096 n'est qu'un **symptôme**. L'objet du match lu par « Navi » (`[composant+52]`, état +128) dit « pas dans
  le match » pour les cases 7-8 ; le cerveau ne leur donne rien à faire, sans doute parce que les tables du match
  (règles à 6 places, équipes, cibles, tombés) ne comptent que 6 catcheurs. C'est le même mur que celui des cases 9+.
- Bilan des essais 15-20 : chargement, programme d'IA, rôle, attente : tout est maintenant pareil que les cases 0-5, sauf
  la place dans le match lui-même.

## PAUSE (2026-11-30, décision d'iMrBurn : « on va faire une pause, tant pis ») : reprise après la Régénération (2.0)

**Ce qu'on sait (essais 1-20)** :
- 8 superstars visibles sur le ring (cases 7-8 prises aux commentateurs), mémoire réglée (patch SDK
  `physical_alloc_any_range`, tas 37-38 agrandis), 60 fps.
- Cases 7-8 : chargement de l'IA complet (essai 17), programme d'IA et place (essais 14-16), rôle 0 (essai 19) :
  **pareil que les cases 0-5**.
- **Ce qui bloque** : l'objet du match lu par le composant « Navi » (`[composant+52]`, état +128 = 4) dit « pas dans
  le match » pour les cases 7-8, et le cerveau les laisse dans l'attente 20150 (essais 18-20). Les tables du match
  (règles RUL à 6 places, équipes, cibles, tombés, éliminations) ne comptent que 6 catcheurs. Même mur que les cases
  9+ : à reprendre avec la Régénération (listes à déplacer, bornes de boucles, tables par place).
- Essai non fait (a) : trouver qui remplit l'état +128 et le copier de la case 2 (1 séance ; ils bougeraient
  peut-être, mais le match ne les compterait pas).

**Options dev, toutes coupées par défaut** : `wwe12_dev_eight_wrestlers` (false ; tous les crochets du fichier
`wwe12_dev_eight_wrestlers.cpp` sortent aussitôt sans lui), `wwe12_dev_eight_block_wait` (false), cvar SDK
`physical_alloc_any_range` (false, mise à true seulement par ce code). Aucune n'est dans `wwe12.toml`. Le jeu normal ne
passe que par un test de cvar dans chaque crochet. Lanceur de test : `tools/dev/lancer_test_8catcheurs.bat`.

## Reprise : l'idée « enlever la limite de 512 Mo » (iMrBurn, 2026-12-04), étude courte

1. **La mémoire a-t-elle été un mur ?** Une fois seulement, et ce n'était pas un manque de place : aux essais 6-7, le
   jeu demandait de la mémoire physique **dans une plage d'adresses** pleine, alors qu'il restait environ **170 Mo
   libres** (essai 8b). Le patch SDK `physical_alloc_any_range` (essai 9) l'a réglé : 8 catcheurs, 60 images / s. Les
   tas 37-38 agrandis (`wwe12_heap_grow`) suffisent. Depuis (essais 10-20), **aucun refus de mémoire** pendant le
   match : le blocage est l'objet du match « pas dans le match » et les tables à 6 places. [PROUVÉ, journaux]
   Pour 10-20 plus tard : un catcheur coûte son tas (1,1 Mo) plus modèle, textures et mouvements (quelques Mo) ;
   10 à 12 de plus tiennent sans doute dans les ~170 Mo libres. [PROBABLE, à mesurer le moment venu]
2. **Peut-on relever les 512 Mo ?** Pas raisonnablement :
   - le SDK (`xmemory.cpp`) place les 512 Mo physiques en **trois vues collées** de 0x20000000 chacune (0xA0000000,
     0xC0000000, 0xE0000000) dans l'espace invité de 32 bits : il n'y a pas de place pour les agrandir ;
   - partout (GPU émulé, code du jeu), une adresse physique = adresse & 0x1FFFFFFF (29 bits) : 512 Mo est câblé ;
   - au démarrage, le jeu **sonde** la mémoire (demandes de 480 Mo, puis 1 Mo de moins à chaque refus : les ~446 refus
     de chaque lancement) et prend le plus gros bloc libre pour ses propres réserves ; ses tables de tas
     (`sub_8269F140`) ont des tailles fixes.
   Le relever voudrait dire refaire la carte mémoire du SDK, l'adressage du GPU et les masques du jeu : très long,
   très risqué, pour un gain que les essais ne demandent pas.
   **Si un jour il en faut plus** (10-20 catcheurs), les bonnes voies sont plus petites : sortir des 512 Mo ce qui n'a
   pas besoin d'être « physique » (le SDK a des tas virtuels de 1 Go, 0x40000000-0x7FFFFFFF, hors de la mémoire
   physique), ou redécouper les tas du jeu, souvent à moitié vides (`[heaps]`).
3. **Ce qui reste de toute façon** : l'objet du match « pas dans le match » (composant « Navi », état +128) et les
   tables du match à 6 places (règles RUL, équipes, cibles, tombés, éliminations), plus la liste des personnages à
   9 cases pour aller au-delà de 8. La mémoire n'y change rien.

**Conclusion** : la mémoire seule ne débloque rien pour 8 catcheurs. Relever les 512 Mo ne mérite pas d'être fait
pour la Régénération / 2.0. Pour 10-20 plus tard, d'abord mesurer ; si besoin, des tas virtuels hors des 512 Mo.

## Étape A (2026-12-14, lecture) : l'octet +998 « dans le match »

- **Prouvé par la lecture** : l'octet +998 de l'acteur est l'état « dans le match » du jeu. Il est lu 465 fois, dont 312
  tests « == 0 » (juge des tombés `sub_82263440`, entrées `sub_823FA310`, cibles…). La mise en place du match
  `sub_82386168` l'écrit pour chaque acteur : 3 pour un catcheur qui doit encore faire son entrée (0 une fois entré),
  9 pour un acteur de rôle 7, 0 dans quelques autres cas. Les essais 15-20 ont rendu les cases 7-8 pareilles aux cases
  0-5, sauf cet octet, que personne n'a réglé.
- **Déduit (pas encore vu)** : les cases 7-8 gardent +998 ≠ 0, ce qui les tient hors du match (l'état « Navi » +128 = 4 et
  l'attente 20150 en seraient la suite).
- **Essai A** (`wwe12_dev_eight_in_match`, sous `wwe12_dev_eight_wrestlers` coupé par défaut) : une fois la case 0 dans
  le match (+998 = 0), les cases 7-8 reçoivent +998 = 0. Le journal note +998 / +999 / équipe / entré des 9 acteurs à
  chaque changement (« [eight] in-match: »).

### Résultat de l'essai A (2026-12-14, joué par iMrBurn) : la déduction +998 était fausse

- Journal : les 9 acteurs ont +998 = 0 dès le début du match (et « entré » +3140 = 1). Les cases 7-8 étaient donc déjà
  « dans le match » pour cet octet ; elles restent pourtant dans le mouvement 20150 (+1044 = 1, +1096 = 0), leur cerveau
  tourne (≈ 600 mises à jour) mais ne les fait jamais agir. [PROUVÉ, journal]
- Le match joué était par équipes (équipes 0/1 alternées ; les cases 2-7 passent à +998 = 1, sur le tablier) : notre option
  a remis la case 7 à 0 contre le jeu. Pour un essai futur : un 6-pack challenge (chacun pour soi).
- **Leçon** : « jamais réglé par nous » ne veut pas dire « faux » : regarder la valeur dans un journal avant de bâtir un
  essai dessus.

### Lecture du 2026-12-14 (seule, sans essai) : ce qui sort un catcheur de l'attente

- 20150 n'est pas une attente « hors match » : c'est un mouvement de repos courant, nommé par une quarantaine de fonctions.
  L'automate « Navi » (`sub_823A70B0`) ne fait que suivre le mouvement en cours ; il n'est pas la cause.
- Une tâche du jeu fait passer un catcheur au mouvement de combat 1350 (`sub_822836A8`, classe 0x82005774, créée par
  `sub_82285958` via `sub_82283FF0(tâche, acteur, cible, mouvement, …)`) : elle attend que la **cible** de l'acteur
  (`[acteur+2984]`) soit dans un état donné. [PROUVÉ, lecture]
- Piste la plus probable : les cases 7-8 n'ont pas de cible (`+2984`), car le choix des cibles passe par les tables du
  match à 6 places. [DÉDUIT, pas vu] `+2984` a environ 70 fonctions qui l'écrivent et 971 lectures : pas de point unique
  sûr à corriger par un crochet.
- **Décision (Main, 2026-12-14)** : la lecture ne montre pas la cause clairement, donc **pause** de nouveau, renvoi à la
  Régénération / 2.x. Si on reprend : un essai journal seul qui note `+2984` des 9 acteurs dans un 6-pack challenge,
  puis, s'il vaut 0 pour les cases 7-8, leur donner une cible.

### Piste 1 (2026-12-14, journal seul, 6-pack challenge joué par iMrBurn) : la cause trouvée

- **Les cases 7-8 ont bien une cible** (`+2984`) : la 7 vise les cases 0 / 1, la 8 vise la 7. La déduction « pas de
  cible » était fausse. [PROUVÉ, journal]
- **La vraie différence : `+3400`**, rempli pour les cases 0-5 (un objet hors de la liste), **vide pour les cases 7-8**,
  pendant tout le match. [PROUVÉ, journal]
- **Pourquoi** : `+3400` est une pièce de 14 928 octets (`sub_822C5FA0(objet, acteur, [[acteur+32]+132])`, ajoutée au
  composant de l'acteur `acteur+1696`). Elle est fabriquée par 4 fonctions de mise en place (`sub_821E1D80`,
  `sub_821E2B98`, `sub_821E3238`, `sub_821E4340`, table vers 0x8213E590). Chacune parcourt les 9 acteurs de
  0x8317B770, et pour les catcheurs ne la fait **que si `[acteur+1764]` < 6** (`cmpwi r11,6 ; bge`). `+1764` est le
  numéro de l'acteur (7 / 8 pour nos cases). C'est un vrai « < 6 » du jeu. [PROUVÉ, lecture]
- **Correctif possible** : après la fonction du jeu, fabriquer cette pièce pour les cases 7-8 avec la même suite d'appels
  (tas de l'acteur `+3476`, `sub_821A0000(14928)`, `sub_822C5FA0`, ajout au composant `+1696`, `+3400` relu par
  `sub_822BB700`). **Risque non levé par la lecture** : les méthodes de cette pièce (classe de 14 928 octets) peuvent
  utiliser le numéro `+1764` dans des tables à 6 places (écriture hors table). Un seul essai le dirait (journal +
  plantage ou non), derrière `wwe12_dev_eight_wrestlers` coupé par défaut.
- Remarque : dans ce 6-pack, la case 6 (arbitre) était vide dans la liste pendant tout le relevé ; les cases 7-8 ont les
  équipes 2 et 5 (les mêmes que les cases 2 et 5) : à corriger aussi pour un chacun pour soi.

**Essai B, la pièce de combat (prêt, 2026-12-14)** : `wwe12_dev_eight_fight_part` (sous `wwe12_dev_eight_wrestlers`,
coupé par défaut). Après `sub_821E4340`, une fois que la case 0 a sa pièce, la même suite d'appels que le jeu pour les
cases 7-8 (tas de l'acteur, `sub_821A0000(14928)`, `sub_822C5FA0`, méthode + 4 du composant `+1696`, `+3400` relu, tas
remis). Chaque pointeur est vérifié avant. Journal : « [eight] fight part: ».
Pas réglés (pas simples ni sûrs sans lecture de plus) : l'arbitre absent de la liste dans le 6-pack, et les équipes des
cases 7-8 (2 et 5, comme les cases 2 et 5) : le numéro d'équipe sert sans doute aussi d'index dans des tables à 6.

**Résultat de l'essai B (2026-12-14, 6-pack joué par iMrBurn)** : la pièce de combat est bien fabriquée pour les cases
7-8 (`+3400` rempli, même objet que celui que voit le composant, aucun plantage), elles ont une cible (la 7 vise la
case 0, la 8 vise la 7) et un programme d'IA, et leur cerveau tourne (≈ 600 mises à jour). Elles restent pourtant au
repos 20150 tout le match. [PROUVÉ, journal]

**Bilan et PAUSE (2026-12-14)** : trois murs « < 6 » sont maintenant franchis pour les cases 7-8 (table des programmes,
« dans le match », pièce de combat) et chacun ne fait que découvrir le suivant. Le prochain n'est pas lisible
simplement : la pièce elle-même (classe de 14 928 octets) ou le cerveau peuvent encore tester le numéro `+1764` < 6, et
le jeu a environ 125 fonctions qui comparent avec 6. Le reste se fera avec la Régénération (2.x), en traitant les
bornes « < 6 / < 9 » dans le code généré plutôt qu'une à une. Les options de dev restent dans le code, coupées par
défaut.

## Avis Régénération (2026-12-14, lecture seule) : « 6 → N » au moment de la génération ?

**Pas d'interrupteur global possible.**
- Le code généré contient **2 448 comparaisons avec 6** et **1 573 lectures du numéro d'acteur `+1764`**.
- Un « 6 » sur deux ou plus n'a rien à voir avec les catcheurs : un autre compteur, un index de menu, un état.
- Changer tous les 6 casserait le jeu.

**Ce qui est faisable** : une liste d'adresses d'instructions, relue à la main. Pour chaque adresse, « cette borne vaut N ».
- Il faut ajouter au générateur une petite fonction, un « immédiat remplacé » par adresse (quelques heures).
- Le SDK sait déjà poser un crochet à une instruction précise (`midasm_hook`).

**Comment trouver la liste** : un script de recherche sur le code généré, dans le scratchpad, qui marque :
- les comparaisons dont le registre vient de `+1764` ;
- les boucles qui parcourent la liste `0x8317B770` ;
- les accès à la liste elle-même (1 098).

Il sort des candidats, puis chaque candidat est relu.

**Le vrai risque n'est pas la borne, ce sont les tables à 6 places.** Une borne passée à 8 qui indexe un tableau de 6 écrit hors
du tableau, et ça ne plante pas tout de suite. Pour chaque borne changée, il faut prouver par la lecture que ce qu'elle
indexe a assez de place, ou agrandir et déplacer ce tableau. Le déplacer revient à changer ses adresses dans le code,
même méthode.

**Pour 9-10 et plus**, il faut en plus déplacer la liste de 9 cases (1 098 accès). Le jeu calcule l'adresse par paires
lis/addi, parfois depuis une base commune à plusieurs variables : on peut le détecter en grande partie, mais pas
entièrement sans relecture.

**Plan court, chaque étape se prouve d'abord par la lecture** :
1. Écrire le script et sortir la liste des candidats (lecture seule).
2. Classer chaque candidat : borne d'acteur sûre / borne qui indexe une table de 6 / sans rapport.
3. Ajouter l'« immédiat remplacé » au générateur, coupé par défaut, et appliquer d'abord **seulement les quatre
   fonctions de la pièce de combat** déjà connues (`sub_821E1D80` et sœurs), pour prouver la méthode.
   Premier résultat visible : pareil que l'essai B, mais sans crochet.
4. Élargir par familles (cerveau, cibles, tombés), avec un essai en jeu par famille, jusqu'à voir bouger les cases 7-8.
5. Ensuite seulement, 9-10 : déplacer la liste.

**Calendrier** :
- pas dans la 2.0 ;
- une 2.x, en plusieurs semaines de lecture, avec beaucoup d'essais en jeu ;
- aucune garantie que 8 marche au bout : les tables du match (RUL, équipes, barres de vie) restent à refaire à côté.
