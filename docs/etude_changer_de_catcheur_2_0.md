# Étude : changer de catcheur en plein match avec une touche (2.0)

Session Gameplay, 2026-12-07. Demande d'un joueur : « changer de catcheur pendant le match comme dans les
2K modernes, avec une touche dédiée pour ne pas avoir à mettre en pause ». Lecture seule : aucun code,
aucun lancement. Rien n'est testé en jeu.

## En bref

- Le jeu sait déjà passer une manette d'un catcheur à un autre : c'est ce qu'il fait à chaque **relais
  (tag)**. Deux fonctions, sub_8232BF20 et sub_8232B538, échangent la manette entre le catcheur qui sort et
  celui qui entre, et l'ordinateur reprend celui qui sort.
- Une touche « catcheur suivant » peut donc réutiliser ce même échange, sans menu de pause.
- Il n'y a dans WWE '12 aucun choix « CHANGE CONTROLLER » ou « SWITCH » (ni texte, ni page Lua trouvés).

## 1. Ce que WWE '12 fait déjà

- **Relais dans un match par équipes** : sub_8232BF20(sortant r3, entrant r4)
  (`wwe12_recomp.123.cpp:3269`, lu et vérifié) :
  1. marque l'entrant légal (+998 = 0 pour lui, 1 pour le sortant) ;
  2. si le sortant a +2552 == 1 et que les deux sont de la même équipe (+2711), **échange +1760** (le
     numéro de manette) ;
  3. échange l'état « joueur humain / ordinateur » (lu par la méthode +92 de l'objet catcheur, écrit par la
     méthode +88) ;
  4. échange +2548 (rôle inconnu) ;
  5. remet à zéro le mot de manette de chacun s'il est humain (sub_8225C4D8(..., 0)) pour éviter qu'un
     bouton tenu passe d'un catcheur à l'autre ;
  6. ensuite des réglages par catcheur (table [0x8317E530]... + 56 × +2508, non lu en détail).
- sub_8232B538 fait le même échange avec une prise de relais (animation 7021 vue). Appelants :
  sub_823B5D18 (remise à zéro du match), sub_8231CAB8, sub_8232CA10, sub_8227CBC8, sub_8232BBC0.
- Special Guest Referee (notre mode) : ce n'est pas un changement en plein match ; l'arbitre reçoit la
  manette dès l'écran de choix (`docs/arbitre_special.md`).
- Élimination, Royal Rumble, Handicap : pas de changement de contrôle connu (non étudié en détail) ; un
  joueur éliminé regarde la suite.

## 2. Où le jeu lie une manette à un catcheur

- **Objet catcheur +1760 = numéro de manette** (0 = première manette ; 6 vu pour un catcheur de
  l'ordinateur ; `wwe12_sref.cpp:2825`). sub_82222E78 le renvoie.
- **Chaque image**, sub_8225BD20 (`wwe12_recomp.38.cpp:1503`) : rôles 4/5/6/10 ignorés ; si la méthode +92
  dit « ordinateur », l'IA donne ses commandes ([+3384] → sub_829598A0) ; sinon on lit la manette n° +1760
  (< 6) et on livre le mot par sub_8225C4D8 (déjà accroché par nous, `wwe12_iquit.cpp:1195`).
- Donc changer de catcheur = échanger +1760, l'état humain/ordinateur (+92/+88) et +2548 entre deux
  catcheurs, comme le relais. C'est modifiable en plein match : le jeu le fait lui-même.
- Choix des manettes avant le match : sub_826E09D8 / sub_826E0B18 (table 2 équipes × 3), automate
  sub_826E1098 ; mise en place sub_82A37AB0(..., pad, ...).

### Effets de bord à surveiller

- **IA du catcheur laissé** : l'échange +92/+88 rend la main à l'ordinateur. Il lui faut un « cerveau »
  ([+3384], peut valoir 0 si le catcheur a été créé humain ?) : à vérifier sur un catcheur qui n'a jamais
  été à l'ordinateur.
- **Caméra** : le stick est lu par rapport à l'angle de caméra (+162 des infos IA) ; une cible de caméra par
  joueur : non trouvée. À regarder au premier essai.
- **Barres / HUD** : 6 emplacements ; suivent-ils le catcheur ou la manette ? Non trouvé. Probablement le
  catcheur (les barres de spécial sont au catcheur).
- **Prise en cours** : changer au milieu d'une prise ou d'un contre est risqué ; le jeu, lui, ne change
  qu'à un relais. Règle simple : changer seulement quand mon catcheur est libre (pas en prise, pas au sol,
  pas en animation), à trouver dans l'état du catcheur (non trouvé encore).
