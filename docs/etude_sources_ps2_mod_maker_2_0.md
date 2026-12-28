# Étude : les sources de jeux de Kaiko (PS2 surtout) dans notre Mod Maker (2026-12-07)

Demande de l'utilisateur pour la 2.0 : notre Mod Maker doit proposer toutes les sources de jeux compatibles du Mod
Maker de Kaiko, notamment la liste PLAYSTATION 2. Chaque jeu a un chemin d'ISO « non réglé » que le joueur règle, et un
résumé de ce qu'on peut en tirer. Étude en lecture seule : pas de code, pas de jeu lancé.

Lu sur GitHub (dépôt https://github.com/KaikoClanworth1/wwe-svr2011-pc) :
- `port/modmaker/disc_list.cpp` / `.h` (sa page « My game discs ») ;
- `port/modmaker/port_page.cpp` (les sortes de contenus) ;
- `port/docs/PS2_MODELS.md` ;
- les en-têtes de `ps2_port.py`, `ps2_entrance.py`, `backstage_port.py`, `discfs.py` ;
- la taille de tous ses outils.

**Licence :** le dépôt a maintenant un fichier `LICENSE` **MIT** (« KaikoClanworth1 and the SvR 2011 PC port
contributors »). En plus, Kaiko a donné son accord général (2026-12-07). On garde la règle : le créditer dans
`THIRD_PARTY.md`, dans la doc, dans les notes de version et en commentaire du code repris, avec la notice MIT.

## 1. Ses sources et les nôtres

Sa liste (`disc_list.cpp`) : 11 jeux Xbox 360 et 10 jeux PS2, reconnus par l'identifiant du disque (title id du XEX,
ou numéro de série PS2 dans `SYSTEM.CNF`). Ses sortes de contenus (`kKinds`, une par outil Python) :
- Superstars, Moves, Entrances, Arenas, Attires, Belts, Weapons ;
- Backstage ;
- VS screens.

