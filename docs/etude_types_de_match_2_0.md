# Types de match et fonctions de match de la liste 2.0 : étude (lecture seule)

Demande d'iMrBurn (liste du 21/11, `docs/feuille_de_route_2_0.md` et `docs/suggestions_joueurs.md`), relayée par la
Main le 2026-12-05. Rien de codé ni de compilé. Taille : **S** = 1 séance, **M** = 2-4, **L** = 5-10, **XL** = plus /
sans garantie. « 6 places » = la limite du match à 6 catcheurs (`docs/etude_plus_de_6_catcheurs.md`, en pause).

## Ce qui sert de base (déjà prouvé)

- **Table des règles RUL** (`misc.pac`, 119 fiches de 108 octets, lecteur `sub_82A30590(id)`) : +0 nombre de
  personnes, +2..+19 six places {numéro, équipe, genre}. **Table OPT** (une fiche de 64 octets par règle, bit 7 =
  verrouillé) : 1 tombé, 2 K.O., 4 sans DQ, 6 par-dessus la 3e corde, 7 abandon, 8 minutes, 12 chutes de l'Iron Man,
  20 Hell in a Cell, 26 Last Man Standing, **32 interférence** (forcée à 0 hors ligne), **34 nombre de personnes**,
  **36 tornado**, **37 élimination**, 40 first blood, 56 extreme rules, 58 tag, 59 inferno (notes de Kaiko pour
  SvR 2011, même moteur, même table : `work/kaiko-svr2011/docs/MATCH_TYPES_RESEARCH.md`).
- **Ajouter une ligne de menu qui joue une autre règle** : crochet sur `sub_82449898(menu, ligne, &a, &b)` (la façon
  dont I QUIT et SPECIAL GUEST REFEREE sont arrivés en 1.4, `wwe12_match_modes.cpp`), sans toucher à `menu.pac`.
- **Juge des chutes / fin de match** et objet de fin (+68 type de fin, match+336 raison) : déjà crochetés pour I Quit.
- **Match Creator étendu** (`wwe12_mc_unlock`, 1.0) : time limit partout, KO / LMS en cage et HIAC, OTR et élimination
  à 3+.
- **Kaiko l'a déjà fait sur SvR 2011** (même moteur) : Slobber Knocker, Three Stages of Hell (et ses « sets »),
  Gauntlet Eliminator (5-6 personnes), Falls Count Anywhere Tornado. Ses notes disent comment ; **lui redemander
  l'accord** avant de s'inspirer de son code pour ces nouveaux sujets (règle de `credits-and-permissions`), et le
  créditer.

## Classement (le plus rentable d'abord)

