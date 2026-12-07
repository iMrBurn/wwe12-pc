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
