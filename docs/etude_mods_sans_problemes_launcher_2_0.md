# Étude : moins de problèmes de mods pour les joueurs (Launcher, 2.0)

Date : 2026-12-13 (Launcher). Étude seulement : rien codé, compilé, poussé. Demande de l'utilisateur relayée par la Main
(« les gens doivent vraiment se servir du CHECK MODS »).

## 1. État actuel

- **CHECK MODS = le docteur des mods du Mod Maker** (`port/src/modmaker/mod_doctor.h`, 571 lignes, d'après Kaiko). Il lit chaque
  mod installé et sort des `Problem {level 2/1/0, mod, text, fix}` : superstar (base, modèle lisible, ≤ 20 os par mesh, NaN,
  taille proche d'une tenue du jeu, vidéo Bink 1, portraits), arènes (base 0-22, ≤ 12,5 Mo, bannière 256×128, ≤ 35), tenues
  (une par tenue), moves, fichiers remplacés (le disque a ce fichier ; deux mods sur un même fichier), numéros gardés pour des mods
  retirés, pack WWE12PCMODS. Avec boutons de réparation.
- Il faut **ouvrir le Mod Maker, aller sur la page CHECK MODS** : la plupart des joueurs ne le font jamais.
- **Le launcher** : page MODS (liste, activer / couper, retirer, installer), diagnostic texte (copiable, zip « report a problem »),
  bandeau rouge si le pilote graphique a planté. Il ne dit **rien** sur l'état des mods avant PLAY, ni après un plantage avec mods.
- « Play without mods » : tooltip dit maintenant que la sauvegarde est remise et que ce qui a été fait va dans SaveBackups (786dbae).
- Jamais de seuil mémoire dans le docteur (la mémoire « façon Jarrod » est ON par défaut : les tas sont en virtuel, 184 Mo + 64 ;
  la limite a bougé et n'est pas mesurée sur un corps réel trop gros).

## 2. Ce que je propose (ordre de valeur)

1. **Voyant sur PLAY** (le plus utile). Au démarrage du launcher et après chaque changement de mod, un contrôle automatique en
   tâche de fond (le docteur, sans le dessin) donne un voyant : vert (rien), orange (niveau 1), rouge (niveau 2), avec le nombre de
   problèmes et un bouton « Details » qui affiche la liste dans le launcher (le même texte que CHECK MODS) et « Open CHECK MODS » pour
   les réparations. Aucun blocage : PLAY reste possible, rouge = une phrase d'avertissement au-dessus du bouton.
   Pour ça : sortir le cœur de `mod_doctor.h` (la classe qui produit les `Problem`, sans ImGui) pour que le launcher l'inclue aussi
   (`Check(fr, disc, mods_dir, user_root)` ne demande que `game_disc.h`, `mods.h` et `svrfmt/*`, déjà en en-têtes). Le Mod Maker garde
   son dessin et ses réparations. Un seul code, deux endroits.
2. **« Copy mods report »** : diagnostic + liste des mods (id, type, version, auteur, actif) + les problèmes du docteur + avertissements
   (les 3 derniers incidents du journal), en un texte à coller dans GitHub / Discord. Le bouton existe déjà pour le diagnostic ; on y
   ajoute la partie mods. Petit.
3. **Plantage avec mods** : au démarrage, si le dernier journal du jeu finit par un plantage / blocage (`crash_trace.txt`,
   `hang_trace.txt` plus récents que le dernier lancement propre) et qu'il y avait des mods actifs, un bandeau orange : « The game
   stopped last time with mods on. Run the check? » (lance le contrôle du point 1 et ouvre le détail ; propose aussi « Play without
   mods »). Même mécanique que le bandeau de plantage graphique.
4. **Avertissements de poids / conflits** : nouveaux contrôles dans le docteur (donc visibles aux deux endroits) :
   - doublons d'un même fichier ou numéro de superstar en conflit : déjà présents, à rendre plus visibles (orange avec le nom des deux mods) ;
   - mod d'un autre jeu / version : manifest `game` ≠ wwe12, ou type inconnu : déjà refusé à l'installation, à dire aussi dans le contrôle ;
   - **poids (#96)** : un seuil unique par défaut « corps > ~1 Mo, cheveux > ~2,3 Mo, tenue lourde » ne doit pas être fixé sans mesure :
     la mémoire façon Jarrod a déplacé la limite (voir `docs/etude_limite_memoire_512mo_2_0.md` §9-10 : « un corps réel trop gros n'a
     pas encore été chargé »). Proposition : **niveau 0 / 1 seulement** (« lourd, peut charger lentement ou échouer sur un PC à 8 Go »),
     seuils lus dans une table à mesurer par Gameplay avec un vrai corps de 8 Mo (Jay), pas inventés par moi.
5. **Play without mods** : texte clair déjà fait ; ajouter dans le détail du voyant « Try Play without mods to see if a mod is the cause ».

## 3. Ce que je ne fais pas

Aucun blocage de PLAY, aucune clé wwe12.toml (le voyant est calculé à chaque ouverture), aucune suppression automatique de mod,
aucun envoi réseau du rapport (copie seulement).

## 4. Séances

| Séance | Contenu |
|---|---|
| 1 | Sortir le cœur du docteur sans ImGui (le Mod Maker continue à marcher), le launcher l'inclut ; calcul en tâche de fond ; voyant + compteur sur PLAY ; détail dans le launcher |
| 2 | « Copy mods report » (mods + problèmes + incidents) ; bandeau « le jeu s'est arrêté avec des mods : lancer le contrôle ? » ; textes EN |
| 3 | Contrôles ajoutés (conflits plus visibles, jeu / version, poids en niveau 0-1 avec seuils fournis par Gameplay) ; essais avec de faux mods (dépôt de test) |

Total : **3 séances** (2 si le poids est repoussé après les mesures de Gameplay). Le Mod Maker est touché (séance 1) : à coordonner avec
sa session avant de découper `mod_doctor.h`, une seule compile à la fois.

## 5. Décisions pour l'utilisateur

1. Voyant sur PLAY seulement informatif (jamais bloquant) : oui ?
2. Poids : niveaux 0-1 d'abord, seuils après mesure de Gameplay (recommandé), ou pas de poids avant la 2.0 ?
3. Bandeau après plantage avec des mods : oui ?
