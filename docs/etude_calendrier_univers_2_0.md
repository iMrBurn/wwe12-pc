# Étude : liberté du calendrier de l'Univers comme 2K14 (2.0)

Session Univers, 2026-11-30. Demande d'iMrBurn relayée par la Main. Étude seulement, rien n'est codé.

## 1. Comment le jeu garde le calendrier (déjà cartographié, `docs/univers.md` §31, §34, « Calendrier »)

Tout est dans le bloc Univers U (`sub_82683A30`), donc dans la sauvegarde.

- **Semaine type** : `U + 0xDE00`, 7 octets, du lundi au dimanche. Chacun vaut l'émission de ce jour : 0 RAW,
  1 SmackDown, 2 Superstars, 3 NXT (show caché du jeu), 0xFF rien. Le dimanche n'est jamais lu : c'est le jour des PPV.
  **Une seule émission par jour**, et **la même chaque semaine**.
- **PPV** : `U + 0xDDD0`, 48 octets = 12 mois × 4 semaines. Chaque case vaut le PPV de ce dimanche (10-22 : Royal
  Rumble … TLC, WrestleMania) ou 0xFF.
  - Une année = 12 × 28 jours = 336 jours ; mois = jour / 28 % 12, semaine = jour / 7.
  - Les 13 PPV sont fixes : ce sont des fiches du jeu, avec leur logo et leurs modèles de cartes.
- **Fiches d'émission** : `U + 27360 + k × 984` pour k = 0..22, soit 10 émissions + 13 PPV.
  - +832 : le nom ; +929 + marque : les marques utilisées.
  - Seuls les shows 0-2 ont leur propre booker (`sub_826EB218`). Le jeu fabrique aussi les shows 3-9 : 3 = NXT,
    déjà branché sur le booker de RAW (réglage `wwe12_universe_nxt`, coupé par défaut), 4-9 jamais utilisés.
- Les cartes sont fabriquées chaque semaine à partir de la semaine type et de la table des PPV (`sub_826C8690` →
  bookers), avec les modèles de matchs MTDT (tables 0-12 PPV, 13 semaine, 14 Superstars).

## 2. Ce que nous avons déjà (1.0 → 1.5)

- **EDIT CALENDAR** (EDIT UNIVERSE) et **Y EDIT DAY sur SCHEDULE**, comme le PLANNING de 2K14 :
  - ajouter, déplacer ou retirer RAW / SmackDown / Superstars sur n'importe quel jour du lundi au samedi ;
  - un PPV sur n'importe quel dimanche de l'année (mois + semaine, échange avec celui qui y était) ;
  - retirer un PPV ;
  - choisir l'émission qui organise un PPV (RAW, SmackDown ou les deux) ;
  - le nombre de matchs par émission et par PPV ;
  - NXT en 4e émission hebdomadaire (réglage, coupé).
- SCHEDULE dessine les émissions déplacées, et le curseur se pose sur les jours vides.
- Pas encore essayé en jeu : retirer RAW ou SmackDown entièrement ; un PPV organisé par une seule marque.

## 3. Ce qui manque par rapport à 2K14, et ce que ça coûte

| Idée | Faisable ? | Effort | Risque pour les sauvegardes |
|---|---|---|---|
| A. Vérifier / finir l'existant (retirer RAW, PPV à une marque, NXT fini) | oui | 1 séance | faible |
| B. Émissions nouvelles : les shows cachés 4-9 du jeu comme émissions hebdomadaires en plus, avec nom, marques et logo d'un show existant | probable : NXT (show 3) marche déjà ainsi | 2-3 séances | faible : les fiches existent déjà dans la sauvegarde |
| C. Deux émissions le même jour | difficile : la semaine type n'a qu'un octet par jour, il faudrait notre propre table et des cartes en plus | 3-5 séances | moyen |
| D. Calendrier qui change selon la semaine (une émission spéciale une seule fois, un PPV un an sur deux) | difficile : la semaine type est la même toute l'année ; il faudrait réécrire la table au passage de chaque semaine depuis notre fichier | 2-3 séances | moyen |
| E. Plus de 13 PPV | **revu le 2026-12-24 : oui, voir §6** (deux PPV le même dimanche : toujours non) | 2 séances | moyen |
| F. PPV un autre jour que le dimanche | **revu le 2026-12-24 : le samedi, oui, voir §6** | 1-2 séances | moyen |

