# Étude : tournois et statistiques de l'Univers (2.0)

Session Univers, 2026-11-30. Demande d'iMrBurn relayée par la Main. Étude seulement, rien n'est codé.

## 1. Tournois

### Ce que le jeu fait seul

- Aucun tournoi dans le jeu d'origine : pas de King of the Ring, pas de bracket. Les PPV « à élimination » (Royal
  Rumble, Elimination Chamber, Money in the Bank, Survivor Series) sont des matchs uniques, faits par les modèles de
  cartes (MTDT).

### Ce que nous avons déjà (1.0 → 1.5, `docs/univers.md` §36, §48)

- **Matchs de qualification** MITB et Elimination Chamber (`wwe12_universe_qualifiers`, coupé par défaut) :
  - un match de qualification par carte de la semaine, dans les 2 semaines avant le PPV ;
  - les qualifiés prennent les places du match au PPV ;
  - news et en-tête de match.
- **Tournoi pour un titre vacant, à 4** (Univers imprévisible, ou au choix « TOURNOI À 4 / LAISSER VACANT ») :
  - demi-finales 1 c. 4 et 2 c. 3 sur la prochaine carte du show, puis la finale = match du titre ;
  - en-tête TOURNOI : DEMI-FINALE, news TOURNOI ANNONCÉ / FINALE ;
  - abandonné après 42 jours ;
  - gardé dans `universe_stats.txt` : lignes « tourney titre jour a b c d » et « tourneysf titre jour vainqueur ».
  - Vu de bout en bout en jeu le 2026-11-13.
- Comment on fait l'arbre : un tournoi est une suite de matchs **qu'on place nous-mêmes sur les cartes de la semaine**,
  dans les fiches du booker, avant que la carte soit écrite. Les résultats viennent de notre crochet de fin de match
  (`sub_826CEF28`). L'état est dans notre fichier. Le jeu ne sait rien du tournoi : ce sont des matchs normaux avec
  un en-tête à nous.

### Ce qu'on peut ajouter (même méthode)