| # | Demande | Faisable dans l'existant ? | Taille | 6 places / 512 Mo ? |
|---|---|---|---|---|
| 1 | **Tornado Tag à 6** (3 contre 3, tout le monde dans le ring) + **Elimination** | Oui : une fiche RUL à 6 (copie du 6-man tag) avec OPT 36 tornado = 1 (+ 37 élimination), servie par une ligne de menu (`sub_82449898`). Le 4-man tornado existe déjà, le moteur sait faire. | **S-M** | Non (6 = la limite, pas au-delà) |
| 2 | **2 contre 3 Tornado** | Oui, même recette sur la fiche handicap TWO ON THREE (5 personnes). | **S** (après le 1) | Non |
| 3 | **2 contre 2 Tornado Table / Extreme Rules**, **Hardcore Triple Threat Tornado** | Oui : tornado + les octets OPT des règles existantes (table = condition FLAMING TABLE / TABLE, 56 extreme rules). Le Hardcore Triple Threat Tornado (3 équipes de 2) dépend du 4. | **S** chacun (après le 1) | Non |
| 4 | **2 contre 2 contre 2** (SvR 2008 : 3 équipes, un seul de chaque équipe dans le ring) | Incertain : WWE '12 n'a que des tags à 2 équipes. Il faut que les relais (tags), l'attente sur le tablier et le juge sachent 3 équipes. À vérifier dans la fiche RUL (+2..+19 : l'équipe par place) avant de promettre. | **M-L** | Non (6 personnes) |
| 5 | **Chronomètre visible dans tous les types** | Le jeu a déjà un chrono à l'écran quand il y a une limite de temps. Piste : l'afficher sans limite (temps qui monte), en réutilisant son élément de l'interface du match ; sinon un petit affichage à nous (dernier recours). | **S-M** | Non |
| 6 | **Liberté totale des règles** (ex. 2 sur 3 Last Man Standing en HIAC / Inferno) + **option du launcher** « configs non restreintes » | En partie fait (`wwe12_mc_unlock`). Ouvrir les combinaisons restantes = lever des verrous OPT (bit 7) et les « allowed » de `/MRME/MRPD`. Risque : certaines combinaisons n'existent pas dans le moteur (plantage ou match sans fin) : à ouvrir une par une, derrière l'option du launcher, coupée par défaut. | **M** (+ essais) | Non |
| 7 | **Slobber Knocker** (le joueur contre une file d'adversaires pendant un temps) | Oui (Kaiko : règle gauntlet 0x52 remodelée, compteur « BEATEN: n », juge des chutes). Le Gauntlet de WWE '12 existe (HANDICAP > GAUNTLET). | **M** | La file passe par les 6 places (au plus 5 adversaires chargés à la fois) |
| 8 | **Gauntlet Turmoil** + sous-menu du nombre d'adversaires | Oui jusqu'à 5-6 personnes (Kaiko : Gauntlet Eliminator à 6, entrées toutes les minutes). Le sous-menu : une page de menu du jeu à nous (comme GRAPHICS / JUKEBOX). Au-delà de 6 : bloqué. | **M** | **Oui au-delà de 5 adversaires** |
| 9 | **3 Stages of Hell** | Oui (Kaiko : juge des chutes + changement de règle entre les manches ; ses « sets » table / échelle / TLC). Plus délicat : changer la règle en plein match (objets, cage). | **M-L** | Non |
| 10 | **Beat the Clock Sprint** (gagner plus vite que le temps fixé, enchaînement) | Un match 1 contre 1 avec un temps cible : chrono (5) + juge (fin si le temps est dépassé). La version « série de matchs » demande d'enchaîner des matchs : plus long. | **M** (1 match), **L** (série) | Non |
| 11 | **Afficher les touches de chaque catcheur à l'écran** | Lecture des manettes faite par nous ; l'affichage serait à nous (pas d'élément du jeu pour ça). Les icônes de boutons (dont PS3) existent déjà. | **M** | Non |
| 12 | **King of the Ring** | Un tournoi : tableau, enchaînement des matchs, couronnement. Rien dans le jeu (pas de trace, comme dans SvR 2011). Le tableau d'un tournoi existe peut-être dans l'Univers (titres vacants : à regarder). | **L** | Non |
| 13 | **Interférence au bouton** | Le jeu a l'interférence (Univers, octet OPT 32, coupé hors Univers). Il faut un personnage de plus qui entre en plein match : il prend une place. En exhibition à 6, plus de place. | **L** | **Oui** (une place libre ; à 6, bloqué) |
| 14 | **Spectateurs qui donnent des armes** | Rien de tel : animations du public, objet passé au catcheur, collisions. | **XL** | Non |
| 15 | **Monter sur la table des commentateurs** | Rien de tel : la table n'est pas un décor où marcher ; collisions, animations de montée / prises dessus. | **XL** | Non (mais la table dépend des commentateurs, gardés) |

## Recommandation

1. **Paquet « Tornado »** (1, 2, 3) : une seule mécanique (fiches RUL / OPT + lignes de menu), 5 types de match pour
   environ 2-4 séances. Le plus rentable.
2. **Chronomètre partout** (5) et **option launcher des règles libres** (6) : petits, utiles à tous.
3. **Slobber Knocker, Gauntlet Turmoil, 3 Stages of Hell** (7-9) : après l'accord de Kaiko, en reprenant ses idées
   (crédit).
4. Plus tard : 2v2v2 (après vérification), Beat the Clock, touches à l'écran, King of the Ring.
5. À mettre de côté : interférence au bouton (bloquée à 6 places), spectateurs et table des commentateurs (XL).

Clés toml : aucune créée sans l'accord d'iMrBurn. Les nouveaux types arrivent comme des lignes de menu du jeu (règle :
menus du jeu d'abord, ImGui en dernier recours).

## Fait : paquet Tornado (2026-12-06, validé par iMrBurn : « pour moi c'est ok »)

- **Déjà dans le jeu** (rien à faire) : 2 contre 2 Table / Extreme Rules tornado = TWO ON TWO > TORNADO TAG > TABLE /
  EXTREME RULES ; 2 contre 2 Elimination Table Tornado = TWO ON TWO > ELIMINATION TAG > TABLE TORNADO.
- **Ajoutés** (`port/src/native/wwe12_tornado.cpp`, réglage `wwe12_tornado`, coupé par défaut en attendant la décision
  d'iMrBurn ; lanceur `tools/dev/lancer_test_tornado.bat`) : PLAY > 6-MAN > TORNADO TAG et ELIMINATION TORNADO,
  PLAY > HANDICAP > TWO ON THREE TORNADO. Vrais lignes des menus du jeu (copies de NORMAL TAG / ELIMINATION TAG /
  TWO ON THREE TAG, comme le Special Guest Referee).
- **Comment** : la ligne joue la règle écrite dans sa fiche (+0x5C) : la règle tornado du jeu, 4 TORNADO TAG TEAM ou
  10 ELIMINATION TORNADO TAG, agrandie le temps du match à 6 ou 5 personnes (personnes, places, table des manettes
  +24 et écran de choix +52 de la règle 8 ou 19). Places de Yuke's : règle 94 (3 contre 3 : forme 6, places
  0,1,2,3,1,2) et règle 111 (2 contre 3 : forme 15, places 0-4). Remis au prochain écran de choix.
- **Leçons** (essais 1-2 ratés) : transformer une règle tag en tornado par ses options ne marche pas. Les options du
  match sont copiées en G+12 (`sub_82A39AC0` → `sub_82A3E090`), mais l'option tag (G+70) n'est jamais lue et
  l'option tornado (G+48) n'a qu'un lecteur : le départ sur le tablier vient de la règle elle-même. La forme (RUL
  +20) choisit le gabarit des places de départ (`sub_82632AD0`, table 0x82032708 ; formes 11 / 12 = gabarit 13 de
  la Chambre).
- À décider par iMrBurn : `wwe12_tornado` activé par défaut (comme I Quit / Special Guest Referee en 1.4) et une clé
  dans `wwe12.toml` / le launcher.

## Suite proposée (dans l'ordre du classement)

1. **Chronomètre visible dans tous les types (S-M)** : le jeu affiche déjà le temps quand une limite est réglée.
   Piste : trouver l'élément de l'interface du match qui le dessine et le montrer sans limite (temps qui monte), via
   l'option du jeu plutôt qu'un dessin à nous. Première étape en lecture seule : qui crée / cache ce chrono.
2. **Règles libres + option du launcher (M)** : prolonger `wwe12_mc_unlock` (Match Creator) : ouvrir, derrière une
   option coupée par défaut, les combinaisons encore verrouillées (bit 7 des OPT, « allowed » de `/MRME/MRPD`), une
   par une, en vérifiant par la lecture du code que le moteur les sait (ex. 2 sur 3 Last Man Standing en HIAC /
   Inferno) ; celles qui n'existent pas dans le moteur restent fermées.
3. Puis Slobber Knocker / Gauntlet Turmoil / 3 Stages of Hell, après l'accord de Kaiko.

## Étude : chronomètre visible dans tous les types (2026-12-06, lecture seule)

Ce qui est prouvé (fichiers et code) :
- **La limite de temps est l'option 8** des règles (OPT, minutes : IRON MAN 54 = 15 ; LAST MAN STANDING 59 et INFERNO
  81 = 0x80, verrouillée à 0 ; toutes les autres 0). En match, les options sont copiées en G+12 (`sub_82A39AC0` →
  `sub_82A3E090`) : **les minutes sont en G+20**, lues par une centaine de fonctions (juge, fin par TIME OUT, HUD…).
  L'option 21 (G+33, « chronométré ») n'a que deux lecteurs (`sub_821B4F70`, `sub_8227EEC0`).
- Le chrono du jeu n'existe à l'écran que dans un match à limite de temps (compte à rebours). Depuis la 1.0,
  `wwe12_mc_unlock` permet déjà de régler TIME LIMIT dans tous les types via le MATCH CREATOR.
- Textes du jeu : 2934 « TIME », 41534 / 3366 « TIME LIMIT », 2944 « TIME OUT ».

Deux voies :
- **A (S, données seules)** : un réglage qui donne une limite de temps à tout match qui n'en a pas (ex. 60 minutes,
  option 8 non verrouillée réglée au lancement) : le chrono du jeu s'affiche partout, **en compte à rebours**, et le
  match finit en TIME OUT (nul) au bout de la limite. Simple, sûr, mais change un peu la règle.