Contrainte commune : rien ne change dans le format de la sauvegarde. Les tables restent celles du jeu, et nos
ajouts vont dans `universe_shows.txt`, comme les matchs par émission. Une sauvegarde reste donc lisible sans nos
réglages : elle revient au calendrier du jeu.

Interface : on reste dans ce qui marche déjà, EDIT CALENDAR et Y EDIT DAY de SCHEDULE.
- Pour B : une ligne « NOUVELLE ÉMISSION » dans EDIT CALENDAR, puis nom, jour et marques.
- Si la liste devient longue, un écran à nous comme MA PLAYLIST.

## 4. Paliers proposés

1. **Palier 1 (A)** : tests guidés de l'existant, et corrections. Une séance, avec iMrBurn.
2. **Palier 2 (B)** : émissions hebdomadaires en plus, à partir des shows cachés 4-9.
   - D'abord une seule (« show 4 ») : nom choisi, jour, marques, booker de RAW ou de SmackDown, logo emprunté.
   - Puis jusqu'à 6.
3. **Palier 3 (D)** : semaines spéciales, c'est-à-dire un calendrier par semaine, depuis notre fichier.
4. **Palier 4 (C)** : deux émissions le même jour, si vraiment voulu.

## 5. Questions pour iMrBurn (avant de coder)

1. Dans 2K14, **qu'est-ce qui te manque exactement** dans notre EDIT CALENDAR / SCHEDULE actuel ? (Déjà possible :
   déplacer, ajouter ou retirer RAW / SmackDown / Superstars du lundi au samedi, un PPV n'importe quel dimanche, son
   organisateur, le nombre de matchs.)
2. Veux-tu **créer de nouvelles émissions hebdomadaires** (par exemple ECW, WCW Nitro, Main Event) ? Combien au
   plus ? Avec leur nom tapé au clavier, ou choisi dans une liste ?
3. **Deux émissions le même jour**, c'est important ? Ou une par jour te suffit (6 jours, lundi-samedi) ?
4. Le calendrier doit-il **changer d'une semaine à l'autre** (une émission spéciale une seule fois, un PPV absent
   certaines années) ? Ou le même chaque semaine te va ?
5. Pour les PPV : les 13 du jeu, chacun **une fois par an** à la date choisie, ça te suffit ? Ou il en faut d'autres ?
6. Une nouvelle émission peut **emprunter le logo** d'une existante, ou tu veux pouvoir mettre ton logo (par le Mod
   Maker) ?

## 6. WWE 2K14 : ce que son calendrier permet (lu sur le disque d'iMrBurn, 2026-11-30, lecture seule)

Méthode : l'ISO (`WWE2K14Game.iso`, titre 545408B2) est lu en lecture seule par un petit lecteur XDVDFS, et ses textes
(`pac/string.pac`) sont décodés par `tools/dev/strpac.py`. Tout reste dans le dossier de travail de la session : rien
dans le dépôt. Le code de 2K14 n'a pas été désassemblé ; on n'en a ni source, ni code traduit. Le dossier
`Desktop\WWE 2K14` contient la recomp d'un tiers : son exe, sans source.

Ce que disent les textes de 2K14 (anglais) :

- Menu de l'Univers : « Create, edit, or delete shows and PPVs ». On **crée, modifie et supprime des émissions et des
  PPV**.
