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

### 8 bis. Ce qu'ont fait Jarrod (WWE 2K14) et Kaiko (SvR 2011) (2026-12-13, lecture seule)

**Jarrod a bien enlevé la limite de 512 Mo** (v0.5.0, `Desktop\WWE 2K14\CHANGELOG.md` l. 392-400 ; code public BSD-3,
`github.com/Jarrodfeng/wwe2k14-recomp`, lu via `gh api`, copie de lecture dans le dossier temporaire). Il ne grandit pas
la mémoire physique : il fait notre phase 2, en entier.
- **Le bloc des tas du jeu passe en mémoire virtuelle** (`src/mem_unbound.h`, `Boot`, crochet de `sub_8225F0F0` ; le plan
  est dans `src/mem_unbound_core.h`). Le bloc fait 0x0BD00000 = 189 Mo : ce sont les tas 0-55 « CYMem », le même découpage
  que nos tas 0-54 (~184 Mo). Il est pris dans le tas à pages de 64 Ko du SDK, à 0x40000000+.
  - Sa preuve que ce bloc est CPU seulement : toutes les données GPU (textures, sommets, index, shaders, ring) sont
    allouées par la bibliothèque D3D avec le bit physique (bit 31 des attributs), que `sub_8225FB30` envoie aux
    « fenêtres » physiques (`sub_8225F650`). Sans ce bit, elles vont aux tas.
- **La mémoire GPU passe de 260 à 480 Mo** : la place rendue par le bloc va au « pool 1 », les fenêtres GPU.
- **Une fenêtre GPU pleine** est redemandée sur tout le pool (`src/gpu_window_overflow.h`, crochet de `sub_8225F650`).
  C'est le cas du corps de Jay : son « BaseHeap::Alloc failed to find contiguous range ».
- **Un tas plein** est redemandé dans des tas de débordement 56-63, en mémoire virtuelle (`src/cpu_heap_overflow.h`,
  crochets de `sub_82C2F718`, `sub_82C2D8C0`, des re-découpes `sub_82C2EA70` / `sub_82C2F000`).
- Exceptions gardées à la taille du jeu (son `Exempt`) : le tas 2 (listes de commandes du rendu), le tas 13 (cache du
  chargeur de fichiers), le tas 43 et les fenêtres 22-33 / 54 (composition des tenues).
- Option `--wwe2k14_mem_unbound` (ON chez lui, OFF = disposition de la console).
- Limites qui restent :
  - 65 535 sommets par maille (le format du jeu : couper les cheveux en plusieurs mailles) ;
  - ~480 Mo de données GPU.
- Vu en jeu chez lui : un match à 6, Créer une superstar, une entrée, même avec une mémoire volontairement serrée.

**Kaiko n'enlève pas la limite** (`github.com/KaikoClanworth1/wwe-svr2011-pc`, `port/src/model_mem.cpp`, MIT). Il rend
les échecs propres :
- un bloc dont la fenêtre physique est pleine est replacé ailleurs dans la mémoire physique (`sub_8215A380`) ;
- les fenêtres du tas de blocs du match sont tenues libres ;
- le cache du chargeur de fichiers ne tourne plus en boucle ;
- après 90 s de chargement sans rien, message « out of game memory ».
Ses gros catcheurs passent parce qu'ils restent dans les 512 Mo (73 Mo libres dans son exemple), pas parce que la limite
est partie.

**Est-ce que la méthode de Jarrod s'applique à WWE '12 ?** *Très probablement oui, c'est le même moteur Yuke's* :
- même « CYMem » (tas 0-54 / 55, table de tailles, descripteurs de 36 octets) ;
- même partage : un bloc de tas (~184 Mo) et une région GPU (~278 Mo), comme ses 189 + 260 Mo ;
- même façon d'allouer les données D3D avec le bit physique.

