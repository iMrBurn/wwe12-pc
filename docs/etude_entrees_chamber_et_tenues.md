# Entrées en Elimination Chamber, plus de 4 tenues par catcheur (étude, 2026-12-28)

Demande de l'utilisateur (via la Main). Lecture du code et des fichiers seulement : rien codé, rien essayé en jeu.

## 1. Entrées en Elimination Chamber

- **Pourquoi le jeu ne les joue pas** [lu] : l'octet **38 de la fiche OPT** (`misc.pac`, 64 octets par règle) dit si le match a des
  entrées. Il vaut 1 dans 77 règles et **0x80 (verrouillé sur non)** dans 31, dont le Chamber (39, 40, 93). Même numéro que dans la carte
  de SvR 2011 de Kaiko (« 38 entrance »). En mémoire : [0x8324E238] + 12852 + règle x 64 + 38 ; en match : G + 50 ; lu par `sub_82A37C38`,
  `sub_82A36560`, `sub_82A38718`.
- **Ce qui rassure** [lu] : les entrées à 6 sont permises ailleurs (Battle Royal, règle 37), ainsi qu'avec des catcheurs qui attendent (gauntlet,
  règle 82, genre 3 comme les cabines). L'arène 21 (`bg21.pac`) contient une scène, une rampe et un titantron.
- **Ce qu'on ne sait pas** : `bg21` a moins d'écrans que la 14 (modèle 800 seul, pas 801-809) ; la rampe du Chamber est notée à 2,73 m contre
  1,80 m ailleurs (`docs/mod_maker.md`, sans dire si c'est la 14 ou la 21) : pieds dans le vide ou dans le sol possibles ; la mise en place des cabines après
  les entrées ; la mémoire à 6 catcheurs.
- **Premier pas, codé et compilé le 2026-12-28, essayé le même jour : AUCUNE entrée** (la ligne du journal y est bien, il y a donc un autre verrou, pas encore trouvé ; gardé coupé, à reprendre après la 2.1) : `wwe12_chamber_entrances` (coupée par défaut, `wwe12_rumble_arena.cpp`) : l'octet mis à 1 pour les règles 39 et 40 à la sortie de `sub_82A3E090` (journal « [chamber entrances] »).
- **Repli** si la 21 ne va pas : jouer les entrées dans l'arène 14, puis charger la 21 pour le match. Bien plus gros.

## 2. Plus de 4 tenues

- **Limites trouvées** [lu] :
  - table COS de `misc.pac` : 40 octets par catcheur, 4 paires {nom, déblocage}. Lue par deux fonctions seulement, `sub_82A41D50` (combien) et
    `sub_82A41C70` (nom et déblocage) : on peut y répondre nous-mêmes sans changer le format ;
  - **liste CHANGE ATTIRE** (`sub_825ADD48`) : lignes de 16 octets à partir de +248, compteur à +360, donc **7 lignes** : 4 tenues et 3
    Superstar Threads. Une 8e ligne écraserait le compteur.
- **Pas une limite** : le numéro de la tenue est un chiffre (numéro x 100 + tenue x 10 + sorte ; fichier `000NNNA2`), donc 10 au plus.
- **Kaiko** (SvR 2011) : 4 tenues au plus, « the game's limit » dans son guide ; choix de 4 quand le jeu source en a davantage.
- **Plus simple d'abord** :
  1. un deuxième catcheur ajouté, avec 4 autres tenues : marche déjà, sans code ;
  2. jusqu'à **7 tenues**, dans les lignes que les Superstar Threads n'utilisent pas ;
  3. jusqu'à 10 : une liste à nous ou des pages. Plus long.
- **À vérifier pour 2** : le chargement d'un fichier `000NNN42` et plus, les images du menu, nos propres limites à 4 (Mod Maker, `superstar_pack.h`,
  entrées par tenue, SUPERSTAR LOOKS, Univers).
- Sauvegarde : rien vu qui garde ce choix en exhibition ; l'Univers le garde dans notre fichier texte `universe_attires.txt`.

Décision de l'utilisateur (2026-12-28, via la Main) : 4 tenues suffisent, point abandonné.

## Second essai des entrées en Chamber (codé le 2026-12-28, pas encore vu en jeu)