- **B (M)** : un vrai chrono qui monte, sans limite : il faut trouver l'élément du HUD qui dessine le temps et la
  condition qui le cache sans limite. La lecture seule ne suffit pas à le désigner parmi la centaine de lecteurs de
  G+20 : une sonde en un essai (journal des lecteurs de G+20 appelés à chaque image dans un match avec TIME LIMIT,
  puis dans un match sans) le donnerait, puis le crochet (montrer l'élément, afficher le temps écoulé).

Recommandation : **A d'abord** si iMrBurn accepte un compte à rebours long (rapide, sans risque) ; **B** s'il veut un
chrono qui monte (une sonde, puis le code).

## Plan : Gauntlet Turmoil (2026-12-07, lecture seule, accord de Kaiko donné) → devenu GAUNTLET ELIMINATOR

> **Renommé le 2026-12-08** (iMrBurn) : ce match, chacun pour soi avec des entrées à la minute, est un **Gauntlet
> Eliminator** (le nom de Kaiko). Le vrai Gauntlet Turmoil, une superstar contre une équipe en 1 contre 1 l'un après
> l'autre, est planifié plus bas. Fichier `wwe12_gauntlet_eliminator.cpp`, réglage `wwe12_gauntlet_eliminator`,
> lignes GAUNTLET ELIMINATOR (4), (5), (6). Les entrées à 60 s sont validées en jeu ; on le garde tel quel.

Le match : 2 catcheurs commencent, les autres entrent un par un toutes les minutes, chacun pour soi. Un tombé ou un
abandon élimine, et le dernier restant gagne. Un sous-menu choisit le nombre de catcheurs : 4, 5 ou 6, soit 3 à
5 adversaires (6 places au plus).

**Ce qu'on reprend de Kaiko** (SvR 2011, `port/src/gauntlet_eliminator.cpp`, licence MIT, copie locale
`work/kaiko-svr2011` du 2026-10-29) :
- la règle gauntlet 0x52 agrandie, chacun dans sa propre équipe ;
- les entrées toutes les 60 s, en avançant l'entrée quand il ne reste qu'un catcheur dans le ring ;
- avant le juge des chutes, un tombé qui ne décide pas le match élimine le perdant : il sort et sa chute est
  reprise ;
- le dernier tombé est laissé au juge, qui donne le gagnant.

La notice MIT sera gardée dans le code, avec un crédit dans `THIRD_PARTY.md`, les docs et les notes de version.

**Ce qui change pour WWE '12** (code lu le 2026-12-07) :
- **Juge des chutes** = `sub_82263440`. Il fait entrer un coéquipier du perdant (même équipe, acteur +2508) en
  mettant son +998 à 0. Il finit le match quand l'équipe n'a plus personne : il écrit G+336, G+11988/11989 et le
  compteur de victoires, puis appelle `sub_82260B90`. Avec une équipe par catcheur, il finirait donc le match au
  premier tombé. Notre crochet avant le juge élimine à la place, tant qu'il reste au moins 2 catcheurs (dans le
  ring ou en attente).
- **Champs des acteurs** : +998 état (0 dans le match, 1/8 en attente, 4 dehors), +999 tombé, +1000 battu par,
  +3428 rôle (3 = entrant en attente), +3140 entré.
- **Entrées** : la tâche `sub_823FA310` amène au ring, en gauntlet, l'acteur dont le +998 vaut 0 et dont le temps
  d'entrée est passé. Ce temps se lit dans la fiche du participant, au champ +36 (en secondes). Donc, comme chez
  Kaiko, l'entrée se fait en mettant +998 à 0 sur le suivant à l'heure voulue.
- **Sortie d'un éliminé** : le jeu a déjà sa propre sortie de gauntlet (mouvement 13118, `sub_8222BE08`), car on
  reste sur la règle 82.
- **Menu** : la ligne HANDICAP > GAUNTLET TURMOIL, copie de la ligne GAUNTLET, se fait comme le Tornado (crochet
  `sub_82DE92F8`). Son sous-menu 4 / 5 / 6 SUPERSTARS se fait en lignes du jeu, comme les sous-menus de durée de
  l'Iron Man ; une page Lua à nous (comme GRAPHICS) seulement si ça ne passe pas. Pas d'ImGui.
- **La règle 82 agrandie à n** : personnes, places {numéro, équipe = numéro, genre 3 pour les entrants}, puis la
  table des manettes (+24) et l'écran de choix (+52) d'une règle de n personnes, comme le Tornado et le Special
  Guest Referee. La règle est remise comme avant au prochain écran de choix.
- **Pas d'affichage « N LEFT / NEXT ENTRANT » en v1.** Le chrono du match suffit ; un affichage serait à décider
  ensuite.

**Risques :**
- La fiche de la règle 82 n'est pas lisible dans le code (elle est remplie au démarrage). Il faut journaliser ses
  108 octets au premier essai, avant d'y écrire quoi que ce soit (on vérifie d'abord, comme pour le Tornado).
- Le juge compte les acteurs à +998 = 0 : un catcheur seul dans le ring avant l'entrée suivante peut le faire
  décider trop tôt.
- L'IA sans adversaire dans le ring : Kaiko a eu un plantage (`sub_8280CFD0` dans SvR 2011), l'équivalent dans
  WWE '12 est à trouver.
- Il faut un écran de choix à 4-6 catcheurs avec la règle 82.
- Le changement de catcheur (BACK) doit sauter les éliminés et ceux qui attendent.

**Taille : M, 3 séances.**
1. Menu, sous-menu, règle agrandie, journal de la fiche 82.
2. Entrées et éliminations (crochet du juge).
3. Corrections après les essais.

Réglage `wwe12_gauntlet_eliminator`, coupé tant que ce n'est pas validé, sans clé toml. Ensuite : Slobber Knocker
(même juge, même règle), puis 3 Stages of Hell.

### Fait (code, 2026-12-07) : Gauntlet Eliminator (d'abord appelé Gauntlet Turmoil)

`port/src/native/wwe12_gauntlet_eliminator.cpp` (commit e3b9868). Le réglage `wwe12_gauntlet_eliminator` est coupé et
n'a pas de clé toml. Compilé, essai en jeu à venir.

**La règle 82 dans le fichier du joueur** (misc.pac RUL à 0x9630) :
- 4 personnes, places {0, éq. 0}, {1, éq. 1}, {2, éq. 1, genre 3}, {3, éq. 1, genre 3} ;
- forme 8, manettes 6, écran de choix 2, nom 40773.

**Écrans de choix empruntés** : règle 14 (4 personnes, manettes 5 / écran 9), règle 38 (5 : 7 / 4) et règle 35
(6 : 9 / 5).

