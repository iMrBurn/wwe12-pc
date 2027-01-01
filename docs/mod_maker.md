# Mod Maker de WWE '12 : état actuel (résumé du 2026-11-12)

Résumé de l'état actuel. Les sections « 1.3 » (2026-11-10 / 11) sont les plus récentes et priment sur les anciennes.
Docs liés : prises ajoutées `docs/prises_svr11.md`, prises / entrées / musiques des autres jeux `docs/plan_movesets.md`,
SvR 2007-2010 `docs/plan_svr_anciens.md`, limites du nombre de mods `docs/mod_maker_limites.md`.

**Nouveauté du 2026-11-18 (commit local, page AIDE à jour, vu en jeu à la taille et à la main ; images des titres des
menus ajoutées à la page)** : CEINTURES ET ARMES > « Porter une
ceinture d'un autre jeu » (`belt_port.h`, mod `type=belt`) - détail au § 9.

**Nouveautés du 2026-11-17 (après le zip 1.4.0, commits locaux ; page AIDE à jour)** :
- Catcheurs ajoutés : jusqu'à 190, tous à l'écran de choix (lignes de remplissage dans la liste du pack ; places 231 et
  289 exclues) - `docs/mod_maker_limites.md`. Entrées tag team : 43 places (757-769 puis 770-799).
- Créer une entrée : les entrées des mods ne sont plus dans la liste MUSIC (muettes, retour de Jay).
- MOVES & ENTRANCES : bouton « Mettre sa musique seule dans le dossier music » (.wav, USER PLAYLIST).
- VIDÉOS : ruban et mur pour une nouvelle vidéo, et « Celui d'un catcheur du jeu » dans les deux modes (Max Matus).
- Objets des entrées SvR apportés et convertis (modèle, shaders, mouvement à os) : tunnel de MVP SvR 2008, micro de
  Kennedy SvR 2010 ; restes listés au § des entrées (caisses noires, rideau immobile par choix, pas de flammes 2008).

## 1. Principe, crédits, programmes

- **Base : le Mod Maker de Kaiko** (portage SvR 2011, dépôt https://github.com/KaikoClanworth1/wwe-svr2011-pc,
  `port/modmaker/`) ; son accord : « feel FREE to use my mod maker as a base… as credit is given ». Crédit obligatoire
  (readme, page AIDE / À propos, launcher, `README`). Son dépôt n'a pas de fichier LICENSE ; des pièces reprises sont
  créditées « MIT » dans ce document (pages MOVES & ENTRANCES, aperçu complet, écran des arènes). Ses outils Python
  (`Desktop\SVR 2011 KAIKO\Mod Maker Tools`) servent de référence. Avant de reprendre du code tiers : relecture et accord
  de l'utilisateur.
- **Deux programmes** : **`WWE12 Mod Maker.exe`** (`port/src/modmaker/modmaker.cpp`, `wwe12_modmaker`) *fabrique* les
  mods ; **le launcher** (`port/src/launcher/mods.h`, page MODS, bouton « Ouvrir le Mod Maker ») les *installe, active,
  désactive, supprime*. `tools/package.ps1` met le Mod Maker dans le zip. Jamais de données du jeu dans le Mod Maker ni
  dans le dépôt : il lit les fichiers du joueur.
- **Lecteurs d'archives** de Kaiko (`port/src/modmaker/svrfmt/` : `archive`, `pac`, `texture`, `jboy`, `xcompress.cpp`
  sur `lzxd.c`) : EPAC/EPK8, PACH, BPE, ZLIB, xcompress, HSPC/SHDC. Aussi compilés dans le jeu (bouchon
  `SVRFMT_NO_XCOMPRESS`). Le Mod Maker est compilé avec `SVRFMT_INFLATE`.

## 2. Format des mods et installation

- **`.svrmod`** = zip (stored ou deflate, CRC vérifiés ; chemins `..`, `:`, absolus, zip64, chiffrés refusés) avec
  `manifest.txt` (clé=valeur UTF-8 : `type=`, `id=` nettoyé `[A-Za-z0-9_.-]`, `name=`, `author=`, `version=`,
  `made_with=`, `needs=`). **`game=wwe12` obligatoire** (un mod de Kaiko est refusé).
