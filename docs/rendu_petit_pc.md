# Petit PC : où part le temps (échantillonnage du 2026-11-20)

Conversation Rendu, 2026-11-20, à la demande de Main. **Lecture seule + script** : rien compilé ni lancé par Rendu.
But de l'utilisateur : le jeu « pas trop mal sur quasi n'importe quel PC ».

## Données

Main a fait la mesure : exe du worktree `2.0-natif` au palier 1 de la régénération (exes du 08:28), petit PC simulé (le
jeu limité à 2 cœurs lents E, affinité `0x30000`, iGPU Intel en 720p). Échantillonnage `SVR_SAMPLE_STACKS=5` pendant le
benchmark (menus, 1 contre 1 avec entrées, 30 s de match). Fichiers dans `Documents\WWE12-PC\samples_2_0\` :
`samples_p1_e2.txt`, la carte du même build `wwe12_palier1.map` et le résumé `sample_p1_e2_benchmark.txt`. Script :
`tools/dev/samples_threads.py` (tous les fils, fonctions) et `tools/dev/samples_window.py` (une fenêtre de temps).

Benchmark pendant l'échantillonnage (ralenti par l'échantillonneur) : match 48 i/s, **CPU par image : fil de rendu
6,3 ms, jeu entier 31,2 ms** (21 ms par image). Entrées 29 i/s, 10,3 / 46,4 ms.

### Limite de la mesure (à lire d'abord)

L'échantillonneur devait passer toutes les 5 ms ; il est passé en moyenne **toutes les 67 ms** (3 672 passages en
248 s). Il tourne sur les mêmes 2 cœurs que le jeu, avec une priorité normale. Il n'a donc pu passer **que quand un cœur
était libre** : les fils sont surtout vus **pendant leurs attentes**, et la part « actif » de chaque fil est
**sous-estimée**.
- Les % d'attente ci-dessous ne disent pas qui limite.
- Ce qui reste fiable : **où chaque fil passe son temps quand il travaille** (le classement des fonctions).
- Les vrais totaux sont ceux du benchmark (`[perf] cpu per frame`).
- Le fait que l'échantillonneur n'ait presque jamais pu passer prouve à lui seul que les 2 cœurs étaient pleins la
  plupart du temps.

## Les fils

| Fil (nom, tid) | Rôle | Quand il travaille (fonctions) | Il attend surtout dans |
|---|---|---|---|
| `XThread9218 (F800002C)` | **Fil principal du jeu** : boucle `sub_827D42F0` → `sub_827DE278` / `sub_827D3A60` | 82 % du code du jeu : `sub_8285E080` 9 %, `sub_82823598`, `sub_82822A48`, memcpy 3 % ; inclus : `sub_8285E080` 35 %, `sub_82871FF0` 27 % | La barrière d'image `sub_827DEA20` (via `sub_821B04D0`) |
| `XThread844C (F8000074)` | **2e fil du jeu : déformation des catcheurs sur le CPU** (`sub_82827698` → `sub_821E8788`) | **`sub_821E6C20` 54 % propre**, `sub_8282D920` 19 %, variantes `sub_821E6E40`, `sub_821E70F0`… | La même barrière `sub_827DEA20` |
| `XThread8CB8 (F800005C)` | **Fil de rendu du jeu (`sub_82826A38`) + notre rendu natif** | pilote Intel `igvk64.dll` 19 %, notre rendu 27 % (copies de textures `Build2DMirror` 5,5 %, empreintes `XXH3` ~7 %, `ResolveLocked`, envois de constantes), D3D invité 7 %, code du jeu 12 % | `PaceFrame` (notre cadence à 60), l'attente du ring `sub_82AA7040`, la barrière |
| `GPU_Commands (F8000018)` | GPU « null » du SDK (lit le ring de commandes PM4) | `rexgpu-xenos.dll` | Ses `Sleep` du `WAIT_REG_MEM` |
| `XThread5684 (F8000038)` | Chargements (fonctions `sub_8300xxxx`) | ne travaille presque que pendant les chargements | — |
| `Audio_Worker`, `XMA_Decoder`, `GPU_VSync`, `Kernel_Dispatch`, `Main_XThread`, ~40 autres `XThread` | son, horloges, fils au repos | presque rien en match | attentes |

Pendant le match seul (les 33 dernières secondes), parmi les passages où un fil travaillait : fil de rendu 67, **GPU
null 39**, fil principal 21, déformation 17. Sur 2 cœurs, le **GPU null** prend donc une part qui n'est pas
négligeable, alors que sur le gros PC elle ne comptait pas.

## Ce qu'on a trouvé

1. **La déformation des catcheurs se fait sur le CPU**, dans un fil à part. `sub_821E6C20` (544 octets) traite chaque
   sommet : 2 os au plus (octet 255 = pas d'os), position et normale multipliées par deux matrices de 64 octets,
   mélange par le poids, écriture d'un sommet de 28 octets, puis `sub_8282D920` pour les coordonnées de texture.
   Le code est en VMX (instructions vectorielles de la Xbox). Recompilé, chaque instruction est émulée.
   C'est **la piste de Jarrod** (« wrestlers skinned once a frame », et sa déformation native −40 % en v0.2.6).
   Variantes probables pour d'autres formats de sommet : `sub_821E5D08`, `sub_821E6AE0`, `sub_821E6E40`,
   `sub_821E70F0`, `sub_821E7540`. Elles appellent toutes `sub_8282D920`.
2. **`sub_8282D920` (48 octets) = 19 % de ce fil** : elle range 2 flottants en 2 demi-flottants (`vpkd3d128 … 5,2,2`,
   format D3D « float16 × 2 »). Une seule instruction Xbox, que le recompilateur émule lentement. Le PC sait le faire
   en une instruction (F16C, `_mm_cvtps_ph`, sur tout CPU depuis 2012).
3. **Notre rendu** : 27 % du fil de rendu. Le plus gros, ce sont les copies de textures (`SvrResolveTexture` 20 %
   inclus, `Build2DMirror` 13,6 % inclus) et les empreintes XXH3 (~7 %). Ce sont les textures que le jeu réécrit à
   chaque image (vidéos des entrées, ~270 reconstructions/s déjà vues).
4. **Le pilote Intel** : 19 % du fil de rendu. C'est le coût du nombre de dessins.
5. **Sur 2 cœurs, trop de fils veulent tourner en même temps** : fil principal, déformation, rendu, GPU null, et le fil
   du pilote. Le jeu entier prend 31 ms de CPU pour une image de 21 ms sur 2 cœurs. Ce n'est pas 100 % des 2 cœurs, mais
   les fils s'attendent à la barrière `sub_827DEA20` : quand le fil qui limite est préempté par un fil moins utile (GPU
   null, son, pilote), toute l'image attend. Ça explique en partie les 419 images > 20 ms et le pire 1 % à 51 ms.
6. **Pourquoi le palier 1 gagne peu ici** (~3 % contre ~12 % sur cœurs rapides) : sur 2 cœurs, ce qui coûte, c'est le
   code VMX émulé (déformation, demi-flottants), le pilote, et les fils qui se gênent. Ranger `cr` / `ctr` / `xer` dans
   des registres touche surtout le code « logique » du fil principal, qui n'est qu'une partie du temps.

## Les 5 pistes les plus rentables pour un petit PC

Gains estimés **en ms de CPU par image en match sur le petit PC simulé** (base 31 ms au total, 21 ms par image). Les
gains sur le fil de la déformation ne raccourcissent l'image que s'il est sur le chemin critique, ou si les 2 cœurs
sont pleins. Toutes les pistes sont derrière une cvar coupée par défaut, avec un mode « comparaison » octet par octet
comme pour memcpy (`wwe12_native_mem_check`).

| # | Piste | Gain estimé | Effort | Risque |
|---|---|---|---|---|
| 1 | **`sub_8282D920` en natif** (F16C), avec un contrôle bit à bit contre l'original. Vérifier l'arrondi de `vpkd3d128` mode 5. | ~1 ms (19 % du fil de déformation) | **1-2 h** | Faible (une fonction de 48 octets, comparaison exacte) |
| 2 | **Déformation des catcheurs en natif** (`sub_821E6C20` puis ses variantes), en SSE / AVX, avec comparaison octet par octet. Même ordre des calculs, sans FMA si le jeu n'en fait pas. | 2-4 ms | 4-8 h pour la 1re, +1-2 h par variante | Moyen (calculs à virgule : il faut un résultat identique) |
| 3 | **Priorités des fils sur peu de cœurs** : fil principal, déformation et rendu au-dessus du GPU null, du son et des fils d'aide, seulement quand le jeu a 4 fils ou moins. Pas d'affinité forcée (piège connu du turbo 0xF). | Moins d'images > 20 ms (pire 1 %), peu sur la moyenne | 1-2 h | Moyen (gel si un fil prioritaire attend un fil affamé : à tester sur 2 et 4 cœurs) |
| 4 | **Copies de textures du rendu** : sauter l'empreinte complète et la recopie des textures réécrites à chaque image quand on le sait déjà (vidéos), et grouper leurs envois. | 1-1,5 ms sur le fil de rendu | 3-6 h | Moyen (image figée si une mise à jour est ratée) |
| 5 | **Régénération, paliers 2-4** (`non_argument`, `non_volatile`, sans `volatile`) | 1,5-4 ms (voir ci-dessous) | 10-14 h (étude du 2026-11-10) | Élevé, contrôlé par paliers |

Hors classement, à mesurer d'abord : le **GPU null** sur 2 cœurs (étapes 3-4 de `rendu_2_0.md`). Sur le gros PC, il ne
rapportait rien ; sur 2 cœurs, il prend une part visible du CPU.

## Ce que la régénération peut espérer sur ce profil

- Les fils du jeu, c'est ~25 ms des 31 ms (le fil de rendu en prend 6,3).
  - Le fil principal est fait à 82 % de code du jeu « logique » : c'est là que `non_argument` / `non_volatile_as_local`
    et le retrait de `volatile` agissent le plus. Le palier 1 n'a donné que ~3 % ici.
  - Avec le retrait de `volatile` (lectures fusionnées, moins d'allers-retours mémoire) : de l'ordre de **5 à 15 %**
    des fils du jeu, soit **~1,5 à 4 ms** par image. C'est une estimation, pas une mesure.
- **Elle ne touche pas** le VMX émulé (déformation, demi-flottants), le pilote, ni la concurrence entre fils. Sur ce
  profil, les pistes 1 et 2 rapportent probablement **plus, pour moins de risque**.
- Ordre conseillé : pistes 1 → 2 (sûres, mesurables, une fonction à la fois), puis 3, puis la régénération.

## Piste 1 faite (2026-11-20, sur `main`)

`sub_8282D920` en code PC : `port/src/native/wwe12_native_vmx.cpp`, avec la cvar `wwe12_native_vmx` (coupée par
défaut) et le contrôle `wwe12_native_vmx_check`. Commits fb4a1f2 et ad637ff.
- **Contrôle** : 0 différence sur 12 248 352 appels (match complet, petit PC simulé), une fois reproduit un défaut du
  code généré : la 1re demi-valeur perd son signe (elle est écrite dans la moitié haute du mot dont le signe est lu
  ensuite).
- **Vitesse** (petit PC simulé, une passe chacune) : jeu entier 14,1 → 13,7 ms par image en match, tous les fils
  16,4 → 15,6 ms. Environ −0,2 à −0,4 ms, moins que l'estimation de 1 ms.
- Aussi sur `main` : la ligne `[perf] cpu per frame by thread (ms)` (`wwe12_thread_cpu.cpp`, `GetThreadTimes`),
  sans le biais de l'échantillonneur.

## Piste 2 : plan (déformation des catcheurs en code PC)

**Le répartiteur** `sub_821E8788` (fil `F8000074`, sous verrou `RtlEnterCriticalSection`) appelle selon le type de
maillage : `sub_821E6AE0` (320 o), **`sub_821E6C20` (544 o, 54 % du fil)**, `sub_821E6E40` (688 o, 4,5 %),
`sub_821E70F0` (824 o, 1,8 %). Un autre chemin, `sub_821E85B8`, appelle `sub_821E5D08` (416 o) et `sub_821E7540`
(1 192 o) : ils n'apparaissent presque pas dans l'échantillonnage. **On commence par `sub_821E6C20` seule**, on
mesure, puis `sub_821E6E40` / `sub_821E70F0` seulement si la ligne par fil montre qu'elles comptent encore.

**`sub_821E6C20`, lue dans le code généré** (`port/generated/default/wwe12_recomp.65.cpp`) :
- **Entrées** :
  - `r4` = description du maillage : `+0` nombre de sommets (int) ; `+104` pointeur vers le pointeur des sommets
    source, de 28 octets (position xyz, normale xyz, 4 octets non lus) ; `+108` fiches d'os, 16 octets par sommet
    (octet `+0` os A, float `+4` poids A, octet `+8` os B ; 255 = pas d'os) ; `+112` les UV, 2 floats par sommet ;
  - `r5` = matrices des os, 64 octets chacune (4 lignes de 4 floats) ;
  - `r6` = sommets de sortie, 28 octets.
- **Calcul par sommet** :
  - `os A` : position = ligne0·x + ligne1·y + ligne2·z + ligne3, normale = ligne0·nx + ligne1·ny + ligne2·nz, les
    deux × poids A ;
  - `os B` : pareil avec le poids `1 − A` (`fsubs` sur la constante `f30`, ou `f30 − f31` si A est absent) ;
  - somme des deux. Les os absents comptent 0.
- **Sorties** :
  - position xyz (12 o) et normale xyz (12 o), écrites float par float (`stvewx`) ;
  - UV en 2 demi-flottants par `sub_8282D920`, en ligne, avec son défaut de signe ;
  - rien d'autre en mémoire qu'on lise ensuite. Les registres non volatils sont rendus tels quels.
- **Exactitude** : le code généré fait `mul` puis `add` séparés (pas de FMA), en float, avec le mode « flush » allumé
  (`enableFlushModeUnconditional` avant les calculs vectoriels). La soustraction `1 − A` est faite en double puis
  arrondie en float, avec le flush éteint. Le code PC refait **exactement ces opérations, dans le même ordre**
  (SSE `_mm_mul_ps` / `_mm_add_ps`, même MXCSR). Les constantes `f30` / `f31` sont lues dans la mémoire du jeu
  comme l'original (`0x8211B034`, `0x82000AD8`).
- **Contrôle** (`wwe12_native_skin_check`), à chaque appel :
  1. copier le tampon de sortie (nombre × 28 octets) et les fiches ;
  2. lancer l'original, garder son résultat ;
  3. remettre la mémoire comme avant, lancer la version PC ;
  4. comparer octet par octet le tampon de sortie, ainsi que `r1`, les registres non volatils (r14-r31, f14-f31,
     v64-v127) et le mode flush ;
  5. garder le résultat du jeu dans tous les cas, et journaliser le premier écart (sommet, os, valeurs).
  - Les registres volatils (r3-r12, f0-f13, v0-v63) ne sont pas comparés : l'appelant ne les relit pas, d'après
    l'ABI. À vérifier une fois dans `sub_821E8788`, après l'appel.
- **Cvar** `wwe12_native_skin` (coupée par défaut). L'original reste appelable (`__imp__sub_821E6C20`).
- **Critères** : 0 différence sur un match complet au petit PC simulé, puis sur un Elimination Chamber (6 catcheurs).
  Ensuite seulement, la mesure off / on.
- **Gain espéré** : la fonction fait ~54 % du fil de déformation. Avec SSE natif, sans l'émulation des
  chargements non alignés ni les bascules de MXCSR, on peut viser ×3 à ×5 sur cette part. Soit environ
  **1-2 ms de CPU par image** sur le petit PC, à confirmer par la ligne par fil (`F8000074`).
- **Effort** : 4-6 h pour `sub_821E6C20` et son contrôle, plus 1-2 h par variante si utile.
- **Commits** : (1) le contrôle seul, avec la version PC coupée ; (2) chaque variante à part.

## Pour une prochaine mesure

- Mettre l'échantillonneur **hors des 2 cœurs du jeu**, ou en priorité « time critical », pour ne plus voir surtout les
  attentes.
- Mieux encore, et sans biais : une ligne `[perf]` avec le **temps CPU de chaque fil nommé** (`GetThreadTimes`, toutes
  les 10 s). C'est une petite sonde d'environ 1 h.