Pour WWE '12, il reste à trouver les fonctions qui correspondent :
- la configuration mémoire (son `sub_8225F0F0`) : chez nous, autour de `sub_821ABC28`, qui cartographie les deux
  régions ;
- le découpage des tas (`sub_827FE8A8`) : chez nous `sub_8269F140` / `sub_8269F680` ;
- l'allocation GPU par fenêtres (son `sub_8225FB30` / `sub_8225F650`) ;
- l'allocateur des tas (son `sub_82C2F718`) : chez nous `sub_827D2548` / `sub_827D3600`, tas courant `sub_827D1F18`.

Ensuite :
- vérifier dans notre code que rien ne lit un bloc de tas par adresse physique : notre rendu, les read-backs, la
  « cuisson » des tenues et nos propres crochets qui supposent une adresse de tas sous 0x40000000 ;
- puis reprendre son code, BSD-3, avec crédit (THIRD_PARTY.md, docs, notes de version).

**Ce que ça change pour la demande de Jay** :
- avec le bloc des tas hors des 512 Mo, la mémoire GPU passerait d'environ 278 à environ 460 Mo ;
- les tas débordent au lieu de planter, et une fenêtre GPU pleine se replie sur tout le pool ;
- **8 Mo de corps et 8 Mo de cheveux deviennent plausibles** pour les catcheurs d'un match, dans les ~460 Mo, avec la
  limite de 65 535 sommets par maille. L'estimation du § 8 (« 2 à 3 Mo ») est donc trop prudente ;
- cela règle aussi le plafond des 25+ superstars ajoutées et les gros mods d'arènes.

**Coût (révisé)** :
- 1 à 2 séances pour trouver nos fonctions et vérifier les adresses physiques (lecture + journal) ;
- 2 à 3 séances pour porter les trois morceaux (bloc virtuel, débordement des fenêtres GPU, puis débordement des
  tas), derrière une option OFF ;
- 2 séances de tests : 6 catcheurs, Univers, Créer une superstar, entrées, gros catcheur de Jay, arènes ajoutées ;
- total environ 5 à 7 séances. Risque moyen, mais la méthode est prouvée sur un jeu jumeau. Le piège principal : une
  donnée GPU allouée sans le bit physique, à chercher dans notre code avant de déplacer le bloc.

## 9. Mémoire façon Jarrod dans WWE '12 : séance 1 de recherche (2026-12-13, GO de l'utilisateur, lecture seule)

Les équivalents dans notre code (code généré `port/generated/default`), face aux fonctions de 2K14 :