| Idée | Effort | Risque |
|---|---|---|
| Tournoi à 8 (quarts, demies, finale, sur 3 semaines) pour un titre vacant | 1 séance (on étend celui à 4) | faible |
| **King of the Ring** : tournoi à 8 ou 16 d'une marque, une fois par an, finale à un PPV choisi, prix : couronne (titre de news) + match de titre au PPV suivant | 2-3 séances | faible à moyen |
| Tournoi par marque (RAW / SmackDown) ou mixte | inclus ci-dessus | — |
| Prix : titre, mallette MITB (on sait la poser : `sub_826CCA90`), match de titre | 1 séance | faible |
| Dates dans le calendrier : les tours sur les émissions de la semaine, la finale sur un PPV | inclus | — |
| **Bracket affiché** (arbre du tournoi à l'écran) | 1-2 séances | faible : un écran à nous comme MA PLAYLIST (ImGui), ou une page de la fiche / des stats |

Limite : un tour = un match par carte hebdomadaire de la marque. À 16, il faut plusieurs matchs du tournoi par carte,
ou plus de semaines. 8 se fait en 3 semaines.

## 2. Statistiques

### Ce que le jeu garde seul

- Classements des titres (points de la semaine, `sub_826CE180`), aspirant n° 1, relations, champions en cours.
- **Aucun historique** : ni des titres, ni des matchs, ni de victoires / défaites.

### Ce que nous avons déjà (§26, §28, §29, §30)

Tout est dans `universe_stats.txt`, à côté de la sauvegarde (hors sauvegarde), lignes par événement : « title »,
« rumble », « mania », « mitb », « cashin », « res » (résultat de chaque match), « vs » (simples), « team »,
« tourney ».

- **Fiche du catcheur** (RB / LB) : page STATISTICS = titres détenus et semaines, Royal Rumble (participations,
  victoires), WrestleMania (matchs, main events), Money in the Bank.
- **Statistiques générales** (Y sur RANKINGS) : TITLES (plus de règnes, plus de semaines), CHAMPIONS (champion + 5
  anciens), MONEY IN THE BANK, ROYAL RUMBLE (vainqueurs et leur match de WrestleMania).
- **News** : séries de victoires et de défaites, règnes longs, Fighting Champion, Double Gold, etc.
- Remise à zéro de l'Univers : le fichier est mis de côté (`universe_stats_before_reset.txt`).

### Ce qui manque, et où le mettre

| Idée | Données | Affichage | Effort |
|---|---|---|---|
| **Victoires / défaites par catcheur** (total, par an) | déjà là : lignes « res » | une ligne de la page STATISTICS de la fiche | petit (½ séance) |
| **Historique des matchs** d'un catcheur (10 derniers : adversaire, résultat, show, date) | « res » + « vs » : il manque le show et le type de match, à ajouter aux nouvelles lignes | une 3e page de la fiche (LB / RB) | 1 séance |
| **Par saison** (année = 336 jours) : champions de l'année, vainqueur du Rumble, MITB, KOTR | tout est déjà daté | une page « SEASON » des stats générales, avec choix de l'année | 1 séance |
| **Palmarès / tableau d'honneur** (Grand Slam, Triple Crown, plus de titres) | calculé des lignes « title » | une page des stats générales | 1 séance |
| **Hall of Fame** (le joueur intronise un catcheur retiré, ou automatique par palmarès) | une ligne « hof id jour » | page des stats générales + news | 1 séance |
| **Meilleurs matchs** (note du match) | la note du jeu n'est pas encore trouvée (ni dans le résultat, ni dans les news) : à chercher | page des stats générales | 1-2 séances + recherche |

Stockage : toujours `universe_stats.txt` (pas le bloc de la sauvegarde : aucun risque pour elle). Pas de clé toml
nécessaire : ce sont des pages à consulter. Exception : un Hall of Fame automatique aurait besoin d'un réglage.

## 3. Paliers proposés

1. **Stats faciles** (1 séance) : victoires / défaites sur la fiche, page SAISON (année par année).
2. **Historique des matchs** sur la fiche, et palmarès / Triple Crown (1-2 séances).
3. **Tournoi à 8** pour un titre vacant, et bracket affiché (2 séances).
4. **King of the Ring annuel** (2-3 séances, demande un réglage : date, marque, prix).
5. Hall of Fame et meilleurs matchs (2-3 séances, recherche de la note des matchs).

## 4. Questions pour iMrBurn

1. Quel tournoi t'intéresse le plus : **King of the Ring** chaque année, un **tournoi à 8** pour les titres vacants, ou
   les deux ?
2. Pour King of the Ring : par marque ou ouvert à tous ? Finale à quel PPV ? Prix : juste le prestige, ou un match de
   titre ?
3. Veux-tu voir le **bracket** (l'arbre du tournoi) à l'écran ?
4. Quelles stats te manquent le plus : victoires / défaites, historique des matchs, stats par saison, palmarès /
   Triple Crown, Hall of Fame, meilleurs matchs ?
5. Les stats sur la fiche du catcheur (pages LB / RB) et dans les stats générales (Y sur RANKINGS), ça te va comme
   endroits ?

## 5. Réponses d'iMrBurn (2026-11-30) et plan révisé

Réponses :
- King of the Ring **quand le joueur le décide** : une action « créer un tournoi », avec la date choisie dans le
  calendrier.
- Le tournoi à 8 pour les titres vacants est gardé aussi.
- KOTR **ouvert à tous**, participants choisis par le joueur. Prix : le prestige (couronne, news, « King of the Ring »
  au palmarès) **et** un match pour un titre majeur.
- Bracket affiché : oui.
- **Toutes** les stats possibles.
- Un **vrai menu dédié**, comme le STATS / HISTORY de WWE '13.

### Le menu UNIVERSE HISTORY (écran à nous, comme MA PLAYLIST)

- **Ouverture** : une ligne « UNIVERSE HISTORY » en tête de la boîte EDIT UNIVERSE. Le Y de RANKINGS, qui ouvre
  aujourd'hui les stats générales, ouvrira aussi ce menu. On ne peut pas ajouter d'entrée au menu Univers du jeu lui-même
  (`docs/menus_natifs.md` : une entrée insérée casse la navigation).
- **Écran** : ImGui par-dessus le menu, plein écran, la manette cachée au jeu pendant ce temps (même technique que
  MA PLAYLIST, déjà validée).
- **Onglets (LB / RB)** :
  - CATCHEURS : liste, puis la fiche du catcheur (bilan victoires / défaites, titres, 10 derniers matchs, Rumble, MITB,
    KOTR, Hall of Fame) ;
  - TITRES : la lignée de chaque titre, avec dates et durée ;
  - MATCHS : derniers résultats, meilleurs matchs ;
  - RECORDS : Triple Crown, Grand Slam, plus de règnes, règne le plus long, séries ;
  - SAISONS : par année (336 jours), les champions, le Rumble, MITB, KOTR ;
  - TOURNOIS : bracket en cours et anciens ;
  - HALL OF FAME.
- **Navigation** : stick et croix pour les listes, A ouvrir, B retour, LB / RB onglets.
  - La souris : à voir avec Rendu. La souris des menus agit sur les menus du jeu ; dans notre écran ImGui, il faudra que
    l'overlay reçoive la souris. Mettre sa file de clics de côté (`Wwe12MouseMenusDrop`) existe déjà.
- **Données** : `universe_stats.txt`, hors sauvegarde. Aucune clé toml : KOTR et Hall of Fame sont des actions du
  menu, pas des réglages.

### Paliers (effort en séances)

1. **Menu UNIVERSE HISTORY**, avec ce qu'on a déjà : onglets CATCHEURS (bilan V / D, titres, Rumble, MITB), TITRES,
   SAISONS. **2 séances.**
2. **Records et historique** : RECORDS (Triple Crown, Grand Slam, règnes, séries) ; MATCHS et 10 derniers matchs
   (lignes « res » enrichies du show et du type). **1-2 séances.**
3. **Moteur de tournoi à 8 / 16** (tours sur les cartes de la semaine, finale à une date), onglet TOURNOIS avec
   bracket ; le tournoi de titre vacant passe à 8. **2 séances.**
4. **King of the Ring** : action « CRÉER UN TOURNOI » (participants choisis dans l'écran à nous, date de la finale =
   un PPV du calendrier). Prix : couronne, news, palmarès, et un match de titre majeur au PPV suivant. Le titre est
   celui de la marque du vainqueur (WWE pour RAW, World Heavyweight pour SmackDown, au choix sinon), placé comme notre
   clause de revanche. **2-3 séances.**
5. **Hall of Fame** (action « INTRONISER » dans le menu, plus une suggestion par palmarès) et **meilleurs matchs**
   (il faut d'abord trouver la note d'un match dans le jeu ; sans elle, on classe sur la durée et le type).
   **2 séances, plus la recherche.**

Total : environ 10-12 séances. Un test par palier, seulement quand le code est sûr.

### KOTR : « un tour par semaine » ou « tout en un show » (précision d'iMrBurn, 2026-11-30)

Le joueur choisit l'émission (ou le PPV) qui accueille le tournoi.

**Un tour par semaine (ou par émission)**
- Chaque tour est placé sur la carte de l'émission choisie, au moment où le jeu fabrique la carte (fiches du booker,
  comme le tournoi de titre vacant). Les participants de chaque tour sont alors connus, puisque les vainqueurs du tour
  d'avant sont déjà notés par notre crochet de résultat.
- 8 participants : quarts (4 matchs), puis demies (2), puis finale (1), sur 3 semaines ; la finale peut aller au PPV
  choisi. 16 : 4 semaines (8 matchs au 1er tour : il faut la carte entière, ou 2 émissions).
- **Difficulté : faible.** C'est notre méthode du tournoi à 4, qui a déjà marché en jeu.

**Tout en un show** (quarts, demies et finale sur la même carte)
- Une carte a 8 matchs au plus : 8 participants = 4 + 2 + 1 = 7 matchs, ça tient. 16 participants = 15 matchs : **impossible**
  sur une seule carte (ni émission, ni PPV).
- Le problème : la carte est fabriquée **avant** le show, donc les demi-finalistes et les finalistes ne sont pas connus.
  - Les places des demies et de la finale partent en « ??? » (le drapeau « caché » de la place, +6, qui marche déjà
    pour les adversaires mystère).
  - Après chaque quart, notre crochet de résultat (`sub_826CEF28`) écrit le vainqueur dans sa place de demie, sur la
    fiche de carte (104 octets, places u16 à +16 + 12 p). Même chose après les demies pour la finale.
  - À vérifier :
    - que le jeu relit bien la carte entre deux matchs. C'est probable, car il lit la fiche à chaque PLAY ;
    - qu'avec SIMULATE sur tout le show, les résultats arrivent un par un avant le match suivant ;
    - que la règle du jeu « un catcheur, un match par carte » ne refuse rien (la carte est déjà écrite, sa vérification
      se fait au booking).
- **Difficulté : moyenne.** 2 séances de plus que le mode par semaine, et un risque sur la simulation d'un show entier.
  Si elle pose problème, on interdit le SIMULATE de ce show.

Recommandation : d'abord « un tour par semaine », qui est sûr et sert aussi au tournoi de titre vacant à 8 ;
ensuite « tout en un show » pour 8 participants.

### Préférence d'iMrBurn : de vrais menus du jeu (2026-11-30) : plan révisé

Base existante, native et déjà validée en jeu :
- le **tableau des stats générales** (Y sur RANKINGS) et la page STATISTICS de la fiche : la mise en page RANKINGS du
  jeu, 12 lignes par page, des **sections avec LB / RB**, des pages avec haut / bas, des titres de section en rouge ;
  les éléments du jeu sont remis en place à la fermeture ;
- la **boîte de choix du jeu** pour les actions (pages de 7 lignes avec MORE...).

Le menu UNIVERSE HISTORY devient donc **le tableau natif des stats générales, avec plus de sections (LB / RB)** :

| Onglet / section | Vrai menu ? | Comment |
|---|---|---|
| TITRES (lignée de chaque titre) | **oui** | un titre par page (haut / bas), ses règnes en lignes : déjà presque fait (TITLES / CHAMPIONS) |
| CATCHEURS (fiche : V / D, titres, derniers matchs, Rumble, MITB, KOTR, HOF) | **oui** | page STATISTICS de la fiche (RB / LB de la fiche du catcheur), avec plus de lignes et une 3e page DERNIERS MATCHS |
| MATCHS (derniers résultats, meilleurs matchs) | **oui** | section du tableau, une ligne par match (« A déf. B, RAW, sem. 3 ») |
| RECORDS (Triple Crown, Grand Slam, règnes, séries) | **oui** | section du tableau, une ligne par record |
| SAISONS | **oui** | section du tableau, une année par page (haut / bas) |
| TOURNOIS : résultats | **oui** | section du tableau, en texte (« QUART 1 : A déf. B », « FINALE : … »), un tournoi par page |
| TOURNOIS : arbre dessiné | **seulement ImGui** | le jeu n'a aucun écran qui dessine un arbre ; en vrai menu, l'arbre est en lignes de texte |
| HALL OF FAME | **oui** | section du tableau ; « INTRONISER » = boîte de choix du jeu |
| Créer un tournoi / KOTR (type, émission ou PPV, participants) | **oui** | boîtes de choix du jeu en suite (déjà utilisées par EDIT CALENDAR) ; participants choisis un par un dans la liste paginée, 8 ou 16 fois (un peu long, mais natif) |

Souris : ces écrans sont ceux du jeu, la souris des menus (Rendu) y marche comme ailleurs. Dans notre tableau, à
vérifier : la molette pour les pages, le clic sur LB / RB.

**MA PLAYLIST en vrai menu ?** Oui, mais moins pratique. La page JUKEBOX est une page Lua du jeu (5 lignes au plus),
donc une ligne THÈME + une ligne « DANS MA PLAYLIST : OUI / NON » (l'option A de l'étude du jukebox). Avec environ 150
thèmes, c'est gauche / droite thème par thème. À garder en ImGui sauf si iMrBurn préfère le natif.

**Paliers révisés (effort)**
1. Tableau natif des stats générales avec plus de sections : TITRES (lignées), SAISONS, RECORDS, et la fiche du
   catcheur avec V / D. **1-2 séances** (la machine existe).
2. MATCHS et DERNIERS MATCHS de la fiche (lignes « res » enrichies). **1 séance.**
3. Moteur de tournoi (un tour par semaine, 8 / 16), section TOURNOIS en texte, tournoi de titre vacant à 8.
   **2 séances.**
4. KOTR : création par les boîtes du jeu, prix (couronne, news, palmarès, match de titre majeur), puis « tout en un
   show » à 8. **3-4 séances.**
5. HALL OF FAME (boîte INTRONISER) et meilleurs matchs (note à trouver). **2 séances, plus la recherche.**
6. (en option, ImGui) arbre de tournoi dessiné, seulement si iMrBurn le veut en plus du texte.

## 6. WWE '13 : son Univers, ses stats et son historique (lu sur le disque d'iMrBurn, 2026-11-30, lecture seule)

Méthode : les textes de `pac/string.pac` (dossier « WWE 13 » de la recomp, titre 545108B4), décodés par
`tools/dev/strpac.py` dans le dossier de travail de la session. Rien dans le dépôt. Pas de code désassemblé.

Ce que disent les textes du mode Univers de WWE '13 :

- **STATISTICS** (fiche du catcheur) :
  - CHAMPIONSHIPS : TIMES et WEEKS HELD, par titre (MAJOR, MINOR, TAG, DIVA) ;
  - ROYAL RUMBLE : WINNER, PAST WINNERS ;
  - WRESTLEMANIA : WIN % ;
  - MONEY IN THE BANK.

  C'est exactement le modèle de notre page STATISTICS et de nos stats générales (déjà faites sur 2K14 / '13 en 1.0).
