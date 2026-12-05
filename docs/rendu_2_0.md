# Rendu 2.0 : un rendu vraiment natif (branche `2.0-natif`)

Conversation Rendu, commencé le 2026-11-19 à la demande de Main (l'utilisateur veut travailler la 2.0 maintenant).
Base : `docs/etude_jarrod_v040.md` et `docs/couches.md`. Travail sur la branche `2.0-natif` (créée depuis `main` à
f83429f), dans le dossier à part `Documents\WWE12-PC\wwe12-pc-2.0` (worktree git) : le dossier partagé reste sur `main`
pour les autres conversations.

## Régénération du code (conversation « 2.0 Régénération », depuis le 2026-11-20)

Décision de l'utilisateur (2026-11-19) : la 2.0 commence par la régénération (`docs/regeneration_1_3.md`). Paliers
dans l'ordre : (1) `cr` / `ctr` / `xer` / `reserved_as_local` ; (2) `non_argument_as_local` ; (3)
`non_volatile_as_local` ; (4) sans `volatile` ; (5) sans test d'adresse. Mesures « avant » : celles du 2026-11-19
plus haut (iGPU, entrées 31 i/s, match 60 i/s, fil de rendu 3,7-3,8 ms, jeu entier 13-14 ms de CPU par image).

**Retour en arrière** : le code généré d'avant est copié dans `Documents\WWE12-PC\sauvegarde_generated_2_0_palier0`
(268 Mo, hors dépôt). Revenir = retirer les lignes `*_as_local` de `port/wwe12_config.toml`, remettre cette copie dans
`port/generated` du worktree, recompiler. Aucun réglage dans le jeu ne peut défaire une régénération.

### Contrôles avant régénération (2026-11-20, lecture du générateur et de nos crochets)

1. **`ctx.lr` avant chaque appel : OK.** Le générateur (`src/codegen/builders/control_flow.cpp`, `build_bl`,
   `build_bctrl`, `build_blrl`, appels conditionnels) écrit `ctx.lr = 0x…;` avant chaque appel tant que `skip_lr`
   n'est pas mis (il ne l'est pas). `lr` n'est jamais une variable locale, quel que soit le réglage.
2. **Registres rendus locaux par chaque palier** (`builders/context.cpp`) :
   - palier 1 : `cr0`-`cr7`, `ctr`, `xer`, `reserved` ;
   - palier 2 : `r0`, `r2`, `r11`, `r12`, `f0`, `v32`-`v63` ;
   - palier 3 : `r14`-`r31`, `f14`-`f31`, `v14`-`v31` et `v64`-`v127` (et les appels `__savegprlr` / `__restgprlr`
     disparaissent).
   - `r3`-`r10`, `f1`-`f13`, `r1` restent toujours dans `ctx`.
3. **Nos crochets (port/src) et les registres des paliers 1-2 : aucun ne les lit.** Recherche de `ctx.r0/r2/r11/r12/f0/
   cr*/ctr/xer/reserved` : zéro résultat. Le SDK ne les lit que pour copier le contexte d'un fil (débogage).
4. **Palier 2, piège trouvé** : les petites fonctions `__savegprlr_N` / `__restgprlr_N` passent l'adresse de retour par
   `r12`. Avec `non_argument_as_local`, leur `r12` est une variable locale (zéro) : la case « adresse de retour » de la
   pile reçoit 0, et après `__restgprlr`, `ctx.lr` vaut 0 jusqu'au prochain appel. Le retour des fonctions n'en dépend
   pas (c'est un `return` C++). Ce qui pourrait en dépendre :
   - un crochet qui lit `ctx.lr` **après** l'original : seulement des journaux de sondes (`sub_8224B008` finisher,
     `sub_826E11E0` / `sub_826E1230` NXT, `sub_822769C8` réglages TU), aucun comportement de joueur ;
   - un crochet qui lit `ctx.lr` à l'entrée, atteint par un saut de fin (`b`) depuis une fonction qui sauve ses
     registres par `__savegprlr` : **aucun cas** (script sur tout le code généré : 68 crochets lisent `ctx.lr`,
     8 sont atteints par un saut de fin, jamais depuis une telle fonction).