- **Rangement** : `mods\.svrmods\<Type>\<id>\` (dépaqueté dans `.incoming` puis renommé) ; fichier `disabled` = mod
  désactivé. Les fichiers sous `files/` (chemins du disque) sont posés dans `mods\<chemin>` en liens physiques,
  `mods\.svrmods\deployed.txt` les liste ; les fichiers mis à la main ne sont jamais remplacés ; deux mods sur un même
  fichier : le premier (type puis nom de dossier) gagne, conflit signalé.
- **Types** : `files`, `media`, `textures` (images vers `textures\<id>\`), `arena` (`arena/`), `superstar`
  (`superstar/`), `attire` (`attire/`), `moves` (dossier `Moves`), `signs`, `background`.
- **Dans le jeu** : dossier `mods` à côté de l'exe (patch SDK `rexglue-sdk-overlay.patch`, `MountModsOverlay` dans
  `wwe12_app.h`) ; arènes ajoutées montées avant (`Wwe12MountArenaSlots`) ; catcheurs, tenues, prises, médias dans le
  **pack DLC maison `WWE12PCMODS`** fait au démarrage (`port/src/native/wwe12_superstar_mods.cpp`, recette
  `port/src/modmaker/superstar_pack.h`, après `Wwe12InstallDlc`).
- **Jouer sans mods** (launcher, page JOUER) : `--wwe12_no_mods=true` coupe `wwe12_texture_packs`,
  `wwe12_superstar_mods`, `wwe12_entrance_mods`, ne monte ni `mods` ni les arènes ajoutées (vérifié une fois le
  2026-10-30). Limite : le pack déjà fait reste lu comme un DLC (catcheurs ajoutés figés).
- **Signaler un problème** (launcher, À PROPOS) : zip `WWE12-PC-report-AAAAMMJJ-HHMM.zip` sur le Bureau.

## 3. Réglages (cvars) et fichiers dans Documents\wwe12

| Cvar | Défaut | Rôle |
|---|---|---|
| `wwe12_texture_dump` | false | dump des textures dans `texture_dumps\` |
| `wwe12_texture_packs` | true | remplacements sous `textures\` |
| `wwe12_superstar_mods` | true | pack WWE12PCMODS (catcheurs, tenues, prises, médias) |
| `wwe12_superstar_roster_fix` | | recopie fiche et prises du mod dans la sauvegarde |
| `wwe12_entrance_mods` | | entrées / victoires portées |
| `wwe12_added_moves` | **false** | prises ajoutées d'autres jeux (coupées depuis le 2026-11-10) |
| `wwe12_heap_grow` | « 12:16384@45,15:4096@25 » | tas 15 agrandi dès 25 superstars ajoutées, tas 12 dès 45 (`wwe12_heap_probe.cpp`, 2026-12-11) |
| `wwe12_no_mods` | | jouer sans mods |
| `wwe12_arena_pages_test` | | 2e page de test des arènes |
| `wwe12_belt_fit`, `wwe12_belt_length` | | ceintures (entrent dans la clé du cache des entrées) |
| `wwe12_dir_log`, `wwe12_entrance_list_log` | | journaux du répertoire / des listes de Créer une entrée |
| sondes `wwe12_roster_probe`, `wwe12_story_probe` (défaut false), `wwe12_moves_probe`, `wwe12_down_probe` | | études |

Fichiers du jeu (`Documents\wwe12`) : `arena_slots\` (+ `cache.txt`), `arena_movies\` (copie d'`evtmov.pac`),
`entrance_slots\` (+ `cache.txt`), `pack_movies\`, `menu_background\`, `added_videos\` + `added_videos.txt`,
`superstar_slots.txt`, `superstar_movies.txt`, `belts.txt`, `moves_mods.txt`, `moves_applied.txt`, `mods_warning.txt`,
`SaveBackups\` (10 copies), `WWE12PCMODS\wwe12pc_stars.txt` et `wwe12pc_stamp.txt`. Mod Maker : `modmaker_discs.txt`
(lignes de disques, `DLC|chemin` pour le dossier commun, `DLC <titre>|chemin` pour les DLC d'un jeu), `modmaker_bink2.txt`. Test sans risque : `tools/dev/lancer_isole.bat`
(`--user_data_root %USERPROFILE%\Documents\wwe12_test`).

## 4. Pages du Mod Maker

ACCUEIL (« PREMIERS PAS (mode simple) »), MES DISQUES (`game_discs.h`), ARÈNES (`arena_page.h` : Nouvelle arène,
Retoucher, Autre fichier, Vue 3D, Éditeur 3D), CATCHEURS (`superstar_page.h`), NOUVEAU CATCHEUR (`new_star_page.h`,
projets `.wwe12proj`), PRISES & ENTRÉES / MOVES & ENTRANCES (`moves_page.h`), VIDÉOS (`media.h`), MÉDIA
(`media_page.h`), TEXTURES, PANCARTES (`signs_page.h`), FONDS DU MENU (`backgrounds_page.h`), CEINTURES ET ARMES
(`objects_page.h`), CAW (`caw_page.h`), FICHIERS DU JEU (`pac_page.h`), REGARDER (`look_page.h`), VÉRIFIER LES MODS
(`mod_doctor.h`), AIDE (guides pour toutes les pages, crédits). Aides de test : `WWE12_MM_PAGE=<n>` (9 animations,
6 prises), `WWE12_MM_ANIM`, `WWE12_MM_MOVES`, `WWE12_MM_PORT=<titre hex>,<n°>`, `WWE12_MM_PLAYNEW=1`, `WWE12_MM_WATCH*`.

- **MES DISQUES** : autres jeux du joueur (ISO ou dossier), reconnus par le numéro de titre du `default.xex` (SvR 2011
  5451085D, WWE '13 545108B4, 2K14 545408B2, 2K15 545408B6, 2K16 315A07D2, 2K17 545408BA ; SvR 2007-2010 : voir
  `docs/plan_svr_anciens.md`) ; « Chercher mes disques » (3 niveaux) ; « + DLC » sur la ligne de chaque jeu (2026-12-12, demande de l'utilisateur : plus de dossier spécial à faire ; des fichiers de paquets ou des dossiers, là où ils sont, autant qu'on veut ; un paquet va à son jeu d'après son en-tête, un dossier extrait au jeu de la ligne) et toujours le « Dossier commun des DLC (facultatif)... » (`dlc.h`, `stfs.h` :
  paquets « LIVE » / « CON » ou extraits ; DLC lus comme le disque, `Read` le disque d'abord, `ReadAll` toutes les
  copies). Rien n'est copié.
  **WWE 2K19 PC (2027-01-01)** : bloc « PC », on choisit le dossier d'installation du joueur (lu seulement) ; NOUVEAU CATCHEUR, apparence « 2K19 (PC) » : catcheur, tenue, portrait. Pas encore vu en jeu. Détails : `docs/etude_2k19_mod_maker.md`.
  **PS2 (2.0, d'après Kaiko, MIT)** : bloc « PlayStation 2 » (10 jeux, de Just Bring It à SvR 2011 PS2), ISO 9660 ou dossier, reconnus par le numéro de série de `SYSTEM.CNF` (identifiants à nous `5032000N`) ; « non réglé » / « Choisir... » par ligne ; recherche en arrière-plan avec barre. Ce qui vient d'un disque PS2 reste à usage perso, jamais partagé. Ce qu'on peut en tirer : voir `docs/etude_sources_ps2_mod_maker_2_0.md`.
  **Lot 1 (entrées PS2 SvR 2007-2010)** : « Ajouter une entrée » prend ces disques ; `svr_old_entrance.h` lit les DPAC / DPK8 et les scripts en ordre PS2 (`ParseEvpPs2`), règles du jeu 360 (`Rules360`) ; sans noms ni objets propres ; mod marqué `private=1`. Vérifié sur des disques PS2 fabriqués depuis les 360 (scripts identiques, pistes identiques sauf le remplissage de zéros des entrées PS2). **Vérifié le 2026-12-07 sur les ISO PS2 PAL de l'utilisateur** contre ses ISO 360 : scripts identiques (2007 147/147, 2008 138/138, 2009 167/167, 2010 210/210), pistes identiques en 2007 (le remplissage de la dernière piste retiré, `ConvertEvt(..., ps2)`), 2008 136/138, 2009 167/167 ; 2010 : pistes PS2 allégées (valides, différentes). Entrées refusées : les mêmes que sur 360. Les 10 ISO PS2 sont reconnues (numéro de série) et lues.

  **Lot 2 (catcheurs PS2, 2026-12-07)** : NOUVEAU CATCHEUR, apparence « PS2 » : on choisit un disque PS2 de MES DISQUES, puis le catcheur (noms lus dans les fiches CHAR du jeu, `ps2_star::Names`) et sa tenue ; la liste est lue en arrière-plan avec une barre. `ps2_star.h` (d'après `ps2_char.py` de Kaiko, MIT) lit CH.PAC (DPAC / DPK8), les modèles YOBJ, les images RTX3 / TIM2 ; `ToSource` en fait une `fbx_star::detail::Source` et `fbx_star::SourceToAttire` (l'import FBX coupé en deux : `LoadFbx` + `SourceToAttire`) pose et met à la taille sur le squelette de la base, une seule image de couleur. Le cou n'est pas tourné (`Source::no_aim`, sinon la tête de HCTP / SYM part en arrière) ; superpositions de sang / pansement retirées ; une maille par image. Mod marqué `private=1`. Vérifié hors jeu sur les 10 ISO PAL : 53 à 82 catcheurs nommés par jeu, rendus de face corrects (Kane 2008, Undertaker HCTP / SYM / 2011, RVD 2004 / 2006, Kane JBI). Limites : pas d'accessoires d'entrée. **Corrigé le 2026-12-28** (Carlito de SvR 2006, signalé par un joueur : vu en jeu à l'envers) : 1) les normales PS2 rentrent dans le corps comme celles de SvR 2011 ; `ToSource` les donne maintenant sortantes (`flip_n`), sinon **tous** les catcheurs PS2 sortaient retournés comme un gant (dos vu à travers le torse) ; 2) cheveux et cils découpés (`CutOut`, règles de Kaiko) mis sur le modèle de cheveux 10000 de la base, alpha dans la normal map (base chauve : pleins, avec un avertissement) ; 3) logos et motifs transparents posés sur les vêtements fondus dans la couleur du dessous (`BakeOver`) ; 4) mâchoire et yeux suivent la tête (`face_with_head`) ; 5) UV ramenés bande par bande (coupe afro) ; 6) os `_wNN` de Just Bring It rendus au bon os (bras pliés) ; 7) portrait dessiné à partir du modèle, détouré (`model_portrait.h`, idée de Kaiko : SvR 2006 et suivants n'ont pas d'images de sélection sur le disque). « Une image à vous » : fond uni enlevé tout seul (case pour le garder ; un trou fermé, comme entre un bras et le corps, reste). Vérifié hors jeu : 294 catcheurs de SYM, HCTP, 2006 et 2008 convertis sans échec, 7 comparés au disque ; Carlito de SvR 2006 validé en jeu le 2026-12-28 (entrée, écran VS). Les mods PS2 déjà faits sont à refaire.

  **Musique, vidéo et entrée du catcheur PS2 (2.1, 2026-12-28)** : choisir un catcheur PS2 reprend aussi, tout seul, ce que son disque a de lui.
  - Musique : `ps2_media.h` (`Find`) la trouve (AFS / YAF / dossiers selon le jeu) ; lue par vgmstream, baissée à -18 dBFS si elle est plus forte.
  - Vidéo : `ps2_movie.h`, lecteur MPEG-1 et IPU à nous, puis Bink 1 ; image 4:3 entière étirée sur l'écran, première minute (l'attente au moment de créer va de 15 à 50 s environ).
  - Entrée : `ps2_media::EntranceOf` lit son numéro dans la fiche (JBI +0xE8, SYM +0xE4, HCTP +0xEC, 2004 +0x10C, 2006 PRO +0x128, 2009 +0xE8, 2010 +0x17C ; 2007 / 2008 : 4000 + numéro), puis `entrance_add::Port` en fait une entrée WWE '12 sous un numéro libre, écrite `entrance_own=` dans le mod.
  - Pas repris : le disque SvR 2011 PS2 n'a pas d'entrée lisible ; Undertaker de HCTP (moto) ; les arbitres, commentateurs et quelques catcheurs n'ont ni vidéo ni entrée à eux. Leur entrée reste alors celle choisie sur la page. Objets propres à une entrée PS2 : pas repris, sauf ceux que WWE '12 a aussi.
  - Vérifié hors jeu sur les dix disques : une vidéo par jeu regardée en images, quatre jouées jusqu'au fichier final ; presque toutes les entrées trouvées se convertissent. Vu en jeu le 2026-12-28 (Triple H de HCTP : musique, vidéo, entrée, « ça marche »). Les mods déjà créés sont à refaire.
  - Mains (2026-12-28, d'après `hand_tracks.py` / `svr06_hands.py` de Kaiko) : les doigts restaient ouverts pendant l'entrée. JBI, SYM, HCTP et 2004 changent la forme des mains par événement (op 16) ; les formes sont lues sur le disque du joueur (M.PAC MOT/GAME n° 6, MOT/PTS pour JBI et SYM), 2006 a ses propres pistes. Refait pour toutes les personnes de l'entrée. Vaut aussi pour AJOUTER UNE ENTRÉE. Vu en jeu le 2026-12-28.
  - Bouteille de Triple H : objet 2044 (HCTP, 2004) ou 69 (SYM), devient la 2049 de WWE '12, tenue dans la main droite d'après son propre mouvement (`PropBlock`, événement 188 repris ; au 1er essai elle suivait la trajectoire de l'entrée 102 de WWE '12 et restait au bord de la scène). Même mouvement propre pour les entrées SvR 2006 à 2011 : celle de SvR 2011 tombe à 1 mm de celle de WWE '12. L'eau crachée n'est pas reprise (effet propre à chaque jeu). Vue en jeu le 2026-12-28.
  - Base : comme chez Kaiko (`ps2_port.py`), le catcheur du même nom dans WWE '12 (prises, notes), sinon le catcheur moyen ; une base choisie par le joueur est gardée.
  - Visages figés (limite connue de la 2.1) : SYM à 2006 ont des os de lèvres, paupières et sourcils, aux mêmes noms que WWE '12, mais `ps2_star::ToSource` les rattache à la tête (seuls la mâchoire et les yeux sont gardés) ; JBI n'a qu'un os de tête. Piste : les garder (`Parent2011`, noms de `TargetBones`), puis vérifier en jeu que le visage ne se déforme pas (articulations à quelques cm).
  L'entrée PS2 reste cochée d'office ; décochée, c'est celle de la base.
  - Noms des entrées de Just Bring It corrigés à partir du n° 18 (la liste suivait l'ordre du programme, pas celui des fiches).

  **Lot 3, partie 1 (entrées HCTP / SvR 2004, 2026-12-07)** : AJOUTER UNE ENTRÉE propose Here Comes the Pain et SvR 2004 (PS2). `ps2_old_entrance.h` (d'après `hctp_entrance.py` / `hctp_motion.py` de Kaiko, MIT) lit PAC/EVTENT.PAC (scripts SEVP, pistes EVET), nomme les entrées depuis PAC/MOVES.PAC et en fait une entrée SvR 2011 (poses ré-encodées, scène et rampe surélevées de HCTP ramenées au sol, caméras 29 octets, événements gardés seulement quand 2011 fait la même chose, segment 0 de HCTP coupé à la première coupe caméra, SvR 2004 : sous-scènes regroupées en 5 segments) ; `svr_scenes` la finit en WWE '12 comme une SvR 2007-2010. Nos ajouts : pas de piste vide dans la banque (elle prenait les octets de la suivante, SvR 2004 3155) ; dans `svr11_entrance.h`, les positions du bassin triées quand une clé est atteinte après la suivante (pas de temps négatif) et l'échelle d'une piste de cordes sans biais agrandie si la première clé dépasse un s16 (seulement là où ça échouait avant). Vérifié hors jeu sur les ISO PAL : HCTP 181 / 185 entrées faites WWE '12 (les 4 entrées en moto refusées pour l'instant), SvR 2004 96 / 96. Limites : pas de mains animées (HCTP change les mains par événement), pas d'accessoires propres, pas de parties Create-An-Entrance. Mod `private=1`. Pas encore vu en jeu.

  **Lot 3, partie 2 (entrées Just Bring It / Shut Your Mouth, 2026-12-07)** : AJOUTER UNE ENTRÉE propose aussi ces deux jeux PS2. Même fichier (`ps2_old_entrance.h`, d'après `sym_entrance.py` / `jbi_entrance.py` de Kaiko, MIT) : SYM lit PAC/EVTENT.PAC (script compact ENTR/SYDT, noms dans PAC/MOVES.PAC), JBI lit EN3.PAC à la racine (script texte par entrée, noms tirés des tables de l'exécutable : roster, équipes). Les flux d'images « par demi-mots » sont recadrés au format HCTP, les positions relatives à chaque prise sont posées dans l'arène (rotation du bassin comprise), la scène surélevée ramenée au sol, une prise par segment 2011 choisie selon où est l'entrant (intro cachée, scène, rampe, bord du ring, ring ; prises en double écartées), puis la suite est celle de HCTP. Vérifié hors jeu sur les ISO PAL : SYM 114 / 114 et JBI 348 / 348 entrées faites WWE '12. Limites : une seule caméra (SYM en a une de rechange), pas de mains animées, seul accessoire gardé : la ceinture tenue (SYM 172 → 2014). Mod `private=1`. Pas encore vu en jeu.

  **Lot 3, partie 3 (entrées SvR 2006, 2026-12-07)** : AJOUTER UNE ENTRÉE propose SvR 2006 (PS2). `ps2_old_entrance.h` (d'après `svr06_entrance.py` de Kaiko, MIT) lit PAC/EVT.PAC (scripts EVTS au format SvR 2007 en ordre PS2, banques EVNT au format HCTP) et applique les règles de SvR 2007 : figurants génériques, ceinture 2021 → 5009, enregistrement de musique (type 9) retiré, 21 cases par objet, poses ré-encodées, caméras déjà au format 2011, événements de taille différente (ops 24 / 65 / 185) retirés, intro d'une image ajoutée quand 2006 n'en a pas. Notre ajout : les positions des personnages descendues de 12 comme notre chemin SvR 2007 (même repère « depuis le tapis » : les mêmes entrées lisent les mêmes cases sur les deux disques PS2, sol 12, objet 6 à 50) ; une première clé caméra en fondu dès l'image 0 (4023, segment 4) devient une coupe, l'étape WWE '12 voulant une clé à l'image 0. Vérifié hors jeu sur l'ISO PAL : 93 / 93 entrées faites WWE '12. Limites : pas de mains ni de visage de 2006 (ceux de WWE '12 par défaut), pas de pyro (particules PS2). Mod `private=1`. Pas encore vu en jeu.

  **Partager un mod (2026-12-07, go de l'utilisateur relayé par la Main)** : VÉRIFIER LES MODS > « Partager un mod (.svrmod)... » (`share_mod.h`). Le Mod Maker lit le mod et refuse : `private=1`, un programme / script, un fichier du jeu qui n'est jamais une création (.xex, .xexp, .iso, banques de sons Xbox), un fichier identique octet pour octet à celui du jeu du joueur au même chemin (ou sous files/), plus de 50 Mo ; avertit dès 25 Mo (envoi web GitHub). Puis il écrit `Documents\wwe12\shared_mods\<id>\` : le .svrmod, `preview.jpg` (256 px, 64 Ko au plus, image du mod ou choisie), `index_entry.json` (format 1 de `../common/community_index.h`, SHA-256 du même code, relue par `community::ParseIndex`) et `HOW_TO_SHARE.txt`, ouvre le dossier, et la page d'envoi si `kUploadUrl` est remplie (vide pour l'instant). Rien n'est lu ni envoyé sur Internet. Guide public : `docs/SHARING_MODS.md`. Testé hors interface sur les mods de test du Launcher et deux mods faits pour l'occasion ; écran pas encore vu.
- **FICHIERS DU JEU** : arbre EPAC / PACH, aperçu, export ; « Remplacer... » puis mod `type=files` ou « Enregistrer
  l'archive sous... ». **Écriture en place** (`pac_page::Browser::InPlace`) : chaque entrée de premier niveau garde son
  début et sa taille (le jeu trouve les entrées par `plist360.arc`) ; une entrée plus grosse est refusée ; BPE
  recompressé par `bpe_like::EncodeLike`. XMemCompress refusé.
- **REGARDER > Images du jeu** (2026-11-28) : chaque image peut être remplacée par une image du joueur (bouton ou
  fichier déposé sur la fenêtre, `file_drop.h`), à la taille du jeu (remplir / tout montrer / étirer), puis mise dans un
  pack `type=textures` (`textures/<nom>_<empreinte>.dds`, empreinte `objects_page::GameHash`). Pas encore vu en jeu.
  Étude : `docs/etude_import_images_mod_maker_2_0.md`. 2026-12-07 : test hors jeu sur les fichiers du jeu (une PNG
  → les 9 catégories : DDS DXT5 à la taille du jeu, chaîne de mipmaps complète, empreinte du nom = celle du jeu) ;
  nouvelle catégorie **icônes de la grille des catcheurs** (`menuHD.pac` MENU/SSFD, 70 DDS 64 × 64 par numéro de
  catcheur) ; `TIMG` n'est pas les logos des shows mais l'écran de l'historique des titres (fonds BG_* des ceintures,
  lignes du classement), renommé ; les logos des shows sont dans `USEI` (page IMAGES DE L'UNIVERS).
- **Glisser-déposer partout** (2026-12-07) : une image déposée sur un bouton « Une image... / Remplacer... /
  Choisir l'image... » (MÉDIA, PANCARTES, FONDS DU MENU, IMAGES DE L'UNIVERS, ARÈNES : bannière, écran VS, textures,
  CAW, CEINTURES ET ARMES, NOUVEAU CATCHEUR, CATCHEUR : render et remplacement, écrans d'entrée) fait comme si on
  l'avait choisie : `file_drop::OnItem` garde le fichier, `arena_page::PickOpen` / `screens_ui` le rendent sans
  ouvrir la fenêtre. Pas sur un bouton grisé ; infobulle « ou déposez une image dessus ».
- **VÉRIFIER LES MODS** (d'après `mod_check.cpp` de Kaiko) : base absente, modèle illisible, NaN, plus de 20 os par
  maillage, vidéo pas en Bink 1, arène de plus de 12,5 Mo, bannière pas en 256 × 128, deux mods sur le même fichier ou
  la même tenue, numéros gardés pour des mods partis… avec boutons de réparation (dont « Retirer du pack »).

## 5. Textures

- Jeu : `port/src/native/wwe12_texture_packs.{h,cpp}`, branché dans `native_texture_mirror.cpp` (`Build2DMirror`) ;
  empreinte = XXH3 des blocs de l'image de base dépliés (DXT1/3/5, 8:8:8:8, textures 2D). Dump :
  `texture_dumps\<l>x<h>_<dxt1|dxt3|dxt5|rgba>_<empreinte>.png`. Packs : tout `.png`/`.dds` sous `textures\` dont le
  nom finit par `_<empreinte 16 hex>`, à toute taille ; lecture synchrone au premier affichage. Vu en jeu.
- L'empreinte calculée depuis un DDS de svrfmt est la même que celle des captures du jeu (ceintures et armes sans
  capture).

## 6. Vidéos d'entrée et médias

- **`movies\titantron\<nnn>.bik`** (Bink 1 `BIKi`, 320 × 320, 29,97 i/s) : haut 320 × 220 = titantron, bas 320 × 100 =
  minitron ; nnn = numéro de vidéo (celui du catcheur ; vidéos sans fiche listées « Video <nnn> »). Page VIDÉOS
  (`media::EntranceVideos`, `media::MovieEditor`) : titantron et minitron séparés, taille 320 / 640 / 1024 (vu en jeu),
  « Chercher sa vidéo dans mes autres jeux », ruban et mur d'un catcheur du jeu. Encodeur Bink au débit des vidéos du
  jeu (≤ ~24 Ko par image en moyenne, ≤ 100 Ko par image) ; ruban et mur ≥ 180 images et ≤ 1,8 Mo ; musiques en
  48 kHz ; le jeu laisse de côté une vidéo hors normes.
- **Nouvelles vidéos dans Créer une entrée (1.3, 2026-11-11, pas encore vu en jeu)** : page VIDÉOS « Ajouter une
  nouvelle vidéo (Créer une entrée) » + nom → `titantron_add=<NOM>` et `media/titantron_add.bik`. Jeu
  (`MountAddedVideos`) : numéro libre pris de 899 vers le bas, gardé dans `added_videos.txt`, servi depuis
  `added_videos\movies\titantron\NNN.bik`, ajouté à la liste MOVIE (remplie par `sub_829F9F90`, genre 0). Corrigé : un
  catcheur ajouté y était sous le numéro de son entrée (Jey Uso 498), maintenant sous celui de sa vidéo (104).
  **Ruban et mur d'une nouvelle vidéo (2026-11-17, suggestion de Max Matus sur Discord, vu hors jeu seulement)** :
  `media/screens/ribbon_add.bik` / `wall_add.bik` dans le mod ; le jeu les sert sous le numéro donné à la vidéo
  (`Wwe12AddedVideoNumber`, même boucle que `ribbon_NNN.bik`) ; `added_videos.txt` ajouté à la clé du cache des
  entrées. Choix « Celui d'un catcheur du jeu » (ruban / mur de `evtmov.pac` MVSB / MVSW, ex. le mur de Natalya)
  dans les deux modes de la page (`screens_ui::ScreenChoice::SetGameStars`, lus une fois : `LoadGameScreens`).
  Pas encore vu : qu'une entrée créée avec cette vidéo montre bien son ruban et son mur en match.
- **Vidéos des autres jeux** : SvR (Bink 1) copiées ; WWE '13 / 2K par notre lecteur Bink 2 (`docs/plan_movesets.md`),
  RAD Video Tools (`radvideo64.exe BinkConv`, bureau Windows caché) ou ffmpeg de Librempeg en secours, jamais la DLL
  d'un jeu. 2K15-2K17 : une image 16:9 écrasée dans 320 × 320 → convertie en 512 × 288 ; 2K17 minitron `pac\mov\ss_mini`.
- **MÉDIA** : portrait (SSFA/B/C HD et SD, vu en jeu) et musique d'entrée d'un catcheur du jeu (`media/music/NNN.mp3`,
  copiée au démarrage dans `music`, à choisir dans Créer une entrée). Remplacer le thème d'un catcheur du jeu : pas fait.
- **MÉDIA, nom annoncé** (2.1, 2026-12-27, **à essayer en jeu**) : `media/names/NNN.wav` (catcheur du jeu) ou
  `media/names/<dossier du mod>.wav` (catcheur ajouté, numéro lu dans `superstar_slots.txt`). Le Mod Maker décode le MP3
  (vgmstream), coupe les silences, 30 s au plus, pic à -7 dB (niveau des voix du jeu) puis le réglage du volume. Dans le
  jeu : `wwe12_announcer_names.cpp` (cvar `wwe12_announcer_names`, OFF tant que pas essayé). Remplace la
  présentation complète à l'entrée, le nom seul (équipe, victoire) et la voix de Ricardo Rodriguez pour Del Rio (322).
  Pas les équipes nommées, ni les commentateurs, ni les catcheurs créés. PC seulement. Idée de Kaiko (`voice=`).

## 7. Arènes

### Retoucher / remplacer
- Images des paquets 400-402, 32010... (remplacer au format de l'originale, exporter PNG) ; **Couleurs du ring**
  (cordes `ar_rop01`, coins `rin_tb00` / `rin_tb20`, poteaux `rin_pos00` / `rin_pos01` ; vu en jeu). Remplacer garde la
  **taille d'origine** du `bgNN.pac` : `Arena::Fit` retire le mip 0 des plus grandes images (jamais `titan`, `tron`,
  `mov`, `light`, `lgt`).
- **Éditeur 3D** (`arena_edit.h`) : déplacer / tourner / cacher (1 km sous le sol) un objet (ce sont les sommets et
  sphères qui bougent), Dupliquer (`AddCopy`, numéros libres 39-99 puis 300-799 ; 950-999 = ring, pièces 951-980 retirées
  de la liste), « Ajouter un objet 3D (OBJ, FBX)... » (`mesh_import.h`, retiré si l'arène dépasse sa place ; pas encore
  vu en jeu), « Exporter en OBJ ». Vu en jeu : barrière soulevée, copiée.
- **Calques** (2026-12-06, pas encore vu en jeu) : pour chaque objet ou tout un calque, « Toujours / Entrée seulement /
  Match seulement » = mots `e` / `g` de la table 50001 (`Arena::SetShown`, les autres mots comme `pe`, `xg` restent).
  Calques nommés de l'éditeur (montrer / cacher dans la vue, liste filtrée) gardés dans l'arène en lignes de
  commentaire à la fin de 50001 : `//@layer <nom>|<n°> <n°>...` (après l'explication de Yuke ; le jeu ne s'en sert
  pas). Vérifié hors du jeu sur bg11 (écrit, relu, défait).
