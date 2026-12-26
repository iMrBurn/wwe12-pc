# Musique d'intro des shows (pyro) : étude (2026-12-19 / 20, mise de côté)

Idée de Jay (Discord) : choisir la musique qui joue pendant le pyro d'ouverture des shows hebdo et des PPV (Raw, NXT,
WrestleMania…), et la garder avec une arène portée. **Décision du user du 2026-12-20 : on laisse tomber pour l'instant.**

## Ce qui est sûr

- **La musique n'est pas dans les données de l'intro.** Les vidéos `movies\season\loading_<show>_pyro.bik` (table de
  pointeurs à 0x82001470, entrées pyro à partir de 0x82001540) n'ont pas de piste audio. Les scènes d'intro de
  l'exhibition (4226-4244, 4263-4265, « Show-Intro_RAW »…, RSC2.pac EVPW) n'ont pas d'enregistrement de musique. Leur
  GMEV (gm.pac) ne contient que les positions des pyros. La table des sons des scènes (sound.pac, entrée GEMD,
  ZLIB → « DBME ») n'a pas d'entrée pour elles ; ses « LoadShow » sont les voix des commentateurs sur l'écran de
  chargement (section SLWR, numéros 7000-7047).
- **En Univers, il n'y a pas de scène d'intro** : aucune scène 42xx n'est demandée. Le pyro est la vidéo
  `loading_<show>_pyro.bik` de l'écran de chargement, et sa musique joue pendant ce chargement.
- **La musique passe par le gestionnaire de musique** (M = `[[0x83231754] + 52]`, ses emplacements ; voir
  `wwe12_jukebox.cpp`). Chaque son de ce gestionnaire reçoit son nom par `sub_8270EEB0(objet, "@%s-%s", conteneur,
  nom)`, écrit à objet+8 : « @System-Menu_Music », « @Entrance_Music-MUS_%04d_0_0 », foules, annonceurs, etc. Les
  constructeurs de noms sont `sub_8271F080`, `sub_8271C9B0`, `sub_8271CA48`, `sub_8271F790` et `sub_8271F1C8`.
- **Journaux du 2026-12-19 / 20 (show Raw et PPV en Univers) :** aucune des trois fonctions de lecture
  (`sub_821D6068` « joue la musique N », `sub_8271A828` le lecteur, `sub_8271F080` le nom MUS) n'est appelée pendant
  le show. Le passage nom → identifiant du moteur de son (`sub_82E578A8`) et son PostEvent par identifiant
  (`sub_82E560F0`) n'ont rien écrit non plus. Le désassemblage de l'exe montre que les appels du jeu arrivent bien
  dans les crochets : ces chemins ne servent simplement pas.
- **Arènes ajoutées** : numéro fictif 150 + n, seule la base est connue (`sub_825A56C8`). En Univers, elles sont
  retirées (décision du 2026-10-26).

## Si on reprend

- Le journal v4 est prêt (8994520) : `port/src/native/wwe12_pyro_music.cpp`, cvar `wwe12_pyro_log` (OFF par défaut),
  lanceur `tools/dev/lancer_test_pyro_journal.bat` (journal `test_pyro_journal.log`, vidé à chaque lancement).
- Il écrit le nom de chaque son du gestionnaire. `sub_8270EEB0` est accroché par `wwe12_universe.cpp`, dont le crochet
  appelle `Wwe12PyroSoundName`. Chaque crochet écrit aussi une ligne témoin « first call of … (log on/off) ».
- Essai à faire : un show Raw en Univers, puis lire le nom « @conteneur-nom » qui part pendant l'écran de chargement.
- Interface déjà acceptée par Main : une page PYRO MUSIC dans OPTIONS > JUKEBOX, une ligne par show (ORIGINAL ou
  n'importe quel thème), réglage dans `jukebox_pyro.txt`, cvar OFF par défaut, pas de clé toml.