**Le juge, `sub_82263440`** : pendant son appel, un catcheur du ring prend l'équipe du perdant. Le jeu continue
alors comme quand un coéquipier entre dans son propre Gauntlet.

## Plan : Slobber Knocker (2026-12-07)

Le match : le joueur contre une file d'adversaires qui ne finit pas, jusqu'à la fin du temps. On compte les
adversaires battus.

**Repris de Kaiko** (`slobber_knocker.cpp`, MIT) :
- la règle gauntlet 0x52 ;
- un écran de choix 1 contre 1, les adversaires suivants pris au hasard ;
- l'adversaire battu, une fois sorti, se remet en attente, et la file tourne ;
- le compteur des adversaires battus.

**Pour WWE '12** (même juge `sub_82263440` que le Gauntlet Turmoil, ici sans astuce : les adversaires sont tous dans
l'équipe 1, c'est le Gauntlet du jeu) :
1. **Ligne HANDICAP > SLOBBER KNOCKER** (copie de la ligne GAUNTLET, règle 82), dans le même fichier de code que le
   Turmoil.
2. **Règle 82 à 5 personnes** : le joueur (éq. 0), puis 4 adversaires de l'éq. 1, dont 3 en attente.
3. **Limite de temps** : option 8 en G+20, 10 minutes par défaut. La fin du temps passe par le TIME OUT du jeu, sans
   changer la fin.
4. **File sans fin** : quand un adversaire battu est sorti (+999 ≠ 0 et plus visible), on remet +998 = 1, +999 = 0,
   +3140 = 0, rôle 3. S'il n'y a personne en attente au moment d'un tombé, on le fait avant l'appel du juge, sinon
   celui-ci finirait le match.
5. **Le compteur** : il est compté à chaque tombé, dans le crochet du juge, et noté dans le journal. Le jeu n'a pas
   d'élément pour l'afficher en match : un petit affichage à nous serait de l'ImGui, à faire seulement si iMrBurn le
   veut. Version 1 : le nombre est écrit dans le texte de fin (« BY WAY OF »), si c'est faisable proprement ; sinon
   on demande.

**Risques :**
- Remettre en attente un catcheur qui vient de sortir. Kaiko a eu des plantages en déchargeant un catcheur, mais ici
  on ne décharge rien : on réutilise les mêmes 4 adversaires, comme sa version finale.
- La sortie du jeu après la défaite (mouvement 13118) doit être finie avant qu'il puisse revenir.

**Taille : M, 2 séances.** On le code après le résultat de l'essai du Turmoil, qui partage le juge et les entrées.