- **Vue 3D** (`arena_view.h`, D3D11) : maillages WWE '12 de 0xB8 octets ; table 50001 (`r` miroir, `a` additif, `m(n)`
  écarté, `e` / `g`) ; brumes (`z` sans `a`) non dessinées.

### Nouvelles arènes (sans remplacer)
- Mod : `slot=new`, `base=NN`, `arena/arena.pac` (un `bgNN.pac` complet), `arena/banner.dds` (256 × 128 DXT5 sans
  mips, 32 896 octets), facultatifs `card_mb.pac`, `card_mf.pac`, `etex_hd.pac`, `transition.bik`. Jusqu'à 35 (les 35
  `CAR_dummyNN` libres de `menu/MatchHD.pac` MLYE/MUPA). **Place d'une arène ajoutée = 12,5 Mo** (limite : tas 12,
  ≈ 18,7 Mo, taille + 5 Mo libres).
- Jeu (`port/src/native/wwe12_arena_pages.cpp`) : pages après celles du jeu (21 cases, LB / RB, « LB PAGE 1 / 2 RB »,
  nom de l'arène sous le curseur ; vu en jeu) ; numéros fictifs 150 + n ; `sub_825A56C8` rend le numéro de la base ;
  `bgNN.pac` de la base réécrit au choix (`Serve`, `bgNN.pac.current`) ; le répertoire (`sub_827F29F0` accroché) répond
  à `/STG/00NN` (enregistrement STG compté à partir de 0x4000), `/MLYE/MUPA`, `/MLYE/MBnn`, `/MENU/MnnF`, `/ETEX/00NN`,
  `/MOVT/M0NN`.
- **Écran VS d'une arène sur la même base** (corrigé, vu en jeu, 2026-10-26) : numéro de scène oublié (-1) et demande
  `/MLYE/MB<base>` réécrite en `MB21` / `MB22`. **Même base via le menu principal (2026-11-11, pas vérifié en jeu)** :
  +36 du chargeur (`*0x8322DD48`, `sub_8268B960`) remis à -1. Piège : base verrouillée dans la sauvegarde → thème
  « /MLYE/MB-1 », écran de SmackDown.
- **ECW de SvR 2011 livrée avec le jeu (2026-12-24, décision de l'utilisateur, pas encore vue en jeu)** : l'arène
  ajoutée faite par le Mod Maker (`newarena_bg05_ECW__SvR_2011_`, jouée comme Fatal 4-Way) est dans l'exe (ressource
  103, `port/res/ecw_svr11.bin`, refaite par `tools/pack_ecw_svr11.py <dossier du mod>`). Au démarrage
  (`InstallEcwArena`), écrite une fois dans `mods\.svrmods\Arenas\` comme une installation du launcher ; l'id est noté
  dans `mods\.svrmods\default_arenas.txt` : coupée ou supprimée par le joueur, elle le reste. Pas écrite s'il a déjà
  une ECW de SvR 2011 à lui (dossier `*_ECW__SvR_2011_`). Cvar `wwe12_ecw_arena` (ON). Pas sur Android/iOS pour
  l'instant (ressource absente de la bibliothèque : rien ne se passe). Une copie déjà écrite par le jeu (manifest
  « comes with the game ») est réécrite quand le manifest de l'exe diffère : monter `VERSION` dans le script à chaque
  nouvelle arène (1.1 = couvercles corrigés ci-dessous).
- **Couvercles des écrans (`StageCover`), corrigé 2026-12-24 (essai ECW de l'utilisateur)** : ils reculaient de 3 cm
  dans la direction de la sphère englobante du maillage, or celle des arènes SvR 2011 portées a z = 0 et r = 0
  (défaut du portage, pas corrigé) : couvercles décalés de côté, au ras des écrans, mélangés aux vidéos pendant les
  entrées. Maintenant chaque sommet recule de 3 cm le long de sa normale, du côté opposé au ring vu à 1,5 m. Le
  minitron (806) porte l'image à plat vue de face (u sur la largeur, v sur la hauteur, faces debout) : le long de son
  propre u (ruban ondulé d'ECW) elle était étirée et pliée en morceaux. 803 = 808 et 806 = 807 au même endroit est
  normal (aussi dans les arènes de WWE '12).
- **Univers** : arènes ajoutées retirées (décision de l'utilisateur, 2026-10-26 ; indicateur 0x8324E51C = 1,
  `sub_8253A028`). Créer un scénario : mis de côté. Limite : `MatchSD.pac` (4:3) pas fait.
- **Cache au démarrage (1.3, 2026-11-10, pas de build, pas d'essai en jeu)** : seul le début d'`arena.pac` est lu
  (`ReadHostHead`) ; copies gardées si la clé `InputsKey` (code + fichiers de `mods`) est celle de
  `arena_slots\cache.txt`. Journal « [arena pages] nothing changed since the last start... ».
- **Assistant « Nouvelle arène »** (6 étapes) : départ (Mes disques, ISO, dossier, fichier), base (place, rampe,
  « aussi utilisée par » ; proposée : même rampe), nom et bannière, ce qui est repris, aperçu 3D, terminer (**Tester en
  jeu**). `port13::RampHeight` avertit si les rampes ne concordent pas (WWE '12 : 1,80 m, sauf bg10 Bragging Rights et
  bg13 Royal Rumble au sol, Elimination Chamber 2,73 m).

### Portages
- **WWE '13** (`port13.h`, vu en jeu : Capitol Punishment, Vengeance) : décompresser, `EPK8` → `EPAC`, drapeau 0x804
  effacé ; **50010 de WWE '12** ; ring de WWE '12 (951, 952, 953, 956, 960, 964, 973, 974, 980 ; 981 / 982 enlevés) ;
  61000 de la base ; coins des barricades 390-397 déplacés ; collision de la base (995-999) ; images du ring manquantes
  recopiées du paquet 400 de la base ; écran VS `MB<fichier>` / `M<fichier>F` copiés (`port13::Card`, identique en
  jeu) ; plaques ETEX (`port13::Etex`, ZLIB repassé en BPE) ; bannières MLYE/MUAS (table `port13::kArenas13`).
- **SvR 2011** (`port_svr_arena.h`, vu en jeu : WM 26, Breaking Point, Royal Rumble) : `fade_lightmap00/01` copiées de la
  base (en gris pour les arènes SvR), `rin_ep01` = `rin_ep00`, barricades `ar_fence01_a` à `_f` de la base, nœuds
  `ar_fen*` de 50020 remplacés, boîtes 50020 ×100 ; foule propre (non agrandie, places ×10) ; **vrai écran VS**
  (`SvrCard`, case cochée par défaut) ; **plaques et locator** (`SvrEtex` : images clés AG2D 96 / 44 → 108 octets) ;
  projecteurs mobiles (`m(N)`) retirés ; `yReflect` → `yDefault` ; pièces `g` gardées pendant les entrées.
- **SvR 2007-2010** : voir `docs/plan_svr_anciens.md`. **SvR 2008 / 2009 (2026-11-11, vu en jeu : Judgment Day 2008,
  SmackDown 2009 « nickel »)** :
  - écran VS : `CardWearing` ; 2008 : plaque `mh_jud_fr` dans `hell_fr`, pièce `plate` 640 × 96 (lue à la main,
    `BundleRead` refuse `atb`) ; 2009 : traité pareil, plaque étirée entière ; logo et barre de Hell in a Cell cachés ;
  - plaques d'entrée : place de l'animation SvR (écran de 512, échelle 2,5), image entière, sans `fit`, plaque de
    ville vide ; vu en jeu comme Xenia ;
  - écrans : 2008 titantron = 808, minitron = 806 ; 2009 (vraies images `_titan`) : titantron = le plus haut des deux,
    minitron = l'autre, aussi derrière 806 ; walltron = copie de `sd_anim00` 3 cm devant, en 803 ; caches poussés 3 cm,
    copies 801 / 803 (ids 760+) poussées 6 cm, pas de `StageCover` ; objets `<show>_titan_l` / `<show>_titan<chiffres>`
    retirés ;
  - tapis `ar_dwnmt` renommé `ar_dwnmt01` ; `yBumpMap` → `yBG_BumpMap` avec `sampDiffusePrm` / `sampNormalPrm` /
    `sampSpecularPrm`, brillance retirée (-1), 0,25 / 0,5 (`yDefault` plantait) ; barrière : `ar_fence` de l'arène si
    elle n'a pas `ar_fen_wwe` ;
  - bannières : 2008 `menuHD.pac` MENU/STTX (`Svr07Banner`), 2009 `ScrLayHD.pac` SCRL/LSSE 7001 (`Svr09Banner`) ;
    transition 2008 = logo W (`pac/movie.pac` `MOV /M0we`), 2009 logo WWE (2D) ;
  - reste : marches et table des commentateurs (`bgEtc.pac` WPON, communs ; le jeu ne cherche pas WPON par
    l'annuaire, essai d'images dans l'arène sans effet, retiré), teinte orange des entrées. Planche de contrôle :
    `tools/dev/svr_arenas_sheet.py "<iso>" 2008` → `work/svr_check/svr2008_arenas.png`. Il faut reporter l'arène dans
    le Mod Maker après ces changements.
- **2K14-2K17** (recette de `port13.h`) : entrées « ZLIB » remises en BPE (`port13::PortTree`, plantage WM 31 de 2K16
  sinon) ; écrans vidéo renumérotés par rôle (`port13::ScreensTo12` ; branche 2K14 seulement pour les arènes sans image
  `layout_*`) ; `LedPanelsTo12` ; transitions Bink 2 → Bink 1 320 × 320 avec alpha ; bannières `port13::Banner2K`
  (2K16 / 2K17 `Pbg_NN_*`, 2K15 `PPVbg_<fiche>` puis `arena_<nom>`, 2K14 `kBanners2K14` MLYE/OLFF) ; noms d'arènes
  2K15-2K17 dans `pac\wuniData.pac` (tables « udt »), 2K14 liste `strings2k::kArenas2K14`.
  - Plaques 2K = vidéos (2K16 / 2K17 `pac/mov/bg_locator|bg_name`, 2K15 `evtmov_bg_locate|evtmov_bg_name.pac`, 2K14
    `evtmov3|evtmov2.pac`, Bink 1 avec plan alpha) : `PlateMovie2K`, `bink2::Still`, `PlateCut`, `EtexWearing`
    (modèle WM XXVII, flip-book `Ag2dFlipBook` / `Ag2dPlaceLayer`), `PlateOnScreen` ; texte dans la case :
    `PlateTextFor` (1080p, mesuré par base : base 1 RAW, 2 NXT nom 918, 857 ville dès x = 440, 3 Superstars nom 1105,
    802, 5 Fatal 4-Way nom 1115, 925, 9 Hell in a Cell nom (1145, 928) ville (385, 265) ; autres = base 2).
    Plaques 2K17 vues en jeu ; 2K15 corrigé (noms `*_logo`).
  - Écrans VS : 2K14-2K16 `Card2KOwn` (3000 doublé, `dummy` → 3002, police renommée `font000`, dans le MB01 de WWE '12 ;
    pas encore en jeu) ; 2K17 : ATB0 version 8, reste à l'écran habillé, trouvé par nom via `pac/evt/evtlayout.pac`
    (39 arènes sur 46).
- **Écrans vidéo de WWE '12, par numéro** : 800/803/806/808 titantron, 801/807/809 vidéo de l'arène, 804/805 caméra en
  direct ; plus précisément (RAW, aperçu des entrées) : 803 / 808 titantron (808 = haut v 0-0,684), 806 / 807 bande
  dessous (806 = minitron v 0,69-1), 801 / 804 le mur (MVSW), 809 le ruban (MVSB), 800 le petit écran.
- **Éléments 2D** : plaques `pac\evt\evtgdhd.pac` ETEX/00NN (images 0, 10, 20, 40 ; AG2D 10000-10040 ; polices
  20000-20011) ; écran VS `menu/MatchHD.pac` MLYE/MBnn (YXMLBIN VER0003 7000, images 7001, animation 7002) + MENU/MnnF ;
  transition `pac\evt\evtmov.pac` MOVT/M0NN (Bink 1 640 × 640). Piège : la mettre dans la copie de `MatchHD.pac` →
  écran noir ; un `evtgdhd.pac` reconstruit en entier dans `mods` plante.

## 8. Catcheurs

### Ajouter un catcheur (pack DLC maison)
- Mod `type=superstar` : `name=`, `base=NNN`, `superstar\ch.pac` facultatif (sinon `look.txt` = apparence de la base),
  `attributes=12 nombres`, `record=OFF:HEX,...` (jamais 0x2C..0x103), `titantron.bik`, portraits `SSF?_HD|SD.dds` (tenues 2 à 4 : `SSF?_HD_2.dds`…`_4.dds`),
  `theme.wem`, `moves/`, `entrance/`, `victory/`, `objects/`.
- Pack `WWE12PCMODS` (numéro = dernier pack + 1, au plus 9) fait des fichiers du joueur, réécrit seulement s'il change
  (cache du jeu vidé alors). **Places** : d'abord une fiche vide du disque (100+), puis DLC 85-99, puis les autres DLC ;
  gardées dans `superstar_slots.txt`. Recette : fiche et prises d'un catcheur de base, numéro (+0x2C, +0xF8, +0x102), nom
  (+0x2E, +0x72, +0xB6), codes de l'emplacement gardés (+0xF0 = `DSBD`), **personne libre (+0x100)** (sinon une seule
  case par personne à l'écran de choix), **drapeau DLC +0x11F = 1** ; ligne de catalogue + entrée `IGST/VOLn` (codes
  « lettre + U » qui se suivent). Portraits cherchés aussi dans les packs (`/SSFx/%04d`).
- **Sauvegarde** : le jeu recopie fiche et prises du mod quand elles diffèrent (`sub_828ADFB8`,
  `wwe12_superstar_roster_fix`, contrôle sur John Cena) ; le pack n'est **jamais** retiré ; un catcheur sans son mod :
  pack laissé tel quel, avertissement `mods_warning.txt`, jusqu'à « Retirer du pack » ; sauvegarde copiée dans
  `SaveBackups` avant chaque changement. Règle pour les joueurs : ne plus utiliser un catcheur ajouté avant d'enlever
  son mod.
- Beaucoup de catcheurs : 50 TEST STAR match joué ; 55 (dont 5 vrais modèles) démarrage OK, match pas testé.
- Les catcheurs ajoutés sont partout (Univers, Créer un scénario).

### Page NOUVEAU CATCHEUR
- Apparence : base, un autre `chNNN.pac`, une tenue d'un autre jeu (Mes disques), ou un FBX (`fbx_star.h`, ufbx 0.23.1,
  `rig_map.cpp` de Kaiko, budget 12 000 sommets ; vu en jeu). Base du même nom proposée d'office. Nom, **attributs**
  (CHAR/DAT +4..+15, recopiés +16..+27), **taille** (+0x28 / +0x2A, 4096 = 1,0 ; vu en jeu), **capacités** (+0x104,
  5 au plus), **marque** (+0x1C..+0x1F : 0 RAW, 1 SmackDown, 6 sans marque, 4 autre ; posée à la première installation
  seulement ; pas encore vue en jeu), portrait (celui de son jeu, « Une image à vous... », ou de la base), vidéo, prises,
  entrée, musique. Bouton « Tester en jeu ».
- Portraits portés : SvR 2011 `DLC_HD.pac` / `DLC_SD.pac` ; 2K14 `menuHD.pac` ; 2K15 / 2K16 `menuHD2.pac` (TGA) ; 2K17
  `menu\SSFaceHD.pac` (HSPC, `faces2k::Match2K17`). Hachage SHDC de 2K17 : MurmurHash64A du numéro en décimal, graine
  0x12345678 (`svrfmt::ShdcHashFor`).

### Tenues
- **Modèles à part (2026-11-12, vus bons)** : coudières (0x1a / 0x1b) gardées sur leur propre squelette, sur le modèle
  de la base de même numéro (`port13_star.h`) ; ceux de la base que la tenue n'a pas rendus invisibles
  (`port_svr::HideBaseExtras`, The Rock de WWE '12 sous Roman 2K17) ; l'aperçu 3D les pose sur les os du bras
  (`arena_view::OnBody`). Lumières 21000+ de WWE '13 (veste de Jericho) ajoutées au modèle des cils, fixes. Aide de
  test : `WWE12_MM_KIDS=<titre hex>,<pac>|*,<rapport>` (enfants de chaque tenue).
- Mod `type=attire` : `attire/attire.pac` + `superstar=NNN`, `attire=000NNNAK` ; mis dans le pack (son annuaire passe
  avant le disque ; vu en jeu). Plusieurs mods sur un catcheur vont ensemble.
- **Ajouter une tenue (4 au plus)** : « En nouvelle tenue (tenue N, garde l'originale) » ; nombre de tenues relevé dans
  la table **COS** de `misc.pac` (BATS/INIT et BATH/INIT, enfants 5 et 201 ; lignes de 40 o {u32 catcheur, u32 tenues,
  4 × {u32 texte du nom, i32 déblocage}}) ; vu en jeu. Catcheurs des DLC officiels aussi.
- **Render** : `attire/SSFA|SSFB|SSFC_SD|HD.dds`, servis sous « ANNN » (SSFB = CHANGE ATTIRE, SSFA = écran VS ; vus en
  jeu). **Nom** (`attire_name=`) : texte 60000+ dans la ligne COS, crochet de `sub_827DB6D0` / `sub_827DB610`.
- **Tenue d'entrée** (`NNNNNNA4`) : portée avec les tenues de WWE '13 (`port13_star::AddEntranceOutfit`, case « Avec sa
  tenue d'entrée » ; vu en jeu : Miz, Cena 4 tenues) ; 2K16 / 2K17 : « Sa tenue d'entrée (de son fichier) » (vu en jeu,
  Rollins). **1.3 (2026-11-10, syntaxe seulement, pas de build ni d'essai)** : section « Tenue d'entrée de cette tenue »
  (`DrawEntranceOutfit`) pour toute tenue d'un catcheur du jeu ou ajouté ; source : une autre de ses tenues ou une tenue
  d'un autre jeu ; `outfit_only=1` quand la tenue ne change pas (un jeu 1.2.0 ignore la clé).
- **FBX sur une tenue ou comme tenue d'entrée : EXPÉRIMENTAL (1.3, 2026-11-10, syntaxe seulement)** : « Importer sur la
  tenue N » / « Importer comme tenue d'entrée » (`fbx_star::FbxToAttire`), curseur « Sommets au plus » (4 000-30 000,
  défaut 12 000) ; avertissement `FbxWarning` ; l'utilisateur ne l'essaiera pas.
- **Noms des catcheurs 2K** (`strings2k::SuperstarNames`, 2026-12-28) : une fiche parasite de 262 octets dans le `chEtc.pac`
  de 2K14 à 2K17 faisait ignorer tous les vrais noms (depuis l'ajout de Legends of WrestleMania). Corrigé : 102 / 102 (2K14),
  90 / 90 (2K15), 168 / 168 (2K16), 162 / 231 (2K17 : les autres n'ont pas de fiche nommée sur le disque ; nom deviné « ? » ou
  `chNNN`). La page CATCHEURS prend la même liste que NOUVEAU CATCHEUR (`star_port::ListGame`).
- **Retouche** (page CATCHEURS) : images de la tenue, Matières (brillance × `g_fSpecLev` / `g_fSpecLvBase`, teinte ×
  `g_f4MatDifCol`, en lot ; vu en jeu), panoplies.
- **Panoplies (Superstar Threads)** : `EDIT/SSTL` (fiches de 484 o) ; le pack ajoute `edit_dlc05.pac` avec une fiche par
  catcheur ajouté copiée de sa base (vu en jeu : Mankind).
- **Matériaux et visages des portages** : SvR (`port_svr.h`) : os alignés d'après les articulations, mains `BloodHand`
  recopiées, couleur rendue opaque puis réencodée au format de la base, `Shine` (alpha de `normal` ramené à 0,8 de la
  moyenne de la base), `HairCut` (alpha et bleu de la normal map des cheveux), trois masques Mask1-3, cils 20000 et voile
  des yeux retirés, `blood_hand` / `bloodhand` retirés, `Turns` ; WWE '13 / 2K (`port13_star.h`) : `FullMipChains`.
- **Cheveux qui bougent** : chaînes `kami_bNN` du modèle 10000, entrées 60 (SpringHairSetting) et 61 (collisions) ;
  `KeepChains`, `HairSettings`, `hair_donor.h` ; les os de cheveux n'orientent plus d'os (`ConvertModel`). Vu en jeu
  (CM PUNK '10, Drew McIntyre). FBX : pas de chaînes.

### Prises, entrées et musiques (page MOVES & ENTRANCES et NOUVEAU CATCHEUR)
- Ce qu'on prend d'un catcheur d'un autre jeu : `star_port.h`. Mod `type=moves` : `superstar=<n° WWE '12>`, `moves=`,
  `entrance=N` (autre catcheur du jeu) ou `entrance_own=`, `entrance_champ=<n>`, fichiers `superstar/`. Jeu :
  `superstar_pack.h` (`Moveset`) écrit CHAR / PRO dans le `chEtc.pac` du pack ; copie de la sauvegarde refaite à l'écran
  de choix ; mod retiré : retour une fois (`moves_mods.txt`) ; `moves_applied.txt` (« n°=empreinte:avant ») pour une
  entrée sautée après un gel. Deux mods sur le même catcheur : le dernier dans l'ordre des dossiers gagne.
- Onglets : Prises / Provocations (`moves_edit.h`), Jouer (`move_preview.h`, animation `m.pac` ZMOT/CAnn par
  `MotionIndex`), Entrée, Depuis un autre jeu (assistant, une case par prise). Prises ajoutées : coupées par défaut,
  voir `docs/prises_svr11.md`.
- **Entrées de champion (1.3, 2026-11-11, pas encore vu en jeu)** : bloc PRO +0x1D4 (répété +0x1E0) : musique, vidéo,
  entrée, puis deux entrées de champion (+0x1DA, +0x1DC) ; WWE '12 600-6xx (Nyujyo9). `star_port` reprend celle que la
  fiche nomme (2K14 +582, 2K15 +586 ; autres jeux pas encore lus), ou une autre de son jeu au choix ; le jeu la met dans
  les deux cases (`PutMoves`) et dans Créer une entrée (« <NOM> CHAMP »).
- **Entrée seule pour Créer une entrée (1.3, 2026-11-12, vérifié hors jeu, pas encore vu en jeu)** : onglet « Ajouter
  une entrée » de MOVES & ENTRANCES (`entrance_add.h`). Jeu, puis une entrée de la liste complète du disque (WWE '13 /
  2K : nom du script, « The_Miz_Champ », 600-6xx = entrées avec ceinture ; SvR 2007-2011 : scripts des Nyujyo*.pac /
  evt1-2.pac, nommés d'après les catcheurs dont c'est l'entrée), un nom. Mod `type=entrance` (dossier `Entrances`) :
  `entrance_own=<n° libre>`, `name=`, `superstar/entrance/`, `superstar/objects/`. Le jeu (`MountEntrances`) la sert
  sous ce numéro et l'ajoute sous son nom aux listes de Créer une entrée ; aucun catcheur modifié. Aide de test :
  `WWE12_MM_PAGE=6 WWE12_MM_MOVES=139,4 WWE12_MM_ADDENT=<titre hex>,<n°>,<rapport>` (2K14 668, SvR 2011 139, SvR 2008
  4012 : convertis en 497).
  Listes de Créer une entrée (journal `wwe12_entrance_list_log`, 2026-11-15) : sorte 0 vidéos, 1 musiques (plus aucune entrée de mod depuis le 2026-11-17 : muettes en CAE, retour de Jay ;
  un thème ajouté est dans la musique du pack DLC, joué pour son catcheur seulement ; en CAE : dossier `music`,
  USER PLAYLIST), 2 entrées
  seules (139…), 16 entrées seules + champion (600-618 puis les 139…), 17 multi-champion (600-614), **3 entrées tag
  team (700-756)**. Le crochet n'ajoute les entrées des mods qu'aux listes qui ont 139 ou 602 : une entrée tag team
  portée (Enzo & Cass, retour de Jay) arrivait donc en solo. **Corrigé (2026-11-15, pas encore vu en jeu)** : une
  entrée 700-769 de WWE '13 / 2K (`star_port::TagEntrance` ; 770-799 = trios, laissés en solo) est servie sous un
  numéro libre de 757 à 769 (Nyujyo9) et le crochet la met seulement dans la liste tag team (celle qui a des 700-769).
  Les entrées d'équipe faites avant sont à refaire.
  **Trios (2026-12-11, retour de Jay, pas encore vu en jeu)** : WWE '12 a 6 trios, 770-775 (Nyujyo9), et une liste à
  eux (sorte 4, `sub_829F0F88`). Une entrée 770-799 de WWE '13 / 2K (`star_port::TrioEntrance`) est servie en 799→776,
  partenaires en objets 4 (12502) et 5 (16102) (`entrance_add::Partner12`) ; le crochet la met seulement dans la liste
  qui a des 770-799. Les tags portés prennent 769→700 (numéros libres seulement), plus 770-799. Testé hors jeu
  (WWE12_MM_ADDENT) : The Shield et 3MB 2K14 → 799, Kendrick & Jackson → 769. Une entrée de tag déjà servie en
  776-799 passerait chez les trios : à refaire. Étude : `docs/etude_entrees_trios_2_0.md`. **Vu en jeu le 2026-11-15** (Enzo & Cass 2K17, servie en 769) :
  dans la liste tag team et les deux entrent en match ; l'aperçu de Créer une entrée ne montre que le catcheur modifié
  (celui de Hardy Boyz montre aussi le partenaire ; objets 0 et 4 pourtant comme WWE '12 : laissé). Le micro d'Enzo est
  un objet 2K17 que WWE '12 ne lit pas : caché par `HideMissing` (même cause que les micros / tunnel du retour de Jay).
  **Suite (2026-11-15, vu en jeu)** : partenaire visible dans l'aperçu (ses cases = celles de l'objet 0, comme
  Legion_of_Doom ; `People12` lui donnait la place d'un figurant d'entrée solo, case 0 éteinte). Micros 2K16 / 2K17
  (`pac/prop/NNNN.pac`, HSPC → SHDC {0 JBOY, 10, 200, 2000}) faits SOBJ 9000 + NNN (`entrance13::Props2K`) : visibles
  en main, mais **à l'envers et mal placés**. Constats : le modèle 159 de 2K17 a le même repère que le micro tenu de
  WWE '12 (3038, R_Truth__Classic, parent objet 0, mêmes mots de case) ; les deux ont une piste YANM v4 mode 0 à 3
  canaux (25012 / 25016-17). La différence est donc dans les valeurs de la piste (repère de la main 2K ≠ WWE '12 ?) :
  à comparer canal par canal. 2755 (dans beaucoup d'entrées 2K17) : pas dans `pac/prop`, inconnu.
  **Objets des entrées SvR (2026-11-17, retour de Jay, vu hors jeu)** : les SOBJ de SvR 2008-2011 sont du même format
  (JBOY + images) et leurs numéros sont les mêmes objets que WWE '12 : ceux que WWE '12 n'a pas sont pris de
  `pac/evt/_EvtObj.pac` (2008-2010) / `evtobj.pac` (`entrance13::Objects`, appelé aussi pour SvR par `star_port` et
  `entrance_add`) au lieu d'être cachés. Tunnel de MVP SvR 2008 (4035) : 2116 apporté. Micro de Mr. Kennedy SvR 2010
  (162) : 2048 existe dans WWE '12 (mêmes images), aucune entrée de WWE '12 ne l'a (pas de donneur), il garde sa piste
  SvR convertie (un seul segment, 20, sans parent) ; ce qui cloche en jeu reste à voir.
  Modèles SvR : 180 o par maillage et 10 cm par unité → `port_svr_arena::detail::SvrToW12` + `Scale` x 10
  (`star_port::SvrPropsTo12`, f34ec91) ; brut, le tunnel de MVP faisait planter le jeu à sa lecture. **Vu en jeu le
  2026-11-17 (aperçu de Créer une entrée)** : plus de plantage, mais le tunnel de MVP ne se voit pas, et le micro de
  Kennedy est mal placé (son fil passe derrière lui) ; Kennedy ne « parle » pas comme dans SvR 2010 (voix / visage).
  **Cause trouvée (même jour)** : un objet qu'aucune entrée de WWE '12 ne tient prend l'enregistrement de la base à
  son index (une corde, type 119, pour le tunnel et le micro) et ses pistes (`RopeBlock` ne lit que des poses de 5
  octets) : il est posé comme la corde (base 284,98 / y / z, la même pour les deux). Or SvR anime ces objets avec leurs
  propres os, comme un corps : tunnel de MVP = racine (0x75) + os 1-5 (0x7B), 61 enregistrements (outil de l'étude :
  `svr_old_entrance::Convert` puis `ReadBank` / `Records` / `SplitRecord` sur l'objet 16). **Désactivé en attendant**
  (`star_port::kSvrProps = false`) : ces objets sont de nouveau cachés ; conversion des modèles prête
  (`SvrPropsTo12`). À faire en janvier : convertir ces pistes à os (racine + os vers les nœuds du JBOY de l'objet,
  comme `BodyBlock` pour un corps) ; Kennedy qui « parle » : voix / visage de SvR 2010, pas étudié.
  **Convertisseur fait (même jour, vu hors jeu)** : `svr11_entrance::detail::PropBlock` (format ci-dessus : 0x75 racine
  + masque + rotations, 0x7E / 0x7F racine, 0x7B ref = décalage de boneNN, 0x00-0x18 un os) → pistes « base » + une par
  nœud boneNN (rot16, échelle, pos16 = place du nœud + décalage ; 0,1 cm), branché dans `Convert` pour un objet sans
  donneur dont on a les nœuds (`svr_scenes::detail::PropNodesOf` : modèle de WWE '12 s'il l'a, sinon celui du jeu SvR
  x 10) ; `kSvrPropMotion` (= `star_port::kSvrProps`) le coupe. Hors jeu : tunnel de MVP base (0 ; 117,8 ; 2881,8) cm,
  ses moitiés bone02 / bone03 en miroir ; micro de Kennedy (2048, 10 os en chaîne vers -y) base de y -785,8 à -158 :
  hauteur peut-être à inverser (le micro descend du plafond dans SvR 2010), à voir en jeu.
  **Essais en jeu du 2026-11-17 (après-midi)** : le micro de Kennedy descend du plafond près de son visage (un peu
  haut ; son visage ne bouge pas quand il parle : animation du visage de SvR 2010 pas reprise). Tunnel de MVP, ce qui a
  marché : place lue telle quelle (comme les objets de scène de WWE '12, y 118-120 / z 2700-2800 ; l'inverser était
  faux, revert) ; shaders convertis comme pour les arènes (yReflect → yDefault, yBumpMap → BumpToBg puis
  yProp_BumpMap) : l'arche et le rideau se voient ; 0x7b = rotation en 1/4096 de tour (x 16), y et z inversés (modèle
  compté vers le bas) : le rideau s'ouvre quand il passe. Restes : après son passage le rideau reste ouvert en V en bas
  (les deux pans tournent en sens opposés ; les mettre en miroir était pire, revert) ; caisses noires (yProp_BumpMap
  comme yBG_BumpMap ; yDefault fait planter les modèles à tangentes) ; pas de flammes (effets de SvR 2008, autre
  format, pas lus). Le « montrer » (180 01) ajouté au début d'un objet qui n'en a pas reste (sans effet nuisible).
  **Choix de l'utilisateur (même soir)** : rideau immobile et plat plutôt que des pans qui se lèvent (`kPropFlaps =
  false` dans `PropBlock` : les 0x7b ne sont plus lus ; les remettre = reprendre l'étude des pans, peut-être pas en
  rotation x 16, ni en miroir). Caisses : le format de sommets 2 n'a rien changé (revert).
  Essais en jeu du 2026-11-15 (entrée Enzo & Cass, aperçu ; fichiers modifiés à la main, Mod Maker inchangé), **aucun
  bon** : piste « root » (hachage 0E5BF7F4) retirée ; modèle retourné Ry(180) ou Rz(180) ; « root » conjuguée ;
  « base » mise à Ry(180) comme R-Truth (avec 159 et avec 3038) ; angles des clés 0x0004 relus dans l'ordre X-Y-Z.
  Les squelettes de 2K17 (ch575) et de WWE '12 (ch139) ont la même main (Bip R Hand, mêmes os). Pistes restantes :
  ce que fait le jeu des clés 0x0004 (cubiques, 20 octets, tangentes non converties) et de la piste « base » quand
  l'objet a un parent (mot 52) — à lire dans le code du jeu ; ou des captures RenderDoc de la matrice du micro.
  **Réglé ensuite le même jour (vu en jeu, « on va dire que c'est bon »)**, `detail::TurnMic` / `detail::MicTracks`,
  micros 142 et 159 seulement (les autres objets 2K sous 1000 restent cachés) : modèle tourné d'un demi-tour autour de
  y (x, z négatifs) et glissé de 3 cm en x ; clés de rotation de « base » × Rx(π) ; décalage de « root » remplacé par
  celui de WWE '12 : (10,0 ; 1,09 ; -4,8) pour la main d'Enzo (R[2][2] de la rotation de « root » < 0), (8,3 ; 1,09 ;
  -0,4) pour l'autre (Cass) ; rotation de « root » gardée. Réglé à l'œil sur l'aperçu (début de l'entrée) : quand la
  rotation de « root » change de main plus tard (Enzo, image 622 du segment 15), non vérifié.
- **Visages animés (1.3, 2026-11-11, pas encore vu en jeu)** : `face12.h` (via `star_port`, entrée, entrée de champion,
  victoire, tous jeux) : les 34 pistes du visage d'une entrée de WWE '12 (base, sinon Cena 139) copiées octet pour octet
  dans chaque segment du catcheur (`xxxx0000`) qui n'en a pas, coupées à sa durée (61 → 95 pistes sur 2K14).
- **Aperçu complet des entrées (1.3, 2026-11-11, hors jeu)** : bouton « Regarder l'entrée » (`entrance_preview.h`,
  d'après `full_preview.cpp` de Kaiko) : script EVP + banque EVZ, catcheur de WWE '12 (« Montrée sur »), caméras A / B
  (`#5edfdf5f` œil, `#70d146a5` cible, `#70d304a4` champ), arène (RAW par défaut, tapis à y = −120, sol par grille de
  20 cm), écrans aux bons numéros (voir § 7), ring recopié (`View::copies`), musique (vgmstream + XAudio2,
  `audio_out.h`). Vu sur images de test (Orton 2K14) ; titantron et musique à voir par l'utilisateur ; restent les
  cordes animées et l'intro cachée.
- **Musique (1.3, 2026-11-10, vérifié hors jeu, pas de build ni d'essai en jeu)** : `theme_convert::Finish` met le thème
  en stéréo 32 kHz (`To32kStereo`) et l'encode en **Wwise Vorbis comme le disque** (`wwise_vorbis.h`, jusqu'à 10 min,
  ~2,3 Mo pour 3 min 15 ; aoTuV beta6.03 + libogg 1.3.5, BSD-3, `wwe12_vorbisenc`) ; setup identique bit pour bit à
  celui des 125 thèmes stéréo du disque (livres de codes `kGameBooks`, table à 0x8310D1D8). Échec : l'ancien PCM (48 kHz,
  coupé à 100 s ; un thème PCM de plus de ~20 Mo ne démarre jamais). Jeu (`wwise::MusicPackage`) : n'accepte un thème
  Vorbis que si son setup est celui du thème 139 du joueur ; un jeu 1.2.0 ne le prend pas.
- **Cache des entrées au démarrage (1.3, 2026-11-10, pas de build ni d'essai)** : clé FNV-1a 64 (code, `wwe12_belt_fit`,
  `wwe12_belt_length`, `superstar_slots.txt`, `superstar_movies.txt`, `belts.txt`, fichiers de `mods`) comparée à
  `entrance_slots\cache.txt` ; pas de cache quand une arène ajoutée sert ses vidéos. Journal « [entrances] nothing
  changed... used again » ou « made again ».
- Gel avant l'entrée avec une arène ajoutée : réglé (rubans / murs des catcheurs ajoutés mis dans la copie
  d'`evtmov.pac` de l'arène ; vu en jeu).

## 9. Autres types

- **Pancartes** (`type=signs`) : `pac\audience.pac` AUDE/BORD (393 lots « no01 » 128 × 64 DXT1 ; catcheur × 10 + 1..4,
  générales 4001-4621 et 5001-5151) ; `signs/NNN_K.dds` ou `signs/<numéro>.dds` ; servies dans
  `pac/audience_dlcNN.pac` ; les catcheurs ajoutés reçoivent celles de leur base. Vu en jeu.
- **Fonds du menu** (`type=background`, `backgrounds/NN/menu.dds`, `title.dds`) : `MnLayHD.pac` MLYE/EM00 (EL00 selon
  la région), `ortontex02` / `ortontex01` remplacées dans une copie servie depuis `menu_background`, un fond tiré au
  sort à chaque lancement. Vu en jeu. Piège : un EM01 dans le pack → écran noir.
- **Ceintures et armes** : `evtobj.pac` SOBJ/NNNN (30 ceintures), `bgEtc.pac` STG/WPON… ; image remplacée = pack de
  textures. Pas encore vu en jeu sur une ceinture.
- **Ceinture d'un autre jeu** (2026-11-18, demande d'un joueur : le titre WWE de 2013 de 2K14 ; l'utilisateur : « de
  n'importe quel jeu WWE », étudier l'ajout). `belt_port.h`, page CEINTURES ET ARMES (2e bouton radio), mod `type=belt`
  (`belt/SOBJ_<n>.bin`, dossier `mods\.svrmods\Belts`), servi à la place de l'`evtobj.pac` SOBJ/<n> du jeu
  (`wwe12_arena_pages.cpp`, « Title belt mods », journal `[belts]`). **Vu en jeu le 2026-11-18** : titre WWE de 2013
  (2K14) à la taille de Del Rio pendant son entrée et à la main, bien placé (`tools/dev/lancer_test_ceinture.bat`).
  Images des ceintures dans les menus (en tête de la liste « Ceintures » de la page, pack de textures ; pas encore vu en
  jeu). Toutes les images 2D du jeu regardées le 2026-11-18 (menuHD, MatchHD, game2dHD, CAE, CAH, evtgdhd : logos de
  PPV, UNIL = logos d'émissions, RSCP = portraits) : les ceintures ne sont que dans `menu\MnLayHD.pac` et son double
  `MnLaySD.pac`, groupes MLY<langue>/<écran>, trois images par titre nommées par lui (Attitude, Champion, Classic,
  Cruiser, Divas, ECW, ECW_old, European, Hardcore, Heavy_WCW, Interconti, Light, million, UF, US, WCW, Womens,
  WorldHeavy, WorldTag, WWE, WWETag, WWE_old, WWE_WCW) : belt_<titre> 256 x 128 (BELT), BG_<titre> 256 x 128 (la
  ceinture sur des flammes : USEI, CHRM, TIMG), sts_<titre> 128 x 64 (la marque du champion : CHRM, CHR1) ; plus UNLK
  icon_24-37 128 x 128 (icônes des ceintures à débloquer) et SAMP belt_US 512 x 128 (l'utilisateur a repéré les BG_ /
  sts_ par titre). Lues dans les deux fichiers, chaque image une fois (par empreinte), « (SD) » après celles du SD.
  - Formes d'un titre dans WWE '12 (noms de SOBJ/LIST : u16 **LE** + nom, 64 octets) : 2NNN / 3NNN dans la main et sur
    l'épaule (os bone01-15 + AW_01-20), 4NNN (17 os), 20N1-2030 / 3011-3024 / 4011-4020 pliées ou roulées (rigides :
    root, bone01), 5MMM à la taille (L_bone01-12, R_bone01-12 ; 5004 = WWE, 5009 = World Heavyweight, 5021 = ECW...).
    PACH {0 JBOY, 10 images, 30, 100, 200, 1000, 1010}.
  - WWE '13 / 2K14 / 2K15 : groupe **BOBJ** d'`evtobj.pac` (2K14 : 154), même format ; 2K14 2004 = le titre WWE de 2013
    (modèle « 2933_New_WWE_01 », à la taille 5004 = « 5066_New_WWE_04 ») ; un enfant 4 (second petit modèle) enlevé.
    Pas de formes pliées / roulées : celles du jeu restent. 2K16 / 2K17 : `pac\prop\NNNN.pac` (HSPC, enfants ZLIB,
    comme `entrance13::Props2K`). SvR 2007-2011 : SOBJ convertis par `star_port::SvrPropsTo12` (SvR 2011 a toutes les
    formes).
  - Familles : nom du modèle (« 2933_New_WWE_01 » -> New_WWE), sinon nom de LIST sans « - Stretched / Folded2... »
    (3NNN / 4NNN prennent celui du 2NNN ; un 5MMM sans nom emprunte celui de WWE '12 au même numéro). Chaque forme de
    WWE '12 reçoit la forme source aux mêmes os (noms, puis ordre, puis millier) ; aucune assez proche = celle du jeu
    reste. Vérifié hors jeu (outil de test) : WWE Title <- 2K14 « New WWE » = 2004<-2004, 3004<-3004, 4004<-2004,
    5004<-5004 ; SvR 2011 : les 9 formes.
  - **Ajouter un titre** : impossible sans changer la sauvegarde (23 titres fixes, tables de champions 23 x 2 places,
    `docs/univers.md` § 3) ni les menus. Ce qu'on propose : la ceinture à la place d'un titre non utilisé (Hardcore,
    Cruiserweight, European...), puis le donner (MODIFIER L'UNIVERS). Le nom du titre dans les menus reste celui du
    jeu (piste : textes de `string.pac`).
  - À vérifier en jeu : 4NNN (os AW_ au repos) ; les jeux autres que 2K14 (la page le dit).
  - 2026-11-18 soir (« certains jeux sont pas lus ») : SvR 2007 = `evt0.pac` SOBJ ; SvR 2007-2010 ont des ceintures à
    bone01-12 seulement (pas d'AW_, pas de taille avant SvR 2011) ; 2K16 / 2K17 = `pac\prop\NNNN.pac` à entrée BOBJ
    (enfants ZLIB, regonflés et mis en BPE ; os bone01-14) - les 29xx / 50xx de 2K17 au nom haché (autre format)
    ne sont pas lus. Os simples acceptés pour un nom de titre ou une entrée BOBJ. Les 10 jeux lus (14 à 55 ceintures).
  - Ceintures SvR « bizarres » (2026-11-18 soir, étudié hors jeu) : la conversion des objets SvR
    (`star_port::SvrPropsTo12`) ne faisait que renommer les shaders ; les paramètres restaient ceux de SvR (22, autres
    noms, autre ordre ; `g_iSpecularPow` entier 50 là où WWE '12 lit un flottant : ~0, brillance extrême), formats de
    sommets de SvR, `yReflect` mis en `yDefault` (shader d'arène). Or WWE '12 a repris les ceintures de SvR 2011 :
    mêmes numéros, mêmes maillages. `belt_port::detail::SvrBeltTo12` les fait comme celles de WWE '12 : yBumpMap 4 ->
    yProp_BumpMap 1, yBumpMap 6 -> 2, yReflect 3 -> yProp_Reflect 8 ; paramètres dans la liste et l'ordre de WWE '12
    (texDiffuse -> sampDiffusePrm, texNormal -> sampNormalPrm, texRefctionReg -> sampRefMapPrm, cube_ref du jeu,
    g_fSpeLodNear / Far 10000 / 20000) ; sphères de SvR x 10 gardées, refaites si incohérentes (SvrToW12 met à 0 la
    fin de la dernière ; SvR 2007 2004 : rayon 7,8e9). Vérifié hors jeu sur SvR 2007 à 2011. Pas encore vu en jeu.
    Les caisses noires de MVP (objets SvR, même conversion) ont sans doute la même cause : à essayer ensuite.
  - Page refaite en étapes (« ça me plaît pas ») : 1. le jeu (liste à icônes), 2. ses ceintures en grille d'images,
    3. la ceinture du jeu remplacée (grille), 4. avant -> après, formes en mots (dans la main, sur l'épaule, à la
    taille, pliée / roulée), le mod. Chemin d'étapes cliquable en haut.
- **CAW** : liste, image des listes, export `.wwe12caw`, import ; sommes de contrôle (`.cas` +12, +0x14B254, fin ; fiche
  dans `SaveData.dat` à 0x1B9E8 + place × 0x6E4). **Supposé, à vérifier en jeu** : 0x6E4 et 50 places.
- **Types de match** : recherche seulement (`pac/misc.pac` `RUL ` à 0x9630, 119 fiches de 108 octets ; en mémoire
  `*(0x8324E238) + id × 108`) ; code de jeu, à décider avec l'utilisateur.

## 10. Formats et offsets utiles

- **`pac/ch/chEtc.pac`** : CHAR/DAT 290 o (BPE) : +4..+15 attributs (12, ordre STRIKE POWER, GRAPPLE POWER, SUBMISSION,
  STRIKE DEFENSE, GRAPPLE DEFENSE, SPEED, AGILITY, ADRENALINE, RECOVERY, DURABILITY, CHARISMA, TAG TEAM), +0x1C..+0x1F
  marque, +0x28 / +0x2A taille, +0x2C numéro, +0x2E / +0x72 / +0xB6 nom, +0xEF nombre de tenues, +0xF0 4 codes
  (= `DSBD`), +0xF8 et +0x102 numéro, +0x100 personne, +0x104 capacités (N → texte 40616 + N, table à 0x8206AD30),
  +0x11F drapeau DLC. CHAR/PRO 1 072 o (prises ; entrée +0x1D4). Numéros 0-49 créés, 50-99 DLC, 100-372 disque
  (réserves 344-372).
- **Sauvegarde** (`SaveData.Dat`) : CHAR/DAT sans ses 4 premiers octets à 0x1C (286 o par catcheur), CHAR/PRO 1 068 o à
  324792 ; fiche de sauvegarde [0x8317FA08] + (numéro − 50) × 286 (octet 247 débloqué, 283 DLC).
- **Pack DLC** : `info/catalog.dlc` (« DLCC », lignes de 0x40 : numéro du catcheur +0x10, nom +0x20 ; fin = liste des
  fichiers), `info/catalog_hd.arc` / `_sd.arc` (annuaire), `DLC.pac` (`IGST/VOLn`, `RGRP/MAGG`) ; le jeu lit
  `/IGST/VOL0` à `VOL9`, monte chaque pack sur `dlc%d:`.
- **Tenues** : `pac/ch/chNNN.pac` EPK8, entrée EMD `000NNNAA` (A = tenue, sorte 2 tenue, 4 tenue d'entrée) ; PACH :
  0 corps (107 os Biped), 10 textures (`normal`), 12 `color` (DXT1 2048 × 1024), 13-15 Mask1-3, 10000 cheveux, 20000
  yeux / cils, 40, 50, 60, 61, 80, 100. Le jeu cherche `/EMD/%06d%02d`. Une tenue reste dans sa taille d'origine.
- **Animations** : YANM gros-boutiste (`yanm.h`, d'après `yanm_decode.py` de Kaiko) ; `pac/m.pac` ZMVM / ZMOT / ZMBS /
  ZCAF / CAV ; numéro d'animation = numéro de la prise (MOVS/WAZE +0x90 en petit-boutiste) ; blocs « PPPPWWWW » ;
  pistes hachées `h = rotl(h, 7) ^ c` ; 60 Hz.
- **Arène** : `bgNN.pac` EPAC + section `STG ` ; taille dans `plist360.arc` (`sub_823E02E0`, `sub_827D99E0`) ;
  bannières `menu/MatchHD.pac` MLYE/MUPA entrée 7001 ; écran de choix `sub_825A67A0`, données à 0x82028560.
- **Vidéo du catcheur** : numéro du script d'entrée (`sub_828F2410`, 999 = vidéo propre) ; `sub_82A316A0(n)` fait le
  chemin (packs DLC d'abord) ; crochet : numéro × 100 + tenue identifie le catcheur qui entre. Ruban / mur :
  `sub_82A31578(numéro, sorte)` (2 mur, 1 ruban).

## 11. Pièges connus

- Un fichier servi plus gros que sa taille dans `plist360.arc` est lu tronqué → plantage ; les entrées compressées se
  décompressent sur place : jamais une taille plus petite que celle du jeu.
- Notre BPE est ~10 % moins bon que celui de Yuke's : `Fit` réduit une image au besoin (un fichier trop gros fait
  planter `sub_827E1428`).
- Un `string.pac` modifié servi par-dessus le disque fait planter (« call to guest 0 ») ; celui du pack DLC n'est jamais
  lu.
- Toutes les versions du jeu partagent `Documents\wwe12` : une version lancée sans mods ne retire plus le pack, mais
  tester avec `lancer_isole.bat`.
- La vidéo ne marchait pas servie depuis un autre fichier ; le jeu lit parfois plus que la taille donnée.
- Écran VS SvR 2011 mis dans le `MLYE/MBnn` d'une base sans conversion → plantage (`sub_82571BA8`, élément 30).

## 12. Pas fait / ouvert

- Ajouter des types de match ; remplacer le thème d'un catcheur du jeu ; petites icônes de la grille (MENU/SSFD
  d'après Kaiko) ; nom annoncé par le speaker, style de combat, catégorie de poids (`sub_8292C538`) ; walltrons 2K ;
  partage en ligne de mods ; agrandir une entrée dans FICHIERS DU JEU (corriger `plist360.arc`).
- Pour plus tard (noté le 2026-11-04) : personnes des entrées 2K visibles, écrans VS et plaques exacts des arènes
  portées, vidéos de l'arène NXT 2K14 sur les bons écrans, au-delà de 55 catcheurs.
- Accessoires des entrées SvR portées (laissé tomber le 2026-11-12, l'utilisateur : WWE '12 a déjà Sandman 506) :
  kendo stick 2108 et bière 2115 de Sandman SvR 2008 invisibles en jeu malgré pistes reprises de WWE '12
  (`svr_scenes::PropDonors12`), commande 180 et emplacements identiques à la 506. Différence restante : le GMEV
  (506 : 14 entrées de type 9 en plus, 0xD2-0xDF ; le nôtre vient de SvR 2008). Essai non fait : le GMEV de la 506.
  Ceintures des entrées 2K (titre 5009 caché sous 2009 / 3009, `belt12.h`) : vu bon en jeu (The Miz 2K14).
- Legends of WrestleMania (Xbox 360) : catcheurs, entrées (sans les chariots), arènes et ceintures faits le
  2026-11-28, vérifiés hors du jeu seulement ; pas les prises (choix de l'utilisateur). Détail :
  `docs/etude_lowm_mod_maker.md`.
- Le disque du rond central de WM 31 caché par le mur vidéo (laissé de côté) ; Mojo Rawley et Tye Dillinger (DLC 2K17)
  verts dans leurs propres fichiers.

Historique complet, essais et détails : docs/archives/mod_maker_anciennes_parties_2026-11-12.md

## WWE All Stars (2026-12-12, demande de l'utilisateur, d'après le Mod Maker de Kaiko)

- Ligne « WWE All Stars » (54510866) dans MES DISQUES, **sans disque** (Unreal Engine 3 : rien du jeu ne se convertit).
- Ses DLC via « + DLC » ; puis « Jumbotrons... » enregistre les 13 vidéos des DLC (`Phase<n>/<nnn>_JumboTron.bik`, Bink 1,
  512 × 512, même nom dans plusieurs phases = une fois) dans un dossier choisi. On les prend ensuite dans VIDÉOS
  D'ENTRÉE (« Vidéo ou image... »).
- Testé hors jeu sur les DLC du PC : All Stars 3 paquets → 31 fichiers .bik, 13 noms ; 2K15 8 paquets (51 catcheurs,
  15 arènes) ; 2K16 6 paquets (38, 6).
- Crédit : idée et liste des fichiers d'après `docs/OTHER_GAMES.md` / `disc_list.cpp` du portage SvR 2011 de Kaiko
  (MIT, déjà dans THIRD_PARTY_NOTICES).

## Issue #102 (2026-12-15, mods 2K14)

- Le Mod Maker ne devine pas le jeu d'un fichier : c'est le jeu coché qui compte. NOUVEAU CATCHEUR : le bouton fichier
  disait toujours « WWE '13 file » même avec 2K14 coché (le portage suivait bien 2K14) ; il dit maintenant le jeu coché.
- Mods 2K14 d'autres sites : ajouter le 2K14 en **dossier** dans MES DISQUES, fichiers moddés à la place des originaux.
- **Idée, pas maintenant (Main 2026-12-15)** : la carte ARÈNES « One arena file » ne prend qu'un fichier SvR 2011
  (`arena_page.h`, PortSvr). Accepter aussi un fichier d'arène WWE '13 / 2K14-2K17 isolé, avec choix du jeu, porté par
  la recette 2K (`port13.h`) ; à vérifier sur un vrai fichier.

## Page LOGOS (2026-12-15, feu vert de l'utilisateur relayé par Main ; idée de Kaiko, MIT, et de Jarrod, BSD-3, aucun code repris)

- `logos.h` (sans ImGui) et `logo_page.h` ; rubrique SAUVEGARDES, sous CAW (`kLogos`, ajouté en fin de l'enum pour garder
  les numéros de WWE12_MM_PAGE).
- 10 pages de 20 places. Page 1 = le vrai `00000001\00PaintTool.pt\SaveData.Dat` : vérifié en entier avant (taille,
  en-tête, 20 sommes, mot final), copie dans `SaveBackups` (comme le CAW), vérifié avant et après l'écriture (.tmp puis
  renommer). Pages 2-10 = `54510890\paint\pNN_sMM.bin` (format 0 validé avec Gameplay ; voir
  `docs/etude_slots_caw_logos_2_0.md` sections 7-9).
- Importer (PNG / JPG / BMP / GIF / TIFF / WebP, aussi en déposant l'image sur « Import ») : mis dans 256 × 256 sans
  déformer, centré, le reste transparent ; toile en vraies couleurs, TGA en 256 couleurs (coupe médiane pondérée,
  alpha compris) ; en-tête de place et en-tête TGA comme ceux d'une place faite par le jeu ; date ; sommes.
  Exporter en PNG (la toile) ; Vider (page 1 : place vide comme celles du jeu ; pages 2-10 : fichier supprimé).
- Testé hors jeu sur une copie du `.pt` de `wwe12_test` : import page 1 et page 2, relecture, vidage ; `pt_check.py`
  trouve les 20 sommes et le mot final justes ; l'image en 256 couleurs est propre (logo du jeu 512 × 512).
- Non vu : l'écran dans la fenêtre du Mod Maker ; en jeu, un logo importé (Paint Tool, CAW) : test de l'utilisateur.

## Entrée, musique et vidéo par tenue (2026-12-21, demande validée par l'utilisateur, relayée par Main)

- NOUVEAU CATCHEUR, sous « Entrance (music, video, entrance) » : quand le mod a 2 tenues ou plus (« All its attires »
  de WWE '13 / 2K), un bloc repliable « Attire N » par tenue, avec 3 listes à recherche (Entrance / Music / Video of
  attire N), « Same as the superstar » par défaut.
- Manifeste : `attire<N>_entrance=<id>`, `attire<N>_music=<id>`, `attire<N>_titantron=<id>` (id d'un catcheur du jeu),
  écrits seulement pour un choix fait et pour les tenues que le portage a faites. Le jeu les lit (Gameplay). Gardés
  dans le projet (mêmes clés), rechargés.
- Le Mod Doctor ne signale pas de clé inconnue : rien à changer.
- Pas dans ce lot : les tenues d'un catcheur du jeu (mods « attire »).

## Arènes PS2 (2026-12-22, liste Kaiko de l'utilisateur relayée par Main)

- `ps2_arena.h` : une arène d'un disque PS2 (Just Bring It à SvR 2011) devient un fichier d'arène « genre SvR 2008 »,
  puis `port_svr_arena::Port` fait le reste. Aucun SvR 2011 nécessaire (l'outil de Kaiko en demande un).
- Dans le Mod Maker : ARÈNES, Nouvelle arène, carte « Jeux PS2 » (liste des jeux PS2 ajoutés dans MES DISQUES).
  Le mod est `private=1` : jamais partagé.
- L'arène de base donne le ring (sans ses images), les barrières, la foule 3D, les lumières et les mouvements.
- **Bannière** (2026-12-23, demande de l'utilisateur : une arène PS2 montrait celle de son arène de base, Fatal 4 Way) :
  `ps2_banner.h` la prend sur le même disque PS2. Affiches toutes faites : 2007 / 2008 (`GM_MODE.PAC` GMMD/Hnnn, 256 x 128),
  2011 (`MATCH.PAC` MENU/MASI), 2010 (fonds d'écran VS). Photo de l'arène assombrie et logo du show : HCTP (`ENTR2D.PAC`
  CS2D), 2004 (`SEASON.PAC` PPVL), 2006 (`MENU.PAC` STTX et SEAM/LGnn), 2009 (`SCRLAY.PAC` et CRMI). Logo sur fond de sa
  couleur : JBI (`EDIT.PAC` STME/PPV), SYM (`EVT.PAC` EVTD/CPPV). Pas de logo sur le disque : le nom écrit. Testé hors
  jeu : 172 arènes sur 172 ont une bannière ; nom écrit pour HCTP SmackDown! (2) et Rebellion, 2009 Night of Champions, et 2006 « Stage 19 » et
  « Stage 21 ».
- **Habillage** (2026-12-23, retour de l'essai : tablier, plaques, écran VS de Fatal 4 Way) : `ps2_look.h`. Tabliers
  `rin_ep00/01` ou `ar_ep00/01` du disque PS2 (même dessin que WWE '12) ; JBI et SYM : logo sur le tablier vierge de
  bg19. Toile : celle d'ECW One Night Stand, sinon la toile unie de bg00. Écran VS (`CardWearing`), transition
  (`Svr07Transition`) et plaques ville / nom (`EtexWearing`) faits du logo ou de l'affiche de la bannière.
- **Flashs du public verts** : les objets du jeu à partir de 20000 viennent de la base, mais leurs images n'étaient
  copiées que pour le ring, la foule et les barrières ; `flash01` (31000) et `rin_mask00` (40200) manquaient. Une image
  absente s'affiche en vert.
- Une arène PS2 déjà faite garde l'ancien habillage : la refaire.
- Laissé de côté : les pièces qu'un mouvement du jeu PS2 déplace (projecteurs mobiles, sinon empilés au centre du
  ring), la table des commentateurs, les armes, la cage.
- Dans les groupes numérotés de `BG.PAC` (JBI, SYM, HCTP, SvR 2004), le numéro s'écrit en hexadécimal : 0x10 = stage 10.
- Testé hors jeu : les 172 arènes des 10 disques converties sur la base RAW, sans erreur, sans image manquante, sans
  numéro en double ; environ 25 vues en 3D dans un petit outil de contrôle.
- Non vu : la carte dans la fenêtre du Mod Maker ; aucune arène PS2 en jeu. Rampe : beaucoup font 1,2 m contre 1,8 m
  pour la base, à surveiller aux entrées. Note de Kaiko : une arène PS2 à la place de SmackDown (numéro 0) figeait son
  jeu avant le menu ; commencer par une arène ajoutée, pas un remplacement.

## Scènes de WWE '13, 2K14, 2K15 pour Créer une histoire (2026-12-22, liste Kaiko de l'utilisateur relayée par Main)

- Page STORY SCENES / SCÈNES (`scenes_page.h`, convertisseur `scenes12.h`) : le joueur choisit un de ces trois jeux dans
  ses disques, coche les scènes, le mod (`type=scenes`, `private=1`, dossier `.svrmods\Scenes`) est créé et installé.
  Les trois jeux ont les mêmes 135 scènes : 30 de leur Créer une histoire (14 seules et 4 questions à 3 suites) et 105
  de leur mode Univers (5000 à 5661, vues chez Kaiko, ajoutées le soir du 22/12). Un disque suffit.
- WWE '12 n'accepte que les numéros 4000 à 4999 : les scènes Univers prennent 4700 à 4804 (`Number12`). **Ne jamais
  changer cet ordre** : une histoire sauvegardée garde le numéro.
- Celles où quelqu'un est attaqué avant ou après le match vont dans ATTACK (liste de Kaiko) : 71 scènes dans cette
  catégorie. La liste prend sa mémoire selon le nombre réel (`sub_8278C2C8`).
- Côté jeu : `wwe12_story_scenes.cpp`, option `wwe12_story_scenes`, **allumée par défaut** depuis le 2026-12-23
  (décision de l'utilisateur ; une histoire avec ces scènes a joué en jeu), pas dans le toml. Elle ajoute les scripts et pistes aux copies servies de `RSC0-3.pac`, et les fiches, placements et
  questions à une copie servie de `sas.pac` (`/SASE/DATA`) ; textes numérotés à partir de 61000.
  Avec le DLC 3 ou 4, le jeu prend `/SASE/DATA` dans le fichier du DLC (`sas_dlc03/04.pac`, 60 Ko : les mêmes 197 scènes,
  ses arènes et tenues en plus dans les morceaux 1 et 2). Notre place y tombait après la fin : CREATE A STORY chargeait
  sans fin (essai du 2026-12-23). La copie part maintenant de la bibliothèque du DLC installé, et la réponse vient de
  `sas.pac` (une autre entrée du fichier est demandée : numéro de fichier et adresse du paquet, +12 et +36).
- Format : les scripts de « 13 » et 2K14 sont ceux de « 12 » à quelques octets près (201 scènes comparées). 2K15 :
  emplacements plus longs, ramenés à ceux de « 12 », question réécrite ; ses textes ont disparu du jeu, remplacés par
  les nôtres. Catégories de 2K14 décalées d'un cran après 6.
- Retiré : les commandes que « 12 » ne connaît pas (0, 53, 54, 55 : liens de la ceinture ; 186 : effet d'écran de la
  caméra) et un numéro de son impossible (4373). Environ 2 500 en tout, dont 2 115 de numéro 0.
- Laissé de côté : les scènes de l'APA (bureau et accessoires absents) et les ouvertures de shows (leurs arènes).
- Testé hors jeu : 135 scènes sur 135 depuis les trois disques (1 min 40) ; la bibliothèque passe de 197 à 332 scènes,
  les 197 du jeu inchangées.
- **Scène absente** (mod retiré, option éteinte) : le jeu plantait sûrement (fiche lue sans vérifier, `sub_82787468`).
  Toujours actif maintenant : une scène parlée du jeu, choisie selon les personnes du moment, joue à sa place ;
  l'histoire garde son numéro. Crochets `sub_828CCC10` (script), `sub_828E5F08` (pistes), `sub_8277CA20` (fiche), méthode
  de Kaiko (`cutscene_mods.cpp`). Journal `[story]`.
- Vignette : une scène ajoutée montre celle d'une scène du jeu (4105 si on s'y bat, 4032 sinon).
- Pas toutes vues en jeu (quelques-unes sur 135). À surveiller : les ceintures (4123, 4164, 4356, 4357, 4371),
  les visages (figés ?).

## Arbitre et annonceur d'une arène ajoutée (2026-12-22, liste Kaiko de l'utilisateur relayée par Main)

- Page ARENA STAFF / ARBITRES (`staff_page.h`, conversion `staff12.h`), refaite le 2026-12-23 comme celle de Kaiko (choix
  de l'utilisateur) : nom, rôle, auteur, version, modèle pris dans un fichier (.pac de personnage ou mod de catcheur
  .svrmod, au format de WWE '12, vérifié par `staff12::Check` ; tenue 1), ce qui manque est affiché. Mod `type=staff`,
  `private=1`, `role=referee` ou `ring_announcer`, modèle `staff/body.bin`, dossier `.svrmods\Staff`.
- Le choix se fait dans la page ARÈNES (`staff_pick.h`) : onglet Départ pour une arène ajoutée installée (écrit tout de
  suite dans son manifest), Détails et étape 4 pour une nouvelle. Manifest de l'arène : `referee=` / `ring_announcer=` =
  dossier du mod, `-` = celui du jeu. Sans ligne : un ancien mod fait pour cette arène (`arena=`) sert encore.
  Vérifié hors jeu (2026-12-23) : les deux pages en anglais, le choix écrit dans le manifest, .pac et .svrmod lus. **Validé en jeu
  par l'utilisateur le 2026-12-23** : WrestleMania 25, avec entrées, Stone Cold annonceur et John Cena arbitre.
- Mêmes numéros que SvR 2011 : arbitre 255, annonceurs 187 et 188. Leur place est petite (un modèle de catcheur entier
  plantait chez Kaiko) : on ne garde que les parties qu'ils ont dans le jeu et on réduit les images. Limites : 1 901 568
  octets pour l'arbitre, 1 087 232 pour l'annonceur (la plus petite des deux), aussi une fois décompressé.
- Côté jeu (`wwe12_arena_pages.cpp`) : option `wwe12_arena_staff`, **allumée par défaut** depuis le 2026-12-23, pas dans le toml. Le modèle est
  ajouté à la copie servie de `chNNN.pac` et donné seulement quand l'arène ajoutée est celle du match (journal `[staff]`).
- Testé hors jeu : 72 modèles du jeu sur 72 tiennent dans la place, pour les deux rôles.
- Limites connues : arènes ajoutées seulement, pas celles du jeu ; pas les commentateurs (150, 153 : refusés aussi par
  Kaiko).

## Page Show pour les shows de l'Univers (2026-12-23)

Go de l'utilisateur, relayé par Main. Partage : la session Mods fait la page et les images ; la session Univers lit le
manifest et crée le show (CREATE A SHOW, `wwe12_universe.cpp`), option `wwe12_universe_show_mods`, allumée par défaut.
**Validé en jeu par l'utilisateur le 2026-12-23** : logo, bannière, calendrier et arène en match.

- Page UNIVERSE SHOWS / SHOWS (`show_page.h`), disposition de Kaiko (`show_page.cpp`) sans le calendrier ni l'image de
  chargement, pas trouvés dans WWE '12.
- Mod `type=show`, dossier `.svrmods\Shows\<id>` (sans espace) : `name` (31 lettres au plus, sans accent), `base` =
  raw / smackdown / superstars, `arena` = numéro de scène du jeu, `arena_mod` = dossier d'une arène ajoutée (passe avant),
  `day` = monday à saturday. Tout sauf nom et base est facultatif. Images `show/logo.dds` (256 x 128) et
  `show/banner.dds` (512 x 128), DXT5. Il se partage comme les autres mods.
- Images : aucune case du jeu n'est prise. Au démarrage, `MenuPictures` (`wwe12_superstar_mods.cpp`) les ajoute sous des
  noms nouveaux : `PPV_M0n` (modèle `Add_01`), `PPV_M0n2` (`Add2_01`), `PPVbg_M0n` (`PPVbg_origin01`). Le mode Univers
  demande leur nom par `Wwe12ShowPictureName(id, 0 logo / 1 petit logo / 2 bannière)`. Six mods avec images au plus.
- Mesuré hors jeu : ces modèles ne sont que dans la mise en page `MLYE/USEI` (HD et SD) ; six shows l'agrandissent
  d'environ 450 Ko dans le fichier et 790 Ko une fois ouverte.
- L'écran VS reste celui du show de base (la bannière ne sert que dans les menus). Non vu : la page en français.

## Comparaison avec la source de Kaiko (608bf8c8, 2026-12-22)

- Arènes PS2 : ses outils n'ont pas changé depuis notre version. Repris : une arène PS2 ne peut pas **remplacer**
  SmackDown (chez lui le jeu se bloquait avant le menu, 2 fois sur 2) ; la page le refuse et propose de l'ajouter.
- Scènes : voir plus haut (105 de plus, scène absente, vignettes). Il n'a pas les questions à trois réponses ; nous oui.
  Pas repris : son aperçu des scènes dans le Mod Maker, et le refus de partager une histoire qui utilise ces scènes.
- Arbitre et annonceur : même règle de taille, même principe. Chez lui l'arène nomme son arbitre et un modèle trop gros
  est refusé ; chez nous le modèle est réduit (et l'arène nomme aussi son arbitre depuis le 2026-12-23). Rien à corriger.

## Noms en double dans les listes (2026-12-28, demande de l'utilisateur)

- Le disque a quatre noms en double : Edge 110 / 54 et Christian 276 / 55 (« (DLC) »), Michael Cole 50 / 150 et Jerry
  Lawler 51 / 153. 50 et 51 sont les jouables (leurs vraies notes, fiche `chEtc.pac`) ; 150 et 153 les commentateurs
  (toutes les notes à 50, comme l'arbitre 255), marqués « (commentator) ». Aucun n'est retiré.
- Un seul endroit : `dlc_stars::DiscName`, aussi utilisé maintenant par la page des pancartes et la liste des vidéos.

## Brillance des catcheurs repris de SvR (2026-12-28, demande de l'utilisateur : « se baser sur ceux de WWE '12 »)

- Cause : chaque morceau du modèle prend la matière du morceau de WWE '12 le plus proche. SvR 2011 marque souvent sa peau
  (`g_iMuscleParts`), SvR 2009 et 2010 jamais : bras, torses et jambes prenaient la matière des vêtements (`yCh_gear`,
  spéculaire 5 à 50 + base 3). Sur 28 catcheurs communs aux deux jeux, 11 de SvR 2009 avaient 17 à 99 % de cette matière
  sur de la peau (Beth Phoenix 34 %) ; chez WWE '12, presque rien.
- Corrigé (`port_svr.h`) : `MarkSkin` reconnaît la peau à sa couleur (60 % de la surface du morceau) et lui donne une
  matière de peau de WWE '12. Contrôle sur les modèles de WWE '12 : moins de 0,2 % des vêtements pris pour de la peau.
  Après : 0 à 8 %, sauf ch137 (24 %, inchangé). Un modèle de base sans matière de peau (costumes : 187, 188) ne change pas.
- `Shine` : la moyenne de toute l'image comptait cheveux et yeux (255). La peau ne dépasse plus celle du modèle de
  WWE '12 ; ne fait que baisser. Vaut aussi pour SvR 2007, 2008, 2010 et 2011.
- Image de relief nommée autrement (2009 ch154 « 5402Norm », 2008 ch12 « 1202bump ») : maintenant trouvée.
- Validé en jeu par l'utilisateur (2026-12-28). Un catcheur déjà porté doit être refait dans le Mod Maker.

## Photographes de Melina (2026-12-28, captures de l'utilisateur : « cameraman » en T)

- Les quatre photographes sont un **objet** (2074, type 0x100), pas des personnages. SvR les anime avec une piste de corps
  (21 os) ; WWE '12 avec ses propres os (Bip...). Le convertisseur leur donnait à tous le même bloc de WWE '12 (son entrée
  571, premier photographe, premier segment) pour tous les segments : tous au même endroit, puis bras écartés.
- Corrigé (`svr11_entrance.h`, `Convert`) : un objet dont le modèle de WWE '12 a un corps est converti comme le catcheur.
  Vérifié hors jeu contre l'entrée 571 de WWE '12, la même : positions identiques à 1 cm près au début des segments, poses proches.
- Entrées touchées : Melina, Nitro et Melina, MNM (et Joey Mercury en 2008), de SvR 2008 à 2011. 2074 est le seul objet de ce genre.
  Une entrée déjà ajoutée doit être refaite dans le Mod Maker.
- Premier essai en jeu (2026-12-28) : un seul photographe bougeait, un homme restait en T dans le ring. Cause : chaque
  piste porte le numéro de son objet en texte (« 250NN », à +0x4C de l'en-tête) et le jeu cherche le mouvement par ce
  numéro. Le convertisseur gardait celui de la piste copiée : les quatre photographes étaient tous « 25022 ». Les 2 415
  pistes des 247 entrées de WWE '12 suivent la règle ; 92 entrées de SvR 2010, 73 de 2009 et 68 de 2008 avaient au moins
  un mauvais numéro (objets, cordes, second catcheur). Corrigé dans `Convert`, plus aucun écart de SvR 2008 à 2011.
- Tapis rouge (objet 2073 : Melina, MNM, Joey Mercury 2008) : jamais montré (`HideCarpet`, `svr_scenes.h`). Le mouvement
  de WWE '12 (entrée 751) le tient à 1,20 m du sol et WWE '12 l'a retiré de son entrée de Melina (571). Validé en jeu par l'utilisateur (2026-12-28).

## Objets tenus en main des entrées SvR 2011 (2026-12-25)

- Commandes : 187 → 166, 188 → 167 (la main), 114 v → 180 v (d'après `wwe13_entrance.py` de Kaiko, dans l'autre sens).
- Pose, dans le repère de la main : position (cm) (x, -z, y) pour 188, (x, z, -y) pour 187 ; rotation C × R, C = `HandA`
  (pas sa transposée). Mesuré sur 139 cas communs aux deux jeux (1 mm, 0,6°) et contrôlé avec le convertisseur sur la
  scène 8102 (`Winning2.pac`, vainqueur qui tient la valise 2053). Couvercle (`bone01`) à 0, comme WWE '12.
- Fait dans `svr11_entrance.h` (`PropBlock`, `kHeldProp`) : seulement les objets sans entrée de WWE '12 qui les tienne
  (`PropDonors12` inchangé).
- `tools/dev/svr_pack_entrance.cpp` : une entrée au format SvR 2011 donnée en deux fichiers → un mod d'entrée privé.
  Essai : entrée avec mallette du paquet de BryanCisf (2053 remplacé par 2557), vue en jeu le 2026-12-25 (« elle est
  bien », mallette à mieux caler dans la main). Cause : la poignée de 2557 est 3 cm plus loin en épaisseur que celle de
  2053, donc derrière le dos de la main. `GripOf` / `kFistX`, `kFistZ` : la poignée est ramenée au creux du poing tant
  qu'elle est à moins de 8 cm (de moins en moins jusqu'à 16 cm) ; pas de décalage fixe, les entrées prennent la poignée
  d'un côté ou de l'autre. Vérifié par calcul sur les 17, pas encore revu en jeu. Données de
  WWE 2K25, jamais dans le dépôt.

- **Repère d'un objet tenu (2026-12-26)** : le moteur l'attache dans les axes de l'os de la main tournés d'un demi-tour
  autour de x. Prouvé sur les ceintures tenues à deux mains de WWE '12 (l'autre main sur l'objet : 64 cas sur 75, 4 avec
  l'os brut) et en redessinant une capture du jeu. La règle ci-dessus est donc juste pour tout, le paquet 2K25 compris.
  Un essai avec « les axes de l'autre main » (849722ea) était faux : vu en jeu, pire qu'avant. Tout calcul de main hors
  jeu doit tenir compte de ce demi-tour ; creux du poing en z -1,6 (il était à +1,6, vers le dos de la main).
- Entrées à mallette de WWE 2K25 (`Held2K25()`, `svr_pack_entrance` seulement) : mallette à 0,8 (205 / 256 : taille
  de la 2053, celle du pack de BryanCisf ; choix de l'utilisateur, 0,7 préparé puis abandonné sans essai),
  clés du corps plus fines (0,04°) pour qu'une mallette posée ne tremble pas.
- Deux défauts du paquet lui-même, corrigés dans ses fichiers avant la conversion : 26007 (GENERIC FEMALE), segments 15
  (après l'image 256) et 20 : mallette décalée de (91, 0, 53) cm dans le monde, et -10 en hauteur quand elle est tenue ;
  26003 (CARMELLA), segments 15 (images 88-204) et 20 (4-184, 194-220) : poignée 20 à 45 cm sous le poing gauche.
- **Pas de commande 179 sur un objet tenu en main (2026-12-26)** : `PropBlock` ajoutait « 179 = 1 » à tout objet qui n'en
  avait pas (règle du tunnel de MVP). Aucun des ~160 blocs d'objets tenus de WWE '12 (166 / 167) n'en a. Avec elle, la
  mallette pendait 10 à 16 cm sous le poing de Beth Phoenix (mesuré sur la vidéo de l'utilisateur, squelette recalé sur
  les images), quelle que soit la main d'accroche. Explication supposée, non lue dans le code du jeu : 179 (1 / 2)
  compense la taille du catcheur pour un objet libre. Vu en jeu le 2026-12-26 : « c'est quasi parfait, on garde ».
- 26007 et 26003 étaient aussi accrochées à la main qui ne tient pas la mallette (19 % et 27 % du temps ; les 15 autres :
  0 à 3 %) : même place dans le monde, bonne main (`work/mitb_2k25/rehand.py`, `fixed3/`, hors du dépôt).

## Son des explosions des entrées ajoutées (2026-12-26, validé en jeu)

Option `wwe12_entrance_pyro_sound` (allumée par défaut), `wwe12_sound_tables.cpp` + `wwe12_pyro_banks.h`. Analyse de
départ : Jay (note d'un joueur).

- Le jeu charge la banque de sons des explosions (`sound/Entrance.pck`) d'après le NUMÉRO de l'entrée, dans une liste de
  `pac/sound.pac` (55 numéros) ou du `sound_dlc_NN.pac` le plus récent (DLC 3 : 55, DLC 4 : 57). Un numéro absent est muet.
- Le chargeur (`sub_827596D0`) convertit les cellules à la suite de l'en-tête, sans suivre leur pointeur « suivant » :
  des cellules ajoutées ailleurs ne sont pas converties. La liste entière est donc réécrite à la fin de la table et le
  seul pointeur vers elle est changé, dans la copie donnée à `sub_82759160` (disque, DLC et `mods/pac/sound.pac`).
- Banques : les sons du `GMEV_<n>.bin` du mod (enregistrement 0, type 1, valeur 10 = numéro du son), deux au plus comme
  les entrées 338, 509 et 702 du jeu ; ou la ligne `pyro_bank=Pyro_Kane,Pyro_Edge` du manifeste.
- Table son -> banque : 40 des 43 entrées du jeu qui ont des sons donnent leur vraie banque ; 509, 702 et 771 diffèrent.