- **Rankings** (classements), **New Rivalry** (rivalités par news), **EDIT TEAMS**, **CALENDARIO / calendrier**.
- **Émissions** : SHOW LOGO, MATCH-UP SCREEN, ROSTER SIZE, ALL BRANDS, THEME, MINIMUM ; des **shows mineurs** (« Please
  select up to 2 Major Shows to host the Minor Show ») et des PPV co-organisés par 2 shows. Nos émissions créées s'en
  approchent (marques d'un show de base) ; un « show mineur » organisé par RAW et SmackDown = notre choix « les deux ».
- **Championship editor** : titres personnalisés (CUSTOM CHAMPIONSHIP, EDIT TITLE, DEFAULT CHAMPIONSHIP).
- Pas trouvé dans les textes : historique des matchs, records globaux, saisons, Hall of Fame. Dans WWE '13, « Hall of
  Fame » est le nom d'une émission (un événement), pas un menu de stats.

### Comparaison avec notre tableau natif

| WWE '13 | Chez nous |
|---|---|
| STATISTICS de la fiche (titres, Rumble, WrestleMania, MITB) | **déjà là**, plus V / D (palier 1) |
| Classements | jeu + classements complets et modifiables (1.0) |
| Rivalités (news) | news de rivalité (1.4), relations |
| Champions / vainqueurs passés | TITRES, CHAMPIONS, MITB, ROYAL RUMBLE |
| — | **en plus** : SAISONS, RECORDS (Triple Couronne, Grand Chelem…) |
| Shows mineurs, PPV co-organisés | émissions créées (base RAW / SmackDown / les deux), organisateur du PPV |
| Éditeur de titres | non (sujet à part) |

À reprendre de WWE '13 :
- le **vocabulaire** (STATISTICS, CHAMPIONSHIPS, TIMES / WEEKS HELD, PAST WINNERS, WIN %), déjà proche du nôtre ;
- une section **RIVALITÉS** (rivalités en cours et passées, d'après les relations et les lignes « vs ») ;
- éventuellement l'idée de **show mineur organisé par 2 shows** pour nos émissions créées.

Sur l'historique, nous allons déjà plus loin que WWE '13.

Captures utiles d'iMrBurn (pour coller à la présentation de '13) :
1. le menu principal du mode Univers de WWE '13 ;
2. l'écran STATISTICS d'un catcheur (toutes ses pages) ;
3. l'écran des champions / historique des titres, s'il existe ;
4. l'écran des rivalités (s'il y en a un).