- **+2552, +2548, +998** : sens inconnu (+998 sert aussi au drapeau FIRED UP). La condition +2552 == 1 du
  relais limite peut-être l'échange à certains catcheurs : à comprendre avant de l'imiter.
- Entrées : rien à changer (le changement ne sert qu'en match).

## 3. La touche

- Chaîne déjà en place : notre crochet de XInputGetState (sub_82A8C070, `wwe12_intros.cpp:125`) →
  Wwe12MatchPad (`wwe12_match_modes.cpp:732`) → I Quit / SREF. Un appui = boutons & ~précédents ; on peut
  **cacher** un bouton au jeu ; rien n'est lu pendant la pause.
- Boutons : A/B/X/Y, gâchettes, croix (provocations), START = pause. **BACK** est le meilleur candidat,
  mais on ne sait pas encore s'il sert à quelque chose en match dans WWE '12 (à noter par la sonde).
  Sinon une combinaison (BACK + croix, ou L3 + R3).
- Clavier : `keybind_back` = Tab/Retour arrière (même bouton BACK), donc rien à ajouter.
- Matchs concernés : tous ceux où j'ai des coéquipiers dans le ring ou sur le tablier : Tag, 6-Man, Tornado
  (notre paquet, tous dans le ring), Handicap (2 contre 1 côté à deux), plus tard Royal Rumble / battle
  royal (n'importe qui ?).
- Pas de nouvelle clé toml : la touche peut être toujours active (BACK ne fait rien aujourd'hui, à
  confirmer) ou passer par une option existante plus tard si l'utilisateur le décide.

## 4. Options, de la plus simple à la plus lourde

1. **Coéquipier suivant, matchs Tornado / Handicap (tous dans le ring)** : BACK = je prends le coéquipier
   suivant (libre, dans le ring), l'ordinateur prend l'ancien. On imite l'échange du relais (+1760,
   +92/+88, +2548, mot de manette remis à 0). ~2-3 jours.
2. **Tag classique** : la même chose ferait entrer un partenaire du tablier sans relais : contraire aux
   règles. À n'autoriser que si l'utilisateur le veut (ou seulement sur le catcheur légal = le relais
   normal existe déjà). ~+1 jour.
3. **N'importe quel catcheur du ring, même adverse** (style « contrôle libre » de 2K) : même échange mais
   entre équipes, l'état d'équipe (+2711), IA, victoires, barres : bien plus risqué. ~5-8 jours.
4. Royal Rumble / battle royal : n'importe quel catcheur non éliminé. Dépend de 3. Après l'étude des
   8 catcheurs.

Recommandation : l'option 1 d'abord (le Tornado en profite tout de suite), puis 2 si demandé.

## 5. Risques

- Le cerveau de l'IA absent sur un catcheur jamais contrôlé par l'ordinateur → le catcheur laissé reste
  figé (ou plante si [+3384] = 0) : vérifier avant d'échanger, refuser sinon.
- Échange au mauvais moment (prise, contre, tombé en cours) → animation cassée : n'échanger que si mon
  catcheur et la cible sont libres.
- Deux joueurs humains dans la même équipe : ne pas prendre un catcheur déjà tenu par une autre manette.
- Barres, nom affiché, caméra qui ne suivent pas : à voir au premier essai.
- Durée totale de l'option 1 : 2-3 jours, dont un test.

## 6. Premier petit test sans risque

Une sonde, **journal seulement** (option de dev coupée par défaut, sans clé toml), dans un match Tag puis un
Tornado :

1. noter chaque relais (sub_8232BF20 / sub_8232B538) avec, avant et après, +1760, +92, +2548, +2552, +998,
   +2711, [+3384] de chaque catcheur ;
2. toutes les 2 s, ces mêmes champs pour les 6 catcheurs ;
3. noter si BACK fait quelque chose en match (appui vu, et réaction du jeu).

On saura ainsi ce que vaut +2552, si chaque catcheur a un cerveau d'IA, et si BACK est libre ; puis
l'option 1 se code d'un coup.

## Suite (2026-12-07) : l'option 1 marche ; plan pour « choisir qui je veux, peu importe le match »

**Fait.** BACK / Tab = coéquipier suivant (`wwe12_tag_switch.cpp`, cvar `wwe12_tag_switch`, désactivée par défaut,
commits 5d3929a → e4d4063). Validé en jeu par l'utilisateur le 2026-12-07 (Tornado Tag 2 contre 2, 4e essai).
Ce qui a coincé avant :
- l'équipe se lit dans les places de la règle, pas dans l'octet +2711 ;
- « libre » = le test du relais du jeu (+998 légal pareil, +2302 = 0), pas une liste de motions, car elles changent
  tout le temps.

**Activée par défaut ?** Pas encore. Il manque :
1. le garde-fou « pas pendant une prise » : le jeu n'a pas de champ « en prise » connu, et +2302 n'en est pas un ;
2. la preuve que BACK ne sert à rien d'autre en match (rien vu dans les 4 essais, mais pas prouvé dans le code).

Une fois le 1 trouvé, on peut l'activer par défaut.

### Plan de l'option 3 : n'importe quel catcheur, même adverse, tous les matchs

**(a) Interface sans pause.**
- BACK = catcheur suivant dans le ring, sur les 6 places, adversaires compris.
- On saute :
  - les catcheurs tenus par une autre manette ;
  - l'arbitre ;
  - les absents ;
  - les éliminés ;
  - les hommes sur le tablier en tag classique (+998 différent du légal).
- Plus tard, si demandé : maintenir BACK + stick = le catcheur le plus proche dans la direction du stick (par
  rapport à la caméra, comme la marche de l'arbitre de I Quit).

**(b) Prendre un adversaire.** L'échange ne touche que la manette (+1760) et « joué par l'ordinateur » (+92/+88). Le
catcheur garde son camp, sa barre de spécial et ses règles de victoire. Si je prends l'adversaire, je joue pour son
camp ; c'est le comportement des 2K récents (on dirige un autre catcheur, le match ne change pas).
- L'IA reprend l'ancien, comme au relais (vu au 4e essai).
- À regarder au premier essai :
  - le repère « P1 » au-dessus du catcheur ;
  - la caméra ;
  - les vibrations ;
  - le nom au bas de l'écran.

**(c) 1 contre 1.** Même mécanisme : je prends l'adversaire, l'ordinateur prend mon ancien catcheur. Rien de
spécial dans le code, mais c'est le cas où l'IA reprend un catcheur jusque-là humain : à vérifier, car elle l'a fait
au relais. À 2 joueurs humains, on ne prend jamais le catcheur de l'autre manette.

**(d) Garde-fous.**
- Seulement en match : image du match récente, phase 1, pas en pause, pas pendant les entrées.
- Pas pendant les cinématiques de fin (victoire, script 6000+).
- Pas pendant une prise, pour les deux catcheurs : champ à trouver avec une petite sonde (journal seul) qui
  compare un bloc de l'objet catcheur au calme et pendant une prise ou un tombé (octets qui changent toujours).
- Royal Rumble / battle royal : sauter les éliminés (fin de match par catcheur, sub_82261320).

**(e) Durée.**
- Cycle sur tous les catcheurs : ½ jour.
- Garde-fou « prise » (sonde + code) : 1-2 jours.
- Vérifications HUD / caméra / 1 contre 1 : 1 jour.
- Choix au stick : 1-2 jours de plus.
- Total : 2-3 jours sans le stick, 4-5 avec.

## État final (2026-12-07) : validé, activé par défaut

**Validé par l'utilisateur** au fil de 12 essais (Tornado Tag 2 contre 2, 1 contre 1, matchs à 4).
`wwe12_tag_switch` est **activée par défaut** (décision du 2026-12-07). On peut la couper avec
`--wwe12_tag_switch=false` ; il n'y a pas de clé toml. Le code est dans `wwe12_tag_switch.cpp`, avec des branchements
dans `wwe12_match_modes.cpp`, `wwe12_iquit.cpp` (sub_82261320) et `wwe12_match_timer.cpp`.

**Ce que ça fait :**
- **Le cycle de la touche.** BACK / Tab passe au catcheur suivant dans le ring, adversaires compris, dans tous les
  matchs, puis à « personne » (l'ordinateur joue tout le monde), puis de nouveau au premier : A → B → … → personne → A.
- **L'échange.** Il copie ce que fait le relais du jeu (sub_8232BF20) :
  - le n° de manette (+1760) ;
  - « joué par l'ordinateur » (méthodes +92 / +88) ;
  - +2548 ;
  - le mot de manette vidé.

  Chaque catcheur garde son camp, ses barres et les règles de victoire.
- **Les catcheurs sautés :** l'autre manette humaine, les éliminés et les hommes du tablier (+998 ≠ 0).
- **Pendant un coup ou une prise.** On le repère quand les deux catcheurs ont le même n° de motion ≥ 1000. L'appui
  est alors gardé 1,5 s et l'échange se fait dès que c'est fini.
- **Quand la touche ne marche pas :** hors du match, en pause, pendant les entrées, après la fin du match et pendant
  la scène de victoire.
- **Une manette sans catcheur** (2026-12-26, à voir en jeu) : BACK lui en donne un, même si elle n'est pas passée par
  « personne ». La manette 1 toujours ; les autres seulement si aucune manette ne joue.
- **La direction du stick.** Elle était fausse après un échange, parce que l'angle caméra des infos d'IA
  ([[+3384]+76] +160/+162) n'était plus tenu à jour. La correction remet cet angle à jour à chaque image sur le
  catcheur pris, avec la formule de sub_82978F38.
- **Le repère « P1 ».** C'est un triangle avec « P1 » à « P4 » aux couleurs des joueurs, dessiné en ImGui (le jeu
  n'en a pas), juste au-dessus de la tête :
  - toujours affiché à 3 catcheurs ou plus ;
  - en 1 contre 1, seulement 2 s après un échange ;
  - caché en pause, pendant les entrées et la scène de victoire, et en mode « personne ».
- **Pendant l'échange, BACK est caché au jeu.** Rien ne s'en est servi en 12 essais.

**Limites connues :**
- Une prise longue (plus de 1,5 s) fait oublier l'appui : il faut rappuyer.
- Le jeu n'a pas de champ « en prise » connu. Le garde-fou repose sur la motion partagée, qui couvre les coups et
  prises à deux, mais pas forcément les prises sur un catcheur au sol qui ne partagent pas la motion.
- Royal Rumble et battle royal ne sont pas testés : les éliminés sont sautés via sub_82261320, mais les entrées de
  la Rumble ne sont pas vues.
- Plus de 6 catcheurs (étude 8 catcheurs, en pause) : le code ne parcourt que les 6 places.
- Le test à 2 manettes humaines reste à faire ; il est dans « Tests avant 2.0 » de la feuille de route.

## Façon nouveaux 2K (2026-12-26, option `wwe12_tag_switch_2k`, validée et allumée par défaut par l'utilisateur le même jour)

Demande de l'utilisateur : « soit s'inspirer des nouveaux jeux, ou faire un mélange des 2 ». Dans WWE 2K24 / 2K25, le bouton View
montre la cible et prend le partenaire, R3 change de cible.
- Appui court sur BACK / Tab : le partenaire dans le ring, sinon le catcheur suivant (jamais « personne »).
- BACK / Tab maintenu 0,25 s : les noms au-dessus des têtes ; un stick, la croix ou les flèches choisissent (gauche / droite
  comme à l'écran, bas = l'ordinateur joue tout le monde) ; relâcher prend le catcheur choisi. Les sticks et la croix ne
  vont pas au jeu pendant ce temps.
- Pendant un coup ou une prise, le choix attend jusqu'à 10 s (1,5 s avant).
- Essai automatique du 2026-12-26 (6 catcheurs, manette simulée) : choix, appui court, « personne » et attente marchent d'après le
  journal ; l'utilisateur l'a vu et validé. Pendant un BREAKING POINT, l'horloge du match est arrêtée : BACK ne fait rien.
- La manette simulée (`remote_pad.txt`) sait maintenir un bouton : `hold<bouton>` / `release<bouton>`.

## Marqueur « P1 » (2026-12-28, 2.1)

Demande de l'utilisateur : son « P1 » le gênait. Avec un seul joueur, les marqueurs ne se montrent plus que quand les noms sont affichés (BACK
maintenu) et 2 s après un changement. À plusieurs joueurs humains, rien ne change. Pas encore vu en jeu.