| Rôle | WWE 2K14 (Jarrod) | WWE '12 (nous) |
|---|---|---|
| Configuration mémoire de démarrage (pose le bloc des tas sous la zone GPU) | `sub_8225F0F0`, config +24 zone GPU 0x10400000, +28 bloc 0x0BD00000 | **`sub_821ABC28`** (r3 config, r4 sortie {+0 adresse, +4 taille du bloc}). Config sur la pile de `sub_8269F140` : **+20 zone GPU 0x10A20000 (266 Mo)**, **+24 bloc 0x0B800000 (184 Mo)**, haut de la zone 0x1FC00000. Elle réserve la zone, cherche le bloc juste en dessous (64 Ko de moins à chaque refus : les « sondes » des journaux), puis libère la réserve. |
| Découpe des tas du bloc | `sub_82C2E2F8` (table de paires) | appelée par **`sub_8269F140`** juste après (`sub_827D2978`), table {tas, Ko} 0x83073260 (déjà crochetée : `BeforeHeaps`) |
| Allocation « XMemAlloc » qui trie selon le bit physique | `sub_8225FB30` (bit 31 → fenêtres GPU) | **`sub_821AC5E8`** (r3 taille, r4 attributs ; octet 1 = l'allocateur, 135 = la bibliothèque D3D) → **`sub_821AE240`** teste le bit 31 (`rlwinm. r11,r4,0,0,0`) |
| Fenêtre GPU du tas courant | `sub_8225F650` | **`sub_821AC190`** : tas courant `sub_827D1F18`, fenêtres de 60 octets à 0x83111864, allocation par plage `sub_821AE1B0`, puis contrôle « adresse & 0x1FFFFFFF ≥ début de fenêtre » |
| Allocation physique par plage / libération | `sub_822616C0` / `sub_82261738` | `sub_821AE1B0` (MmAllocatePhysicalMemoryEx) / `sub_821AE228` |

**Même moteur, même disposition** : un bloc de tas posé sous une zone GPU qui finit à 0x1FC00000, 266 Mo de zone GPU contre
260 dans 2K14, 184 Mo de bloc contre 189, et un XMemAlloc qui trie selon le bit 31. La méthode de Jarrod se transpose donc
presque ligne pour ligne.

**Plan de code (séances 2-3, option `wwe12_mem_unbound`, OFF par défaut, sans clé toml)**, en reprenant
`src/mem_unbound.h` / `mem_unbound_core.h` de Jarrod (BSD-3, son en-tête gardé, crédit dans THIRD_PARTY.md) :
1. Crochet de `sub_821ABC28` :
   - avant l'original : config +24 (bloc) = 64 Ko, que le jeu « réserve » sans s'en servir, et config +20 (zone GPU)
     agrandie vers le bas, jusqu'au-dessus du bloc de rendu du SDK (même calcul que son `kPoolFloor`) ;
   - après l'original : un bloc de 184 Mo pris dans le tas virtuel à pages de 64 Ko (0x40000000+), son adresse et sa
     taille écrites dans la sortie (r4 +0 / +4) avant que `sub_8269F140` découpe les tas.
2. Débordement des fenêtres GPU (son `gpu_window_overflow`) : crochet de `sub_821AC190`. Un 0 est redemandé sur toute la
   zone GPU. Ça règle le corps de Jay (« contiguous range ») et les fenêtres de sommets trop petites.
3. Plus tard, si besoin : débordement des tas (son `cpu_heap_overflow`, tas de secours en mémoire virtuelle) pour les
   tas pleins, au lieu d'agrandir à la main (`wwe12_heap_grow`).

**À vérifier en séance 2, avant d'activer** :
- nos propres crochets qui supposent qu'un bloc de tas est sous 0x40000000 ou dans 0xA0000000+ (heap_probe et ses
  journaux, arena_pages, copies de tenues) ;
- tout code du jeu qui donnerait l'adresse physique d'un bloc de tas au GPU ou au son (XMA). Chez Jarrod, le moteur
  jumeau tourne avec le bloc en virtuel (6 catcheurs, entrées, créations), donc c'est peu probable.

**Le corps de Jay** : dans 2K14, la catcheur de la place s du match charge ses données de modèle dans le tas 22 + s (1088 Ko)
et ses sommets dans la fenêtre GPU 34 + s (864 Ko). Ses 1088 Ko sont exactement les ~1,08 Mo de corps que voit Jay. Chez
nous, ses tas 18-23 / 30-35 / 24-26 sont la même idée. Avec le bloc en virtuel, ces tas pourront grandir sans retirer de
place au reste, et la zone GPU, ~266 → ~440 Mo, nourrira les fenêtres de sommets.

