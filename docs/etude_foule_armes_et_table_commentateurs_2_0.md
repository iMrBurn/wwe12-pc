# Étude : spectateurs qui donnent une arme, monter sur la table des commentateurs (2.0)

Demande de l'utilisateur (via la Main, 2026-12-08). Étude seulement : rien n'est codé, aucun essai en jeu, aucune
donnée du jeu dans le dépôt. Session Gameplay.

Légende : **prouvé** = lu dans les fichiers ou le code ; *supposé* = probable, à confirmer à l'étape 0.

## Ce que WWE '12 a déjà

**La table des commentateurs**
- **Prouvé** : l'IA connaît une zone « table des commentateurs ». Les noms d'états de l'IA (com.pac) contiennent
  `AreaAnnouncerT`, à côté de `AreaEntranceT`, `AreaUpperT` et `AreaLowerT`. Le jeu sait donc où elle est et s'en
  sert pour déplacer les catcheurs autour du ring.
- **Prouvé (SvR 2011, même moteur ; notes de Kaiko, `docs/OTHER_GAMES.md`)** : la liste des armes (`bgEtc.pac`,
  STG/WPON, réglages 0x9C40, 58 modèles) contient des **tables de commentateurs** comme objets d'arme. Le type 11 =
  table. La table normale, elle, se monte : poser la table, monter dessus, plonger. Ce sont des mouvements et des états
  du jeu.
- *Supposé* : la table des commentateurs du décor est une arme de type table posée près du ring, pas un simple décor.
  Si c'est le cas, monter dessus réutiliserait la montée de la table normale. Sinon (décor fixe), il faut une zone de
  montée à nous.
- **Prouvé** : WWE '12 n'a ni prise ni montée sur la table des commentateurs dans ses menus et ses listes de prises.

**La foule et les armes**
- **Prouvé (même moteur)** : les spectateurs sont des modèles 3D animés (squelette de 17 os, deux blocs de poids,
  fichiers de sièges ; entrées 0x4E20 à 0x52FF des arènes). Ils jouent un petit nombre d'animations en boucle (encourager,
  applaudir). Aucune animation « tendre un objet » n'est connue.
- **Prouvé (SvR 2011)** : les textes de placement des armes (0xAFC8-0xAFCF, 0xC350-0xC354) donnent, pour chaque arme,
  son modèle, sa position, sa rotation, son mouvement de départ et **sa place : ring, extérieur ou foule**. Le moteur
  sait donc déjà poser une arme « dans la foule ».
- **Prouvé** : l'IA a des états `GetWeaponRing`, `TakeWeapon`, `DumpWeaponOut`, `AtkChair`… Prendre une arme posée par
  terre ou sous le ring est un geste du jeu, avec ses mouvements.
- **Pas vérifié dans WWE '12** : ses textes d'armes sont compressés dans `bgEtc.pac` (aucun texte lisible au premier
  passage). Ils sont à décompresser avec les outils du Mod Maker (étape 0).

## Ce que les autres jeux ont (selon ce qu'on sait, à vérifier sur les disques du joueur)

- **SvR 2010 / 2011** : les mêmes 58 armes, tables de commentateurs comprises ; pas de spectateur qui tend une arme
  connu.
- **WWE '13** : les armes et ceintures sont lisibles (format déjà lu par le Mod Maker, `wwe13.cpp`).
- **2K14 / 2K15 / 2K16** : prises sur la table des commentateurs (« announce table » ; montée et plongeon *supposés*
  dans 2K15+). Leurs animations sont dans le format 2K que le Mod Maker lit déjà pour les prises : on pourrait reprendre
  une montée et un plongeon depuis la table, comme les autres prises 2K portées.
- Spectateur qui tend une arme : rien de connu dans ces jeux non plus. Ce serait de l'animation de foule neuve.

## Difficulté et voies

### 1. Monter sur la table des commentateurs — **moyen** (3 à 5 séances), si l'étape 0 confirme le *supposé*

- **Voie A (préférée)** : si la table du décor est une arme de type table, on lui donne la montée de la table normale
  (même type, mêmes états). Le travail : trouver où le jeu refuse la montée pour cet objet, puis vérifier la hauteur
  (la table des commentateurs est plus haute et plus large) et les prises depuis le dessus (plongeon, sortie).
- **Voie B** : si elle est un décor fixe, poser une table normale invisible à sa place et à sa hauteur, que le catcheur
  « monte ». C'est plus fragile (collisions, caméra, la table invisible qui casse).
- **Phase 2** : les prises sur la table (la casser en y projetant quelqu'un) avec des mouvements 2K14-2K16 portés, si
  l'utilisateur le veut.

### 2. Un spectateur qui donne une arme — **faisable** en version simple (2 séances), **dur** en vraie version

- **Version simple (proposée)** : près de la barrière, une touche (ex. la provocation dos à la foule) fait apparaître
  une arme dans la foule juste derrière la barrière (la place « foule » du moteur), et le catcheur la prend avec le
  geste du jeu (`TakeWeapon`). On voit l'arme venir de la foule, mais aucun spectateur ne bouge.
- **Vraie version (dure, 6 séances ou plus, risquée)** : un spectateur près de la barrière tend l'arme. Il faut une
  animation de foule neuve (squelette de 17 os, pas celui d'un catcheur), choisir le siège le plus proche, synchroniser
  le geste et la prise. Aucun jeu WWE connu n'a cette animation à reprendre. À ne faire que si la version simple plaît.

## Plan par phases

0. **Lecture (1 séance, sans compile)** :
   - décompresser `bgEtc.pac` de WWE '12 et lire 0x9C40 et les placements (place « foule », table des commentateurs) ;
   - trouver les lecteurs de `AreaAnnouncerT` ;
   - savoir si la table du décor est un objet d'arme (table des objets du match, son type).
   - Résultat : voie A ou B pour la table, et la place « foule » confirmée ou non.
1. **Arme venue de la foule, version simple** (2 séances : une de code, un essai). Réglage coupé par défaut, ON après
   validation.
2. **Monter sur la table des commentateurs** (3 à 5 séances, voie A ou B, un essai par étape vérifiée dans le code).
3. **Plus tard, si demandé** : prises 2K sur la table (phase 2 de la table), spectateur animé (vraie version).

Crédits : la carte des armes de SvR 2011 vient des notes de Kaiko (dépôt MIT, accord du 2026-12-07), à citer dans
THIRD_PARTY.md si on s'en sert dans le code.