La décision finale est dans `sub_82A38718(préparation du match)` : G + 311 (« pas d'entrées ») n'est remis à 0 que si trois champs de la
préparation disent oui : + 456 (autorisé, 1 par défaut), + 50 (l'option 38) et + 333 (le choix ENTRANCE du joueur) ; l'arène 25 les coupe
aussi. Le premier essai ne forçait que l'option 38. `wwe12_chamber_entrances` (éteinte par défaut) force maintenant les trois, pour les
règles 39 et 40. Les lignes `[chamber entrances]` du journal disent les valeurs avant, la décision, les entrants chargés
(`sub_828D35B8`), l'étape suivante du match (`sub_823DC978` : 2 = les entrées, 24 = aucune) et un saut (`sub_828C1D38`, `sub_82405E60`).

**Résultat du second essai (2026-12-28)** : les entrées se jouent (une seule regardée). Ce qui bloquait : ENTRANCE = 0 dans les options du
match. Deux manques, corrigés dans le code le même jour, pas encore vus en jeu :

- **plaques de nom** : `evtgdhd.pac` n'a de groupe `ETEX/00NN` que pour les arènes 0 à 15 ; le Chamber est l'arène 21. On lui donne celui de
  l'arène 14 (le gala Elimination Chamber), dans le répertoire des fichiers (`sub_827F29F0`) ;
- **métal de la cage** : la structure est `bgEtc.pac` `/STG/CHAI` (pas dans `bg21.pac`), dessinée par deux fonctions : le métal
  (`sub_823C0EF0`, couche d'affichage 3) et les vitres (`sub_823C1E68`, couche 36). Aux entrées (phase 5) on ne voyait que les vitres. Pourquoi
  la couche 3 manque n'est pas prouvé ; si le jeu n'a pas dessiné le métal, on le dessine juste avant les vitres, et le journal dit lequel des deux.

Reste : voir si le match démarre bien après les entrées, et respecter ENTRANCE sur OFF avant d'allumer l'option (l'option force ce choix pour
l'instant ; le journal donne la valeur du match et celle des options sauvées, pour savoir laquelle lire).

**Troisième essai (2026-12-28, `test_chamber3.log`)** : le journal confirme que le jeu ne dessine pas le métal pendant les entrées (0 fois avant
les vitres), et que le match démarre ensuite. ENTRANCE était sur OFF : la ligne est grisée pour ce match (`sub_82603C10` lit l'option 38, 0x80
pour le Chamber). Avec l'option, elle est maintenant réglable, sur ON au départ, et le match suit ce choix ; plus rien ne le force. À voir en jeu.

Vu par l'utilisateur au troisième essai : la plaque du nom s'affiche et le match démarre normalement. Deux défauts :
- **mur noir** : les trous des chaînes sont dans la transparence de la texture, que notre dessin ajouté n'activait pas. Il reçoit maintenant les
  réglages que la fonction des vitres donne à ses propres grillages ;
- **caméra dans les chaînes** : les caméras d'entrée sont placées sans tenir compte de la cage. À moins de 1,50 m du mur (cylindre de 7 m de
  rayon), le mur seul n'est plus dessiné ; le sol et les cabines restent. Les caméras elles-mêmes ne bougent pas. À voir en jeu.

**Quatrième essai (2026-12-28, `test_chamber4.log`)** : ENTRANCE toujours pas réglable, donc aucune entrée. La ligne ouverte (`sub_82603C10`) est
celle d'un autre écran. En Exhibition, c'est l'écran de choix des catcheurs : `sub_828AB2E0` (réglable ?), `sub_828A9A50` (valeur imposée),
`sub_828A97A0` (choix du joueur). Tous lisent l'octet 38 du bloc d'options de la règle (`sub_82A30688`), 0x80 pour le Chamber : c'est lui qui est
maintenant ouvert, en mémoire seulement.

**Cinquième essai (2026-12-28, `test_chamber5.log`)** : l'utilisateur règle ENTRANCE dans le **MATCH CREATOR**, page ENVIRONMENT, une troisième
page avec son propre verrou : `sub_82594188` remet la ligne à OFF et la grise dès que le ring est le Chamber. La ligne y est maintenant ouverte
(valeur +372, permission +376), et garde la valeur sauvée du type de match, OFF tant qu'il n'a rien choisi.

**Écran PLAY / MATCH CREATOR (demande de l'utilisateur, 2026-12-28)** : dans les autres matchs, la ligne d'aide du bas porte aussi ENTRANCE ON / OFF
(`sub_828942C0` : ligne 28 = ON, 30 = OFF, 9 = SELECT / BACK seuls). Avec le ring du Chamber (choix du Match Creator, octet +8 = 3), le jeu met la
ligne 9 et bloque le réglage à trois endroits (`sub_82574BD8`, `sub_825749F8`, `sub_82576120`). Ouvert avec l'option ; pas encore vu en jeu.

**Validé par l'utilisateur le 2026-12-28 (« nickel ça marche »).** Sort dans la 2.1 comme option « experimental » : `wwe12_chamber_entrances`
reste éteinte par défaut, le Launcher ajoute une case. Limite connue : les caméras d'entrée ne tiennent pas compte de la cage, son mur peut donc
apparaître ou disparaître d'un coup quand l'une d'elles le traverse.