### Captures de WWE '13 envoyées par iMrBurn (11, en français, 2026-12-01) : ce qu'elles montrent

Les textes seuls ne le montraient pas : WWE '13 **a des records**, ses « STATS HISTORIQUES ». Son menu STATISTIQUES a
5 pages, LB / RB, avec un indicateur de page :
- (a) **fiche d'un catcheur** :
  - TITRES (MAJEUR / MINEUR / TAG / DIVA : DÉTENU / SEMAINES, TOTAL) ;
  - **DURÉE D'ACTIVITÉ** (années / mois) ;
  - ROYAL RUMBLE : victoires, participations, **adversaires éliminés**, **temps sur le ring** (sur un match / au total) ;
  - WRESTLEMANIA : participations, main events, victoires, taux ;
  - MONEY IN THE BANK : victoires, taux après cash-in ;
- (b) **TITRES** : une carte par titre (logo de la marque, ceinture), NB DE FOIS REMPORTÉ et NB DE SEMAINES DÉTENU,
  chacun **avec le nom du détenteur du record** ;
- (c) **classement d'un titre** : top 10, avec ◄ ► pour passer de « fois remporté » à « semaines détenu », et un
  bandeau **NOUVEAU RECORD** ;
- (d) **SHOWS** : un jour par ligne (LUNDI SOIR RAW…, show mineur), puis les PPV ;
- (e) **un show** : le champion actuel (portrait) et les **ANCIENS CHAMPIONS** (9 lignes), par catégorie MAJEUR /
  MINEUR / TAG / DIVA ;
