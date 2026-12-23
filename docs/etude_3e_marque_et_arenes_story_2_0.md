# Étude : ECW en 3e marque, shows créés comme marques, arènes modées dans le Story Designer (2.0)

Étude du 2026-12-21, **lecture seule** : aucun code, aucune compilation, aucun lancement. Demande de l'utilisateur
(points 2 et 3 de sa liste Kaiko). Sources : le port SvR 2011 de Kaiko (MIT, clone du 2026-12-17 :
`port/docs/EXTRA_UNIVERSE.md` §49, `port/src/story_arenas.cpp`, notes 2.2.7 / 2.2.8), nos docs (`univers.md` §45,
« CREATE A SHOW », arènes de l'Univers ; `etude_story_designer_univers.md`) et notre code
(`wwe12_arena_pages.cpp`, `wwe12_story_probe.cpp`, `wwe12_universe.cpp`). Le dossier « SVR 2011 KAIKO » du bureau
ne contient que le jeu, les mods et des journaux : pas de guide ni de captures.

Légende : **[PROUVÉ]** lu dans le code ou un journal ; **[PROBABLE]** déduit ; **[À VOIR]** une sonde ou un essai le
dira.

## 1. En bref

- **Point 2 (ECW + shows créés comme marques) : faisable, gros (4 lots).** Le jeu sait déjà ranger un catcheur dans
  une autre marque que RAW / SmackDown et un show sait quelles marques il prend ; ce qui manque, c'est que le booker
  choisisse dans cette marque. On le fera comme Kaiko : le jeu fait sa carte, puis on remplace les catcheurs par ceux
  de la marque.
- **Point 3 (arènes modées dans le Story Designer) : faisable, moyen (2 lots).** Nos arènes ajoutées marchent déjà
  dans l'Univers par un fichier à côté de la sauvegarde ; il faut la même chose pour un match d'histoire, et une sonde
  d'abord pour lire le match d'histoire de WWE '12.
- **Ordre conseillé : 3 puis 2.** Le 3 est plus court, réutilise du code validé et ne touche pas la sauvegarde de
  l'Univers ; le 2 est long et touche le booking.

## 2. Point 2 : ECW en 3e marque et shows créés comme marques

### 2.1 Ce qui existe déjà

- **La marque d'un catcheur [PROUVÉ]** : octet +27 de sa fiche (`univers.md`, « Marques »). 0 RAW, 1 SmackDown,
  6 sans marque ; **2 et 4 sont acceptées par le jeu**, sens inconnu chez nous. Chez Kaiko (SvR 2011, même famille de
  code) : 2 = ECW, 4 = légendes, 5 = WCW, 6 = agents libres [PROBABLE pour WWE '12].
- **L'effectif d'un show [PROUVÉ]** : les catcheurs dont la marque est cochée dans la fiche du show
  (U + 27360 + k × 984, octets +929 + marque, `sub_826CC0B8`). Un show peut donc « prendre » la marque 2.
- **Les shows créés [PROUVÉ, 2.0]** : CREATE A SHOW / DELETE A SHOW (EDIT CALENDAR), jusqu'à 6 shows dans les fiches
  cachées 4-9, dont un nommé « ECW » ; ils copient RAW, SmackDown ou Superstars et bookent avec ce show de base.
- **L'essai NXT (§45, coupé, pas fini) [PROUVÉ]** : la fiche de NXT avec la marque 2 est bien lue, mais **le choix des
  catcheurs ne passe pas par elle** : la carte prend toujours des paires RAW / SmackDown (filtres de marque du booker,
  vtable 0x8203E3A0). C'est le vrai mur, et la raison de passer par un « re-cast » après le booking.
- **EDIT BRAND du jeu [PROUVÉ, dump]** : page d'une marque avec BRAND NAME, CHANGE BRAND LOGO, MANAGE SUPERSTARS,
  SAVE, ROSTER SIZE. Sa grille a 12 marques, dont 6 vides à créer : voir § 2.6.

### 2.2 Ce qui manque

1. **Booker** : sur la soirée d'ECW (ou d'un show-marque), remplacer après coup les catcheurs de la carte du jeu par
   des membres de la marque (même genre, même nombre, pas de champion d'une autre marque ; enjeu de titre retiré s'il
   n'a plus de sens). Kaiko : `ThirdBrandNight`, cartes refaites une par une, une carte gardée et notée au journal
   quand il manque du monde.
2. **Qui est dans quelle marque** : ECW = marque 2 sans ligne dans un fichier ; un show-marque = marque 2 + une ligne
   `member <id> <show>` dans un fichier à côté de la sauvegarde (la sauvegarde ne garde que l'octet +27).
3. **Écrans** : rejoindre / quitter la marque. Menus du jeu d'abord : MANAGE SUPERSTARS d'EDIT BRAND s'il accepte une
   3e marque, sinon notre boîte de choix (comme EDIT UNIVERSE).
4. **PPV d'une marque** : un mois réservé à ECW ou à un show-marque (Kaiko 6d) ; il faut 14 membres pour une carte
   pleine, sinon les cartes de trop gardent les catcheurs du jeu.
5. **Sortie propre** : « rendre les membres à RAW / SmackDown » avant de couper l'option, et quand on supprime un show.

### 2.3 Ce que l'utilisateur verrait

- EDIT UNIVERSE → EDIT BRAND : RAW, SMACKDOWN, **ECW**, puis un show créé marqué « sa propre marque » ; pour chacun
  ses membres et « 8 NÉCESSAIRES » s'il en manque.
- MANAGE SUPERSTARS (ou notre boîte) : envoyer un catcheur à ECW ou à NXT ; un champion est refusé (« libère le titre
  d'abord »), comme le fait le jeu.
- Le soir d'ECW : une carte avec seulement des membres d'ECW ; les autres soirs, plus aucun d'eux.
- EDIT CALENDAR → un PPV : « ECW » ou un show-marque comme hôte.

### 2.4 Risques (sauvegardes)

- L'octet +27 = 2 est **dans la sauvegarde**. Option coupée ensuite : le jeu les traite comme des catcheurs parqués
  (aucun show ne les prend) ; d'où la commande « rendre les membres » et une copie de la sauvegarde avant le premier
  passage.
- Le résultat d'un match (`sub_826CEF28`) ne remet un catcheur dans la plus petite des marques RAW / SmackDown que s'il
  **gagne le Royal Rumble** (test `sub_82A2FA18` : types 20-23 ; `sub_826CCA20` écrit U + 51000) [PROUVÉ, corrigé le
  2026-12-22]. Un match ordinaire ne déplace personne.
- Effectif minimum 15 de RAW / SmackDown (contrats, transferts) : vider une marque vers ECW peut déclencher les refus
  du jeu ; notre réglage de minimum existe déjà.
- Les champions, les équipes partagées entre deux marques, les rivalités : à vérifier sur plusieurs semaines simulées.

### 2.5 Lots proposés (option `wwe12_universe_third_brand`, active par défaut depuis le 2026-12-23 ; aucune clé toml)

| Lot | Contenu | Essai de l'utilisateur |
|---|---|---|
| 2a | Sonde : liste des marques d'EDIT BRAND et de MANAGE SUPERSTARS, valeur +27 de chaque logo, où le résultat de match déplace un catcheur | aucun (journal seul) |
| 2b | ECW = marque 7 (§ 2.6) : show ECW (un show créé « ECW »), sa marque dans la fiche du show, re-cast de ses soirées. **Codé le 2026-12-22 (§ 2.7), validé en jeu le 2026-12-23 (4 matchs sur 4)** | 1 |
| 2c | Shows créés comme marques : fichier des membres, ligne BRAND dans le show, re-cast, « rendre les membres » | 1 |
| 2d | PPV d'une marque (hôte ECW / show-marque, 14 membres), puis polissage des écrans | 1 |

Ce que je teste avant de dire « prêt » : sur une copie dans `Documents\wwe12_test`, journal des cartes avant / après
re-cast sur 2 semaines simulées, sauvegarde rechargée, option coupée = jeu d'origine (cartes identiques).

### 2.6 Lot 2a fait en lecture (2026-12-22) : oui, le menu du jeu accepte une 3e marque

Lu dans le code et dans la sauvegarde de `wwe12_test` ; aucun code écrit, rien d'essayé en jeu.

- **La table des marques [PROUVÉ]** : 13 fiches de 53 octets à U + 0xC348 (nom de 46 octets, +49 logo, +50 bit 0x80 =
  marque active), lues par `sub_826CCE28(vue, marque)`. Elles sont **dans la sauvegarde**. Contenu : 0 RAW,
  1 SmackDown, **2 NXT**, 3 Diva, 4 LEGENDS, 5 WCW, 6 FREE AGENT ; **7 à 12 vides et inactives**. La 2 n'est donc
  pas ECW, au contraire de SvR 2011 : ECW doit prendre une fiche vide (7).
- **Grille d'EDIT BRAND [PROUVÉ]** : 4 lignes de 3, liste à 0x83071040 = {0, 1, 2, 5, 4, 6, 7, 8, 9, 10, 11, 12}.
  Son test de case répond toujours oui (`sub_8244D640`), et A ouvre l'éditeur avec le numéro de la case, même vide
  (`sub_82558348` → `sub_8258AAC0(this, marque)`, texte 784 comme nom par défaut).
- **Éditeur [PROUVÉ]** : ajouter des catcheurs écrit +27 = la marque ouverte, quelle qu'elle soit (`sub_8258B5F0`) ;
  en retirer un le met à 6, FREE AGENT (`sub_8258B248`). SAVE copie la fiche (`sub_8258AFC8` → `sub_826CC290`).
  Choisir un logo pose le logo et le bit « active » (`sub_8258AD58` → `sub_826CC398`, `sub_826CC2D8`), donc une marque
  sans logo reste sans doute inactive [PROBABLE]. Le jeu a un logo ECW (0x82022E74, 7e : `PPV_ECW`).
- **EDIT SHOW, marques d'un show [PROUVÉ]** : même grille (0x82026AF0), mais une marque doit être active et pas déjà
  prise par l'autre show ; 3, 4 et 6 sont toujours refusées (`sub_82587808`, `sub_825819F8`). RAW ou SmackDown
  peuvent donc prendre la marque 7.
- **Ce que le jeu ne fait pas** : une marque n'est pas un show. Sans show qui la prend, ses catcheurs ne sont sur
  aucune carte de la semaine. Des endroits du booker ne regardent que RAW et SmackDown (Royal Rumble `sub_826F0290` :
  marques 0 et 1, puis 6 et 4).
- **Pas trouvé** : pourquoi la carte de NXT prenait des paires RAW / SmackDown (§ 45 d'univers.md). Le remplacement
  après coup reste la solution prévue, à prouver par le journal avant tout essai.

**Ce que l'utilisateur verrait** : EDIT UNIVERSE → EDIT BRAND, une case vide ; il l'ouvre, met le nom ECW, le logo ECW,
ajoute ses catcheurs, SAVE. C'est l'écran du jeu, sans code de notre part. Notre travail : que le show créé « ECW »
prenne cette marque et que sa carte n'ait que ses membres (lot 2b). Les membres et la marque restent dans la
sauvegarde même option coupée, comme le permet déjà le jeu d'origine.

**Pour 2b** : une ligne « marque du show » dans CREATE A SHOW (marques actives), la marque écrite dans la fiche du show
(+929 + marque), le remplacement de la carte, copie de la sauvegarde avant le premier écrit. NXT (2) et WCW (5), déjà
actives, marcheraient de la même façon, ce qui couvre une bonne part de 2c.

### 2.7 Lot 2b codé (2026-12-22), validé en jeu le 2026-12-23

Option `wwe12_universe_third_brand` (active par défaut depuis le 2026-12-23, aucune clé toml). Méthode de Kaiko (`ThirdBrandNight`, MIT,
idée de BryanCisf), réécrite dans `wwe12_universe.cpp`.

- **Créer** : la marque et ses membres se font dans EDIT BRAND du jeu ; EDIT CALENDAR → CREATE A SHOW → « à qui ? »
  propose en plus chaque autre marque (NXT, WCW, 7-12) avec son effectif et « 8 NEEDED ». La marque est l'octet
  +929 + b de la fiche du show, à côté de celui de RAW (qui donne le booker). Copie de la sauvegarde avant.
- **La soirée** : le booker de RAW fait sa carte (`sub_826EB510`), puis `RecastBrandNight` remplace chaque personne par
  un membre non blessé (femme par femme, équipes d'abord, personne deux fois, rotation chaque semaine). Titres,
  aspirant n° 1, rivalité et WrestleMania retirés ; scènes du modèle retirées ; aucune histoire ne démarre ce jour-là ;
  nos autres réservations (surprises, qualifications, défenses de titre) ne touchent pas cette carte.
- **Moins de 8 membres** : la carte du jeu reste. **Plus assez de membres pour un match** : un 1 contre 1, sinon le match
  du jeu reste, noté au journal. Un match déjà joué ou modifié par le joueur n'est pas touché.
- **DELETE A SHOW** : si c'était le dernier show de la marque, propose de rendre ses membres à RAW ou SmackDown.
- Journal : lignes `[univers] third brand:`.

**Écarts avec Kaiko, imposés par WWE '12** : ECW n'est pas la marque 2 (c'est NXT) mais une marque du joueur (7-12) ; les
membres se gèrent dans l'écran du jeu, qui ne refuse pas un champion : notre crochet (`sub_8258B5F0`) le remet dans sa
marque **sans message** (ligne au journal ; libérer le titre avant), et un champion n'est jamais pris sur ces soirées ; les
managers sont retirés (le match devient un 1 contre 1) ; un match de femmes sans assez de femmes devient un 1 contre 1
d'hommes (chez Kaiko, le match du jeu reste) ; le vainqueur du Royal Rumble est toujours envoyé à RAW ou SmackDown par
le jeu, règle laissée telle quelle (son match de WrestleMania dépend peut-être de sa marque : non vérifié).

Comparé le 2026-12-22 à sa source à jour (608bf8c8, 2.2.9) : `ThirdBrandNight` est identique à la version suivie ici. Chez lui
et pas chez nous : changer la marque d'un show déjà créé (ligne BRAND), PPV d'une marque (lot 2d), effectif et « 8
NEEDED » dans l'écran des marques (chez nous : dans CREATE A SHOW).

### 2.8 SHOW EDIT d'un show-marque : titres vides, RAW retiré, images ECW (2026-12-23)

Demandes de l'utilisateur après l'essai du lot 2b. Les deux premiers points sont validés en jeu le 2026-12-23.

- **Titres vides.** Sur CHAMPIONSHIPS, **X = NO TITLE** vide la case pointée (MAJOR, MINOR, TAG ou DIVA) ; ACCEPT puis
  SAVE l'enregistrent, A remet un titre. 23 = « aucun » est une valeur du jeu : `sub_826CC180` la rend déjà et
  `sub_825883E0` (ACCEPT) n'écrit alors aucun octet. Seulement pour un show-marque : les bookers de RAW et SmackDown
  comptent sur leurs 4 titres. Pour la même raison, le booker de base reçoit, pour une case vide, le titre de son propre
  show (`sub_826F15E8`, retour 0x826F163C) ; il booke donc comme avant. Kaiko n'a pas d'équivalent (case vide = titre du
  show de base).
- **RAW dans ROSTERS.** L'octet +929 (RAW) de la fiche reste, il donne le booker ; il est seulement caché pendant le
  dessin (`sub_82588EA0`). Seuls les membres de la marque combattent, sauf sous 8 membres valides (carte de RAW).
- **Limite inchangée** : les titres du show-marque s'affichent mais ne sont pas mis en jeu lors de ses soirées.

**Images et arène ECW, lues sur les disques de l'utilisateur (étude, rien de codé, rien du jeu dans git)** :

- Écran d'affiche : **SvR 2010 a `003_ECW`** (menuHD.pac, MENU/RSCI/7001), 512 x 128, la taille exacte des `PPVbg_*` de
  WWE '12. SvR 2011 a les siens (`PPV_BG_*`, MENU/WSDI/7001, même taille : raw, SD, super et ses PPV), **aucun ECW**.
- Où le mettre : une des 10 cases `PPVbg_origin01..10` (page UNIVERSE LOGOS du Mod Maker, qui prend une image), puis
  SHOW EDIT > MATCH-UP SCREEN. L'image d'origine de cette case est remplacée. À faire par Mods si l'utilisateur le veut :
  un choix « depuis mon disque » dans cette page, sans passer par un fichier image.
- Arène : le Mod Maker liste ECW (n° 2) dans SvR 2008, 2009, 2010 et 2011. Une fois ajoutée, elle se choisit dans
  SHOW EDIT > ARENA (déjà en place depuis la 1.1). Portage d'ECW lui-même pas essayé.
- Logo : le jeu a déjà `PPV_ECW` (SHOW EDIT > LOGO).

## 3. Point 3 : arènes modées dans les matchs du Story Designer

### 3.1 Ce qui existe déjà

- **Arènes ajoutées [PROUVÉ, validé]** : pages en plus sur l'écran ARENAS (`sub_825A67A0`) ; une arène ajoutée joue
  sous le numéro de son arène de base, dont on sert le fichier (`Serve`).
- **Dans l'Univers [PROUVÉ, validé 1.1]** : la fiche du show garde le numéro de BASE et `universe_arenas.txt`
  (show → id du mod) dit quelle arène ajoutée joue ; avant chaque match, `Wwe12ArenaPlay`. Mod retiré = la base joue.
- **Story Designer** : seule une sonde de la liste LOCATION des scènes (`wwe12_story_probe`) ; rien pour les matchs.
- **Aujourd'hui [PROBABLE]** : si la ligne ARENA d'un match d'histoire ouvre le même écran ARENAS, nos pages s'y
  montrent déjà (elles ne sont limitées que dans l'Univers) ; mais l'histoire ne garde que le numéro de base, et
  l'arène choisie en dernier joue dans **tous** les matchs suivants sur cette base, jusqu'au retour au menu principal.
  C'est le défaut que Kaiko a corrigé.

### 3.2 Comment Kaiko l'a fait (SvR 2011, `story_arenas.cpp`, MIT)

Un match d'histoire garde son type à +0 et son arène à +2. Il pose une **étiquette** (hachage du dossier du mod) dans
deux octets que le jeu met à zéro, ne lit jamais et copie avec le moment (+366) ; +2 garde l'arène de base. Un
fichier `story_arenas.txt` (étiquette → arène, dossier) ; avant chaque match joué, il lit le moment joué et sert le
mod. Copie des fichiers d'histoire avant la première étiquette. Changer le type de match remet l'arène.

### 3.3 Ce qui manque chez nous

1. **Sonde** : dans WWE '12, la taille et l'agencement d'un moment de match, la fonction « moment édité » et
   « moment joué », et s'il existe deux octets libres comme chez Kaiko (sinon : un fichier histoire → moment → mod,
   moins solide quand on copie / déplace un moment). Vérifier aussi `*0x8324E51C` dans l'éditeur d'histoires.
2. **Choix** : sur la ligne ARENA d'un match d'histoire, l'arène ajoutée choisie est gardée pour CE match (étiquette
   ou fichier), la base dans l'histoire.
3. **Jeu** : avant le chargement d'un match d'histoire joué (mode 3), servir l'arène de ce match (ou la base), comme
   `Wwe12ArenaPlay` dans l'Univers ; remettre l'état après l'histoire.

### 3.4 Ce que l'utilisateur verrait

Dans le Story Designer, ligne ARENA d'un match : les pages des arènes ajoutées (LB / RB), avec leur bannière ; le
match joue dans l'arène choisie, chaque match la sienne. Sans le mod, l'arène de base joue. Matchs seulement, pas
les scènes (les lieux des scènes sont une autre liste).

### 3.5 Risques

- Fichiers d'histoire de l'utilisateur : une étiquette y est écrite ; copie de sauvegarde avant la première.
- Une arène ajoutée qui reste servie après l'histoire (un match d'exhibition ensuite dans la mauvaise arène) : la
  remise à zéro au menu principal existe déjà, à vérifier en sortie d'histoire.
- Le piège de l'Univers (`g_reload_vs` laissé = scène -1, plantage) peut exister ici aussi.

### 3.6 Lots proposés (option `wwe12_story_added_arenas`)

| Lot | Contenu | Essai de l'utilisateur |
|---|---|---|
| 3a | Sonde : moment édité / joué, agencement d'un match (+0 type, +2 arène ?, octets libres), écran ouvert par ARENA | 1 court (ouvrir un match d'histoire, choisir une arène, le jouer) |
| 3b | Étiquette ou fichier, copie des histoires, service avant chaque match joué, remise à zéro | 1 |

Ce que je teste avant « prêt » : journal du moment lu / écrit, de l'arène servie avant chaque match d'histoire et de
la remise à zéro ; un match d'exhibition après l'histoire dans la bonne arène.

### Lot 3b VALIDÉ (2026-12-22, option `wwe12_story_added_arenas`, active par défaut ; `false` = jeu d'origine)

- Étiquette : 8 derniers octets du moment (moment + 4048 : 'SA', numéro, décor de base, contrôle). Lu dans le code :
  un match n'écrit que jusqu'à +836 (sub_8275CC00), sa somme porte sur 768 octets (sub_8275BE10), la suite sert aux
  textes des scènes ; copie, collage et fichier prennent les 4056 octets. Un nouveau match n'efface pas cette zone :
  nous le faisons (sub_8275D280).
- `story_arenas.txt` à côté de la sauvegarde (numéro, décor, identifiant du mod) ; histoires sans étiquette copiées
  dans `story_backups` avant la première étiquette ; copie impossible = pas d'étiquette.
- Service : début d'un groupe de moments (sub_823E42E8, étape 0), puis passage au moment suivant (sub_8275F990) ; une
  scène remet l'arène du jeu. Pas de lecture d'avance du décor dans une histoire étiquetée (sinon une scène puis un
  match sur le même décor garderaient le décor de la scène).
- Limites : la ligne ARENA affiche le nom de l'arène de base ; les scènes ne prennent pas d'arène ajoutée ; une histoire
  téléchargée au format compacté (sub_8277A518) perd l'étiquette.
- Essai : `tools/dev/lancer_test_story_arenes_3b.bat`, journal `test_story_arenes_3b.log`.

## 4. Ordre conseillé

1. **3a puis 3b** (arènes du Story Designer) : 2 essais, code déjà validé réutilisé, pas de sauvegarde d'Univers.
2. **2a, 2b, 2c, 2d** (3e marque) : 3 essais au moins, plus de risques pour la sauvegarde de l'Univers.

Crédits : idées et méthodes de Kaiko (port SvR 2011, MIT) ; l'idée d'ECW en marque vient du mod Univers de
BryanCisf, repris par Kaiko (PR #66, MIT). Aucune donnée d'un autre jeu n'est nécessaire.

## Crash au 2e match (2026-12-22, essai 3b) : vu une fois, cause pas trouvée

- **Essai suivant (10:50, sans les looks)** : même histoire, même rechargement du décor 15, aucun plantage, aucune
  ligne `[dead texture]`. Le rechargement seul ne suffit donc pas ; un seul essai ne dit rien de plus sur les looks.

- **Prouvé** (dump 15908) : le fil de dessin exécute la commande 36 (attacher une texture, `sub_82826080`, mise en
  file par `sub_828223B8`) sur une texture déjà détruite (table de base 0x82058250) ; le jeu s'arrête lui-même
  (`sub_82A779E8`, KeBugCheck). `sub_8281B328` détruit une liste de textures tout de suite, sans attendre la file.
- **Quand** : chargement de fin d'entrées du 2e match, 13 s après le rechargement du décor (fini sans erreur).
- **Pas prouvé** : quelle texture, et qui la détruit. Ni l'option 3b, ni SUPERSTAR LOOKS (active aussi), ni le jeu
  d'origine ne sont mis hors de cause. Le dump ne contient pas la mémoire du jeu.
- **Sonde** `wwe12_dead_texture_probe` (coupée par défaut, active dans `lancer_test_story_arenes_3b.bat`, looks
  coupés) : ligne `[dead texture]` avec le nom, qui a détruit et qui a mis en file ; le dessin fautif est sauté.
  Elle reste coupée : elle travaille à chaque texture dessinée et cacherait le problème au lieu de le corriger.

## Plantage au démarrage (2026-12-22 10:48, 0xc0000374, dump 13008) : pas lié au lot 3b

- Pile : `XamInputSetState` (vibration, fil principal du jeu) > `InputSystem::SetState` > `RefreshDevices` >
  `~DeviceInfo` : le tas est trouvé abîmé en libérant la liste des manettes du SDK, avant toute histoire.
- `RefreshDevices` (rexglue-sdk, `src/input/input_system.cpp`) vide et refait `devices_` à chaque lecture de manette,
  sans verrou ; seule la copie `devices_snapshot_` en a un. Deux fils en même temps abîmeraient le tas. Cause
  probable, pas prouvée : le dump ne montre pas de deuxième fil dedans.
- Même code d'erreur et même adresse dans ntdll les 7 et 12 décembre, avant le lot 3b et la sonde (piles non gardées).
- **Corrigé par Gameplay (2026-12-22, commit local e75ab37a)** : verrou dans `InputSystem`. Hors du jeu, 4 fils sans
  verrou plantent 3 fois sur 3 ; avec le verrou, plus aucun plantage (résultat donné par Gameplay). Le lien avec le
  dump 13008 reste probable, pas prouvé.

## Les deux correctifs de Kaiko (sa version 2.2.9), lus le 2026-12-22 : ils n'expliquent pas nos deux plantages

- **Démarrage** (`XThread::Create`) : la faute venait d'une recherche de noms de threads qu'il avait ajoutée pour son
  journal. Notre SDK ne l'a pas. Son correctif change aussi 4 tests de `xmemory.cpp` (`page_number > size` devient `>=`) :
  nos 4 tests ont encore `>`. Petite erreur réelle, sans lien montré avec un plantage chez nous ; rien changé.
- **Fin de match / highlights** : des gardes sur le tas de blocs de SvR 2011 (`reel_save.cpp`) réparent un en-tête
  écrasé ; la cause de l'écrasement n'a pas été trouvée dans ses sources. Notre crash du 2e match est une texture
  détruite encore attendue par le dessin : autre signature. Pas cherché à fond si WWE '12 a le même tas.