**Codé le 2026-12-08** (cvar `wwe12_slobber_knocker`, coupée tant que non validée) : HANDICAP > GAUNTLET >
SLOBBER KNOCKER > 5 / 10 / 15 MINUTES. Règle 82 à 6 (le joueur contre 5 adversaires, écran de choix de la règle 35),
limite de temps verrouillée dans l'option 8 (et G+20 vérifié au départ). Le battu sort par la sortie du gauntlet
(+998 4 aussitôt, +999 revient à 0 vers 4 s, vu dans gauntlet5.log) puis se remet en attente : +998 1, rôle 3,
+3140 0, +1000 0, +1752 0, temps d'entrée 1 s. La tâche d'entrée `sub_823FA310` exige +1028 0, +3140 0 et, en
gauntlet, +998 0 (lu dans le code). Compteur : « SLOBBER KNOCKER - BEATEN: n » à la place du nom du match (non prouvé
que l'écran relise le texte pendant le match) et dans le journal. Ses dégâts restent.

## Plan : le vrai Gauntlet Turmoil (2026-12-08)

Le match : la superstar du joueur affronte une équipe de N adversaires (2 à 5), en 1 contre 1, l'un après l'autre.
- Un seul adversaire est dans le ring à la fois.
- Quand il est battu (tombé, abandon ou K.O.), le suivant entre aussitôt.
- La santé et l'endurance de la superstar ne repartent pas à zéro : tout se passe dans un seul match.
- La superstar gagne quand le dernier adversaire tombe, et perd dès qu'elle perd une fois.

**C'est déjà le Gauntlet du jeu** (HANDICAP > GAUNTLET, règle 82), avec 3 adversaires.
- Sa fiche (lue dans misc.pac) : le joueur dans l'équipe 0, un adversaire de l'équipe 1 dans le ring, et deux de
  l'équipe 1 qui attendent (genre 3).
- Le juge `sub_82263440` fait entrer le coéquipier suivant du perdant. Il finit le match quand l'équipe n'a plus
  personne, donc dès que le joueur perd, puisqu'il est seul dans son équipe.
- La tâche d'entrée `sub_823FA310` amène le suivant au ring.

Le Turmoil, c'est donc la règle 82 avec N adversaires au lieu de 3, sans rien changer à la façon de jouer.

**Ce qu'on fait :**
1. **Lignes** : HANDICAP > GAUNTLET TURMOIL (2), (3), (4), (5), à côté de GAUNTLET ELIMINATOR (4), (5), (6).
   - Même code de menu : une liste de lignes, chacune avec son nombre de catcheurs et sa façon de jouer.
   - Le (3) est le GAUNTLET du jeu, sous un autre nom ; on peut s'en passer.
2. **Fiche 82 à N+1 personnes** : place 0 = {0, équipe 0}, place 1 = {1, équipe 1}, places 2 à N = {i, équipe 1,
   genre 3}.
   - On réutilise le `Patch` de l'Eliminator, avec en paramètre « chacun son équipe » (Eliminator) ou « le joueur
     contre l'équipe 1 » (Turmoil et Slobber Knocker).
   - On réutilise aussi le crochet du genre (`sub_82A36150` : les places 2 et suivantes en attente) et la remise de
     la fiche au prochain écran de choix.
3. **Écran de choix** :
   - à 4 personnes, celui du Gauntlet du jeu ;
   - à 3 personnes, celui de ONE ON TWO (règle 1 contre 2, à lire dans misc.pac) ;
   - à 5 et 6, ceux des règles 38 et 35 (tout le monde sur l'écran, le joueur en premier), comme l'Eliminator.
4. **Le match** : pas de minuteur et pas d'astuce sur le juge, le jeu fait tout. Notre code journalise seulement les
   changements d'état et met un temps d'entrée à 1 s au suivant si le sien est à 0. Il faut vérifier par le journal
   que le jeu donne bien un temps d'entrée aux attendants 4 et 5.
5. **Compteur « Opponent n/N »** : le jeu n'a pas d'élément pour l'afficher en match. Il ne sera fait que si l'on
   trouve un texte du HUD à détourner (par exemple le nom du match) ; sinon rien, pas d'ImGui.

**Code commun avec le Slobber Knocker** : celui-ci est un Turmoil avec une limite de temps (option 8 en G+20) et une
file sans fin. L'adversaire battu, une fois sorti, est remis en attente (+998 = 1, +999 = 0, +3140 = 0, rôle 3), et
on compte les battus. Les deux types passent par la même fiche « le joueur contre l'équipe 1 » et le même journal ;
le Slobber Knocker n'ajoute que la file sans fin et le temps.

**Risques :**
- 5 ou 6 places dans un gauntlet : la forme 8 (départ) et le temps d'entrée des attendants 4 et 5 ne sont pas
  prouvés. On les journalise au 1er essai, et on met un temps de 1 s s'il est à 0.
- Les écrans de choix à 5 et 6 ne montrent pas « 1 contre N » (pas de tel écran dans le jeu).

**Taille : S, 1 séance** (surtout des données). Puis le Slobber Knocker, M (la file sans fin).

## Plan et code : GAUNTLET 1V1 (2026-12-08, le « Gauntlet » de 2K26)

Le match :
- N catcheurs (4 à 6), chacun pour soi, et seulement deux dans le ring.
- Au tombé, à l'abandon ou au K.O., le perdant est éliminé et sort. Le gagnant reste avec ses dégâts et affronte le
  suivant, qui entre aussitôt.
- Il finit quand il n'en reste qu'un.
- Le joueur choisit un catcheur, ou personne (Tab → « personne ») pour regarder l'IA. Tab peut prendre un autre
  catcheur du ring (règle du changement de catcheur : pas ceux qui attendent).

**C'est le code de l'Eliminator sans son minuteur** (même fichier `wwe12_gauntlet_eliminator.cpp`, réglage
`wwe12_gauntlet_1v1`, coupé) :
- même fiche 82 (chacun son équipe, places 3 et suivantes en attente) ;
- même crochet du juge `sub_82263440` : tant qu'il reste au moins 2 catcheurs, dans le ring ou en attente, un tombé
  élimine ; au dernier, le juge finit le match normalement ;
- l'entrée « un seul dans le ring → le suivant entre » fait déjà venir le suivant dès l'élimination. Seule l'entrée à
  la minute est coupée.

**Lignes** : GAUNTLET 1V1 (4), (5), (6). La page HANDICAP montre au plus 14 lignes (4 du jeu + 1 tornado + 3 Turmoil +
3 Eliminator + 3 1V1 = 14). Donc pas de « (3) » : le GAUNTLET TURMOIL (3) a été retiré, c'est le GAUNTLET du jeu.

**Risque :** le suivant entre pendant que le perdant est encore à terre. C'est comme le Gauntlet du jeu ; on ajoutera
un délai de quelques secondes si ça gêne.

## Plan : un seul GAUNTLET avec sous-menus (2026-12-08, demande d'iMrBurn : « pas 36 lignes »)

**Le menu voulu :**
- HANDICAP > **GAUNTLET ▶** : la ligne du jeu elle-même, rendue sous-menu.
  - Elle ouvre la page « type » : **GAUNTLET TURMOIL ▶**, **GAUNTLET ELIMINATOR ▶**, **GAUNTLET ▶** (le 1 contre 1
    successif).
  - Chaque type ouvre la page « participants » : **4 / 5 / 6 SUPERSTARS** (Turmoil : 3 à 6 ; le 4 du Turmoil est le
    Gauntlet du jeu tel quel).
- HANDICAP revient à 5 lignes : les 4 du jeu et TWO ON THREE TORNADO.

**Le piège de la flèche** (vu le 2026-12-07) :
- Le jeu retrouve une ligne par son id (recherche binaire : les ids doivent monter dans la table, et une ligne
  ajoutée dans une page doit reprendre l'id d'une voisine).
- Il retrouve les lignes d'une sous-page par l'id de leur parent.
- Une ligne-sous-menu qui partage l'id d'une autre fait donc paraître la flèche, et sans doute la sous-page, sur
  l'autre ligne.

**Ce qu'on fait pour l'éviter, sans aucun id partagé avec un sous-menu :**
1. **La ligne GAUNTLET du jeu devient le sous-menu.** Elle garde son propre id, son texte (41089) et sa place : genre
   1 ou 3, lien 0, comme ONE ON TWO. Plus de ligne à côté.
2. **TWO ON THREE TORNADO** (`wwe12_tornado.cpp`, aujourd'hui après la dernière ligne avec l'id de GAUNTLET) est
   déplacée juste après TWO ON THREE TAG, avec l'id de celle-ci (une ligne de match sans sous-page). Les ids montent
   toujours, et l'id de GAUNTLET n'est plus partagé.
3. **Les pages « type » et « participants » vont à la fin de la table, avec des ids neufs** (le maximum + 1…), comme
   les pages du SPECIAL REFEREE.
   - Leurs parents ont des ids uniques : GAUNTLET pour la page « type », chaque type pour sa page « participants ».
   - Les lignes de participants sont des copies de l'ancienne ligne GAUNTLET (lien 0x7D0, règle 82). On les reconnaît
     par leur id, qui est unique.
4. **Textes à nous** :
   - 43927-43929 : GAUNTLET TURMOIL / GAUNTLET ELIMINATOR / GAUNTLET ;
   - 43923-43926 : 3 / 4 / 5 / 6 SUPERSTARS.
   - Le nom à l'écran pendant le match (27482 / 40773) suit le type joué, comme maintenant. La ligne du jeu garde
     « GAUNTLET » : plus de renommage en « GAUNTLET TURMOIL (4) ».
5. **Réglages** (`wwe12_gauntlet_turmoil` / `_eliminator` / `_1v1`, tous coupés) :
   - le sous-menu n'existe que si l'un d'eux est actif ;
   - la ligne TURMOIL est toujours là (sa ligne 4 est le Gauntlet du jeu, qui reste donc jouable) ;
   - les autres types n'apparaissent que si leur réglage est actif.
6. **Le reste ne change pas** : fiche 82 agrandie, genre 3 des places 3 et suivantes, juge, entrées.

**SPECIAL REFEREE / CHAMPIONSHIP SCRAMBLE** : SPECIAL REFEREE est un sous-menu qui partage l'id de CHAMPIONSHIP
SCRAMBLE, la seule ligne de match de SPECIALTY. Il y a donc le même risque : une flèche sur CHAMPIONSHIP SCRAMBLE, ou
CHAMPIONSHIP SCRAMBLE qui ouvrirait la page de l'arbitre. C'est à regarder à l'écran.
- S'il y a le problème : SPECIALTY n'a pas d'autre ligne de match libre pour prêter son id. La correction serait de
  faire de CHAMPIONSHIP SCRAMBLE elle-même une entrée de la page de l'arbitre… ou de renuméroter la table, ce qui est
  plus risqué. À voir seulement si le problème se voit.

**Taille : S, 1 séance** (code du menu seulement).

## Participants : 8 / 10 / 20 / 30 (2026-12-08, lecture seule, rien codé)

2K26 propose 4 / 5 / 6 / 8 / 10 / 20 / 30. Dans GAUNTLET et ELIMINATOR, il n'y a que 2 catcheurs dans le ring à la
fois (au début de l'Eliminator ; ensuite ils s'accumulent, jusqu'à 6).

**Ce qui bloque aujourd'hui** (`docs/etude_plus_de_6_catcheurs.md`) :
- Le match a 6 cases de catcheurs, plus l'arbitre et les 2 commentateurs. Tous ceux qui attendent sont chargés dès le
  début et occupent une case. Avec la fiche 82, on ne dépasse donc pas 6.
- Ajouter des cases (essais 6 à 20) plante ou laisse des catcheurs inertes. Ce travail est en pause jusqu'à la
  régénération.

**La piste qui marche dans le jeu : le Royal Rumble.**
- Il a jusqu'à 40 entrants avec seulement 6 cases. La table des personnes du match a 43 places, et les personnes 6 à
  39 sont la file des entrants.
- Un éliminé est remplacé dans sa case par le suivant : entrée « RREn » de `sub_82386168` / `sub_823317D8`, qui
  charge le nouveau modèle.
- Kaiko n'a pas réussi à décharger et recharger un catcheur à la main dans SvR 2011 (plantages). Ici, ce serait le
  chargement du jeu lui-même qui le ferait.

**Ce qu'il faudrait :**
1. Partir d'une fiche Royal Rumble (règles 20-23 : 10, 20, 30, 40 hommes ; leur écran de choix sait prendre autant de
   catcheurs), mais avec la fin par tombé ou abandon au lieu de « par-dessus la 3e corde », et 2 dans le ring au
   début.
2. Faire déclencher l'entrée suivante du Rumble par une élimination (GAUNTLET), ou par la minute (ELIMINATOR, comme le
   Rumble), au lieu de son compte à rebours.
3. Éliminer au tombé : le crochet du juge actuel, mais le perdant doit être sorti comme un éliminé du Rumble, pour
   que sa case soit réutilisée.
4. Turmoil à plus de 6 : même chose, avec une équipe contre le joueur.

**Risques :**
- La logique du Rumble est liée à ses règles (les tests de famille « Rumble », règles 20-23) : son élimination
  par-dessus la corde, ses entrées.
- Mélanger le Rumble et le juge des tombés n'a jamais été essayé, et peut planter au remplacement d'une case.
- Le chargement d'un nouveau catcheur prend quelques secondes ; c'est le cas dans le Rumble aussi.

**Estimation : L, 5 à 8 séances**, avec plusieurs essais en jeu. Je ne le commence pas sans accord.
Recommandation : faire d'abord le sous-menu (4 / 5 / 6), puis une étude en lecture seule de l'entrée « RREn » du
Rumble (1 séance), avant de promettre 8 à 30.

### Étude du Royal Rumble pour 8 à 30 participants (2026-12-08, lecture seule, rien codé)

Le but : comme le Rumble, au plus 6 catcheurs chargés ; les autres attendent hors écran, et le suivant est chargé
quand un éliminé sort. Ce qui suit est lu dans le code, sauf ce qui est marqué *supposé*.

**Comment le Rumble remplit ses cases.** Un « régisseur » (tâche `sub_82389030`, automate sur obj+124) ne tourne
que si `sub_82387380` est vrai : règle Rumble (`sub_82A2FA48`, règles 20-23) et match en cours.
- **File des cases libérées** : `0x831757D0` (jusqu'à 9) et son nombre en `0x831757C4`. Entrants déjà utilisés /
  total : `0x8306AE84` / `0x8306AE88` (le total vient de G+80).
- **État 0** (`sub_82387AA0`) : il prend la 1re case de la file. Si son catcheur est éliminé (+999 = 5) et que
  +1028 = 0, il le décharge (`sub_822CE3F0`, `sub_822CF850`, puis `sub_821EF8B0`).
- **État 1** (`sub_82388990`) : personne suivante = utilisés + base (`0x831757B8`). Il prépare sa fiche
  (`sub_8268B380`) et lance un compte à rebours de 41 s, le temps de charger le modèle.
- **État 2** (`sub_82388BC8`) : chargement du modèle (`sub_823876C0`), puis à 0 `sub_82386168(acteur, personne, 1)`.
  Celui-ci met l'équipe = numéro de la case et lance l'entrée « RREn » (`sub_823317D8`).
- Il n'y a donc **pas de minuterie fixe** : un entrant n'est mis en file que quand une case se libère.

**L'élimination.**
- Par-dessus la corde : `sub_822E8D88` (mouvements de chute) et `sub_822E8F50`, qui met +999 = 5, met la case dans la
  file et compte l'éliminé.
- **`sub_82287EC8(acteur)` est une élimination « façon Rumble » toute faite** : +999 = 5, +998 = 5, +3140 = 0, la
  case en file, les compteurs et le score.
- Le juge des tombés (`sub_82263440`) est appelé aussi en Rumble, mais tombés et abandons y sont coupés
  (`sub_82265D10`, `sub_82266028` : 0 en Rumble, *supposé* pour leur rôle exact).
- La fin au dernier debout n'est pas confirmée dans le code (*supposé* : chacun est son équipe, la fin habituelle « une
  seule équipe »).

**Au départ.** G+80 = nombre d'entrants, G+81 = combien commencent dans le ring (les cases G+81..5 partent vides,
dans la file), G+83 = cases utilisées. *Supposé* : G+81 = 2 donne le départ d'un gauntlet.