- (f) **STATS HISTORIQUES** : les records par titre et par show, avec le nom du détenteur :
  - Rumble : sur un match, éliminés et temps ; au total, victoires, participations, éliminés ;
  - WrestleMania : victoires, main events, participations ;
  - MITB : victoires, victoires après cash-in.

Le menu MODIFIER UNIVERS a des **OPTIONS SCÉNARISTIQUES** : un interrupteur général des scénarios, puis 4 sous-options
(shows sans PPV, former / dissoudre des équipes, humeur de la foule, blessures).

Ce qu'on garde, ce qu'on ajoute (comparé à notre tableau natif) :

| WWE '13 | Chez nous | À faire |
|---|---|---|
| 5 pages LB / RB + indicateur | 6 sections LB / RB | **réordonner comme '13** : FICHE, TITRES, CLASSEMENTS, SHOWS, STATS HISTORIQUES, puis nos SAISONS et RECORDS ; indicateur de page dans le sous-titre (« 2 / 7 ») |
| (a) fiche + DURÉE D'ACTIVITÉ | fiche + V / D | ajouter **DURÉE D'ACTIVITÉ** (du 1er au dernier match noté) |
| Rumble : éliminés, temps sur le ring | non noté | **recherche** : le jeu compte-t-il les éliminations et le temps d'un entrant ? sinon non faisable |
| (b) TITRES : records avec nom | section TITRES (déjà avec noms) | OK, garder |
| (c) top 10 fois / semaines + NOUVEAU RECORD | non | **ajouter** : une page par titre, deux variantes (fois, semaines) avec gauche / droite ; news « NOUVEAU RECORD » quand un record tombe |
| (d) SHOWS par jour + PPV | non | **ajouter** une page SHOWS (lecture de la semaine type et des PPV) |
| (e) champion + anciens par show et catégorie | CHAMPIONS par titre | **réorganiser** : une page par show × catégorie |
| (f) STATS HISTORIQUES avec noms | RECORDS (règnes, semaines, victoires, séries, Triple Couronne, Grand Chelem) | **ajouter** les meneurs Rumble (victoires, participations), WrestleMania (victoires, main events, participations), MITB (victoires, cash-in gagnés) |
| OPTIONS SCÉNARISTIQUES | UNIVERSE OPTIONS en 3 groupes | **rapprocher** : interrupteur « former / dissoudre des équipes » faisable (on connaît les effets 6 / 7 des histoires) ; blessures déjà là ; humeur de la foule et shows sans PPV : à chercher |