**Plus de 6 catcheurs par match (question de l'utilisateur)** : la mémoire libérée aide (place pour 7-10 modèles), mais
ne suffit pas. Ce qui bloque encore :
- les 6 places du moteur (règles RUL à 6 places, tableaux par place, tas et fenêtres par place 22-27 / 34-39 chez 2K14) ;
- l'écran de choix à 6 cases (table 0x82025030) ;
- l'étude en pause `docs/etude_plus_de_6_catcheurs.md`.
C'est un projet à part, mais il devient possible côté mémoire.

## 10. Mémoire façon Jarrod : codée et testée (2026-12-13, séances 2-3)

Code : `port/src/native/wwe12_mem_unbound.cpp`, option `wwe12_mem_unbound` (OFF par défaut, sans clé toml). Code de
Jarrod repris (BSD-3, notice complète dans THIRD_PARTY.md).

**Ce que fait l'option**
- Le bloc des tas du jeu (184 Mo + `wwe12_mem_unbound_extra_mb`, 64 par défaut, pour le tas 54) va en mémoire
  virtuelle 0x40000000+ (crochet de `sub_821ABC28`).
- Les fenêtres graphiques restent découpées exactement comme sans l'option (les 266 Mo du jeu, en haut).
- Une fenêtre pleine prend sa place dans la plage de **repli** (crochet de `sub_821AC190`) : les 184 Mo de l'ancien
  bloc des tas, qu'aucune fenêtre ne couvre.
- Journal : ligne `[memunbound]` au démarrage, mémoire physique libre toutes les 10 s, chaque fenêtre qui déborde et
  où atterrit son bloc.

**Leçon (déformations)** : la première version découpait les fenêtres dans toute la zone agrandie et servait le repli
dans toute cette zone. Ses blocs tombaient donc dans la plage d'autres fenêtres. Avec le repli forcé, les catcheurs
ajoutés étaient déformés (lames et pointes). Avec le repli dans sa propre plage, le même test est normal. La cause
exacte (quelle fenêtre suppose sa plage à elle seule) n'est pas prouvée. La construction l'évite.

**Tests de l'utilisateur (Vulkan, Documents\wwe12_test)**

| Test | Résultat |
|---|---|
| Menu + match à 6, option ON | normal ; 450 Mo libres de mémoire graphique |
| 30 copies de catcheur, match à 6 avec 3 copies | normal ; 376 Mo libres au plus bas, repli jamais utilisé |
| 46 copies, tas des modèles (18-23, 30-35) et des cheveux (24-26) à +8 Mo chacun (+120 Mo ; avant l'option, +20 Mo plantait au démarrage) | normal (le 1er essai avait planté : tas 15 plein, faute du lanceur qui écrasait le réglage par défaut 12/15) |
| Le même avec toute allocation graphique ≥ 256 Ko forcée dans le repli (simule un corps trop gros) | déformé avec la 1re version, **normal** avec le repli dans sa propre plage |

Les 446 refus « contiguous range » au démarrage sont identiques avec l'option OFF : le jeu sonde la plus grande taille
libre. C'est normal.

**Coût en RAM du PC** : le SDK réserve déjà les 512 Mo physiques au démarrage (`xmemory.cpp` l. 221). L'option ajoute
248 Mo de mémoire virtuelle, que Windows remplit à l'usage. Au pire ~+250 Mo, en pratique proche d'avant. Non mesuré.

**ON par défaut sur PC (2026-12-13)**, après les derniers tests de l'utilisateur :
- Univers sous Vulkan : avancer d'un show, sauver, quitter, recharger : « oui nickel » ;
- D3D12 et D3D11 : menu + match, aucune violation dans les journaux.

Android et Apple restent OFF (`#if` dans le fichier) jusqu'à leur propre test.

Risques restants :
- la cause exacte des déformations de la 1re version n'est pas prouvée (la construction l'évite) ;
- un corps réel trop gros (Jay) n'a pas encore été chargé : seule la simulation forcée l'a été ;
- la RAM réelle n'est pas mesurée sur une machine à 8 Go ;
- le repli n'a que 184 Mo : au-delà, refus propre dans le journal, puis comportement du jeu d'origine.
- Jay pourra alors agrandir les tas 18-26 / 30-35 (`wwe12_heap_grow`) bien au-delà de 20 Mo en tout, et un corps trop
  gros pour sa fenêtre passera par le repli. Son catcheur de test reste la vraie preuve.

**Catcheur de test de Jay « BRIE BIG TEST » (2026-12-13, Vulkan) : réussi.**
- Le fichier : EPK8 de 2 tenues EMD (00010102 / 00010104) ; décompressés, corps 3,62 Mo, cheveux 5,02 Mo, carte
  normale 3,76 Mo, couleur 1,40 Mo. C'est bien au-delà des limites d'avant (corps ~1,08 Mo, cheveux ~2,3 Mo).
- Installé en mod privé dans le dossier de dev (base Brie Bella n° 64), tas des modèles et cheveux à +8 Mo.
- Écran de choix, match, entrée Royal Rumble : modèle complet, cheveux, tenue, visage. Aucun plantage, 418-425 Mo libres.
- Le repli a servi pour son vrai modèle : 27 fois (3,7 Mo), fenêtres 30 (écran de choix) et 18 (sa place en
  match), avec les mêmes attributs que le jeu (B2800000), sans déformation.
- Quelques bords irréguliers sur le liseré du haut et à la taille du pantalon, et des cheveux en mèches fines. Un
  défaut de mémoire (bloc mal servi) donne des lames et des pointes sur tout le modèle (la 1re version), pas des
  bords de texture. Ces détails viennent très probablement du modèle converti (transparence des bords, maillage).
  À confirmer par Jay sur sa propre installation.
- Deux pièges réglés en chemin :
  - le bloc des tas doit grandir avec `wwe12_heap_grow` (+136 Mo de tas dans 248 Mo plantait au démarrage). Le
    bloc se taille maintenant tout seul : db4c6ea ;
  - un pack maison qui garde des catcheurs dont le mod a disparu n'accepte pas de nouveau catcheur. Le pack de test
    a été mis de côté dans `Documents\wwe12_test\SaveBackups\pack_avant_test_jay_2026-12-13`.

**Tas 54 (Univers, menus, images, tampon de sauvegarde) : la question de Jay (2026-12-14).** Sans l'option, chaque Ko
ajouté par `wwe12_heap_grow` est pris au tas 54 (31,6 Mo → ~11 Mo avec ~20 Mo de tas agrandis). Effets vus par Jay :
logos du calendrier perdus, plantage au changement de champions (713 592 octets refusés dans le tas 54), ~10 arènes au
plus. `54:2048` n'y fait rien : le tas 54 n'est pas dans la table, il prend le reste du bloc.

Tailles mesurées (ligne `[heaps] heap 54: … of its N KB`) :

| Cas | Tas 54 |
|---|---|
| Option OFF, 3 catcheurs ajoutés (test_catcheurs.log) | 31 626 Ko (30,9 Mo) |
| Option ON (avant db4c6ea), 49 ajoutés, réglage par défaut (+20 Mo de tas) | 76 682 Ko (74,9 Mo) |
| Option ON (db4c6ea), réglages de Jay (+136 Mo de tas) | 98 314 Ko (96,0 Mo) |
| Option ON, marge de 256 Mo (test gros catcheurs) | 170 890 Ko (166,9 Mo) |

Avec l'option, depuis db4c6ea, le bloc est taillé sur les tas agrandis + 32 Mo + la marge (64 Mo) : **le tas 54 ne
descend jamais sous ~96 Mo**, quels que soient les réglages et le nombre de catcheurs ajoutés (3 fois le jeu d'origine).
Le plantage de 713 592 octets vient d'un tas 54 de ~11 Mo ; il n'est pas reproduit ici (test Univers à faire). Sans
l'option (Android, Apple), rien ne change : le tas 54 rétrécit toujours avec `wwe12_heap_grow`.

**Plus de 6 catcheurs par match** : côté mémoire, la place existe maintenant (~375 Mo libres en match, plus 184 Mo de
repli). Ce qui bloque encore : les 6 places du moteur (règles, tableaux, tas et fenêtres par place) et l'écran de
choix à 6 cases. C'est un projet à part (`docs/etude_plus_de_6_catcheurs.md`).