**Voie recommandée (A) : garder une règle Rumble (10, 20, 30…) et éliminer au tombé.**
1. Crocheter `sub_82265D10` / `sub_82266028` pour permettre tombés et abandons.
2. Dans le crochet du juge : au tombé ou à l'abandon, appeler `sub_82287EC8(perdant)` et continuer le match, sauf
   s'il n'en reste qu'un.
3. Couper l'élimination par-dessus la corde (`sub_822E8D88` → 0), si on la veut hors gauntlet.
4. Pour GAUNTLET (2 à la fois) : G+81 = 2 et seulement 2 cases utilisées (G+83 = 2), le suivant chargé à chaque
   élimination. Pour ELIMINATOR : 2 au départ, les cases qui se libèrent se remplissent (proche du Rumble lui-même).
   TURMOIL à plus de 6 : une équipe contre le joueur (à voir, la règle Rumble met une équipe par case).

**Risques :**
- **Le blocage du déchargement** : le régisseur attend +1028 = 0 sur l'éliminé. Un catcheur tombé au sol, et non
  sorti du ring, pourrait ne jamais y arriver, et la file resterait bloquée.
- Le chargement prend jusqu'à 41 s entre deux entrants. Le Rumble a ce temps, un gauntlet le sentirait.
- L'affichage et les commentaires du Rumble avec des tombés n'ont jamais été essayés.
- La fin au dernier debout n'est pas prouvée.

