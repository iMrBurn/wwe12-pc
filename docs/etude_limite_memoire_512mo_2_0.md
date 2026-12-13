# Limite de 512 Mo et plafond de 24 superstars ajoutées (étude, 2026-12-11)

Demande de l'utilisateur via la Main : « enlever la limite de 512 Mo, c'est plus possible en 2026 ». Joueurs (Discord) :
plantage dans l'Univers ou au chargement d'un match dès qu'il y a plus de 24 superstars ajoutées (« exactement 24, un de
plus = crash »). Issue #96 : chargement infini avec un mod de tenue lourd.

Étude **en lecture seule** : rien n'a été compilé ni lancé. Elle complète `docs/etude_limite_512mo_2_0.md` (2026-12-05),
qui reste vraie pour la carte des adresses.

Légende : **PROUVÉ** = lu dans le code ou les journaux ; *PROBABLE* = à confirmer par un test ou un journal.

## En bref

1. **Le plafond de 24 vient de notre propre code, pas de la Xbox.** À partir de **25** superstars ajoutées,
   `wwe12_heap_grow` agrandit deux tas du jeu de 20 Mo en tout (tas 12 : +16 Mo, tas 15 : +4 Mo,
   `wwe12_heap_grow_from = 25`). **PROUVÉ** (`wwe12_heap_probe.cpp`, `BeforeHeaps`). Ces 20 Mo sont pris sur le **tas 54**,
   le dernier fait avec la place qui reste : menus, Univers, transitions d'arènes. Il passe de 31 à 11 Mo. **PROUVÉ** par
   la note du 2026-11-05 dans ce même fichier : avec ce réglage forcé et seulement 8 superstars, le jeu a planté après un
   match (393 Ko refusés pour la transition) et dans l'Univers (713 Ko refusés). Ce sont **les mêmes symptômes** que ceux
   des joueurs. 24 superstars = rien n'est changé ; 25 = tas 54 réduit = plantage. *PROBABLE à 90 %* : il reste à voir un
   journal de joueur avec 25+ (lignes à chercher plus bas).
2. **Ce n'est pas une table de taille fixe.** Le test des copies (2026-11-17) a chargé 101, 151 puis 191 superstars ajoutées
   à l'écran de choix (`docs/mod_maker_limites.md`). Il n'y a ni « 24 » ni « 25 » dans le code des superstars ajoutées.
   **PROUVÉ.** (Ces copies partagent les mêmes fichiers : l'écran de choix tenait, mais ni l'Univers ni un match n'ont été
   faits avec.)
3. **Agrandir la mémoire « physique » au-delà de 512 Mo : toujours non.** Le jeu est en 32 bits, ses 4 Go d'adresses
   sont pleins, et trois vues de la même mémoire physique occupent 0xA0000000-0xFFFFFFFF ; un masque 29 bits est écrit en
   dur dans environ 500 endroits du code (étude du 2026-12-05). Une mémoire physique plus grande casserait le GPU émulé, les
   read-backs et les adresses de textures. Plusieurs semaines de travail, risque très élevé.
4. **Mais on peut donner plus de place au jeu sans toucher aux 512 Mo**. Le SDK a environ **1 Go de mémoire
   « virtuelle »** (0x40000000-0x7EFFFFFF, pages de 64 Ko), à part des 512 Mo. Les tas que seul le processeur lit peuvent
   y aller. C'est la vraie façon d'« enlever la limite » pour les mods.
5. **L'issue #96 est une autre cause** : une tenue (Rey Mysterio 18) trop lourde pour la place des textures au chargement
   du match. Ce n'est pas le tas 54. Les lignes « PhysicalHeap::Alloc unable… » du début de chaque journal sont normales :
   le jeu sonde la mémoire. Nos journaux ordinaires en ont environ 446 au démarrage, puis 2 sondes de plus. Une tenue trop
   lourde est un problème de taille des textures (alerte du Mod Maker, réduction des textures), pas de tas.