### Plan des paliers révisé (après WWE '13)

1. ~~Palier 1~~ fait (SAISONS, RECORDS, V / D ; build 20:55).
2. **Palier 1 bis, « comme WWE '13 »** (2 séances) :
   - ordre des pages, avec indicateur ;
   - DURÉE D'ACTIVITÉ ;
   - CLASSEMENTS top 10 (fois / semaines) ;
   - SHOWS ;
   - anciens champions par show et catégorie ;
   - meneurs Rumble / WM / MITB dans STATS HISTORIQUES ;
   - news NOUVEAU RECORD.
3. Palier 2 : historique des matchs (1 séance).
4. Palier 3 : tournois à 8 / 16, section TOURNOIS (2 séances).
5. Palier 4 : King of the Ring (3-4 séances).
6. Palier 5 : Hall of Fame et meilleurs matchs (2 séances, plus la recherche).
7. En plus : options scénaristiques façon '13 (1 séance pour équipes + blessures ; le reste après recherche), et la
   recherche Rumble éliminations / temps.

## 7. Fait : paliers 2 à 4 (2026-12-05 / 06), et ce qu'iMrBurn doit tester

Rien de tout ceci n'a encore été vu en jeu. Aucune clé toml nouvelle. Tout passe par de vrais menus du jeu (tableau
des stats, fiche du catcheur, boîtes de choix, en-têtes de MATCH CARDS).