5. **Palier 3 : 4 crochets lisent un registre non volatile de l'appelant à l'entrée**, ils liraient une valeur
   périmée (le registre de l'appelant serait une variable locale chez lui) :
   - `wwe12_jukebox.cpp` `sub_821D6368` (`r31` = l'écran) : **comportement du joueur** (musique du menu sur le thème) ;
   - `wwe12_universe.cpp` `sub_826CC718` (`r28`-`r31` selon 5 appelants : deux mallettes Money in the Bank) :
     **comportement du joueur** ;
   - `wwe12_universe.cpp` `sub_828AC150` (`r31` = le show : arènes ajoutées de l'Univers) : **comportement du joueur** ;
   - `wwe12_title_update.cpp` `sub_822769C8` (`r25` / `r28` / `r31`, `f30`) : sonde coupée par défaut.
   L'étude du 2026-11-10 n'avait vu que la sonde. Avant le palier 3 il faudra réécrire les trois premiers (lire la
   valeur autrement, ou crocheter l'appelant). Marquer les appelants `share_registers` **ne convient pas** : ce
   réglage est fait pour les funclets SEH (l'appelé recopie ses registres dans ceux de l'appelant).

### Palier 1 (2026-11-20)

- Réglages ajoutés dans `port/wwe12_config.toml` ; régénération + compilation release dans le worktree (20/11, exes
  07:57-07:58) : **compile OK**, aucun saut non résolu.
- **C++ produit vérifié** : 301 360 écritures `ctx.lr = 0x…` avant et après (identique) ; plus aucun `ctx.cr*` /
  `ctx.ctr` / `ctx.xer` / `ctx.reserved` dans le code généré (déclarés en locaux, ex. `PPCCRRegister cr6{};`).
- Taille : `wwe12.exe` 100,5 → 89,8 Mo (−10,7 Mo) ; `wwe12_d3d11.exe` 101,4 → 90,9 ; `wwe12_d3d12.exe` 106,4 → 95,6.
- Exes copiés pour comparer le même jour : `Documents\WWE12-PC\exes_2_0_palier0\` (avant) et `…\exes_2_0_palier1\`.
- **Référence palier 0 sur la RTX** (Main, 20/11 07:53, 1080p, une passe) : entrées 31 i/s, jeu entier 17,0 ms/image,
  fil de rendu 5,9 ms ; match 60 i/s, 1 % pire 18,0 ms, 4 images > 20 ms, jeu entier **14,5 ms**/image, fil de rendu
  4,0 ms (`mesure_2_0_rtx_benchmark.txt`).
- Mesure palier 1, essai 1 (Main, 07:58) : **passe ratée, pas à cause du code**. Le parcours de boutons minuté s'est
  décalé avant l'écran d'arène (« arena select opened » absent, match lancé 26 s après le menu au lieu de 43 s) ; les
  appuis suivants sont tombés en match et ont passé les entrées (aucun script 604, seulement la victoire 6139, 8 min
  plus tard). Le contrôle du benchmark ne vérifie que le type de match et le nombre de catcheurs, pas les entrées.
  Essai 2 (08:08, même exe) : arène ouverte, script 604, vidéo d'entrée, scène atteinte : **normal**. À retenir : ne
  compter que les passes où les entrées se sont jouées ; idée pour le benchmark (pas fait) : échouer si l'écran
  d'arène n'a pas été vu.
- **Résultat essai 2** (RTX, 1080p, une passe, `mesure_2_0_rtx_palier1_benchmark.txt`), palier 0 → palier 1 :
  match : jeu entier **14,5 → 12,3 ms** (−15 %), work 11,1 → 10,4, fil de rendu 4,0 → 3,6, 1 % pire 18,0 → 18,2,
  images > 20 ms 4 → 2, 60 i/s ; entrées : jeu entier 17,0 → 16,6 ms (−2 %), fil de rendu 5,9 → 5,7. Prudence :
  une passe chacun, bruit ~1 ms entre passes ; la Main refera 2 passes par palier pour des moyennes.
- 2e passe (palier 1 recompilé, exes 08:24, saine) : match jeu entier 13,2 ms, entrées 16,6 ms. **Moyenne palier 1
  en match : 12,75 ms contre 14,5 (≈ −12 %)**, bruit ~1 ms.
- Comportement vu par le benchmark : même verdict, pas de plantage, entrées jouées. **Pas encore testé en jeu par
  l'utilisateur.**

### Palier 2 (2026-11-20)

- `non_argument_as_local = true` ajouté. Le piège `r12` (point 4 des contrôles) laissé tel quel : aucun comportement
  touché. Effets connus : 3 lignes de sondes affichent « from 00000000 » (`sub_8224B008` finisher,
  `sub_826E11E0` / `sub_826E1230` NXT) ; les sondes de dev qui remontent la pile invitée (`LogChain` d'Univers,
  `au_sol`) et la copie de pile invitée de `crash_trace` perdent des adresses de retour. La pile du PC des traces de
  plantage (RtlVirtualUnwind + `wwe12.map`) n'est pas touchée. Corriger demanderait un patch du générateur.
- **Compile OK** (exes 08:17, aucun saut non résolu). C++ vérifié : plus aucun `ctx.r0/r2/r11/r12/f0`, `ctx.lr = 0x…`
  toujours 301 360 fois ; le `stw r12,-8(r1)` de `__savegprlr` écrit bien le `r12` local (piège attendu).
- Taille : `wwe12.exe` 89,8 → 86,7 Mo (−13,8 Mo depuis le palier 0). Copie : `Documents\WWE12-PC\exes_2_0_palier2\`.
- **ÉCHEC : le jeu gèle au démarrage** (Main, 08:17, `mesure_2_0_rtx_palier2_a_bloque.log`) : tas créés, puis plus
  rien pendant 1 min 30 (vblank invité seul), avant l'initialisation GPU / audio ; pas de plantage.
- **Cause (lecture du code)** : `__savefpr_N` / `__restfpr_N` / `__savevmx_N` / `__restvmx_N` (plus de 2 000 appels)
  reçoivent dans `r12` l'adresse de la zone où ranger `f14`-`f31` / les vecteurs (`stfd f28,-32(r12)`). Avec
  `non_argument_as_local`, leur `r12` est une variable locale à 0 : les flottants s'écrivent près de l'adresse 0 et
  reviennent faux. Script (`livein.py`, code du palier 0) : 66 autres fonctions lisent aussi `r11` / `r12` laissés par
  leur appelant (surtout des petites fonctions du CRT vers `0x82A7xxxx`, une dizaine de `r11`). Le générateur ne
  supporte ce réglage **qu'avec** `non_volatile_as_local`, qui supprime tous les appels `__save*` / `__rest*`.
- **Retour en arrière** : `non_argument_as_local` retiré, palier 1 recompilé dans le worktree.
- **Préparation du palier 3** (script, code du palier 0, sauvegardes de prologue exclues) : 52 fonctions lisent un
  `r14`-`r31` / `f14`-`f31` laissé par leur appelant, presque toutes avec un seul appelant (`0x82A7xxxx`,
  `0x82E0xxxx`…) : ce sont surtout des funclets SEH, que le générateur repère seul (tables de portée,
  `function_graph.cpp`, `setSharesRegisters`) et laisse sur `ctx`. À vérifier sur le C++ du palier 3 : chacune des 52
  doit encore utiliser `ctx.rN`, sinon la marquer `share_registers` dans `wwe12_config.toml`.
- **Les 3 crochets réécrits** (2026-11-20, un commit chacun, worktree) : la valeur de l'appelant est prise par un
  petit crochet « enregistreur » (variable `thread_local`) là où l'appelant l'obtient, au lieu de `ctx.r28`-`r31` :

  | Crochet | Lu avant | Source dans le code du jeu | Enregistreur |
  |---|---|---|---|
  | `sub_828AC150` arènes Univers (lr `826BBE88`) | `r31` de `sub_826BBE30` | retour de `sub_826CCD90` (appel `826BBE58`) | `sub_826CCD90` |
  | `sub_826CC718` MITB, lr `826C0BE8` | `r29` de `sub_826C0910` | retour de `sub_82A35618` (appel `826C0B48`) | `sub_82A35618` |
  | idem, lr `82DEA6B4` | `r30` de `sub_82DEA688` | son `r3` à l'entrée | `sub_82DEA688` |
  | idem, lr `826DB618` | `r28` de `sub_826DB518` (+8) | retour de `sub_826BA5F0` (appel `826DB574`) | `sub_826BA5F0` |
  | idem, lr `826E6278` | `r31` de `sub_826E6238` | retour de `sub_82A31FD0` (appel `826E625C`) | `sub_82A31FD0` |
  | idem, lr `826D7A94` | `r31` de `sub_826D7A40` (+8) | retour de `sub_826BA5F0` (appel `826D7A78`) | `sub_826BA5F0` |
  | `sub_821D6368` jukebox (lr `8261A07C` / `8261B6E0`) | `r31` (l'écran) | `r3` à l'entrée de `sub_8261A020` / `sub_8261B688` | ces deux-là (journal seul) |

  Contrôle `Wwe12RegenCheck` (`wwe12_regen_check.h`) : tant que `ctx` est juste (palier 1), il compare la valeur
  enregistrée à `ctx` : « [regen] <site> ok » une fois par site, ou un avertissement par différence (20 au plus).
  Les sites MITB et arènes ne passent qu'en Univers (deux mallettes, arènes ajoutées) : le benchmark ne les voit
  pas, il faut une semaine d'Univers. Non repris : la sonde `sub_822769C8` (Gameplay, coupée par défaut), qui
  affichera des valeurs fausses au palier 3.
- Compilé (palier 1 + enregistreurs, exes 08:28, copie `exes_2_0_palier1_crochets`). Passe de contrôle (Main) :
  **saine** (entrées jouées, match 60 i/s, jeu entier 13,0 ms, verdict OK) ; aucune ligne `[regen]`, normal : le
  benchmark ne passe ni par l'Univers ni par l'écran de musique. **Preuve en Univers à faire par l'utilisateur**
  (`tools\dev\lancer_test_mallettes.bat` du worktree, 2 mallettes, arène ajoutée, journal `mallettes_test.log`).
- Attention aux comparaisons : `recomp/` est partagé (jonction). Le 2026-11-20 vers 09:30, Rendu a reconstruit le SDK
  (sonde `gpu_wait_probe`, coupée par défaut, `rexglue-sdk-wait-probe.patch`) : seul `rexgpu-xenos.dll` a changé, rien
  dans le générateur (`src/codegen`, `.inja`) ; les compiles du worktree faites ensuite l'incluent, les exes
  `exes_2_0_palier*` d'avant ne l'ont pas. 2e reconstruction le même jour après 14:28 (journal d'E/S `io_log_all`,
  coupé par défaut, `rexglue-sdk-z-io-log-all.patch`) : `rexruntime.dll` change ; les exes du palier 3 (14:28) ne
  l'ont pas, la prochaine compile du worktree l'aura.
- **Preuve en Univers** (utilisateur, 2026-11-20 14:17-14:23, `mallettes_test.log`, exes 08:28, 2 mallettes) : « tout
  marche bien ». 4 sites prouvés `ok`, **aucune différence** (`recorded` : 0) : MITB `sub_82DEA688` r30,
  `sub_826C0910` r29, `sub_826DB518` r28, et le show `sub_826BBE30` r31 (le site des arènes passe à chaque match
  d'Univers, même sans arène ajoutée). Pas vus : MITB `sub_826E6238`, `sub_826D7A40`, et l'écran de musique du jukebox
  (même méthode). Remarque de l'utilisateur, **pas liée à la 2.0** (« encore » : bug déjà connu) : les shows SmackDown
  n'ont souvent que 0 ou 1 match (transmis à la Main pour la session Univers).
### Palier 3 (2026-11-20)

- `non_volatile_as_local = true` (seul, sans `non_argument_as_local`). Régénéré à 14:25, aucun saut non résolu.
- **C++ lu avant la compile** : `ctx.lr = 0x…` toujours 301 360 fois. Des 51 fonctions qui lisent `r14`-`r31` laissés
  par l'appelant (script, palier 0) : 31 restent sur `ctx` (funclets marqués par le générateur) ; 20 deviennent
  locales mais sont de fausses alertes du script (lecture après écriture dans une boucle ; ou tables de données
  décodées comme du code, 0 appelant ; ou routines de sauvegarde de vecteurs).
- **Risque noté** : 3 sites setjmp (`ppc_setjmp` = `setjmp` de l'hôte, contexte restauré par `ctx = env`). Les
  registres non volatils devenus locaux ne sont plus dans `ctx` : après un longjmp, ils peuvent garder leur valeur
  du moment du longjmp au lieu de celle du setjmp. Ce chemin ne sert qu'aux erreurs (libjpeg : logo / image du Create
  a Superstar). À tester exprès.
- **Compile OK** (exes 14:28, aucun saut non résolu). Taille : `wwe12.exe` 89,8 → 84,4 Mo (−16,1 Mo depuis le palier 0).
  Copie : `Documents\WWE12-PC\exes_2_0_palier3\`. À faire : mesure (Main), tests. **Pas encore lancé ni testé en jeu.**
- **Ordre ensuite** : palier 3 = `non_volatile_as_local` seul (après réécriture des 3 crochets), puis `volatile` ;
  `non_argument_as_local` à la fin, avec `non_volatile`, après vérification des 66 fonctions.
- **Mesure Main (2026-11-21, 2 cœurs lents + iGPU 720p, 1 passe chacun)** : CPU jeu par image en match p0 22,1 /
  p1 20,9 / p3 19,0 ms ; images > 20 ms 100 / 93 / 61 ; entrées 28,0 / 26,5 / 25,5 ms ; 58 fps partout ; aucun crash.
  3 passes de contrôle du palier 3 : 3/3 complètes. Recompilé avec la correction du gel « NOW LOADING » (main 42a0942)
  : `Documents\WWE12-PC\exes_2_0_palier3_correction\` (2026-11-21 11:22).

### Palier 4 : sans `volatile` (2026-11-22)

- **Nouveau réglage du générateur `plain_memory`** (patch `port/patches/rexglue-sdk-plain-memory.patch`, 9 fichiers du
  codegen + `pch_h.inja`). Coupé si absent : la sortie du générateur pour `main` ne change pas.
- **Piège trouvé** : `sync`, `lwsync`, `eieio`, `db16cyc` étaient traduits par **rien** ; seul `volatile` empêchait le
  compilateur de déplacer les lectures / écritures autour. Et le jeu a de vraies boucles d'attente sans appel ni
  barrière (ex. `sub_82E364C8` : `while (*(r31) - 1 > 14)`), qui sans `volatile` pourraient lire une seule fois et
  tourner sans fin.
- **Ce que fait `plain_memory`** :
  - `REX_LOAD_*` / `REX_STORE_*` sans `volatile`, types `may_alias` + `aligned(1)` (lectures non alignées et
    mélanges u8 / u32 sûrs) ;
  - le MMIO (`REX_MM_*`) garde `volatile` ;
  - `REX_FENCE()` (asm vide « memory ») à chaque `sync` / `lwsync` / `eieio` / `db16cyc` : 334 dans le code ;
  - `REX_LOOP_FENCE()` avant chaque saut en arrière et chaque table de sauts : 41 339. Une boucle relit donc la
    mémoire à chaque tour et ne peut pas être supprimée. On perd l'optimisation d'une boucle à l'autre, on garde
    celle du code en ligne droite (l'essentiel).
- **C++ lu avant la compile** : `ctx.lr` toujours 301 360 fois ; boucles d'attente vues avec leur barrière.
- **Compile OK** (exes 2026-11-22 09:37) : `wwe12.exe` 84,5 → 80,6 Mo. Copie : `Documents\WWE12-PC\exes_2_0_palier4\`.
  Sauvegarde du code palier 3 : `Documents\WWE12-PC\sauvegarde_generated_2_0_palier3`. **Pas encore lancé.**
- **Retour en arrière** : retirer `plain_memory = true` de `port/wwe12_config.toml`, régénérer.
- **Validé** : contrôles de la Main et test de l'utilisateur, « rien de bizarre » (2026-11-22).

### Palier 2 repris : `non_argument_as_local` (2026-11-22)

- **Lecture du C++ du palier 4** (script `nonarg_scan.py`, écritures simde comptées) : 68 fonctions lisent `r0` / `r2` /
  `r11` / `r12` / `f0` / `v32`-`v63` laissés par l'appelant :
  - 58 funclets SEH : cadre de leur propriétaire dans `r12` (`addi r31,r12,-320`). Appelés par le propriétaire (`bl`,
    `r12` posé juste avant) ou par le gestionnaire d'exceptions (appel indirect) ;
  - la sonde de pile `__chkstk` `sub_82A77A44` : taille du cadre dans `r12` ;
  - le reste : données décodées comme du code (0 appelant) ou fausses alertes de boucle.
  - 11 cas « l'appelant relit après l'appel » : aucun dangereux (l'appelé n'écrit pas le registre, ou la valeur ne
    compte pas : `subfe r8,r11,r11` ne dépend que de la retenue).
- **Patch du générateur** (`port/patches/rexglue-sdk-regen-2-0.patch`, renommé : il contient aussi `plain_memory`) :
  - funclets SEH et fonctions `non_argument_in_ctx = true` gardent ces registres dans `ctx` ;
  - leurs appelants recopient leurs copies locales dans `ctx` avant l'appel et les reprennent après ;
  - avant chaque appel indirect, `r0` / `r2` / `r11` / `r12` sont recopiés (gestionnaire d'exceptions → funclet).
  - `wwe12_config.toml` : `non_argument_as_local = true`, `0x82A77A44 = { non_argument_in_ctx = true }`.
- **C++ lu** : 84 fonctions seulement lisent encore ces registres dans `ctx`, toutes funclets ou `__chkstk` ;
  `ctx.lr` toujours 301 360 fois ; barrières du palier 4 intactes.
- **Compile OK** (exes 2026-11-22 20:04) : `wwe12.exe` 80,6 → 78,9 Mo. Copie : `Documents\WWE12-PC\exes_2_0_palier2b\`.
  Sauvegarde du code palier 4 : `sauvegarde_generated_2_0_palier4`. **Pas encore lancé.**
- **Retour en arrière** : retirer `non_argument_as_local = true`, régénérer (ou remettre la sauvegarde du palier 4).

## État (2026-11-19)

- **Étude finie (2026-11-19 au soir)** : mesures faites, voir « Conclusion finale » plus bas. On s'arrête là ; la
  suite (régénération du code) est à décider par l'utilisateur.
- On dessine déjà tout nous-mêmes (re:Blue + plume, ~50 crochets D3D). Ce qui reste de la Xbox : la **bibliothèque
  D3D du jeu** (≈ `0x82AA0000`–`0x82AC0000`) tourne encore dans nos crochets (appels `__imp__…`) et écrit ses paquets
  PM4 dans un ring buffer. Le **GPU « null » du SDK** (`src/graphics/null/graphics_system.cpp`) lit ce ring buffer :
  il exécute les écritures de registres, fences, événements, interruptions et attentes, et jette les dessins
  (`IssueDraw`, `IssueCopy` et `IssueSwap` ne font rien). La cadence du jeu (vblank, 60 / 30) passe par lui.
- Coût déjà visible dans les journaux normaux : la ligne `[perf] render thread split … game D3D in hooks X ms`
  (zone `kGuestD3D`, `cpu_zones.h`). Exemple `test_rumble_c.log` (2026-11-19, gros PC) : 3,1 à 5,3 ms par image.
  **Ce chiffre inclut les attentes** (temps écoulé, pas temps CPU) : le fil de rendu ne consomme que 3,4 à 7,2 ms de
  CPU au total. Il faut séparer « travail » et « attente » : c'est le rôle de l'étape 1.

## Inventaire : ce que le jeu attend du GPU invité

Relevé par `tools/callgraph.py` (appels `bl` directs) et lecture du code généré (`port/generated/default`), du SDK et de
nos crochets.

### Attentes du jeu (sur le fil de rendu)

| Fonction | Rôle | Appelée depuis | Chez nous aujourd'hui |
|---|---|---|---|
| `sub_82AA83D8` D3DDevice_SynchronizeToPresentationInterval | Une fois par image : écrit dans le ring un `WAIT_REG_MEM` (attendre le compteur de vblank) ; réserve sa place par `sub_82AABF80`. | `sub_82AA85B8`, `sub_82AA8670`, `sub_82AA9000` (Present, jamais appelé en jeu) | Pas de crochet. Le GPU null exécute le `WAIT_REG_MEM` : il **dort** jusqu'au vblank (`command_processor.cpp`, `ExecutePacketType3_WAIT_REG_MEM`). |
| `sub_82AAAAF8` | Attendre que le GPU ait lu le ring au-delà d'un point (pointeur de lecture écrit en retour à `device + 11024`, device `0xADB97A80`). | 16 sites : `sub_82A9C9D8` (×8), `sub_82A9CE70`, `sub_82AA8898` (Swap), `sub_82AAABC8`, `sub_82AAAC28`, `sub_82AAAE58`, `sub_82AABF80` (réserve de place dans le ring), `sub_82AAC230`, `sub_82AAD870` | Crochet `wwe12_cpu.cpp` : on tourne quelques tours, puis on cède / dort (`wwe12_gpu_wait_yield`, `wwe12_gpu_wait_sleep_us`). La logique du jeu est inchangée. |
| `sub_82AA7040` | Un tour d'attente (32 × `db16cyc`, puis test de délai qui peut « réveiller » le GPU). | `sub_82AAAAF8`, `sub_82AA8898`, `sub_82AAA4F0`, `sub_82AAA588`, `sub_82AADFB8`, `sub_82ABE290`, `sub_82ABE848` | Crochet `wwe12_cpu.cpp` (même principe). |

**Pourquoi le jeu attend** : en général, ce n'est pas un vrai travail du GPU. Le `WAIT_REG_MEM` de
SynchronizeToPresentationInterval fait dormir le GPU null jusqu'au vblank. Le ring se remplit derrière, et le jeu
attend alors qu'il se vide (`sub_82AAAAF8`). **La cadence 60 / 30 du jeu passe donc par ce chemin**, ce qui explique
le lien avec `wwe12_fps.cpp` et le turbo des chargements (`wwe12_load_turbo.cpp` coupe le vsync du SDK).

### Ce que le GPU invité renvoie au jeu

| Mécanisme | Où | Utilisé pour |
|---|---|---|
| Pointeur de lecture du ring | `VdEnableRingBufferRPtrWriteBack` (dans `sub_82AAC300`) → `device + 11024` | Les attentes ci-dessus. |
| Ring buffer lui-même | `VdInitializeRingBuffer`, `VdSetSystemCommandBufferGpuIdentifierAddress` (`sub_82AAC300`, `sub_82AB5A20`) | Toutes les commandes. |
| Callback d'interruption | `VdSetGraphicsInterruptCallback` (`sub_82AB5848`, `sub_82AB5A20`) | Appelé par le SDK à **chaque vblank** (`MarkVblank` → `DispatchInterruptCallback(0, 2)`) et sur les interruptions du flux (paquet INTERRUPT, `EVENT_WRITE`). Le jeu y compte les vblanks et les images montrées. |
| Compteur de vblank | `command_processor_->increment_counter()` dans `MarkVblank` | Lu par le `WAIT_REG_MEM` de SynchronizeToPresentationInterval. |
| Fences / `EVENT_WRITE*` | `ExecutePacketType3_EVENT_WRITE*` (`command_processor.cpp`) : écrivent une valeur en mémoire du jeu | Le jeu sait qu'une ressource n'est plus utilisée par le GPU (réutiliser un tampon). **Liste exacte à relever** (étape 2 bis). |
| Swap | `sub_82AA8898` D3DDevice_Swap : seul appelant de `VdSwap` et `VdGetSystemCommandBuffer` ; crocheté (notre Present). | Fin d'image. |
| Notifications | `VdCallGraphicsNotificationRoutines` (`sub_82AB5598`, `sub_82AB5610`, `sub_82AB9918`) | Changements de mode d'affichage (rare). |

### Ce qui n'est pas encore connu

- Les fonctions D3D pas encore identifiées (`DrawVertices`, `SetScissorRect`, getters, `docs/d3d_functions.md`) : un
  paquet inconnu peut encore être attendu par le jeu.
- La liste des adresses de fences que le jeu relit (étape 2 bis : journaliser chaque `EVENT_WRITE` du GPU null, une
  fois par adresse).
- Le recensement `-DWWE12_D3D_CENSUS=ON` **ne peut pas servir ici** : il est interdit avec le rendu natif
  (`port/CMakeLists.txt` : les deux crochètent les mêmes fonctions). On garde `callgraph.py` et la sonde.

## Mesures de l'étape 1 (2026-11-19, Main ; build du worktree, exes 20:36)

Benchmark (une passe : menus → 1 contre 1 avec entrées → 30 s de match), sonde `wwe12_syncprobe`. **Les deux passes
sont sur l'iGPU Intel** (la RTX 5070 n'était pas visible par Windows ce soir-là) : `mesure_2_0_gros_pc.log` (1080p,
échelle auto) et `mesure_2_0_intel.log` (720p, échelle 1), avec leurs résumés `*_benchmark.txt` dans le worktree.

| | 1080p | 720p |
|---|---|---|
| Entrées | 31 i/s, CPU fil de rendu 5,5 ms, jeu entier 16,8 ms | 33 i/s, 4,8 / 14,9 ms |
| Match | 60 i/s, 1 % pire 18,3 ms, pire 31,4 ms, 8 images > 20 ms ; CPU fil de rendu 3,8 ms, jeu entier 14,3 ms | 60 i/s, 18,2 / 30,5 ms, 10 > 20 ms ; 3,8 / 14,0 ms |
| Images (`[perf] frames:`) | 100 % montrées en jeu ; seules les images cachées du turbo de chargement sont « skipped » (342 dans la fenêtre du chargement) | idem |

**Ce que dit la sonde** (lignes `[syncprobe]` toutes les 2 s) :

- **SynchronizeToPresentationInterval (`sub_82AA83D8`)** : 60 appels/s en match, 30/s en entrée, ~0,001 ms par appel. Elle
  ne fait qu'écrire le `WAIT_REG_MEM` : **elle ne coûte rien**.
- **`sub_82AAAAF8`** : ~61 appels par image en match (~3 660/s), ~64 par image en entrée. Par fenêtre de 2 s, le
  total va de 380 à 1 290 ms en match, et de ~1 700 ms en entrée. **Il reste toujours sous les 2 000 ms d'une fenêtre** :
  c'est un seul fil, le fil de rendu, pas plusieurs fils. Le « 114 578 ms cumulés » vient de l'addition de toutes les
  fenêtres de toute la passe (~4 min), pas de 30 s. Pire attente : ~30 ms en entrée, 6-14 ms en match.
- **Ce n'est pas du CPU brûlé** : depuis 1.0 / 1.1, l'attente dort par pas de 200 µs (`wwe12_gpu_wait_sleep_us`). Le CPU
  réel du fil de rendu reste 3,4-5,8 ms par image. Ce sont des **attentes de cadence** : le GPU null dort dans le
  `WAIT_REG_MEM` jusqu'au vblank invité ; le ring (petit) se remplit derrière, et presque chaque réservation de place
  (`sub_82AABF80`) attend.
- **Les 28 ms de « game D3D in hooks » en entrée** : à 30 i/s, une image dure 33,3 ms. Le fil de rendu passe ~28 ms à
  attendre le 2e vblank dans le ring, ~5 ms à travailler. C'est le rythme de 30 voulu par le jeu, pas un coût. Même
  chose en match (4-9 ms d'attente sur 16,7). Attention : la valeur « work » du benchmark **compte ces attentes comme du
  travail** (elle ne retire que nos attentes à nous : GPU, swap, cadence). Il faut lire « CPU per frame » pour le vrai
  coût.

**Deux horloges** : la cadence du jeu suit le vblank **invité** (fil « GPU VSync » du SDK, ~60 Hz minuté par le CPU), et
la présentation suit le V-sync **de l'écran** (FIFO, `swap/vsync` 5-9 ms par image en match). Deux horloges à « presque
60 Hz » qui ne sont pas calées l'une sur l'autre glissent : de temps en temps, une image attend un vblank de trop. C'est
une explication possible des 8 à 10 images de plus de 20 ms par 30 s de match, alors que le CPU et le GPU sont loin de
leur limite. **Pas encore prouvé** : à vérifier en journalisant, image par image, l'heure du vblank invité et celle de
la présentation.

### Verdict pour la vitesse

- **Pour les images par seconde, la 2.0 ne vaut pas le coup seule.** Ce que la bibliothèque D3D du jeu coûte vraiment
  en CPU tient dans les ~3,8 ms du fil de rendu. Ce fil n'est pas la limite : le jeu entier fait 14 ms de CPU, surtout
  dans les fils du jeu, qui sont la cible de la régénération (point 6 de `etude_jarrod_v040.md`). On gagnerait au mieux
  1 à 2 ms par image sur le fil de rendu, utile seulement sur un CPU à 4 fils (Steam Deck).
- **Pour la régularité, elle vaut le coup, en commençant petit** : une seule horloge au lieu de deux (étape 3) peut
  retirer les images à plus de 20 ms et la sensation de saccade (#70), sans réécrire le rendu.
- Les étapes 5 à 7 (ne plus appeler `__imp__`, retirer le GPU null) : **à garder pour plus tard**. Elles rapportent peu
  en vitesse pour beaucoup de risque. On les fera seulement si l'étape 3 réussit et que l'utilisateur veut aller au bout.

### Première attente à remplacer (confirmé)

Toujours **SynchronizeToPresentationInterval (`sub_82AA83D8`)**, mais pour la régularité et non pour la vitesse. Avec la
cvar `wwe12_native_present_sync` (coupée par défaut), on ne fait plus écrire le `WAIT_REG_MEM`. Le jeu attend alors
l'image suivante sur **notre** cadence (celle du Present et du V-sync de l'écran, 1 ou 2 intervalles selon 60 / 30 :
struct `0x8324CE28`). Le GPU null ne dort plus, et les ~61 attentes par image dans le ring disparaissent.

Avant d'écrire ce crochet : une sonde de 1 h qui note par image l'écart entre le vblank invité et la présentation, pour
**prouver les deux horloges**. Si l'écart est stable, l'étape 3 ne changera pas la régularité, et on s'arrête là.

## Mesure « deux horloges » (2026-11-19, Main ; exe 21:16, iGPU 720p)

Fichiers du worktree : `mesure_2_0_horloges.log` (104 lignes `[clockprobe]`) et `mesure_2_0_horloges_benchmark.txt`
(benchmark OK : entrées 31 i/s, match 60 i/s, fil de rendu 3,7 ms, jeu entier 13,1 ms de CPU par image).

- **Les deux horloges sont calées.** En match, 18 fenêtres de 2 s : vblanks invités 60,0/s (période 16,66-16,67 ms) et
  présentations 59-60/s. La phase « présentation − vblank invité » vaut en moyenne 1,2-1,5 ms (2,8 une fois), et de
  la première à la dernière image d'une fenêtre elle reste dans 0,2-3 ms : **aucun glissement** d'une fenêtre à
  l'autre. Entrées : 0,7-2,0 ms.
- **Les images de plus de 20 ms** (25 en ~36 s de match, par paquets de 1 à 3) tombent dans les fenêtres où la phase
  **maximale** monte à 7-13 ms : la présentation part tard après le vblank. **Cette image-là a demandé plus de travail**,
  ce n'est pas une dérive d'horloge.
- **Les rafales de vblanks invités** (372/s, 781/s, puis 168/s à 21:19:43) tombent dans les écrans de chargement : c'est
  notre turbo des chargements (`wwe12_load_turbo.cpp`), qui fait battre le vblank invité à 1 kHz, et sa fin au début
  du match. Rien d'anormal.

**Critère atteint : on s'arrête là.** `wwe12_native_present_sync` n'est pas écrit : une seule horloge n'apporterait
rien, puisqu'elles sont déjà calées.

## Conclusion finale (2026-11-19)

**2.0 « couche PM4 / D3D » : pas de gain d'images par seconde, et pas de gain de régularité prouvé.** Les images
lentes viennent d'images qui demandent plus de travail. D'après le CPU mesuré (jeu entier 13-14 ms, fil de rendu
3,7 ms), ce travail est **probablement dans les fils du jeu** ; sur l'iGPU, la carte graphique peut aussi y être pour
quelque chose (pas séparé ici). Le levier, c'est la **régénération du code** (section suivante), pas le rendu.
Les étapes 3 à 7 du plan restent écrites ici, mais ne sont pas recommandées.

Ce qui reste utile de ce travail : le compteur `[perf] frames:` (sur `main`, 1.4.2 ; 100 % des images montrées en
jeu, ce qui écarte la piste « images jetées » de #70), les sondes `wwe12_syncprobe` / `wwe12_clockprobe` (dev) et le
lanceur `lancer_mesure_2_0.bat`. **À refaire un jour** : les mêmes mesures avec la RTX (elle n'était pas visible ce
soir-là), et une mesure qui sépare CPU et GPU sur les images à plus de 20 ms.

## Conclusion pour l'utilisateur (2026-11-19)

**Retirer la couche PM4 / D3D du jeu ne fera pas gagner d'images par seconde.** Elle coûte peu de calcul : le fil
de rendu entier prend ~3,8 ms par image, et il n'est pas ce qui limite le jeu. Ce qui ressemblait à un gros coût
(28 ms par image dans les entrées), c'est le jeu qui **attend** le bon moment pour afficher l'image suivante. C'est
voulu. Elle peut seulement rendre l'image **plus régulière** (une horloge au lieu de deux), si la sonde « deux
horloges » le confirme.

**Le vrai gain de vitesse est dans les fils du jeu** : ~14 ms de calcul par image sur le i7, et 36-43 ms sur le petit
Ryzen de l'issue #53. Le moyen, c'est la **régénération du code du jeu** (`docs/regeneration_1_3.md`, mise dans
« Plus tard » par l'utilisateur le 2026-11-11), ajoutée du point 6 de `etude_jarrod_v040.md` :
- garder les registres de la Xbox dans ceux du PC (six réglages du générateur, sans code à écrire) ;
- retirer `volatile` des accès mémoire (patch du SDK) ;
- retirer le test d'adresse sous Windows (`REX_PHYS_HOST_OFFSET`, une projection mémoire de Windows 10). C'est le
  « −25 % de code » de Jarrod.

Gain attendu : 10 à 20 % du calcul du jeu d'après Jarrod (WWE 2K14, même générateur : −15 % sur le fil principal),
un peu plus avec le test d'adresse retiré. Sur le i7, rien de visible : il tient déjà 60. Sur les petits PC et le
Steam Deck, c'est **le seul gain « partout à la fois »** qui reste.

**Effort** : 10-14 h pour la régénération seule (étude du 2026-11-10), plus 6-10 h pour le test d'adresse. Total
≈ **16-24 h**, en 3-4 séances, plus ~1 h de machine par compilation complète.

**Ce qui la rendrait sûre** :
1. **Des paliers**, chacun régénéré, compilé et passé au benchmark. On s'arrête au dernier qui tient :
   (1) `cr` / `ctr` / `xer` / `reserved_as_local`, presque sans risque ; (2) `non_argument_as_local` ;
   (3) `non_volatile_as_local` ; (4) sans `volatile` ; (5) sans test d'adresse.
2. **Le travail dans ce worktree** (`2.0-natif`, son propre build) : la 1.4.x et les autres sessions ne sont pas
   touchées. On compare au même benchmark que `main` (le lanceur de mesure existe déjà).
3. **Avant de compiler** : lire le C++ régénéré pour vérifier que `ctx.lr` est toujours écrit avant chaque appel
   (correctifs THQ et Univers), et réécrire les 12 crochets qui lisent un registre après l'original (liste dans
   `regeneration_1_3.md`).
4. **Avant de retirer `volatile`** : repérer les boucles du jeu qui attendent l'écriture d'un autre fil (risque de gel).
5. **Le gros test de l'utilisateur** (1 h 30 à 2 h, une fois, sur le dernier palier qui tient) et le benchmark en
   4 fils. Le retour en arrière, c'est la version précédente (aucun réglage dans le jeu ne peut défaire une
   régénération).

C'est à l'utilisateur de décider s'il sort la régénération de « Plus tard ».

## Plan par étapes

Règle à chaque étape (style Jarrod) : **une cvar coupée par défaut** active le nouveau chemin, l'ancien reste à côté.
Si un joueur a un souci, `--cvar=false` rend le comportement d'avant. On ne retire l'ancien chemin qu'à la toute fin.

| Étape | Quoi | Cvar (coupée par défaut) | Retour en arrière | Test en jeu |
|---|---|---|---|---|
| 1 | **Mesurer** : séparer, dans `game D3D in hooks`, le travail CPU des attentes. Sonde `wwe12_syncprobe.cpp` (existe, jamais compilée) : appels, temps total et pire temps de SynchronizeToPresentationInterval et de `sub_82AAAAF8`, et pointeur de lecture. | `wwe12_syncprobe` | Sonde seule, ne change rien | Menu + match 60 s + une entrée, gros PC puis iGPU Intel |
| 2 bis | Relever les fences / `EVENT_WRITE` que le jeu relit (journal du GPU null, une ligne par adresse). | `wwe12_fence_probe` | Sonde seule | Même parcours |
| 3 | **SynchronizeToPresentationInterval natif** : au lieu du `WAIT_REG_MEM`, attendre sur le CPU le prochain vblank de l'hôte (même intervalle 1 ou 2 selon 60 / 30), puis laisser le jeu continuer. Le ring ne se bloque plus. | `wwe12_native_present_sync` | Cvar à false = `WAIT_REG_MEM` d'origine | Voir « Première attente » ci-dessous |
| 4 | **Attentes du ring sans GPU** : `sub_82AAAAF8` répond tout de suite quand le pointeur de lecture n'a plus besoin d'être réel (après l'étape 3, le GPU null ne dort plus). | `wwe12_native_ring_wait` | Cvar à false | Match + entrées + chargements + replays |
| 5 | **Ne plus appeler `__imp__`** des crochets déjà natifs, une famille à la fois : états, constantes, puis dessins, Resolve, Clear. La bibliothèque D3D du jeu n'écrit plus de paquets. | `wwe12_native_d3d_states`, `…_draws`, … | Une cvar par famille | Tous les modes, les 3 exe, Android |
| 6 | **Fences et interruptions natives** : écrire nous-mêmes les valeurs de fence et appeler le callback d'interruption du jeu à notre vblank. | `wwe12_native_fences` | Cvar à false | Tous les modes |
| 7 | **Retirer le GPU null et le ring** quand plus rien n'en dépend ; garder la dernière version avec les cvars comme repli. | — | Version précédente | Tests complets |

Estimation : étapes 1-2 bis ≈ 4-6 h (sûres) ; 3-4 ≈ 8-12 h ; 5-7 ≈ 30-60 h et beaucoup de tests (cadence 60 / 30,
replays, turbo des chargements, gels déjà connus). Les trois exe (Vulkan, D3D12, D3D11) et Android partagent les
crochets : un seul chantier.

## Première attente à remplacer : SynchronizeToPresentationInterval (`sub_82AA83D8`)

- **Pourquoi elle** : appelée une seule fois par image, un seul rôle (attendre le vblank), et c'est elle qui fait
  dormir le GPU null puis bloquer le ring. Le remplacer découple la cadence du jeu de l'émulation. C'est la base des
  étapes suivantes.
- **Comment** : crochet `extern "C" REX_FUNC(sub_82AA83D8)`. Avec la cvar, on attend nous-mêmes jusqu'au prochain
  intervalle (1 vblank à 60, 2 à 30 : lu dans la struct `0x8324CE28`), sans appeler l'original. Le ring n'a plus de
  `WAIT_REG_MEM`. Sans la cvar : l'original, comme aujourd'hui.
- **Risques connus** : le compteur de vblank et le callback d'interruption continuent de tourner (vsync worker du
  SDK), donc les replays et les compteurs du jeu ne devraient pas changer. À vérifier : 30 / 60 (`wwe12_fps.cpp`),
  turbo des chargements (vsync coupé), gels « le rendu s'arrête, le son continue » (#4, #11).
- **Test en jeu demandé** (après le go de l'utilisateur, dossier `wwe12_test`, cvar à true) :
  1. menu principal 30 s ;
  2. un match d'exhibition **avec** entrées, 60 s de match : la vitesse du jeu doit être normale (minuteur, son
     calé) ;
  3. le même en mode 30 (`--wwe12_frame_mode=30`) ;
  4. un chargement long (Royal Rumble ou Univers) ;
  5. un replay à la fin du match.
  On compare au même parcours cvar à false : ligne `[perf]` (interval, work, game D3D in hooks) et ressenti.

## Fichiers communs touchés (à signaler à Main)

Rien pour l'instant (doc seul sur la branche). Plus tard : `port/src/native/wwe12_cpu.cpp`,
`port/src/native/wwe12_syncprobe.cpp`, `port/src/reblue/gpu/present.cpp`, peut-être `wwe12_fps.cpp` et
`wwe12_load_turbo.cpp`, et le patch du SDK `rexglue-sdk-reblue.patch` (GPU null) à l'étape 7.

## Exe de test « fusion » (2026-12-05)

Le palier 2b (non_argument_as_local) avec main fusionnée jusqu'à 53e7880 (essai sang des catcheuses : crochet sub_82210DB0 coupé par défaut, il lit et écrit seulement r3, sans danger avec les locaux). Contrôles du C++ : ctx.lr identique au palier 4, 41 339 REX_LOOP_FENCE et 334 REX_FENCE. rexruntime.dll contient toujours physical_alloc_any_range. Les exe sont dans Documents\WWE12-PC\exes_2_0_fusion.

## Plan de fusion dans main (accord de la Main, 2026-12-05, en attente du go de l'utilisateur)

Exe « fusion » validé par l'utilisateur (environ 14 min de jeu, sans gel ; les 2-3 points non regardés sont considérés validés).

Avant la fusion : passe 2 cœurs + benchmark. Lanceur `Documents\WWE12-PC\bench_fusion.bat <n>` : mêmes réglages que weak_p2bc_1..4, journal weak_fusion_<n>.log.

Fusion :
1. Refusionner main dans 2.0-natif et relire les nouveaux crochets.
2. Dans le dossier partagé : `git merge --no-ff 2.0-natif`.
3. Sauvegarder l'ancien port/generated, puis y copier celui du worktree (même config, même xex, même générateur).
4. Compiler une fois et vérifier physical_alloc_any_range dans rexruntime.dll.
5. Pousser seulement sur le go de l'utilisateur.

Android/iOS restent sur l'ancien réglage jusqu'à un test sur téléphone. Le build Android compile le même port/generated, il lui faut donc avant la fusion son propre code généré : une copie de la config sans les lignes de la 2.0 et un dossier generated séparé, à voir avec la session Android.

### Benchmark 2 cœurs de l'exe fusion : en pause (2026-12-05 10:34, PC éteint par l'utilisateur)

Passe 1 lancée à 10:32 (journal `Documents\WWE12-PC\weak_fusion_1.log`), laissée finir seule ; boucle des passes 2-4 arrêtée. À la reprise : lire les chiffres de la passe 1 si elle est allée au bout (lignes « Entrances: » / « Match: »), sinon la refaire, puis `bench_fusion.bat 2`, `3`, `4` l'une après l'autre (machine seule), et comparer à weak_p2bc_1..4 (match : 59 fps, ~17,0 ms par image, CPU jeu 17,0-17,5 ms ; entrées : CPU jeu 22,3-23,1 ms).

Réponse à Android (à envoyer) : les crochets adaptés (wwe12_regen_check.h, universe, jukebox) marchent aussi avec l'ancien code généré : les enregistreurs gardent la valeur eux-mêmes, et sur l'ancien code ctx est juste, donc Wwe12RegenCheck écrit seulement « [regen] … ok ». Aucun #if nécessaire.

### Benchmark 2 cœurs, exe fusion (2026-12-05, mesures Main + Régénération)

- **weak_fusion_1 écartée** : la fenêtre a été réduite (« no window » 6560). Le jeu n'a pas gelé : [bankfix] s'est déclenché et le match a été atteint (mark MATCH 13:58:48).
- **Match, 3 passes chacune, aucun « no window »** :

  | Passes | sample_min | 1 % pire (ms) | images > 20 ms | CPU jeu (ms) | Géométrie hachée par image |
  |---|---|---|---|---|---|
  | 5-7 | 32768 (défaut actuel) | 25,4 / 27,9 / 26,7 | 81 / 69 / 88 | 17,8 / 18,2 / 18,0 | ~2,1 MB |
  | g1-g3 | 4096 (avant e823994) | 26,3 / 22,0 / 20,1 | 73 / 56 / 19 | 17,5 / 19,4 / 17,6 | ~0,9 MB |
  | weak_p2bc (22/11, sample_min 4096) | 4096 | 21,1-21,8 | 21-29 | 17,0-17,5 | — |

  Les mesures sont bruitées : g1 ressemble aux passes 5-7, g3 à p2bc.
- **Lecture** : 58-59 fps partout. Une partie de l'écart de régularité vient de sample_min 32768 (#78, sang). Le CPU du jeu ne bouge pas au-delà du bruit. Aucun signe d'une régression due à la 2.0.
- **wwe12_init.h** est identique dans l'ancien et le nouveau code généré : la note d'Android (main.cpp l'inclut) ne pose pas de problème.

## Fusion dans main (2026-12-05, go de l'utilisateur relayé par la Main)

- **Fusion** : merge 8cceb63 (2.0-natif, avec main jusqu'à 753ec77 + a788612). Les nouveaux crochets d'Univers (historique des matchs) appellent le jeu avec leurs propres arguments (Call), sans lire de registre de l'appelant.
- **Code généré** :
  - l'ancien port/generated est sauvegardé dans Documents\WWE12-PC\sauvegarde_generated_avant_fusion_2_0 ;
  - celui du worktree a été copié, et codegen.d corrigé vers le dossier partagé ;
  - la compile a quand même relancé le codegen dans le partagé (règle de dépendance de CMake). Le résultat est identique au worktree (diff -r, seul codegen.stamp diffère) ;
  - port/generated_android n'a pas été touché.
- **Compile release** : OK. rexruntime.dll contient physical_alloc_any_range (×2).
- **Test automatique** (benchmark, gros PC, une passe, test_fusion_main_2_0.log) :
  - menus, puis entrées, puis match atteint, puis fin, sans plantage ;
  - « no window » 0, 446 refus d'allocation comme d'habitude ;
  - entrées 31 fps (1 % pire 35,3 ms) ;
  - match 60 fps (1 % pire 18,2 ms, CPU jeu 10,9 ms).
- **Pas poussé.**

## Plan en attente : sample_min plus fin (#78, Rendu, 2026-12-05)

- **Aujourd'hui** : `svr_geometry_sample_min` vaut 32768 (e823994). Avec 4096, le contrôle par échantillon peut manquer la réécriture sur place du petit tampon de sommets qui sert à peindre le sang une seule fois dans la texture de peau : pas de sang. Validé sur PC (match Extreme Rules d'iMrBurn). Pas encore confirmé sur le téléphone du joueur du #78.
- **Coût mesuré** : gros PC, aucune perte. Petit PC 2 cœurs (Régénération), 1 % pire environ 26,7 ms contre 22,8 ms, dans le bruit.
- **Plan (non codé)** : dans `SvrBindDrawGeometry` (`svr_geometry.cpp`), lire la cible de dessin en cours (`state().render_target`). Pour un dessin hors écran (cible pas en 16:9 : texture de peau, bakes 512x512), utiliser 32768. Pour la scène, 4096 comme en 1.2. Environ 10 lignes, aucune nouvelle clé.
- **Limite** : un petit tampon dessiné d'abord dans la scène puis dans la peau, dans la même image, reprend le contrôle du 1er dessin.
- **Conditions pour le coder** (décision de la Main) : le joueur du #78 confirme le sang, ET un petit PC montre un vrai gain avec au moins 6 passes par réglage. Validation ensuite : un match FIRST BLOOD d'iMrBurn et le banc 2 cœurs.