**Voie B** (règle 82 + régisseur forcé) : 6 à 10 séances et plus risquée. Les ~180 tests « Rumble » resteraient
faux, la mise en place prendrait le chemin générique et l'entrée ne serait pas « RREn ».

**Estimation A : 3 à 5 séances** :
- 1 pour les crochets et le journal ;
- 1-2 pour le déchargement d'un tombé (+1028) ;
- 1-2 pour la fin du match et l'affichage.

À ne commencer qu'avec l'accord d'iMrBurn.

## Plan : 3 Stages of Hell (2026-12-08, lecture seule, en attente de l'accord)

**Ce qui se change en plein match** : les options vivantes (G+12+k = octet k de la fiche OPT ; G+20 = option 8 le
temps, déjà prouvé). Fiches OPT de misc.pac comparées à la règle 0 (même carte que SvR 2011 chez Kaiko) : +1 tombé
(2 = partout), +7 abandon, +17 falls count anywhere (règle 43), +18 table (68), +19 échelle (55), +20 cellule (49),
+24 TLC (72), +26 last man standing (59), +9 = 3 cage (60, 64), +40 (règles 41-42, first blood chez Kaiko : *à vérifier*
dans WWE '12), +56 extreme rules (77). Kaiko change ces octets entre les manches, le juge des tombés reprend le tombé
qui ne finit pas le match et compte la manche ; dégâts gardés ; décomptes à l'extérieur coupés partout.
**Ce qui ne se change pas** : ce qui est chargé au coup de cloche (cage, cellule, trophée suspendu de l'échelle). Une
série avec ÉCHELLE ou TLC se joue en règle TLC dès le départ (trophée suspendu, remis en place après un tombé repris :
le travail le plus long chez Kaiko) ; une série en cellule ou en cage se joue en entier dedans.
**Menu** : ONE ON ONE > 3 STAGES OF HELL (sous-menu) : 3 séries toutes faites (NORMAL / FCA / LMS, NORMAL / LMS /
SUBMISSION, TABLE / TLC / LADDER) + CUSTOM, soit 4 lignes. CUSTOM ouvre une page Lua du jeu (comme OPTIONS > GRAPHICS)
de 3 lignes ROUND 1 / 2 / 3 à choix gauche-droite : NORMAL, FALLS COUNT ANYWHERE, EXTREME RULES, TABLES, LAST MAN
STANDING, SUBMISSION (+ LADDER, TLC en phase 2 ; I QUIT et FIRST BLOOD à vérifier). Trois pages de lignes en arbre
feraient 8 + 64 + 512 lignes : non.
**Taille** : phase 1 (tout sauf échelle) M, 2-3 séances ; phase 2 (échelle / TLC, trophée remis) M-L.

**Décision et code (2026-12-08)** : pas de page CUSTOM (« on va laisser comme Kaiko pour le moment »). Phase 1 codée
dans `port/src/native/wwe12_three_stages.cpp` (cvar `wwe12_three_stages`, coupée jusqu'à l'essai) : ONE ON ONE >
EXTREME RULES devient un sous-menu (EXTREME RULES, le match du jeu, et 3 STAGES OF HELL > NORMAL / FCA / LMS,
NORMAL / LMS / SUBMISSION ; un 1 contre 1 NORMAL, règle 0). Options vivantes en G+12 réglées à chaque manche, tombé
repris avant le juge `sub_82263440`, nom du match (40687) « 3 STAGES OF HELL 1-0 (FCA) », journal [3stages]. Non
prouvé : que le juge soit appelé en 1 contre 1 normal comme en gauntlet, et la fin d'une manche LAST MAN STANDING (chez
Kaiko, le décompte finit le match lui-même en tag / triple threat).

## Étude : 2 contre 2 contre 2 et 6-Man Hardcore Triple Threat Tornado Tag (2026-12-12, lecture seule)
- Le moteur connaît plus de 2 équipes. Le triple threat a les équipes 0, 1, 2 ; le Lumberjack de SvR 2011 a 0, 1, 2,
  3, 3, 3, et `sub_82225D68` décide qui combat (notes de Kaiko). Notre Tornado (`wwe12_tornado.cpp`) écrit déjà
  l'équipe de chaque place dans une règle agrandie à 6.
- **Hardcore Triple Threat Tornado** (3 équipes de 2, tout le monde dans le ring, sans disqualification) :
  - la recette : la ligne 6-MAN > TORNADO TAG avec les équipes 0, 0, 1, 1, 2, 2 et les options sans DQ / extreme rules ;
  - **1 à 2 séances** ;
  - risques :
    - l'écran de choix du 6-man montre 3 contre 3 (il faut prendre les places dans l'ordre) ;
    - l'écran de victoire avec une équipe de 2 parmi 3 ;
    - les partenaires de l'IA.
- **2 contre 2 contre 2** (SvR 2008, un seul catcheur de chaque équipe dans le ring, relais) :
  - incertain : les relais et l'attente sur le tablier sont faits pour 2 équipes, avec 2 coins ;
  - une séance d'essai d'abord (une règle tag à 6 avec 3 équipes, regarder ce que fait le moteur), puis 2 à 4 séances
    si ça tient ;
  - risque fort : le coin de la 3e équipe, le relais, le juge du catcheur légal. Repli possible : la version tornado
    seulement.