## 1. Comment la mémoire du jeu est découpée (rappel, mesuré)

- 512 Mo physiques = 131 072 pages de 4 Ko. Au démarrage, le jeu prend presque tout en grands blocs (sondes de 255 Mo,
  puis 1 Mo de moins à chaque refus). Il cartographie deux régions (environ 184 et 278 Mo, `sub_821ABC28`).
- Dans la première, `sub_8269F140` / `sub_8269F680` font 45 tas à taille fixe d'après la table **0x83073260**
  ({tas, Ko}) : environ 153 Mo. **Le tas 54 prend le reste** de la région (31 Mo sans agrandissement).
- Nos crochets : `wwe12_heap_probe` (journal d'un refus de `sub_827D2548` / `sub_827D3600`), `wwe12_heap_watermark` (le
  remplissage de chaque tas), `wwe12_heap_grow` (Ko ajoutés aux tas de la table avant leur création).
- Dans un journal ordinaire (3 superstars ajoutées) : « 64K pages 5196 of 8192 free » après les tas, et à la fin les
  sondes du jeu tombent à 7 pages libres. Les 512 Mo sont donc vraiment pleins dans un match. **PROUVÉ** (37 journaux
  récents).

## 2. Pourquoi les tas 12 et 15 avaient été agrandis

- 2026-11-04, test avec 50 superstars ajoutées : le tas 15 a refusé 148 octets au chargement du match (plantage), après
  des refus de gros blocs dans le tas 12. Avec +16 Mo / +4 Mo, le match a chargé.
- 2026-11-05 : on voit que ces 20 Mo sont pris au tas 54. On applique alors l'agrandissement seulement à partir de 25
  superstars, en pensant que les joueurs n'iraient pas si loin. C'est ce seuil que les joueurs touchent aujourd'hui.
