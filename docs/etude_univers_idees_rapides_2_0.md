# Étude : idées Univers rapides (2.0)

Session Univers, 2026-11-28. Demande de la Main pour iMrBurn : saignement des catcheuses, challengers pour les
titres mineurs, Légendes du Royal Rumble. Où ça se passe, effort, risque, puis ordre proposé.

## 1. Challengers pour les titres mineurs : déjà fait (1.0)

La demande des joueurs (`docs/suggestions_joueurs.md`) était la liste complète des challengers des titres mineurs,
Divas et par équipes, comme pour les titres majeurs.

- **C'est fait depuis le 2026-10-21** (`docs/univers.md` §18) : le crochet de `sub_825535E0` laisse défiler tout le
  classement (US : 29 classés sur 3 pages ; équipes 6, Divas 13).
- S'y ajoutent les classements changés à la main (X EDIT, §19), les réglages d'aspirant par catcheur et les matchs
  #1 contender.
- Si iMrBurn pense à autre chose, par exemple « un aspirant n° 1 et un match #1 contender pour chaque titre
  mineur chaque semaine », c'est à préciser. Rien à coder sans ça.

## 2. Légendes du Royal Rumble : faisable, petit à moyen, sans risque pour le reste

Où ça se passe : la carte du Rumble est faite par `sub_826F0290(match, record)` (lu le 2026-11-28 dans le code
traduit).

- Elle ne travaille que sur un match de type Rumble (`sub_82A2FA18(match +16) != 0`).
- Elle range les 373 catcheurs en groupes :
  - `sub_826D3218(id, 1)` : disponible ;
  - `sub_826EE998` ;
  - `sub_826E1968` : deux listes ;
  - marque 6 = sans marque ;
  - marque 4 = une autre marque, sens inconnu.
- Elle mélange chaque groupe (`sub_826F0228(tableau, n)` = mélange au hasard).
- Elle garde **7 places pour les groupes « hors effectif »**, puis écrit les entrants dans la fiche du match :
  `record +16` = nombre (30), places `+40 + 32 × k` (catcheur), `+68 + 32 × k` = 0.
- C'est la même fiche que celle de nos matchs de semaine (retours surprise, revanches). On sait donc déjà la modifier.

**Proposition** : un crochet *après* `sub_826F0290`.

- Il remplace 0 à 4 entrants au hasard par des « Légendes » : des catcheurs débloqués qui ne sont dans **aucune
  émission** (marque cochée nulle part), pas blessés, pas déjà dans la carte.
- Leur place reste normale, en « ??? » si on veut l'effet surprise (`+28 = 1`, comme les retours).
- Option : une news « LEGENDS RETURN » après le match.
- Au premier test, un journal liste les légendes trouvées, pour qu'iMrBurn vérifie que ce sont bien les bonnes.
  Si la marque 4 est le groupe des légendes du jeu, on prendra celui-là.

Réglage : il en faut un, avec `0` = le jeu d'origine. Je propose **`wwe12_universe_rumble_legends`** (0 à 4,
nombre de légendes), avec **0 par défaut** ou **2 par défaut** si iMrBurn le veut actif. C'est une clé toml
nouvelle : à valider. On peut aussi le mettre dans UNIVERSE OPTIONS (une 7e ligne : la boîte à 2 colonnes la prend).

- Effort : environ 2 h (crochet, liste, « ??? », log), plus un test : un Univers avancé jusqu'au Royal Rumble
  (mois de départ : janvier, ou SCHEDULE pour le rapprocher).
- Risque : faible. On n'écrit que dans la fiche du match une fois faite, sans changer son nombre de places.
  Le plantage du Rumble connu (émission vide, §20) se passe avant, dans le jeu, et n'est pas touché.

## 3. Saignement des catcheuses : long, risqué, plutôt Gameplay

Ce qu'on sait (`docs/savoir_acquis.md`, 2026-10-21/22, `wwe12_blood.cpp`) :

- l'option BLOOD est l'octet 0x8322660D ;
- les règles du match ont un « pas de sang » (+32) ;
- **le test homme / femme est dans le code du saignement en match, pas encore trouvé**. La piste était un piège
  d'écriture sur l'octet « saigne » d'un catcheur (sonde `wwe12_blood_trap`).

C'est du code de match (moteur de combat, textures de sang sur le visage), pas de l'Univers. Il faut encore une vraie
recherche (plusieurs heures, résultat non garanti). Risque : moyen, car on touche au match.

Le sang des catcheuses peut aussi avoir besoin de textures de sang sur leurs modèles. Si leurs modèles n'en ont pas, il
n'y aura rien à afficher.

L'issue **#78 est une autre chose** : sur Android (Poco X3 Pro, Adreno 640), le sang ne s'affiche sur **personne**,
même en Extreme Rules avec BLOOD activé. C'est un problème de rendu Android (session Android / Rendu). Il ne vient pas
de la règle homme / femme.

Proposition : le garder pour plus tard, et le confier à Gameplay (code de match) si iMrBurn le veut en 2.0.

## Ordre proposé

1. **Légendes du Royal Rumble** (le plus simple et le plus sûr) : à coder dès qu'iMrBurn a validé le réglage.
2. Challengers : rien à faire, sauf si iMrBurn précise un manque.
3. Saignement des catcheuses : plus tard, recherche côté Gameplay. #78 va à Android / Rendu.

## Fait (2026-11-28)

- Décisions d'iMrBurn : clé `wwe12_universe_rumble_legends` (0-4, **0 par défaut** = jeu d'origine), dans UNIVERSE
  OPTIONS ; challengers : rien à faire ; sang des catcheuses : confié à Gameplay.
- Légendes du Rumble codées (commit 40b9920, `wwe12_universe.cpp`, crochet après `sub_826F0290`) : n entrants au
  hasard remplacés par des catcheurs en service, d'aucun show hebdomadaire, pas blessés, du même genre. Pas de « ??? »
  (plus sûr pour une carte de 30). 7e ligne d'UNIVERSE OPTIONS « ROYAL RUMBLE LEGENDS » (OFF, 1-4).
- Compilé seul, pas encore testé en jeu. Le journal liste les légendes trouvées et chaque remplacement
  (« [univers] rumble legends: ... »).
