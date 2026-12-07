# Étude : sous-onglet DISCOVERY dans la page MODS du launcher (2.0)

Date : 2026-12-07 (Launcher). **Étude seulement** : aucun code, aucune compile, aucun lancement du jeu, rien poussé.
Demande de l'utilisateur relayée par la Main (modèle : Mods > Discovery du launcher 2.2.6 de Kaiko). Base :
`docs/etude_creations_communaute_2_0.md` (§ 2 bis, § 3) et `docs/mod_maker.md`.

## 1. Comment ça s'insère dans la page MODS

- Aujourd'hui (`launcher.cpp`, `PageMods`) : une barre d'onglets `modtabs` avec **Mods installés** (liste `g_mods.Draw`, dossier
  mods) et **Textures**. On ajoute un 3e onglet **Découvrir / Discovery** (à côté de Mods installés, avant Textures). Pas de
  nouvelle page de gauche. Les « sous-onglets INSTALLÉS / DISCOVERY » demandés = les onglets existants + celui-ci.
- Premier clic sur Discovery : **écran de consentement** (rien n'est lu avant) : d'où on lit (liste des dépôts), que ce sont des
  créations de joueurs non vérifiées par nous, bouton « Voir l'archive (GitHub) ». Le choix est gardé dans un fichier à nous
  (`discovery_consent.txt` à côté de l'exe, **pas de clé toml**). Un bouton « Retirer mon accord » dans l'onglet.
- Même style que Kaiko : barre du haut (recherche nom / auteur / tag, filtre par type, tri Récents / Nom A-Z / Auteur,
  « N trouvés »), **grille de vignettes 24 par page** (ImGui : vignette 256 px, nom, auteur, date, marque « installé » / « version
  du port plus récente »), « Page 1 sur N » + Précédente / Suivante, **page détail** au clic (grande image, auteur, créateur
  d'origine, tags, date, version, taille, notes, lien vers la fiche du dépôt, bouton **Installer**). Recherche, filtre et tri sur
  l'index déjà lu (pas de nouvelle requête).
- **Installer** = confirmation (nom, auteur, taille) → téléchargement dans un dossier temporaire du launcher → taille réelle,
  SHA-256 de l'index, zip aux contenus attendus → **le code d'installation qui existe déjà** (`g_mods.InstallFile(fr, zip)` :
  copie dans le dossier mods, jeu fermé exigé). Rien de neuf côté pose des fichiers.
- Vignettes : WinHTTP → octets → WIC (Windows) → texture D3D11 ImGui, **seulement celles de la page affichée**, cache disque
  (`discovery_cache/`), taille ≤ 64 Ko, ≤ 256 × 256 (sinon cadre gris avec le type).
- Hors ligne / GitHub en panne / limite de requêtes : message clair, rien ne change ; l'index lu est gardé en cache avec sa date.

## 2. Ce qui est partagé avec le Mod Maker

- **Un en-tête commun** `port/src/common/community_index.h` (à créer, sans dépendance ImGui) : lecture HTTPS WinHTTP (style
  `updater.h`), analyse de `index.json` (format 1), contrôle taille / SHA-256 / chemin, liste des dépôts, cache. Le launcher et
  le Mod Maker l'incluent tous les deux : le code réseau n'est écrit qu'une fois. L'écran (grille, détail) reste à chacun
  (ImGui du launcher / interface du Mod Maker), car ce n'est pas la même bibliothèque d'écran.
- **Qui fait quoi** : le **Launcher** installe les `.svrmod` (superstars, arènes, ceintures, thèmes...) ; le **Mod Maker** garde les
  **CAW** (`.wwe12caw`, import dans la sauvegarde, qui exige ses vérifications propres) et plus tard logos / arènes créées. Un
  champ `type` de l'index répartit : `svrmod` → Launcher ; `caw` (et plus tard `logo`, ...) → Mod Maker. Chacun **cache** les types
  qu'il n'installe pas (ou les montre avec « s'installe depuis le Mod Maker »).
- **Accord de la session Mod Maker (2026-12-07)** : aucun code réseau chez elle ; en-tête commun accepté. **Format de l'index = celui
  du § 2 de `etude_creations_communaute_2_0.md`, tel quel** (`"format": 1`, `entries` : id, type, name, author, original_creator,
  tags, date, port_version, url, size, sha256, preview, preview_size, picture, notes) : pas de 2e format ; seule valeur nouvelle :
  `type = "svrmod"`. **Contrainte dans l'en-tête** : un mod dont le manifest a `private=1` (fait depuis le disque du joueur : PS2,
  ports d'autres jeux) n'est **jamais proposé au partage ni envoyé** (le code de partage refuse). Le Mod Maker ne code rien sans le go de
  l'utilisateur et sera prévenu quand l'en-tête existera.
- Reste à caler avant de coder : **nom et emplacement de l'en-tête**, **format exact de l'index** (champs du
  § 2 de l'étude communautés + `type = svrmod` + `files` ?), et **un seul fichier de consentement** commun.

## 3. Dépôts et règles

- Liste **dans le code** (pas de clé toml, pas d'URL tapée par le joueur) : au départ **vide** pour `svrmod` ; CAWchive
  (`github.com/Python840/CAWchive`) pour les CAW (lue par le Mod Maker). Un dépôt de plus = une mise à jour du launcher, après
  l'accord de l'utilisateur.
- **Aucune donnée de jeu** : un mod qui en contient (mods portés d'un autre jeu, PS2 compris) n'est **jamais listé** ; ils restent
  **privés** (envoyés de main à la main). Règle écrite dans le texte de consentement et dans le README du dépôt. Contrôle
  technique minimal au téléchargement (pas de `.pac`, `.xex`, `.bik`, `.iso`, sons du jeu dans le zip ; types de fichiers
  autorisés d'une liste fixe), mais **la vraie barrière est le dépôt** (revue de son mainteneur). On ne peut pas vérifier
  automatiquement qu'un fichier n'est pas dérivé du jeu : on le dit au joueur.
- Garde-fous du § 3 de l'étude communautés repris : consentement avant tout réseau, confirmation à chaque téléchargement, plafond
  de taille (mod : à fixer, 50 Mo ?), SHA-256, zip aux contenus exacts, aucun chemin `..` ou `\`, rien exécuté, retrait par le
  dépôt (l'index change, le launcher ne montre plus l'entrée), sauvegarde avant import (CAW : Mod Maker).

## 4. Premier « mod » de test, sans rien télécharger de réel

- Un **dépôt factice local** : un dossier `discovery_test/` (dans `Documents\wwe12_test`) avec `index.json` et 3 à 5 entrées
  (petits `.svrmod` **sans données de jeu**, par exemple un mod qui ne contient qu'un `mod.json` et une image fabriquée par nous),
  vignettes générées. Une variable d'environnement de test (comme `WWE12_LAUNCHER_ROSTERS_FILE`) fait lire ce dossier en
  `file://` au lieu de GitHub : on montre la grille, la recherche, le détail, l'installation et les refus (SHA-256 faux, trop
  gros, chemin piégé) **sans aucun réseau**. L'entrée « Installer » pose le mod dans le dossier mods de test.
- Ensuite seulement un essai réseau, sur un dépôt de test créé par l'utilisateur ou la Main, après son accord.

## 5. Estimation (jours de travail)

| Étape | Jours |
|---|---|
| En-tête commun (réseau, index, SHA-256, cache) avec le Mod Maker | 1 à 1,5 |
| Onglet Discovery : consentement, recherche / filtre / tri, grille 24 / page, vignettes (WIC → D3D11), pagination | 1,5 à 2 |
| Page détail + Installer (confirmation, téléchargement, vérifications, `InstallFile`) | 1 |
| Dépôt factice de test, refus, pièges (hors ligne, index invalide) | 0,5 à 1 |
| **Total launcher** (en-tête compris) | **4 à 5,5 j**, dont 1 à 1,5 j partagé avec le Mod Maker |

## 6. Questions pour l'utilisateur

1. Onglet **Discovery** à côté de « Mods installés » (recommandé) : oui ?
2. Le launcher n'affiche que les `.svrmod`, les CAW vont au Mod Maker : d'accord ?
3. Dépôts : liste vide au départ pour les mods ; qui crée le premier dépôt (toi, ou un joueur) ?
4. Plafond de taille d'un mod (50 Mo ?) et types de fichiers autorisés dans un mod public ?