- Le tas 12 est aussi celui des arènes ajoutées (12,5 Mo par arène, `docs/mod_maker_limites.md`). Il contient donc
  sans doute des données lues par le GPU (modèles, textures d'arène). Le tas 15 sert à de petits blocs (148 octets) :
  *PROBABLE* que seul le processeur le lise.

## 3. Plan en phases

**Phase 0 : confirmer (aucune compile).** Dans un journal de joueur qui plante avec 25 superstars ou plus, chercher :
- `[heaps] 25 added superstar(s): the heaps grown` (ou un nombre plus grand) ;
- `[heaps] heap 12: … KB -> … KB` ;
- `[heaps] sub_827D2548 failed: … heap 54` (ou `sub_827D3600`).

Ou bien : un joueur qui plante lance le jeu avec `--wwe12_heap_grow_from=1000` (aucun agrandissement). Si l'Univers et
le match passent, c'est confirmé.

**Phase 1 : correction rapide, risque faible (1 séance).**
- Agrandir selon le besoin, pas en bloc : le tas 15 (+4 Mo) dès 25 superstars, le tas 12 (+16 Mo) seulement à partir de
  45. Ou mieux : rendre au tas 54 au moins ses 31 Mo, en prenant la place ailleurs (phase 2).
- Plus un message clair au lieu d'un chargement infini : quand `wwe12_heap_probe` voit un refus, le journal le dit déjà.
  Un avertissement à l'écran serait une étape à part.
- À valider par l'utilisateur : 25, puis 40 superstars ajoutées (copies), Univers (un show entier), un match, retour au
  menu, un second match.

**Phase 2 : la vraie « limite enlevée » (3 à 5 séances, risque moyen, derrière une option coupée par défaut).**
1. Prouver dans le code que le tas 15 (puis d'autres petits tas) n'est jamais lu par le GPU : pas d'adresse de ce tas dans
   les commandes graphiques ni dans les textures ou sommets (lecture du code généré, comme pour la 2.0).
2. Dans notre crochet de `sub_8269F140`, créer ce tas dans la mémoire virtuelle du SDK (0x40000000+, pages de 64 Ko) au
   lieu de la région physique. La place libérée revient au tas 54 et aux textures.
3. Gain : 4 à plusieurs dizaines de Mo selon les tas déplacés, jusqu'à environ 1 Go pour les données du processeur.
4. Le tas 12 (arènes) ne bouge **pas** tant qu'on ne prouve pas qu'il est sans données GPU.

**Phase 3 (pour l'issue #96, session Mods).** Le Mod Maker avertit quand une tenue dépasse la taille des textures du jeu
et propose de les réduire, comme pour les arènes.

## 4. Risques

- Phase 1 : un tas 12 trop petit entre 25 et 44 superstars → refus de gros blocs (le jeu y a survécu à 50). Facile à
  défaire (`--wwe12_heap_grow_from`).
- Phase 2 : un tas déplacé en mémoire virtuelle qui contient quand même une donnée lue par le GPU → texture fausse ou
  plantage, parfois loin de la cause. D'où la preuve dans le code d'abord, un tas à la fois, derrière une option.
- Aucune phase ne touche à la carte des 512 Mo physiques, au masque 29 bits ni au rendu.

## 5. Ce qu'un test de l'utilisateur devrait valider

1. Phase 0 : avec 25 superstars ajoutées ou plus, `--wwe12_heap_grow_from=1000` → l'Univers et un match passent-ils ?
2. Phase 1 : 25 puis 40 superstars → Univers (un show), match, retour au menu, second match, sans plantage. Le journal
   ne montre aucun refus `[heaps] … failed` pour le tas 54.
3. Phase 2 : la même série, plus une arène ajoutée et une tenue lourde, avec l'option ON, puis OFF pour comparer.

## 6. Phase 1 codée (2026-12-11, GO de la Main)

- `wwe12_heap_grow` prend un seuil par tas : `"tas:Ko@à_partir_de"`. Nouvelle valeur par défaut
  `"12:16384@45,15:4096@25"` : le tas 15 grandit de 4 Mo dès 25 superstars ajoutées, le tas 12 de 16 Mo dès 45
  seulement. Le tas 54 garde donc 27 Mo de 25 à 44 superstars (au lieu de 11 Mo).
- Une entrée sans `@` suit `wwe12_heap_grow_from` (25), comme avant. L'ancienne valeur par défaut `"12:16384,15:4096"`,
  restée dans le `wwe12.toml` des joueurs (le programme de mise à jour le garde), est lue comme la nouvelle.
- `wwe12_heap_added_test=N` (test seulement, pas de clé toml) : compte N superstars ajoutées pour ce choix, sans en
  installer. Utile pour voir les tailles ; la charge mémoire réelle, elle, demande de vraies copies.
- Journal : `[heaps] N added superstar(s): grown by "…" where reached`, puis par tas `heap 15: … KB -> … KB` ou
  `kept as the game has it (grown from 45 …)`, et `[heaps] made:` avec la taille de chaque tas (le 54 compris).
- Pour retrouver l'ancien comportement : `--wwe12_heap_grow="12:16384@25,15:4096@25"`.

## 7. Phase 2 en détail (plan seulement, pas de code sans l'accord de la Main)

**Idée.** Les tas du jeu sont des tranches de la région physique (`sub_8269F140`). Un tas que seul le processeur lit
peut vivre ailleurs : dans la mémoire virtuelle du SDK (0x40000000-0x7EFFFFFF, environ 1 Go, en dehors des 512 Mo). Sa
place dans la région physique revient alors au tas 54 (fait en dernier avec ce qui reste) : plus de place pour
l'Univers et les menus, et indirectement pour le reste.

**Étapes.**
1. **Inventaire (lecture + journal, sans changer le jeu).** Pour chaque tas : sa taille, son remplissage maximal
   (`wwe12_heap_watermark`) et qui y alloue. On journalise une fois par appelant de `sub_827D2548` / `sub_827D3600`, avec
   le tas courant (`sub_827D1F18`). On en déduit ce que contient chaque tas (personnages, mouvements, IA, textes,
   modèles…).
2. **Preuve « jamais lu par le GPU », tas par tas, en deux temps :**
   - lecture du code : les appelants de ce tas ne donnent pas leurs blocs aux fonctions qui créent textures, sommets
     ou index (création de ressources D3D invitées, fetch constants), et ils n'en font pas de copie physique ;
   - sonde à l'exécution (option OFF) : dans notre rendu (`port/src/reblue`), à chaque texture ou tampon de sommets lu
     par le GPU, on vérifie que son adresse physique ne tombe pas dans la plage du tas candidat. On fait une longue
     session : match, Univers, Créer une superstar, entrées, menus. Zéro occurrence exigée.
3. **Déplacement, derrière une option OFF** (`wwe12_heap_virtual = "15"`, puis d'autres numéros) :
   - avant la création des tas (notre crochet `BeforeHeaps`), mettre la taille de ce tas à presque rien dans la table
     0x83073260 : sa place physique va au tas 54 ;
   - après la création (crochet de `sub_8269F140`), allouer la vraie taille en mémoire virtuelle invitée
     (`MmAllocateVirtual`/`NtAllocateVirtualMemory` du SDK, adresses 0x40000000+) ;
   - réécrire le descripteur du tas ({début, fin, premier libre…}, 36 octets dans [0x83232A90]) pour qu'il pointe là.
     Il faut lire `sub_8269F140` pour connaître tous les champs du descripteur et les remettre à l'état « vide ».
4. **Test long** avec l'option ON puis OFF (comparaison des journaux `[heaps]`).

**Candidats probables** (à prouver) : le tas 15 (petits blocs de 148 octets), les tas des mouvements, de l'IA, des
textes et des tables de match. **Pas candidats** sans preuve : le tas 12 (arènes : modèles et textures) et tout tas de
modèles ou de textures.

**Risques.**
- Un tas déplacé qui contient malgré tout une donnée lue par le GPU : texture ou modèle faux, ou plantage, parfois loin
  de la cause. Parade : la sonde de l'étape 2, un seul tas à la fois, l'option OFF par défaut.
- Un code du jeu qui calcule une adresse physique (masque 0x1FFFFFFF) sur un bloc de ce tas : il tomberait ailleurs. À
  chercher dans les appelants (le masque est visible dans le code généré).
- Un descripteur de tas mal remis : plantage au premier bloc demandé, donc vu tout de suite au démarrage.
- La sauvegarde n'est pas touchée : les tas ne vont pas sur le disque.

**Coût.** Étape 1 : 1 séance. Étape 2 : 1 à 2 séances par tas (lecture + sonde). Étape 3 : 1 séance pour le mécanisme,
puis quelques minutes par tas prouvé. **Gain** : de quelques Mo (tas 15 seul) à plusieurs dizaines de Mo rendus au tas 54
et aux textures, selon les tas prouvés.

## 8. Demande de Jay (MMC) : corps et cheveux jusqu'à 8 Mo par catcheur (étude, 2026-12-13, lecture seule)

Contexte (Discord, relayé par la Main) : outil de conversion des catcheurs 2K22-2K26. Aujourd'hui, environ 1,08 Mo de
corps et 2,3 Mo de cheveux passent ; 2,55 Mo de cheveux plantent à l'écran de choix. Ses meilleurs réglages ajoutent
environ 20 Mo : tas 18-23 et 30-35 à +1 Mo, tas 24-26 à +2,5 Mo. Au-delà, le jeu plante au démarrage. Un corps de plus
de ~1,08 Mo échoue quel que soit le réglage (« BaseHeap::Alloc failed to find contiguous range »).

**1. Le plafond de ~20 Mo au démarrage : pas une limite à nous.** **PROUVÉ** (`wwe12_heap_probe.cpp`, `BeforeHeaps`)
- Notre `wwe12_heap_grow` ajoute seulement des Ko dans la table 0x83073260 ; le code ne fixe aucun maximum.
- Mais les 45 tas fixes sont taillés dans une région physique de taille fixe (~184 Mo). Le **tas 54** prend ce qui
  reste : 31 Mo. Tout Mo ajouté à un tas est retiré au tas 54.
- 12 x 1 Mo + 3 x 2,5 Mo = 19,5 Mo, donc il reste ~11 Mo au tas 54. Le démarrage et les menus en ont besoin (la note du
  2026-11-05 montre des refus dès 11 Mo). Au-delà, plantage au démarrage.
- On ne peut donc que déplacer de la place entre les tas, pas en créer : le total est fixé par les 512 Mo physiques,
  presque pleins dans un match (7 pages libres à la fin des sondes).

**2. L'échec du corps au-delà de ~1,08 Mo : pas un tas du jeu.**
- Le message vient du SDK (`recomp/rexglue-sdk/src/system/xmemory.cpp`, `BaseHeap::Alloc`) : une demande de pages au
  « noyau » qui ne trouve pas de suite de pages libres. Un tas plein du jeu ne donne pas ce message, mais
  `[heaps] sub_827D2548 failed`. Agrandir des tas n'y peut donc rien, et l'agrandissement retire même de la place au
  pool.
- *PROBABLE* : le corps (sommets, index, peut-être ses textures) est lu par le GPU. Il va dans de la mémoire physique
  demandée à part, et ~1 Mo de suite libre, c'est ce qui reste dans les 512 Mo à ce moment-là.
- À prouver avec un journal du catcheur de test de Jay : la pile de l'appel qui échoue. On peut l'ajouter au crochet
  existant, option OFF, sans changer le jeu.
- Le scinder ou le placer ailleurs : non pour une donnée GPU (un tampon de sommets doit être d'un seul tenant, en
  mémoire physique). Le faire échouer proprement : oui (message clair au lieu d'un plantage). C'est une petite séance
  une fois la pile connue.

**3. Estimation réaliste.**
- **8 Mo de corps + 8 Mo de cheveux par catcheur : hors de portée.** À 6 catcheurs, c'est jusqu'à ~96 Mo de mémoire GPU
  en plus, dans des 512 Mo déjà pleins.
- **Phase 1 (1 séance, sans risque)** : rien à gagner en place totale. On peut :
  - mieux répartir pour un usage précis : les réglages de Jay le font déjà, à la main ;
  - mettre un message clair au lieu d'un plantage ;
  - dans le Mod Maker et pour son outil, une alerte au-delà de ~1 Mo de corps et ~2,3 Mo de cheveux. Dans son outil,
    le plus efficace est de réduire les textures et le nombre de triangles, souvent la plus grosse part.
- **Phase 2 (section 7 : 3 à 5 séances, puis 1 à 2 par tas)** : déplacer en mémoire virtuelle les tas que seul le
  processeur lit. On récupère quelques Mo à quelques dizaines de Mo dans les 512 Mo, rendus au tas 54 et au pool. De
  quoi permettre plutôt **2 à 3 Mo** par corps ou cheveux pour les catcheurs du match, pas 8. Le chiffre exact dépend
  des tas prouvés.
- **Au-delà** : seule une mémoire physique plus grande que 512 Mo le permettrait. Masque 29 bits dans ~500 endroits
  (section 3) : plusieurs semaines, risque très élevé, non recommandé.
- **Ce qu'on peut faire du catcheur de test de Jay** : utile pour la pile de l'échec et pour mesurer la phase 2. Il
  reste chez nous (données d'un jeu 2K : jamais sur GitHub ni dans un zip).