### Palier 2 : historique des matchs (commit a788612)

- Après chaque match de l'Univers (joué ou simulé), une ligne « match » dans `universe_stats.txt`.
- Stats générales (RANKINGS, Y), section **DERNIERS MATCHS** (4 / 11) : une seule liste, la plus récente d'abord,
  100 matchs au plus ; l'émission et sa date en rouge au-dessus de ses matchs ; « A DÉF. B », TITRE ou NUL à droite.
- Fiche du catcheur, STATISTIQUES (descendre) : page **DERNIERS MATCHS** (11 derniers, adversaire et émission à
  gauche, V / D / NUL et TITRE à droite), puis page **FACE À FACE** (les 5 adversaires les plus rencontrés, V-D).
- L'historique commence avec ce build : les matchs d'avant n'y sont pas.

### Paliers 3 et 4 : tournois en arbre (4 / 8 / 16) et King of the Ring

- **Moteur** : un tour par carte. Les matchs d'un tour vont, en simple sans titre ni histoire, sur les cartes
  hebdomadaires de l'émission hôte ; le tour suivant attend les résultats. Un blessé déclare forfait quand son match
  arrive (sauf en finale : elle attend). Un tournoi se ferme après 16 semaines au plus.
- **Titre vacant** (réglage existant `wwe12_universe_tournaments`) : le tournoi passe à **8** quand 8 prétendants
  sont libres, sinon 4 comme avant ; la finale est le match de titre. News « TOURNOI ANNONCÉ » adaptée.
- **King of the Ring** : EDIT UNIVERSE > **TOURNOIS** > CRÉER UN KING OF THE RING :
  1. 8 ou 16 Superstars ;
  2. les mieux classées (classements des titres majeurs, champions majeurs exclus), ou au hasard ; hommes en
     activité, non blessés, toutes marques ;
  3. l'émission des tours (RAW, SmackDown ou Superstars, si elle est au calendrier) ;
  4. la finale : dans cette émission, ou à un PPV du calendrier assez loin pour les tours d'avant. Si les finalistes
     ne sont pas connus à temps pour ce PPV, la finale va à la carte suivante de l'émission.
- **Prix** : news « VIVE LE ROI », « KING OF THE RING » sur la fiche (palmarès), et un match pour le titre majeur de
  sa marque (sinon l'autre) : au PPV suivant, il prend la place du challenger du match de ce titre ; sinon, au bout de
  5 semaines, un match contre le champion sur une carte hebdomadaire. Pas de couronne visible : le jeu n'en a pas.
- **ANNULER UN TOURNOI** dans le même menu.
- **Bracket visible** : stats générales, section **TOURNOIS** (5 / 11) : les Kings of the Ring par année, puis
  chaque tournoi sur sa page (émission, finale, vainqueur ou EN COURS, puis chaque tour : « A DÉF. B », « A VS
  B », « ??? » pour une place pas encore connue). Sur MATCH CARDS, l'en-tête du match dit « KING OF THE RING : QUART
  DE FINALE », « TOURNOI : DEMI-FINALE »…
- Pas encore fait : le mode « tout en un show » (quarts, demies et finale sur la même carte). Il reste risqué (la
  carte est faite avant le show) ; à faire après un premier test réussi du mode « un tour par semaine ».

### Tests à faire par iMrBurn (un seul passage, dans l'ordre)

1. **Derniers matchs** : jouer un match et simuler le reste d'une émission. RANKINGS, Y, LB / RB jusqu'à DERNIERS
   MATCHS (4 / 11) : les matchs sont là, sous le nom de l'émission. Fiche d'un catcheur qui a combattu, STATISTIQUES,
   descendre : DERNIERS MATCHS, puis FACE À FACE.
2. **Créer un King of the Ring** : EDIT UNIVERSE > TOURNOIS > CRÉER, 8 Superstars, les mieux classées, RAW, finale
   « DANS RAW ». La boîte de fin résume le tournoi ; la news « KING OF THE RING » arrive.
3. Semaine suivante : MATCH CARDS de RAW, des matchs ont l'en-tête « KING OF THE RING : QUART DE FINALE ». Les simuler
   ou les jouer. Section TOURNOIS (5 / 11) : les vainqueurs passent au tour suivant.
4. Continuer jusqu'à la finale (3 semaines) : news de finale, puis « VIVE LE ROI ». Section TOURNOIS : VAINQUEUR. Sa
   fiche : KING OF THE RING 1. Au PPV suivant : il est le challenger du titre majeur de sa marque.
5. Bonus si le temps le permet : un 2e King of the Ring à 16 avec la finale à un PPV ; ANNULER UN TOURNOI ; libérer un
   titre (TITLE MANAGEMENT > VACATE) avec 8 prétendants libres : tournoi à 8.

À regarder dans le log en cas de souci : les lignes `[univers] tournament`, `[univers] King of the Ring`.

## 8. Étude : King of the Ring « tout en un show » (2026-12-05, lecture du code, rien de codé)

But : 8 participants, quarts (4 matchs), demies (2) et finale (1) sur la même carte, soit 7 matchs. À faire seulement
après un premier test réussi du mode « un tour par semaine » (§7).

### Ce que le code du jeu montre déjà (lecture du code traduit)

- **Simuler un match** (`sub_826C9050(owner, match, mode, …)`) charge le match **au moment de le simuler** :
  `sub_826BFE18(contexte, match)` → la fiche de la carte de l'émission du jour (`sub_826CCD90(vue) + 4`,
  `sub_826CB8B0(liste, match)`, fiche de 104 octets), puis ses places une par une (`sub_826D4958`). Ensuite le résultat
  (`sub_826C8690(owner, match, 1)`, où notre crochet de résultat `sub_826CEF28` est appelé).
