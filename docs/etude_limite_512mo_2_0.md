# Enlever la limite de 512 Mo, maintenant que la 2.0 est faite ? (étude, 2026-12-05)

Demande de la Main pendant l'absence de l'utilisateur. Étude **en lecture seule** : rien n'a été compilé ni lancé.

Sources :
- le SDK : `recomp/rexglue-sdk/src/system/xmemory.cpp` et le modèle `pch_h.inja` ;
- le code généré de la 2.0 (`port/generated`) ;
- le journal `test_fusion_main_2_0.log` ;
- l'étude des 8 catcheurs (`docs/etude_plus_de_6_catcheurs.md`, section « Reprise »).

## En bref

- **Passer la mémoire « physique » du jeu au-dessus de 512 Mo : non, pas raisonnablement.** La régénération n'y
  change rien. Le jeu est du code 32 bits, et ses 4 Go d'adresses sont **déjà entièrement occupés**. Il n'y a pas
  de place pour une mémoire physique plus grande (détails au § 1).
- **De toute façon, la mémoire n'est pas le mur aujourd'hui** :
  - il reste environ 170 Mo libres dans les réserves du jeu ;
  - le seul refus vu (essais 6-7 des 8 catcheurs) était un problème de plage d'adresses, réglé par le patch
    `physical_alloc_any_range` ;
  - les 8 catcheurs bloquent sur les tables du match à 6 places, pas sur la mémoire. [PROUVÉ, journaux]
- **Si un jour il faut vraiment plus** (10 à 20 catcheurs, des arènes énormes) : il existe une voie réaliste. Le
  jeu dispose d'environ **1 Go d'adresses « virtuelles » encore libres**. On y déplacerait les données que seul le
  processeur lit (pas la carte graphique). C'est un chantier moyen, à faire seulement après une mesure qui montre un
  manque.
- **Ce que ça débloquerait** :
  - **8 catcheurs : rien**, car le blocage est ailleurs ;
  - **plus de slots CAW : rien** non plus. Leur nombre est fixé par le format de la sauvegarde et les tables du
    jeu, pas par la RAM.

## 1. Pourquoi 512 Mo est gravé (et pourquoi la 2.0 n'y change rien)

Carte des adresses du jeu (le SDK la recopie de la Xbox 360, `xmemory.cpp`) :

| Adresses | Taille | Usage |
|---|---|---|
| 0x00000000-0x3FFFFFFF | 1 Go | mémoire virtuelle, pages de 4 Ko |
| 0x40000000-0x7EFFFFFF | ~1 Go | mémoire virtuelle, pages de 64 Ko |
| 0x80000000-0x9FFFFFFF | 512 Mo | l'exe (xex) |
| 0xA0000000-0xBFFFFFFF | 512 Mo | **vue 1** de la mémoire physique (pages de 64 Ko) |
| 0xC0000000-0xDFFFFFFF | 512 Mo | **vue 2** de la **même** mémoire physique (pages de 16 Mo) |
| 0xE0000000-0xFFFFFFFF | 512 Mo | **vue 3** de la **même** mémoire physique (pages de 4 Ko) |

- **Le jeu manipule des adresses de 32 bits.** Ses pointeurs, ses structures et les commandes envoyées à la carte
  graphique les gardent sur 4 octets. On ne peut donc pas lui donner une 5e « tranche ». La régénération a changé la
  façon dont le C++ lit la mémoire, mais pas la taille des adresses du jeu.
- **Les trois vues montrent les mêmes 512 Mo.** Une adresse physique vaut « adresse & 0x1FFFFFFF » (29 bits) :
  - partout dans le SDK et dans le GPU émulé ;
  - dans le code du jeu : 499 lignes du code généré contiennent ce masque. Une partie ne sont que des décalages de
    bits, mais il faudrait les trier un par un ;
  - le code généré contient aussi 103 adresses de vue en dur (0xA0000000 / 0xC0000000 / 0xE0000000).
- **Agrandir une vue à 1 Go** voudrait dire supprimer une autre vue que le jeu utilise. Les trois servent : la
  vue 2 sert au retour du GPU à 0xC0000000, la vue 3 aux textures et aux sommets. Il faudrait en plus :
  - changer le masque 29 bits du jeu (environ 500 endroits à trier) ;
  - changer l'adressage du GPU émulé et du rendu natif ;
  - vérifier les adresses de textures des commandes graphiques.
- **Coût** : plusieurs semaines. **Risque** : très élevé. Une erreur ne plante pas toujours tout de suite : elle peut
  donner des textures fausses ou des données écrasées longtemps après.
- **Gain** : les essais n'en ont jamais eu besoin.

