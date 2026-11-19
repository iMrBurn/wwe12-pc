# Rendu 2.0 : un rendu vraiment natif (branche `2.0-natif`)

Conversation Rendu, commencé le 2026-11-19 à la demande de Main (l'utilisateur veut travailler la 2.0 maintenant).
Base : `docs/etude_jarrod_v040.md` et `docs/couches.md`. Travail sur la branche `2.0-natif` (créée depuis `main` à
f83429f), dans le dossier à part `Documents\WWE12-PC\wwe12-pc-2.0` (worktree git) : le dossier partagé reste sur `main`
pour les autres conversations.

## État (2026-11-19)

- **Lecture seule jusqu'ici** : rien compilé, rien lancé.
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