- Une émission a :
  - un **nom** (SHOW NAME) et un **logo personnalisé** (CUSTOM LOGO) ;
  - un **jour** (TUESDAY, FRIDAY, SATURDAY… : du lundi au samedi) ;
  - ses **catcheurs** (SHOW'S SUPERSTARS) et ses titres (MAJOR…), plus une ARENA.
- Un PPV a :
  - un **logo** (PPV LOGO) ;
  - un **organisateur** (HOST SHOW) ;
  - un **thème** : « This theme is inspired by an actual PPV. The same matches as the SummerSlam PPV will take place. »
    Le thème choisit les modèles de matchs d'un vrai PPV, ou ceux du PPV par défaut du mois.
- **Marques** : on peut en créer et en supprimer (« Delete this brand? »). Il faut au moins 15 catcheurs pour faire
  une émission. Une marque qui organise des PPV ne peut pas être supprimée.
- Le calendrier est « divided into months, each ending with a Pay-Per-View » : **un PPV par mois**, à la fin du mois.
- Rien dans les textes ne parle de deux émissions le même jour.

Format de sauvegarde : les données de départ de l'Univers de 2K14 (`pac/misc05_save.pac`) sont compressées avec
XMemCompress (LZX). C'est un autre format que le bloc Univers de WWE '12 : **rien à recopier tel quel**, ni données,
ni sauvegardes.

### Comparaison avec WWE '12

| 2K14 | WWE '12 aujourd'hui | Faisable en WWE '12 |
|---|---|---|
| Émission : jour du lundi au samedi | **déjà là** (EDIT CALENDAR, Y EDIT DAY) | — |
| PPV : date, organisateur | **déjà là**, et plus libre : n'importe quel dimanche, jusqu'à 4 par mois | — |
| Créer une émission (nom, logo, jour, marques) | non | **oui** : les fiches d'émission 4-9 existent déjà dans la sauvegarde, avec un nom (+832) et des marques (+929). Logo emprunté à une émission existante, ou par le Mod Maker plus tard |
| Supprimer une émission | retirer du calendrier : déjà là | oui (retirée de la semaine type) |
| Thème d'un PPV (les matchs d'un autre PPV) | non | **probable** : chaque PPV a sa table de modèles MTDT (0-12). Il suffirait de prendre celle d'un autre PPV au moment de faire la carte |
| Logo / nom d'un PPV | non | nom : probable (texte de la fiche +832) ; logo : par le Mod Maker |
| Créer / supprimer une marque | non (valeurs 0, 1, 2, 4, 6 existantes) | difficile : les cases de marque des émissions vont jusqu'à 13, mais les menus et le Draft ne connaissent que RAW / SmackDown |
| 14e PPV, PPV hors dimanche | — | impossible (13 fiches de PPV, dimanche codé en dur) ; 2K14 ne le fait pas non plus |
| Deux émissions le même jour | — | pas vu dans 2K14 : inutile de le viser |

Conclusion : ce qui manque vraiment à WWE '12 par rapport à 2K14, c'est **créer des émissions** (palier 2,
shows 4-9) et le **thème d'un PPV** (nouveau palier, petit). Le reste existe déjà, ou n'existe pas non plus dans 2K14.

## 6. PPV du samedi et PPV en plus (étude du 2026-12-24)

**Le samedi est codé** (`univers.md` §51), sans les fiches en plus. Les PPV en plus restent une étude.

**PPV en plus (jusqu'à 6).** Les fiches 4 à 9 (celles de CREATE A SHOW) ont tout ce qu'un PPV a : nom, logo, arène, écran
d'affiche, table de cartes (+900). La table des PPV (`U + 0xDDD0`) accepte leur numéro : `sub_826CCCD8` donne la fiche de
n'importe quel numéro. Ce qui fait un PPV est `sub_826D2830(numéro)` (10 à 22, 15 appels) : un crochet y ajouterait nos
fiches marquées « événement ». Les 6 places sont partagées avec les émissions créées.
- À vérifier : les 8 autres fonctions qui comparent elles-mêmes à 10 et 22/23 (`sub_8259FEE0`, `sub_8259F560`, `sub_826A59A8`,
  `sub_825C88D0`, `sub_82571560`, `sub_825A0360`, `sub_826C2A78`, `sub_826C8690`), et nos propres tests « 10 à 22 ».

**PPV du samedi.** Tout passe par `sub_826CCCD8(vue, jour)` : du lundi au samedi il lit la semaine type, le dimanche la table
des PPV. Un crochet peut répondre un PPV pour un samedi précis, depuis `universe_shows.txt` (le format de la sauvegarde ne
change pas).
- À vérifier : le dessin de SCHEDULE (`sub_8255C770`, `sub_8255CE40`, `sub_8255CCC8` calculent le dimanche eux-mêmes), la
  préparation des stories (`sub_826CF3D8` ne regarde que les dimanches) et notre code qui cherche « le PPV de la semaine » par
  jour / 7 (PpvCount, `sub_826F1EF8`, titres vacants, tournois).
- Un samedi occupé par une émission : l'émission saute cette semaine-là.

**Le même PPV deux fois par an.** La table l'accepte, mais la carte d'un PPV n'est renouvelée qu'au changement d'année
(`sub_826D1078` → `sub_826CC020`) : il faudrait la renouveler après chaque date. Moins utile que les fiches en plus.

**Ordre conseillé** : les PPV en plus le dimanche d'abord, le samedi ensuite (il réutilise les mêmes fiches).