## 2. Combien de mémoire le jeu a vraiment (mesuré)

- Au démarrage, le jeu prend le plus gros bloc physique libre pour ses réserves. Il demande 480 Mo, puis 1 Mo de
  moins à chaque refus : ce sont les **~446 refus** de chaque journal, normaux.
- Ensuite il découpe ses tas à tailles fixes (`sub_8269F140`). Dans `test_fusion_main_2_0.log`, la ligne
  « [heaps] sizes » fait **environ 140 Mo** au total pour les 25 tas, avec 3 superstars ajoutés.
- Il reste **~170 Mo libres** dans les réserves pendant un match (essai 8b des 8 catcheurs).
- On sait déjà agrandir un tas qui déborde (`wwe12_heap_grow` : tas 12, 15, 37-38) et voir lequel déborde
  (`wwe12_heap_probe`, `wwe12_heap_watermark`).
- **Combien de Mo utiles** : aujourd'hui, ~170 Mo de marge à l'intérieur des 512 Mo. Un catcheur coûte son tas
  (1,1 Mo) plus son modèle, ses textures et ses mouvements, soit quelques Mo. 10 à 12 catcheurs de plus
  tiennent sans doute dans la marge. [PROBABLE, à mesurer]

## 3. La voie réaliste si un jour il en faut plus : la mémoire virtuelle

- Sur la 360, mémoire virtuelle et physique se partageaient les mêmes 512 Mo. **Dans le SDK, la mémoire virtuelle
  est à part** : 0x40000000-0x7EFFFFFF, soit ~1 Go d'adresses de 64 Ko, que le jeu utilise sans doute peu [PROBABLE : à mesurer, aucun journal ne le montre encore].
- Ce qu'on y mettrait : **les tas que seul le processeur lit**, par exemple les mouvements (motions), l'IA, les
  tables du match et les textes. Pas les textures ni les sommets : la carte graphique les lit par adresse physique.
- Étapes :
  1. **Mesurer d'abord** : qui manque de place, et dans quel tas (`wwe12_heap_probe` / `wwe12_heap_watermark`),
     avec le contenu qui le demande (10 catcheurs, grosse arène, etc.).
  2. Pour chaque tas candidat, prouver dans le code que son contenu ne part jamais vers le GPU (lecture du code
     généré, comme pour les crochets de la 2.0).
  3. Dans le crochet de `sub_8269F140` (déjà le nôtre pour `wwe12_heap_grow`) : prendre ce tas dans la mémoire
     virtuelle (allocation 0x40000000+) au lieu du bloc physique, derrière une option coupée par défaut.
  4. Test long : match, Univers, Create a Superstar, retour menu, second match.
- Gain possible : jusqu'à **~1 Go de plus pour ces données**, sans toucher aux 512 Mo physiques.
- Coût : quelques jours par tas, surtout de la lecture. Risque : moyen et local, car chaque tas est derrière son
  option. On revient en arrière en coupant l'option.
- La 2.0 aide un peu : le code généré est plus facile à lire et à vérifier. Mais elle n'est pas nécessaire pour
  cette voie.

## 4. Ce que ça débloque, ou pas

| But | La mémoire est-elle le mur ? | Vrai blocage |
|---|---|---|
| **8 catcheurs** | Non (essais 9-20 : aucun refus de mémoire, 60 i/s) | L'objet du match dit « pas dans le match » aux cases 7-8 (composant Navi, état +128). Les tables du match ont 6 places (règles RUL, équipes, cibles, tombés, éliminations) |
| **10 catcheurs et plus** | Pas encore (marge de ~170 Mo) | En plus de ce qui précède, la liste des personnages a 9 cases (`0x8317B770`, 969 fonctions la lisent) |
| **Plus de slots CAW** | Non | Format de la sauvegarde (paquets STFS) et tables du jeu à nombre fixe de slots |
| **Plus de superstars ajoutés** | Rarement (tas 12 / 15, réglé par `wwe12_heap_grow`) | Déjà géré |
| **Grosses arènes portées** | À surveiller (textures = mémoire physique) | À mesurer arène par arène |

## Conclusion et proposition

1. **Ne pas** chercher à dépasser 512 Mo de mémoire physique : l'espace d'adresses 32 bits est plein, et le coût
   comme le risque sont très hauts pour un gain que rien ne demande.
2. Pour les 8 catcheurs, le prochain pas n'est pas la mémoire. C'est l'objet du match et les tables à 6 places
   (`docs/etude_plus_de_6_catcheurs.md`, essai (a) non fait).
3. Si une mesure montre un jour un vrai manque, utiliser la voie du § 3 (tas du processeur dans la mémoire
   virtuelle), tas par tas, derrière une option.