- **Lu dans SvR 2008** (2026-12-12, `string.pac` du disque 360 de l'utilisateur, extrait dans le dossier temporaire) :
  - son 2 on 2 on 2 n'a **pas de relais** : « all teams are legal and in the ring at the same time » ;
  - il existe en 4 versions : normal (premier tombé), table, échelle, et une élimination à 3 contre 3 à part ;
  - c'est donc la recette de la Hardcore 3-Team Tornado sans le hardcore. L'essai « relais à 3 équipes »
    (`wwe12_tag_2v2v2`) ne correspond pas à SvR 2008 : il reste coupé.
- Le vrai blocage est l'écran de choix. Dans WWE '12, aucune règle n'a 3 équipes de 2 (lecture de la table RUL :
  seulement des chacun-pour-soi, équipes 0..n-1), donc aucun écran de choix à 3 équipes à reprendre.
- **Nos propres écrans de choix** (souhait de l'utilisateur, 2026-12-12 : 3 équipes de 2 maintenant, 8 ou 10
  catcheurs plus tard) : première piste.
  - `sub_828AE798` copie la mise en page de la règle (RUL +52) dans l'écran de choix (+1588).
  - Une dizaine de fonctions la lisent. Dans l'une d'elles, `sub_824F7C28` reçoit « mise en page + 2244 », sans doute
    le numéro d'un élément d'affichage dans les données des menus.
  - Si c'est bien ça, une mise en page à nous se fait par les données : copier celle du 6-man et changer les cases
    (équipes, couleurs, places), comme nos lignes de menu.
  - À étudier en une séance, avant toute promesse. 8 ou 10 catcheurs dépendent en plus de la limite des 6 places
    (`docs/etude_plus_de_6_catcheurs.md`, en pause).
- **Étude de l'écran de choix (2026-12-12, lecture seule).**
  - La mise en page de la règle (RUL +52) est un numéro dans une table fixe du jeu : 0x82025030, 13 fiches de
    324 octets (`sub_8256CEB0` : mise en page x 324).
  - Une fiche = 3 numéros d'en-tête, puis **6 cases** de 13 mots :
    - mot 0 : 0 = case utilisée, 0xE = vide ;
    - mot 2 : la colonne (0 gauche, 1 milieu, 2 droite) ;
    - mot 3 : un pointeur vers la liste des cases de la même équipe (octets, 0xFF à la fin) ;
    - mots 4, 7, 8, 11 : les numéros des images de la case (cadre, portrait…), chacune à une place fixe ;
    - mots 6, 9, 10 : des décalages en flottants.
  - Exemples :
    - 6-man, mise en page 10 : colonnes 0, 2, 0, 2, 0, 2 (gauche = cases 0, 2, 4) ;
    - 2 contre 3, mise en page 11 : 0, 2, 0, 2, 2 ;
    - mise en page 4 : 1, 0, 2, 0, 2 (une case au milieu).
  - L'image « 2244 + mise en page » (`sub_824F7C28`) est dessinée en plus (sans doute le fond / le « VS »).
  - **3 équipes de 2** : changer, le temps de notre ligne, la fiche 10 (copie sauvegardée, remise après, comme les
    règles). Les listes d'équipes deviennent des paires (une ligne = une équipe : cases 0+1, 2+3, 4+5, face à face),
    avec RUL équipes 0, 0, 1, 1, 2, 2. Les images restent celles du 6-man, donc l'écran affiche toujours 2 colonnes.
    Inconnu : les couleurs / « TEAM A-B » par colonne. 1 séance d'essai, puis 1 de finition.
  - **8 ou 10 catcheurs** : la fiche n'a que 6 cases et les images sont fixes. Il faudrait de nouvelles images de
    cases dans les fichiers des menus et du code qui boucle au-delà de 6, en plus de la limite des 6 places du match.
    Très gros (L-XL), à part.
- **Test du 2v2v2 (2026-12-12, 22:51)** : la mise en page « une ligne = une équipe » a bien été appliquée (journal :
  « ecran de choix 10 : une ligne = une equipe »), mais l'écran ressemble toujours à un 3 contre 3 : 1P / COM / COM à
  gauche, COM / COM / COM à droite, le « VS » au milieu.
  - La liste d'équipe d'une case ne change pas le dessin : les images sont fixes.
  - Piste pour masquer le VS : l'image propre à la mise en page (n° 2244 + 10, dessinée par `sub_824F7C28`) est sans
    doute ce VS. Un crochet sur `sub_824F7C28` sauterait cette image le temps de notre ligne. Il faut d'abord prouver
    que c'est bien elle (journal des numéros dessinés sur cet écran).
- **Idée de l'utilisateur pour 7 à 10 catcheurs** (plus tard, rien de codé) :
  - réduire la taille des portraits et des rendus des catcheurs choisis, pour tout faire tenir ;
  - au besoin, remplacer la grille de portraits du bas (3 rangées de 21) par une liste, pour gagner la place des
    cases.
  - À étudier avec les écrans à nous : les images des cases ont des places fixes (table 0x82025030), donc réduire ou
    déplacer veut dire toucher à leur dessin (échelle et position dans `sub_824F7C28`, ou les données de l'écran
    dans les fichiers des menus).

## Royal Rumble dans toutes les arènes, Elimination Chamber verrouillé (2026-12-14, validé en jeu)

- **Royal Rumble** (`wwe12_rumble_any_arena`, ON depuis le 2026-12-14, `port/src/native/wwe12_rumble_arena.cpp`, idée
  de Kaiko) : l'écran prêt-à-jouer de l'exhibition est la classe `sub_82575688` (la même que l'écran de match de
  l'Univers). Le bit 4 SELECT ARENA est ajouté hors Univers pour les règles 20-23. La liste est celle d'un match
  normal (`sub_82A31AD8` avec la règle 0, sauf pendant le tirage au hasard `sub_828AB980`). Le choix est gardé par
  `sub_828AC150` à 0x8257622C, le mode +36 lu 1 le temps de l'appel. Sans choix, le Rumble garde son arène 22.
  Utilisateur : « nickel, ça fonctionne ! ».
- **Elimination Chamber : reste verrouillé.** Lu dans `misc.pac` (RUL / OPT) : ses règles 39, 40 et 93 sont en mode 4,
  arène **21**, et le mode 1 des matchs normaux refuse l'arène 21. L'arène 21 (`bg21.pac`) **est** la structure du
  Chamber, chargée comme une arène (la 14 n'est que la salle de la soirée Elimination Chamber). Un Chamber ailleurs
  n'aurait pas de Chamber : il faudrait mélanger deux arènes, c'est un autre chantier. Kaiko l'a laissé verrouillé
  lui aussi. Les objets de match (`bgEtc.pac` : CAGE, CELL, CASK, CHAI, échelles, SNCE) sont chargés à part par
  `sub_823C00A0` ; CHAI n'est pas le Chamber (règles par équipes 9-12).
