# Étude : créations de la communauté (« Community Creations », 2.0)

Demande de l'utilisateur relayée par la Main le 2026-12-06 : partager et télécharger les créations des joueurs (CAW,
arènes, logos / Paint Tool, histoires, entrées, Create-a-Finisher, Match Creator). Point de départ : la proposition de
Python840 (issue #94). **Étape 1 acceptée** : son archive `github.com/Python840/CAWchive` (vide pour l'instant ; envois
par formulaire d'issue, retrait par un 2e formulaire, version du port et créateur notés). **Étape 2** : un navigateur
en lecture seule dans le Mod Maker. **Étude seulement, en lecture seule** : rien de codé, compilé ni lancé.

## 0. En bref

- **Seuls les CAW ont déjà un export / import** (`.wwe12caw`, page CAW). Les autres créations sont rangées dans la
  sauvegarde, la plupart dans **leur propre fichier** (arène `.car`, logo `.pt`, histoire `.sas`...), dont **aucun
  n'est décodé**.
- **Sans serveur à nous** : des dépôts GitHub de la communauté, chacun avec un `index.json`. Le Mod Maker les lit en
  HTTPS (WinHTTP, comme la mise à jour du launcher), **seulement après un « oui » du joueur**, et il vérifie chaque
  fichier avant de l'importer.
- **Ordre conseillé :** (1) navigateur CAW en lecture seule (avant la 2.0, ~2 à 3 jours) ; (2) logos Paint Tool
  (étude du format, puis export / import) ; (3) arènes créées ; (4) histoires ; le reste après la 2.0.

## 1. Inventaire par type

Les noms de fichiers viennent du `default.xex` du jeu (chaînes `%02d...`, relevées le 2026-12-06). Chacun est un
fichier dans le paquet de sauvegarde (`Documents\wwe12\B13EBABEBABEBABE\54510890\00000001\`), comme
`NNCreateSuperStar.cas`.

| Création | Où dans la sauvegarde | Export / import aujourd'hui | Ce qu'il faudrait | Difficulté |
|---|---|---|---|---|
| **CAW** | `NNCreateSuperStar.cas` (1 357 028 octets) + sa fiche dans `SaveData.dat` (0x6E4 octets) | **Oui** : `.wwe12caw` = zip de `caw.cas`, `record.bin`, `header.bin` (`caw_page.h`), sauvegarde copiée avant l'import, première place libre | Rien pour l'archive. Logos : voir ci-dessous | **fait** |
| **Logo Paint Tool** (Create-a-Logo, aussi utilisé sur les CAW, arènes, pancartes) | `NNPaintTool.pt` (nom dans le xex), 20 fiches de 0x50468 octets (`docs/univers.md`) | **Non** | Lire le format sur une sauvegarde qui a un logo ; export / import comme les CAW (fichier + place libre). **On ne sait pas si un logo suit son CAW** : le `.wwe12caw` ne contient pas la bibliothèque Paint Tool, et on ignore si le `.cas` garde une copie du logo ou un numéro (#94 : Python840 va tester) | **M** (risque : sauvegarde) |
| **Arène créée** (Create an Arena) | `NNCreateARing.car` (nom dans le xex) ; dans l'Univers, scènes 200-249 (`Uni_arena_CAR`) | **Non** | Lire le format ; ses logos sont sans doute des logos Paint Tool (même problème que les CAW) | **M** |
| **Histoire** (Story Designer / Create a Story) | `NNScriptShow.sas` (vu dans la sauvegarde de test) ; sans doute `NNSceneDat.scn` avec | **Non** | Format à lire ; une histoire nomme des catcheurs (y compris des CAW) et des arènes : il faut les retrouver ou les remplacer à l'import | **L** |
| **Entrée créée** (Create an Entrance) | Pas de fichier à elle dans le xex : sans doute dans `SaveData.dat` (non vérifié) | **Non** | Trouver sa place et sa taille ; elle peut utiliser des musiques et vidéos du joueur (à exclure ou à remplacer) | **M** |
| **Finisher créé** (Create-a-Finisher) | Pas de fichier à lui : sans doute dans `SaveData.dat` (non vérifié) | **Non** | Trouver sa place ; il ne nomme que des pièces d'animation du jeu (pas de données à copier) | **M** |
| **Prises d'un catcheur** (move-set édité) | `SaveData.dat` (non vérifié) | **Non** (le Mod Maker fait des mods de prises, pas des exports de sauvegarde) | Comme les entrées | **M** |
| **Match Creator** | Pas de fichier connu ; on ne sait pas si le jeu garde des réglages nommés | **Non** | Vérifier d'abord qu'il y a quelque chose à partager | **S** à vérifier, sans doute rien |
| Ralentis / captures | `NNRecordingDat.rec`, `NNScreenShot.ss` | **Non** | Hors sujet (pas des créations à partager) | — |
| `NNEncodeDat.enc` | inconnu | — | à identifier | — |

**Mods du Mod Maker** (`.svrmod`) : ils se partagent déjà comme fichiers, mais beaucoup contiennent des **données
d'autres jeux** (catcheurs, arènes, entrées, ceintures portés depuis les disques du joueur). Ceux-là **ne peuvent pas**
aller dans une archive publique. Seuls ceux faits entièrement par le joueur (images à lui, par exemple un pack de
REGARDER avec ses propres images) le peuvent, et c'est difficile à vérifier automatiquement. → Hors de l'archive pour
l'instant (question à l'utilisateur).

## 2. Hébergement sans serveur à nous

- **Les dépôts** : des dépôts GitHub publics tenus par la communauté (le premier : CAWchive). Chacun a un **index**
  `index.json` à sa racine, lu par `https://raw.githubusercontent.com/<compte>/<dépôt>/<branche>/index.json` :

  ```json
  {
    "format": 1,
    "name": "CAWchive",
    "entries": [
      {
        "id": "scorpion-python840",
        "type": "caw",
        "name": "Scorpion",
        "author": "Python840",
        "original_creator": "",
        "tags": ["mortal kombat", "masked"],
        "date": "2026-12-06",
        "port_version": "1.5.0",
        "url": "caws/scorpion.wwe12caw",
        "size": 1410000,
        "sha256": "…",
        "preview": "caws/scorpion_thumb.jpg",
        "preview_size": 24000,
        "picture": "caws/scorpion.png",
        "notes": "custom logo untested"
      }
    ]
  }
  ```

  Champs : `name`, `author`, `type` (caw, logo, arena...), `tags`, `date` (AAAA-MM-JJ), `preview` (petite vignette,
  au plus 256 × 256 et 64 Ko : refusée au-delà), `size`, `sha256`, `url` (chemin dans le dépôt ou lien
  `raw.githubusercontent.com` du même dépôt, rien d'autre), plus `port_version`, `original_creator`, `picture` (grande
  image de la page détail, 2 Mo au plus), `notes`. L'index est lu au départ, les vignettes de la page affichée ensuite
  (gardées en cache), le fichier seulement au clic sur Installer.
- **Liste des dépôts** : écrite dans le code du Mod Maker (pour commencer, CAWchive seul ; d'autres après accord de
  l'utilisateur). Pas de clé toml (pas sans l'accord de l'utilisateur), pas d'URL tapée par le joueur au début : on
  évite qu'un lien piégé passe pour officiel.
- **Lecture en HTTPS** : WinHTTP, comme `launcher/updater.h` (déjà fait pour les versions sur GitHub). Pas de compte, pas
  de jeton, pas de cookie. Rien n'est envoyé depuis le jeu ni le Mod Maker : **lecture seule**. Les envois se font sur
  GitHub, par les formulaires de l'archive.
- **Consentement** : l'onglet COMMUNAUTÉ de la page CAW est **éteint** tant que le joueur n'a pas cliqué « Voir l'archive
  de la communauté (GitHub) ». Ce bouton dit ce qui sera lu et d'où, et que ce sont des créations de joueurs, non
  vérifiées par nous. Chaque téléchargement demande un « oui » avec le nom, le créateur et la taille. On garde le choix
  dans le dossier du Mod Maker (fichier à lui, pas de clé toml).
- **Hors ligne, GitHub en panne, limite de requêtes** : un message clair, rien ne change ; le reste du Mod Maker marche
  comme avant. L'index lu est gardé en cache (avec sa date), pour ne pas relire GitHub à chaque ouverture.

## 2 bis. Maquette du palier 1 (souhait de l'utilisateur, 2026-12-06)

Sur le modèle de la page Mods > Discovery du launcher de Kaiko (SvR 2011 PC), dans le Mod Maker :

- **Deux onglets : INSTALLÉS / DÉCOUVRIR.** INSTALLÉS = ce que le joueur a déjà (ses CAW de la sauvegarde, les
  créations importées depuis l'archive, avec leur auteur et leur version). DÉCOUVRIR = l'archive. Le premier clic sur
  DÉCOUVRIR montre le consentement du § 2 ; rien n'est lu avant.
- **Barre du haut** : recherche (nom, auteur, tag), filtre par type (Tous, CAW, puis Logos, Arènes... quand ils
  existent), tri (Plus récents, Nom A-Z, Auteur), et « N trouvés. Cliquez sur une création pour sa page. »
- **Grille de vignettes** : pour chaque création, son aperçu (la vignette `preview` de l'index, téléchargée en petit),
  son nom, son auteur et sa date ; une petite marque si elle est déjà installée ou si sa version du port est plus
  récente que celle du joueur. Vignette absente ou refusée : un cadre gris avec le type.
- **Pagination** : 24 par page, « Page 1 sur N », boutons Précédente / Suivante. Seules les vignettes de la page
  affichée sont lues.
- **Page détail au clic** : la grande image, le nom, l'auteur et le créateur d'origine, les tags, la date, la version
  du port, la taille, les notes (par exemple « logo perso non testé »), un lien vers sa page dans le dépôt (pour
  signaler ou demander un retrait), et **INSTALLER** : confirmation (nom, auteur, taille), téléchargement, vérifications
  du § 3, copie de la sauvegarde, puis l'import qui existe déjà (première place de CAW libre). Résultat en clair.
- **Partager** (onglet INSTALLÉS, sur un de ses CAW) : pas d'envoi direct, on n'a pas de serveur. Le bouton prépare
  dans un dossier choisi le `.wwe12caw`, une vignette (256 × 256 JPG faite depuis l'image du CAW), la grande image, et
  une fiche texte avec les champs de l'index à remplir (nom, auteur, tags, version du port déjà mise). Puis il ouvre la
  page d'envoi de l'archive (son formulaire d'issue) avec les instructions. Le joueur dépose lui-même ses fichiers.
- **Recherche, filtre et tri** se font sur l'index déjà lu, sans relire GitHub.

## 3. Règles

- **Que des créations de joueurs** : CAW, logos, arènes, histoires faits dans le jeu, et des images faites par le
  créateur. **Jamais** de fichiers du jeu, de Title Update, de DLC, d'ISO, de liens de téléchargement du jeu, ni de mods
  qui contiennent des données d'un jeu (`.svrmod` portés). C'est déjà la règle de CAWchive (README, section Rules).
- **Version du port dans chaque entrée** (`port_version`) : l'import prévient si la version est plus récente que celle
  du joueur, ou si le format a changé (plus de places de CAW en 2.0, format de sauvegarde).
- **Crédit** : le nom de l'envoyeur et le créateur d'origine s'il est connu, montrés dans la fiche ; le Mod Maker ne
  les retire jamais.
- **Retrait à la demande** : c'est l'archive qui retire (formulaire de CAWchive) ; le Mod Maker relit l'index et ne
  montre plus l'entrée. Ce qui est déjà importé reste dans la sauvegarde du joueur (on ne touche pas à sa sauvegarde à
  distance).
- **Validation à l'import** (un fichier de l'archive est une donnée inconnue) :
  - taille maximum avant téléchargement (CAW : 4 Mo ; image : 2 Mo et 2048 × 2048) et contrôle de la taille réelle ;
  - **SHA-256** du fichier égal à celui de l'index ;
  - `.wwe12caw` : un zip non compressé avec **exactement** `caw.cas`, `record.bin`, `header.bin`, aux tailles connues
    (1 357 028 / 0x6E4 / taille de l'en-tête) ; somme de contrôle du `.cas` vérifiée ; pas de chemin (`..`, `\`) ni
    d'autre fichier. Tout ce qui ne passe pas est refusé avec sa raison, sans rien écrire ;
  - aucun code exécutable : on n'exécute rien, on ne garde que des données à format fixe ; les images passent par
    Windows (WIC) en mémoire et ne sont jamais ouvertes par un autre programme ;
  - la **sauvegarde est copiée avant** chaque import (déjà fait par la page CAW), et l'import refuse si le jeu tourne.
- **Modération** : dans le dépôt (revue des envois par son mainteneur). Le Mod Maker ne modère rien ; il peut seulement
  ne plus lire un dépôt (mise à jour du Mod Maker).

## 4. Plan par paliers (du plus rentable au moins rentable)

| Palier | Quoi | Effort | Quand |
|---|---|---|---|
| 0 | Lien vers CAWchive dans le README et l'aide de la page CAW, dès qu'il y a un premier lot (déjà promis dans #94) | 1 h | dès que Python840 le dit |
| 1 | **Navigateur CAW en lecture seule** (maquette du § 2 bis) : onglets INSTALLÉS / DÉCOUVRIR, consentement, index, recherche / filtre / tri, grille paginée de vignettes, page détail, INSTALLER avec toutes les vérifications du § 3 puis l'import qui existe déjà ; PARTAGER prépare les fichiers à déposer | 3 à 4 jours, risque faible (l'import existe) | **avant la 2.0** |
| 2 | **Logos Paint Tool** : lire `NNPaintTool.pt` sur une sauvegarde avec un logo ; dire si un logo suit son CAW ; export / import `.wwe12logo` ; puis l'archive | 2 jours d'étude + 2 jours | 2.0 si l'utilisateur donne une sauvegarde avec un logo |
| 3 | **Arènes créées** : `NNCreateARing.car`, même méthode (ses logos dépendent du palier 2) | 3 à 4 jours | après la 2.0 si possible |
| 4 | **Entrées et finishers créés** : trouver leur place dans `SaveData.dat`, export / import | 3 à 5 jours | après la 2.0 |
| 5 | **Histoires** : `NNScriptShow.sas` (+ `.scn`), catcheurs et arènes à retrouver à l'import | 1 à 2 semaines | plus tard |
| — | Match Creator : vérifier d'abord qu'il y a des réglages à partager | 2 h | quand on y passe |
| — | Plus de 50 places de CAW (2.0, `docs/limit_breaking.md`) : change le format de sauvegarde → revoir l'import des `.wwe12caw` à ce moment-là | — | 2.0 |

Envoi direct depuis le Mod Maker : **pas prévu** (il demanderait un compte GitHub ou un serveur). Le bouton PARTAGER
prépare seulement les fichiers et la fiche, puis ouvre le formulaire de l'archive (§ 2 bis).

## 5. Questions pour l'utilisateur

1. Palier 1 (navigateur CAW en lecture seule) **avant la 2.0** : oui ?
2. Quels dépôts le Mod Maker a-t-il le droit de lire ? CAWchive seul pour commencer, d'autres seulement après ton
   accord ?
3. Où mettre le navigateur (INSTALLÉS / DÉCOUVRIR) : une page COMMUNAUTÉ à part dans le Mod Maker (conseillé, elle accueillera logos et arènes ensuite), ou dans la page CAW ?
4. Les logos (palier 2) : peux-tu faire, dans le dossier de test, un CAW avec un logo Paint Tool à toi, pour qu'on lise
   le format (et qu'on réponde à #94) ?
5. Les `.svrmod` faits uniquement avec des images du joueur : dans l'archive, ou on garde l'archive aux créations du
   jeu (CAW, logos, arènes, histoires) ?