- **Simuler toute l'émission** (menu Univers, boucle en `0x82546928`) : pour chaque match pas encore joué
  (`sub_826D21D8(vue, k) == 1`), `sub_826C9050(owner, k, 0, -1, -1)`. Donc un match à la fois, et le chargement du
  match suivant a lieu **après** le résultat du précédent.
- **Jouer un match** : `sub_826C9128` appelle aussi `sub_826BFE18` (même chargement depuis la fiche).
- Conclusion : si notre crochet de résultat réécrit les places des demies et de la finale dans les fiches de la carte,
  le match suivant les lit. Ce point, le plus risqué de l'étude du 2026-11-30, est **prouvé par la lecture**.

### Comment le coder

1. **Fabrication de la carte** (au jour du show hôte, crochet `sub_826EAEB0` déjà utilisé) : les 7 fiches de
   l'émission hôte deviennent des simples (seulement des fiches à 2 places, sans histoire ni titre). Les quarts sont en
   matchs 1-4, les demies en 5-6, la finale en 7 (en-tête MAIN EVENT). S'il manque des fiches à 2 places, on garde le
   mode « un tour par semaine ».
2. **Places pas encore connues** : un catcheur du tournoi en « place réservée » (par exemple le premier de chaque
   quart), avec le drapeau « ??? » (+6 = 1, comme les adversaires mystère, déjà vu en jeu).
3. **Après chaque quart / demie** (notre crochet de résultat) : on écrit le vainqueur dans sa place de demie ou de
   finale, dans la fiche de la carte (`sub_826CCC38(vue, show) + 4`, place à +16 + 12 p : u16 catcheur, +6 remis à
   0). Si l'écran MATCH CARDS est ouvert, on met aussi à jour sa copie (C+3248 + ligne × 104).
4. **Garde-fous** :
   - X SIMULATE (notre crochet de `sub_826C9050`) et PLAY refusés sur une demie ou la finale tant que ses places ne
     sont pas connues (message dans la boîte du jeu).
   - Un nul en quart : le match est rejoué en simulation forcée (vainqueur au hasard), comme notre X à vainqueur
     imposé (`sub_826C4358`).
5. Option dans le menu TOURNOIS : « TOUT EN UN SHOW » (8 participants seulement : 16 = 15 matchs, impossible sur une
   carte).

### Ce qu'il reste à prouver (en jeu, pendant le premier test de ce mode, pas avant)

- Que la règle du jeu « un catcheur, un match par carte » ne refuse pas la carte avec une place réservée (le même
  catcheur sur deux fiches avant le résultat). Sinon : une place réservée hors tournoi, cachée.
- Que l'écran d'entrée et la sélection montrent bien le vrai catcheur une fois le drapeau « ??? » retiré.
- Que la sauvegarde garde les places réécrites (elles sont dans la carte, donc dans le bloc Univers : très probable).

Effort : 1 à 2 séances. Risque : moyen, surtout la règle d'un match par carte.
