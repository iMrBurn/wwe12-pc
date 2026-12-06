# Étude : page PLAYLIST DU JUKEBOX dans le launcher (2.0)

Date : 2026-11-30 (Launcher). Étude courte, **aucun code écrit**. Demande d'iMrBurn relayée par la Main.

## 1. Ce qui existe (jeu, `wwe12_jukebox.cpp`)
- `Documents\wwe12\jukebox_playlist.txt` : une ligne `off <n>  # NOM` par thème retiré ; pas de ligne = dans la playlist ; fichier absent = tout.
- Le jeu **lit le fichier une seule fois** (`LoadPlaylist`, au premier besoin) et le **réécrit en entier** à chaque changement dans l'écran MA PLAYLIST.
- Les noms des thèmes = noms des catcheurs (`SuperstarName(n)`), plus « musique des menus du jeu » (numéro 1), plus les thèmes ajoutés par mod.
- La liste des thèmes (table de l'exe, DLC possédés, mods) n'est connue que du jeu au lancement.

## 2. Le problème des noms
Le launcher ne sait pas quels thèmes existent (table dans l'exe, DLC possédés, mods). Il sait lire les noms des catcheurs (`disc::SuperstarNames`) mais pas **quels** numéros ont un thème.
- **Option A (recommandée)** : le jeu écrit au lancement `Documents\wwe12\jukebox_themes.txt` (une ligne `<n>  NOM`, ≈ 84 à 150 thèmes). Petit ajout côté Univers (quelques lignes dans `LoadThemes`). Le launcher lit ce fichier : liste complète et exacte (DLC, mods compris).
- Option B : sans changement du jeu, le launcher n'affiche que les thèmes déjà retirés (numéro + nom en commentaire). Il ne peut pas retirer un thème nouveau. Trop pauvre.
- Avant le premier lancement du jeu avec cet ajout : la page dit « Lancez le jeu une fois pour voir les thèmes » (et rien d'inventé).

## 3. Proposition de page
- **Où** : un onglet **JUKEBOX** dans les réglages (à côté de GRAPHICS / ADVANCED), pas dans la barre de gauche (les pages de gauche sont des outils lourds : SAVES, ROSTERS, MUSIC).
- Liste défilante : case à cocher + nom, étiquette MOD, compteur « 71 / 84 dans la playlist », champ de recherche, boutons **TOUT** / **RIEN** (pas de bouton annuler : le fichier est simple ; TOUT = supprimer toutes les lignes).
- **Sauvegarde immédiate** à chaque case (écriture atomique `.tmp` + renommage, même format que le jeu, commentaires `# NOM` conservés).
- **RIEN** : le jeu traite une playlist vide comme « tous les thèmes » (ligne de log) ; donc RIEN est refusé avec une phrase (« une playlist vide joue tout ») ou demande de garder au moins un thème. À décider.
- Fichier absent : tout coché, rien n'est créé tant qu'on ne touche à rien.

## 4. Pièges
1. **Jeu ouvert** : il ne relit pas le fichier en cours de partie et le réécrit depuis sa copie en mémoire : ce qu'on change dans le launcher serait écrasé ou ignoré. → page **grisée si le jeu tourne** (même détection que ROSTERS) ; changements pris au prochain lancement.
2. Numéros de thèmes qui disparaissent (DLC retiré) : les lignes `off` inconnues sont **gardées telles quelles** (jamais perdues).
3. Format : garder les deux lignes d'en-tête du jeu et les lignes inconnues ; accepter `off 12` avec ou sans nom.
4. Ne pas toucher à `wwe12.toml` (aucune clé). Le jukebox ACTIVÉ/DÉSACTIVÉ et l'ordre restent dans le jeu.

## 5. Décisions pour iMrBurn
1. Option A (le jeu écrit `jukebox_themes.txt`) : oui / non ?
2. Onglet JUKEBOX dans les réglages (recommandé) ou page de gauche ?
3. RIEN : refusé (au moins un thème) ou accepté (= tous les thèmes) ?
4. Page grisée quand le jeu tourne (recommandé) : d'accord ?

Estimation après décisions : 2 à 3 h (page, lecture / écriture, test sur copie de fichier dans `Documents\wwe12_test`, aucun lancement du jeu nécessaire sauf pour le fichier des noms).
