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
| E. Plus de 1 PPV le même dimanche, ou un 14e PPV | non : 13 fiches de PPV fixes, une case par dimanche | — | — |
| F. PPV un autre jour que le dimanche | très difficile (le dimanche est codé en dur dans le jeu) | — | élevé |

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