| Jeu | Plateforme | Chez Kaiko | Chez nous (`game_discs.h`) |
|---|---|---|---|
| SvR 2007, 2008, 2009, 2010, Legends of WrestleMania | 360 | superstars, entrées, arènes, (prises, tenues, ceintures, armes selon le jeu) | **oui** : superstars, arènes, entrées, prises |
| SvR 2011 | 360 | (c'est son jeu) | **oui** |
| WWE '13, 2K14, 2K15, 2K16, 2K17 | 360 | oui | **oui** : superstars, arènes, entrées, prises ; ceintures de tous les jeux |
| SmackDown! Just Bring It | PS2 | superstars + entrées | **non** |
| SmackDown! Shut Your Mouth | PS2 | superstars + entrées | **non** |
| SmackDown! Here Comes the Pain | PS2 | superstars + entrées + **backstage** | **non** |
| SmackDown! vs. Raw (2004) | PS2 | superstars + entrées | **non** |
| SmackDown! vs. Raw 2006 | PS2 | superstars + entrées | **non** |
| SvR 2007, 2008, 2009, 2010 (PS2) | PS2 | superstars + entrées | **non** |
| SvR 2011 (PS2) | PS2 | superstars (sa doc dit encore « pas fait » pour ce disque : à vérifier) | **non** |

**Écart exact :**
- les **10 jeux PS2** ;
- le **backstage** de Here Comes the Pain ;
- côté 360, sans doute ses sortes « Weapons » (look des armes) et « VS screens » en source à part. Nos arènes portent
  déjà un écran VS ; les armes ne sont pas vérifiées : **à vérifier**.

Il **n'y a aucune lecture d'ISO PS2 chez nous** : pas de lecteur ISO 9660 dans `port/src/modmaker`. On lit seulement
les images Xbox et les dossiers.

## 2. Ce qu'il faut pour chaque source manquante

Tout chez Kaiko est en **Python** : son Mod Maker lance les scripts (`tool_run.cpp`). **Le nôtre est en C++ seul**
(pas de Python chez le joueur) : on réécrit en C++, comme déjà fait pour les outils de LA Max et de Kaiko, au même
octet près quand c'est possible.

Sa chaîne PS2 sort un **catcheur au format SvR 2011**, et nous savons déjà porter SvR 2011 → WWE '12 (`port_svr.h`).
On réutilise donc notre portage : PS2 → SvR 2011 (son code) → WWE '12 (le nôtre).

| Brique | Fichiers de Kaiko (taille) | Ce que c'est | Travail en C++ |
|---|---|---|---|
| Lire l'ISO PS2 | `discfs.py` (14 Ko), `extract_iso.py` | ISO 9660, noms en majuscules avec `;1`, numéro de série dans `SYSTEM.CNF`. Lit sur place, sans extraire. | **1 j** (ajout à notre lecteur de disque) |
| Archives PS2 | dans `ps2_char.py` + `PS2_MODELS.md` | DPAC (`CH.PAC`), DPK8 (SvR 2010 PS2), PAC, BPE (2006-2007 ; on a déjà `bpe_like.h`) | inclus ci-dessous |
| **Catcheurs PS2** (9 jeux) | `ps2_char.py` (63 Ko), `svr11_build.py` (40 Ko), `ps2_port.py` (15 Ko), `ps2_records.py` (5 Ko) noms et stats, `ps2_moves.py` (22 Ko), `ps2_media.py` (20 Ko) portraits | Modèle YOBJ, textures RTX3 / TIM2 à palette (dépalettisées), squelette replié sur celui de 2011, pose T → pose A, une feuille de textures, accessoires d'entrée | **8-12 j** |
| **Entrées PS2 SvR 2007-2010** | `ps2_entrance.py` (6 Ko) | Mêmes entrées que sur 360, octets retournés (avec des pièges notés par Kaiko), puis le convertisseur 360. Nous avons déjà les convertisseurs 360 (`svr_old_entrance.h`). | **1-2 j** |
| Entrées JBI, SYM, HCTP, SvR 2004 / 2006 | `jbi_entrance.py` (21 Ko), `sym_entrance.py` (35 Ko), `hctp_entrance.py` (49 Ko), `hctp_motion.py` (13 Ko), `svr06_entrance.py` (25 Ko), dossier `tools/hctp/mot/` | Autres formats de scripts et d'animations (anciens moteurs) | **8-12 j** |
| **Backstage HCTP** | `backstage_port.py` (9 Ko), dossier `tools/hctp/` (~20 scripts), plus **du code dans son jeu** (`src/hctp_room.cpp`) | Les 7 salles, objets et passages entre salles. Chez lui, il faut du code dans le jeu, et ces mods sont **coupés** dans son jeu pour l'instant. | **plusieurs semaines** + code du jeu WWE '12 : à étudier à part |

Dépendances : aucune bibliothèque nouvelle (Python seulement chez lui ; nous avons déjà le zlib, le BPE, les DDS et le
format SvR 2011).

## 3. Ordre conseillé (valeur / effort)

| Lot | Contenu | Effort | Pourquoi |
|---|---|---|---|
| **0** | Page « Sources de jeux » (§5) avec les 10 PS2 « non réglé » + lecteur ISO 9660 + numéro de série | 1½-2 j | Base de tout le reste ; le joueur voit déjà la liste complète |
| **1** | Entrées PS2 SvR 2007-2010 | 1-2 j | Très proche : nos convertisseurs 360 font le reste |
| **2** | Catcheurs PS2 (SvR 2004 → SvR 2010 PS2, puis JBI / SYM / HCTP), noms, stats, portraits | 8-12 j | La grosse demande ; un seul moteur pour 9 jeux |
| **3** | Entrées JBI / SYM / HCTP / SvR 2004-2006 | 8-12 j | Formats plus anciens, un par jeu |
| **4** | SvR 2011 PS2, sortes 360 manquantes (armes ?) | à mesurer | Petit gain : on a déjà SvR 2011 sur 360 |
| **5** | Backstage HCTP | à étudier | Demande du code dans le jeu ; même chez Kaiko, c'est coupé |

Total lots 0-3 : **environ 4 semaines** de travail réparties en plusieurs fois.

**Lot 4 mesuré (2026-12-07)** : rien à coder. SvR 2011 PS2 : ses catcheurs passent déjà par le lot 2 (vérifiés hors jeu, Undertaker 2011) ; ses entrées sont celles des SvR 2007-2010 PS2 (lot 1) et n'existent pas sur ce disque sous une autre forme. Sortes 360 de Kaiko : les armes (`weapon_port.py`) ne sont que des retouches de textures des armes de SvR 2011 lui-même (les autres jeux « research ») - notre page BELTS & WEAPONS fait déjà la même chose pour WWE '12 ; ses styles d'écran VS (`vs_port.py`) viennent des thèmes VS par arène, que nos arènes portées emportent déjà (onglet VS screen, thème d'une autre arène) ; nos mods de catcheur ont déjà une tenue d'entrée (entrée « kind 4 ») et les capacités dans leurs réglages. Écarts, petits et non demandés : `gear_port.py` (poser la tenue d'entrée d'un modèle sur un autre), `abilities_port.py` (capacités d'un autre jeu traduites automatiquement), `vs_renders.py` (les images de catcheurs d'un ancien jeu pour les catcheurs du jeu) ; à faire seulement si un joueur le demande.

## 4. Risques

- **Droits sur les données :** le joueur donne ses propres ISO ; rien du jeu dans le dépôt ni dans un zip. Attention au
  futur écran Communauté : un catcheur PS2 converti **contient les données du jeu PS2**. Le partager pose la même
  question que les autres portages ; il faudra une règle (ex. partager seulement les mods faits soi-même).
- **Cohérence du catalogue :** 10 jeux, des centaines de catcheurs. Il faut des noms sans doublon (ex. « The Rock (HCTP) »),
  et des numéros de mod stables.
- **Disques USA :** Kaiko n'a vérifié la disposition des fichiers que sur des disques PAL ; un disque USA peut échouer.
- **Taille et vitesse :** une ISO PS2 fait jusqu'à 4,7 Go ; on lit sur place, seulement les fichiers utiles. La liste
  des catcheurs se lit une fois et se garde en cache.
- **Qualité :** les modèles PS2 sont légers (textures 256 à palette, peu de polygones). Il y a des défauts connus chez
  Kaiko (bande blanche sur la tête du Rock de SvR 2007 PS2). On passe par deux conversions (PS2 → SvR 2011 → WWE '12),
  donc les erreurs peuvent s'ajouter.
- **Place des tenues :** les modèles PS2 sont petits, donc pas de souci de place (voir
  `docs/etude_textures_corps_resolution_2_0.md`).
- **Tests :** chaque jeu doit être vérifié en jeu par l'utilisateur ou un joueur qui a le disque. Nous ne lançons
  pas le jeu.

## 5. Interface : page « Sources de jeux »

Notre page « Mes disques » (`game_discs.h`, fichier `modmaker_discs.txt`) existe déjà. On l'élargit au lieu d'en faire
une autre :

- **Deux blocs : Xbox 360, PlayStation 2** (puis d'autres plus tard), un jeu par ligne, dans l'ordre de sortie.
- Par ligne :
  - le logo du jeu (déjà prévu pour MOVES & ENTRANCES) et son nom ;
  - le chemin de l'ISO ou du dossier, sinon « non réglé » en gris ;
  - les types qu'on peut en tirer (« catcheurs, entrées » ; « bientôt » pour ce qui n'est pas encore fait) ;
  - les boutons « Choisir… » et « Retirer ».
- Le bouton « **Chercher mes disques** » cherche dans un dossier : les ISO et les dossiers reconnus par leur
  identifiant (title id ou numéro de série) sont réglés tout seuls.
- Un message clair si le joueur choisit un mauvais fichier (« ce n'est pas un disque PS2 de SmackDown »).
- **Même style que le futur écran Communauté** (`docs/etude_creations_communaute_2_0.md`) : mêmes onglets, mêmes
  lignes, même recherche, mêmes pastilles de types. Une création de la communauté pourra dire « nécessite : Here Comes
  the Pain (PS2) », et cette page dira si le joueur l'a.

## Musique, vidéo et entrée d'un catcheur PS2 (étude du 2026-12-28, demande de l'utilisateur)

Lecture seule, sur les 10 ISO PAL et l'outil de Kaiko `ps2_media.py` (MIT). Rien de codé.

| Élément | Aujourd'hui (NOUVEAU CATCHEUR, PS2) | Sur les disques (vérifié) | Kaiko | Taille |
|---|---|---|---|---|
| Musique | non : celle de la base | HCTP, 2004, 2006, 2007 : CRI ADX non chiffré (type 3, stéréo 48 kHz) dans des AFS ; 2008-2011 : `SOUND/MUSIC*.YAF` ; JBI, SYM : ADS 16 bits (JBI 48 kHz, SYM 44,1 kHz) | fait, sauf 2011 (via vgmstream et ffmpeg) | petite : un décodeur ADX à nous, le reste existe (`theme_convert.h`) |
| Vidéo d'entrée | non : celle de la base | HCTP à 2011 : `.sfd`, MPEG-1, 224 x 192 ; JBI, SYM : `.IPU` | fait, sauf 2011 (via ffmpeg) | moyenne : un lecteur MPEG-1 à écrire ; IPU en plus |
| Entrée animée | convertie, mais à part (« Ajouter une entrée »), 9 jeux ; pas reliée au catcheur ; jamais vue en jeu | - | à part aussi : son catcheur PS2 prend une entrée de SvR 2011 par le nom | moyenne : la proposer dans la page, trouvée par le nom ; risque surtout à l'essai |
| Bandeau du nom, habillage | non | pas cherché | non | grosse, peu d'intérêt : WWE '12 dessine le sien |
| Prises | non | noms dans les disques | rapproche les noms, sans les animations | moyenne |

Où lire le numéro de la musique et de la vidéo d'un catcheur : l'en-tête de `ps2_media.py` (un octet ou un u16 de sa
fiche, selon le jeu). Un numéro partagé par 4 catcheurs ou plus est un bouche-trou du jeu : garder celui de la base.
Reste à vérifier : SvR 2011 PS2 (pas couvert par Kaiko), et si Windows lit ces `.sfd` sans lecteur à nous.

**Fait le 2026-12-28 pour la 2.1** : musique, vidéo et entrée, voir `docs/mod_maker.md`. Correction : vgmstream, livré avec le Mod Maker, lit déjà l'ADX et l'ADS ; aucun décodeur de son à nous n'a été nécessaire.
