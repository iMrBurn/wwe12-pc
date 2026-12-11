# Étude : plus d'un match de femmes par carte dans l'Univers (2026-12-11, lecture seule)

Suggestion de Jay (Discord, MMC) : « un seul match de femmes par show hebdo et par PPV, même avec plus de matchs ;
une option pour en mettre plus (ou un ratio hommes / femmes), maintenant qu'on peut ajouter des femmes en mods ».

## Ce qui limite à un match (lu dans `wuniData.pac`, MTDT, et dans le code traduit)

**Il n'y a pas de plafond codé : ce sont les modèles de cartes.**

- Un modèle de match (84 octets) a un **genre** à +4. `sub_826EA830(titres, genre)` donne le titre visé :
  - semaine : genre 1 → titre mineur du show, 2 → par équipes, **3 → titre Divas du show** (+16), 4 / 8 / 19 → majeur
    (4 = main event, 8 = aspirant n° 1) ;
  - PPV : 9 / 11 / 10 = mineur / majeur / **Divas de RAW**, 12 / 14 / 13 = mineur / majeur / **Divas de SmackDown**
    (`sub_826D26D8(marque, catégorie)` ; catégorie 3 = Divas), 15 = équipes.
- Les places des matchs de genre 3 sont « n-ième du classement Divas » (codes 0/0/1, 0/0/2...) : c'est ce qui en fait un
  match de femmes.
- **RAW / SmackDown (table 13, 32 cartes de 4 modèles, prises dans l'ordre semaine après semaine)** : 25 cartes ont
  **un seul** modèle de genre 3, et 7 n'en ont **aucun** (cartes 4, 10, 13, 19, 21, 29, 30).
- **Avec MATCHES PER SHOW**, nos matchs en plus reprennent en boucle les modèles de la carte (sauf aspirant n° 1) :
  le 2e match de femmes n'arrive qu'à partir de 7 matchs, et toujours avec les mêmes places (n° 1 contre n° 2 du
  classement), donc le jeu le rejette ou le répare en match d'hommes.
- **PPV (tables 0-12, 3 cartes de 6 modèles chacune)** : au plus un match de titre Divas (genre 10 ou 13), parfois aucun.
- **Superstars (table 14)** : genres 23 / 26 / 27 seulement, jamais de femmes.

## Ce qu'on peut faire

Le crochet qui existe déjà sur le choix des modèles (`sub_826DC6E8`, celui de MATCHES PER SHOW) peut rendre un autre
modèle que celui de la carte. On y ajoute des **modèles de femmes à nous** : 84 octets en mémoire du jeu, copiés d'un
modèle de genre 3 du jeu, avec des places différentes pour chacun (n° 1 contre n° 2, n° 3 contre n° 4, n° 5 contre
n° 6 du classement Divas), pour ne jamais prendre deux fois la même catcheuse.

**Réglage proposé** (cvar d'abord, aucune clé toml sans accord) : `wwe12_universe_women_matches` = 0 (le jeu) / 1 / 2 / 3,
une ligne **WOMEN'S MATCHES PER SHOW** dans UNIVERSE OPTIONS (vrai menu du jeu, comme les autres lignes), valeurs
GAME'S / 1 / 2 / 3.
- Le nombre total de matchs ne change pas (celui du jeu ou de MATCHES PER SHOW) : les matchs de femmes **remplacent**
  des matchs d'hommes ordinaires, jamais le main event ni un match d'aspirant n° 1.
- 1 = au moins un par carte (même les 7 cartes qui n'en ont pas).
- Un ratio en pourcentage (60 / 40) revient au même ici, avec des cartes de 4 à 8 matchs : 1 / 2 / 3 est plus simple
  à comprendre.
- S'il n'y a pas assez de femmes libres (une marque a souvent 6-8 Divas, et le jeu repose 7 jours toute personne d'une
  carte), le match en trop est réparé ou abandonné par le jeu comme aujourd'hui : notre réparation des catcheurs au
  repos (1.5) s'applique aussi. Avec des femmes ajoutées en mods, ça tient.

**PPV (2e temps)** : forcer les deux titres Divas au PPV (genres 10 et 13) se fait de la même façon (un modèle de titre
du jeu, rien à inventer). Un match de femmes sans titre au PPV demande de vérifier d'abord que le booker des PPV lit le
titre +16 comme celui de la semaine : à lire avant d'en parler.

## Ce qu'il reste à lire avant de coder (pas de test pour ça)

- La table de règles de carte 0x8203E680 (25 règles) : vérifier qu'aucune ne refuse deux matchs de même genre sur une
  carte (sinon elle effacerait nos matchs en plus).
- La règle de réparation 22 (`sub_826F09D0`) : vérifier qu'elle répare un match de femmes avec des femmes (classement
  du titre du modèle) et pas avec des hommes.

## Effort

- Semaine (RAW / SmackDown) : 1 séance, plus la ligne d'options (½ séance). Risque faible : même crochet que MATCHES PER
  SHOW, qui marche depuis la 1.1.
- PPV, deux titres Divas : ½ séance de plus.
- Un seul test en jeu à la fin : une carte RAW avec le réglage à 2, regarder la carte et le journal (« [univers]
  women: ... »).
