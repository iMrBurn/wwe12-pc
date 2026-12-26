# Mods, CAW et sauvegarde : fichiers effacés, CAW « perdus » (étude, 2026-12-11)

Demande de la Main, priorité haute :
- **A.** Ghost (Discord) : « à chaque fois que j'enlève les mods, mes CAWS partent avec ».
- **B.** Issue #100 : ses copies de sauvegarde renommées (`SaveData.bak`, `SaveData3.bak`...) ont été **effacées** au
  lancement suivant. L'import de CAW ne marcherait pas sans modifier `SaveData.dat`. Le diagnostic donne de faux chiffres.

Étude **en lecture seule** : rien n'a été compilé ni lancé, aucun code changé.
Légende : **PROUVÉ** = lu dans le code ; *PROBABLE* = à confirmer par un test en jeu.

Le plantage vers 24 superstars ajoutées est traité dans `docs/etude_limite_memoire_512mo_2_0.md` (même jour) : il vient de
`wwe12_heap_grow_from = 25`. Il n'est pas repris ici.

## En bref

1. **Oui, notre jeu efface des fichiers du dossier de sauvegarde que nous n'avons pas créés.** C'est le cas de #100.
   **PROUVÉ** :
   - WWE '12 enregistre ses paquets avec le mode **CREATE_ALWAYS** : drapeaux `0x812` dans `sub_8288BA00` et
     `sub_8288B338`, passés par `sub_8288A940` puis `sub_82A8C568` à `XamContentCreateEx`.
   - Notre SDK (comme Xenia) traite ce mode en **effaçant tout le dossier du paquet** avant de le recréer : `xam_content.cpp`
     case 2, puis `ContentManager::DeleteContent`, puis `std::filesystem::remove_all(package_path)`.
   - Le dossier `...\00000001\SaveData.dat\` contient normalement un seul fichier, `SaveData.Dat`. Un `SaveData.bak` posé
     **dans ce dossier**, à côté de `SaveData.Dat` (c'est là qu'on le met quand on copie-renomme), disparaît donc au
     premier enregistrement du jeu, juste après le démarrage.
   - Sur Xbox 360, un paquet ne peut pas contenir d'autre fichier : la question ne se pose pas.
2. **Deuxième façon d'effacer : PLAY WITHOUT MODS.** **PROUVÉ** :
   - Au démarrage suivant, `Wwe12NoModsRestore` (`wwe12_superstar_mods.cpp`) **efface tout le dossier**
     `B13EBABEBABEBABE\54510890` et remet la copie faite au lancement sans mods.
   - Tout ce qui a été écrit ou posé dans ce dossier entre-temps est perdu, sans copie : la partie jouée sans mods
     (voulu), les CAW créés pendant cette partie, et tout fichier ajouté à la main.
3. **Les CAW de Ghost.** Le numéro d'un catcheur ajouté est **stable** : `superstar_slots.txt`, gardé même quand le mod
   est coupé. Le pack `WWE12PCMODS` **n'est jamais retiré** quand on désinstalle les mods (`RemovePack` le garde).
   Désinstaller un mod ne décale donc rien et n'efface aucun CAW. **PROUVÉ.** Il reste deux chemins qui font
   « disparaître » des CAW :
   - **PLAY WITHOUT MODS** (point 2). Les CAW créés pendant une partie sans mods sont effacés au démarrage suivant.
     *PROBABLE* aussi : sans le pack, le jeu refuse la sauvegarde qui utilise ses catcheurs (« downloadable content
     missing or damaged ») ou cache les CAW qui en utilisent (thème, vidéo d'entrée, prises du pack). Ces CAW-là
     reviennent dès que le jeu repart avec les mods : **réversible**.
   - **VÉRIFIER LES MODS > « Retirer du pack »** dans le Mod Maker, ou effacer à la main
     `Documents\wwe12\0000000000000000`. La sauvegarde qui utilise ces catcheurs est alors refusée par le jeu.
     **Réversible** : remettre le mod, ou la copie automatique de `SaveBackups` (faite avant chaque changement du pack).
4. **L'import de CAW écrit bien `SaveData.dat`** (Mod Maker > CAW > Importer, `caw_page.h` `Import`). Il copie la
   sauvegarde, choisit une place libre, écrit le `.cas`, son en-tête **et la fiche du CAW dans `SaveData.dat`**
   (0x1B9E8 + place × 0x6E4), puis refait la somme de contrôle. **PROUVÉ** (lecture).
   - Il lui faut un `SaveData.dat` lisible. Le joueur de #100 avait perdu le sien, donc l'import refusait (« save can't
     be read »).
   - Déposer des `.cas` dans le dossier `mods` ne marche pas : ce n'est pas la bonne voie.
   - « 0x6E4 et 50 places » reste **à vérifier en jeu** avec un 2e CAW (`docs/mod_maker.md`).
5. **Le diagnostic du launcher est trompeur.** **PROUVÉ** (`launcher.cpp`, rapport de diagnostic) :
   - « DLC installed » compte les dossiers de `0000000000000000\54510890\00000002`, **notre pack `WWE12PCMODS` compris**.
     Un joueur sans DLC voit donc « 1 ».
   - « Mod files » compte **tous les fichiers** sous `mods\`, y compris ceux des mods installés (`mods\.svrmods\...`) :
     174 fichiers pour quelques mods. Ce n'est pas un nombre de mods.
   - « Windows: 10.0 build 28000 » : Windows 11 se déclare 10.0. Un build ≥ 22000 est Windows 11.

## 1. Où sont les fichiers de sauvegarde

`Documents\wwe12\B13EBABEBABEBABE\54510890\` :
- `00000001\SaveData.dat\SaveData.Dat` : la sauvegarde. Chaque « paquet » Xbox est un **dossier**, comme sous Xenia.
- `00000001\NNCreateSuperStar.cas\SaveData.Dat` : un CAW par paquet ; `00ScriptShow.sas\SaveData.Dat`...
- `Headers\00000001\<paquet>.header` : l'en-tête de chaque paquet (nom affiché, titre, licence).

Le joueur de #100 se plaint de ce découpage « header + données ». C'est le format des paquets Xbox, rangés en dossiers
comme le fait Xenia. Le launcher sait **importer** une sauvegarde Xbox 360 (STFS) : SAUVEGARDES > Importer. Il ne sait pas
**exporter** vers un fichier STFS pour un éditeur de sauvegardes 360. C'est une idée à garder.

## 2. Tout ce qui efface dans le dossier de sauvegarde (relevé du code)

| Qui | Quoi | Copie avant ? | Risque |
|---|---|---|---|
| SDK, `XamContentCreateEx` CREATE_ALWAYS (le jeu, à chaque enregistrement) | `remove_all` du dossier du paquet + son `.header` | **non** | **fichiers ajoutés dans un dossier de paquet : perdus** (#100) |
| `Wwe12NoModsRestore` (démarrage après PLAY WITHOUT MODS) | `remove_all` de `54510890`, remise de la copie | non (c'est la copie qu'on remet) | **tout ce qui a été fait ou posé pendant / après la partie sans mods** |
| Launcher SAUVEGARDES « Restaurer » / « Repartir de zéro » | `remove_all(SaveDir())` | **oui** (copie automatique avant) | faible : la copie garde les fichiers ajoutés |
| Launcher, élagage des copies automatiques (`PruneAutomatic`) | copies automatiques au-delà des plus récentes | — | une vieille copie contenant des `.bak` finit élaguée |
| `BackupSave` (`wwe12_superstar_mods.cpp`, avant un changement du pack) : 10 copies automatiques gardées | idem | — | idem |
| Import de sauvegarde 360 (`wwe12_saves.cpp`) | remplace le paquet du même nom | copie par le launcher avant | faible |
| Mod Maker CAW (import, image) | écrit le `.cas`, l'en-tête, `SaveData.dat` | **oui** (`SaveBackups`) | faible |

Pas de suppression trouvée dans l'installation des DLC (`wwe12_dlc.cpp` n'efface que dans le cache Xbox et ses
dossiers à elle) ni dans le nettoyage de la partition cache (`xbox_cache`).

## 3. Ce qu'on peut faire (à décider ; rien de fait)

1. **SDK, CREATE_ALWAYS sans perte** (Gameplay, patch du SDK, petit) : avant `remove_all` d'un dossier de paquet,
   **déplacer les fichiers qui ne sont pas les siens** dans `Documents\wwe12\SaveBackups\<date>_rescued\<paquet>\`.
   Pour WWE '12, les siens = `SaveData.Dat` (le même nom dans tous ses paquets). Plus général : sauver tout le paquet
   s'il contient autre chose qu'un seul fichier. Une ligne de journal le signale. Environ 1 h, risque faible.
2. **PLAY WITHOUT MODS plus sûr** (Mods / launcher) :
   - avant l'effacement, garder la sauvegarde de la partie sans mods dans `SaveBackups` (« partie sans mods ») au lieu
     de la jeter ;
   - dire clairement dans le launcher, sur le bouton : « ce que vous faites dans cette partie (CAW compris) n'est pas
     gardé ».
   Environ 1 h.
3. **Avertir avant de casser une sauvegarde** :
   - Mod Maker, « Retirer du pack » : dire si la sauvegarde utilise ce catcheur. Il le dit déjà en partie
     (`mod_doctor.h` : « once no save does »).
   - Launcher, désinstallation d'un mod de catcheur : expliquer que le catcheur reste dans le jeu tant qu'une sauvegarde
     l'utilise.
4. **Diagnostic** (Launcher, petit) :
   - « DLC installed » sans `WWE12PCMODS` ;
   - compter les mods installés par type plutôt que les fichiers ;
   - écrire « Windows 11 (10.0 build N) » quand N ≥ 22000.
5. **FAQ** : où mettre ses propres copies (hors du dossier `54510890`, ou par SAUVEGARDES > Copie), et comment importer
   un CAW (Mod Maker > CAW > Importer, jamais par `mods\`).

## 4. Ce qui reste à vérifier en jeu (test de l'utilisateur)

- Partie **sans mods** avec une sauvegarde qui a des catcheurs ajoutés : le jeu refuse-t-il la sauvegarde, ou cache-t-il
  seulement les CAW qui utilisent le pack ? Au retour avec les mods, tout est-il là ?
- Import d'un **2e** CAW (taille de fiche 0x6E4 et 50 places, jamais vues avec deux CAW).
- Après le correctif 1 : un fichier `SaveData.bak` posé dans `SaveData.dat\` part dans `SaveBackups\..._rescued`.
