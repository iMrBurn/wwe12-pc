# Plan : un Mod Maker pour WWE 2K15, 2K16 et 2K17

Écrit le 2026-12-29 à la demande de l'utilisateur. **Plan seulement : rien n'est codé ni essayé.** Fait en lisant le
code du Mod Maker de WWE '12 et les trois recomps présents sur le PC. La copie de 2K15 lue s'arrête au 9 novembre.

## En bref

- **Un seul Mod Maker pour les trois jeux**, avec une fiche par jeu.
- **Les trois jeux avancent ensemble** (décision de l'utilisateur, 2026-12-29) : chaque étape est validée sur 2K15,
  2K16 et 2K17 avant la suivante. La correction du catalogue (partie 2) est à faire pour les trois.
  2K17 est le plus difficile ; s'il bloque, on le dit et on décide, on ne bricole pas.
- Lire les fichiers de ces jeux : on sait déjà en grande partie. **Les réécrire pour que ces jeux les acceptent :
  jamais prouvé.** C'est la première chose à faire, avant toute page.
- Première version : images et tenues, rien d'autre.

## 1. Où en est chaque jeu

| | 2K15 | 2K16 | 2K17 |
|---|---|---|---|
| Version lue | 0.3.5 bêta | 2.0.2 | 0.2.0 bêta |
| Charge des mods | Oui, dossier `mods` : un fichier en remplace un autre | Oui, un dossier par mod, à activer dans le launcher | **Non**, seulement des images (dossier `textures`) |
| Corrige le catalogue | **Non** | Essaie (`launcher/ModStore.cs`), mais **à refaire** : voir partie 2 | **Non** |
| Archives | EPAC, proche de WWE '12 | EPAC un peu différent, compressé | HSPC, nouveau : les noms sont **codés** |
| Ajouter une entrée dans une archive | Oui | Oui | Possible : le code des noms a été trouvé (étape 0), l'ajout reste à brancher |
| Difficulté | Moyenne | **La plus simple** | La plus élevée |

## 2. Le piège à connaître : le catalogue

Ces jeux ont un fichier `plist360.arc` qui dit où se trouve chaque morceau de chaque archive et quelle taille il fait.
Si un mod change une taille sans corriger ce catalogue, le jeu lit au mauvais endroit et peut planter.

Le launcher de 2K16 essaie de le corriger, mais l'étape 0 a montré que son code ne traite pas les archives compressées,
ne regarde que deux sortes de morceaux et peut écrire une mauvaise place (lu dans le code, pas essayé en jeu). Ne pas le
recopier : partir de `src/catalog.h` du nouveau projet, **avant** le premier mod de tenue.
Vérifier aussi que la mise à jour du jeu n'apporte pas sa propre version du catalogue (c'est le cas sur 2K15).

## 3. Ce qu'on réutilise du Mod Maker de WWE '12

| Partie | Réutilisable ? |
|---|---|
| Ouvrir et réenregistrer les archives des trois jeux (`svrfmt/`) | **Oui.** À prouver en jeu : l'écriture se fait sans recompresser |
| Images : PNG vers le format du jeu, et retour | Oui |
| Lecture du disque ou du dossier du joueur (MES DISQUES) | Oui |
| Noms des catcheurs, portraits, modèles, aperçu 3D | Oui ; 2K17 : 162 noms trouvés sur 231 |
| Vérifier les mods, les partager (`mod_doctor.h`, `share_mod.h`) | L'idée oui, les règles sont à refaire |
| Import d'un modèle Blender (`fbx_star.h`) | En partie : il fabrique un modèle pour WWE '12 |
| Portage de catcheurs, prises, entrées, arènes | **Lecture oui, écriture non.** Tout va aujourd'hui *vers* WWE '12 |
| Catcheurs ajoutés | Non : ça repose sur du code propre à WWE '12, à refaire pour chaque jeu |
| Vidéos | **À étudier** : ces jeux utilisent Bink 2 ; nous savons le lire, pas l'écrire |
| Musiques | À étudier : vérifier le format attendu par chaque jeu |

## 4. Les décisions à prendre dès le départ

1. **Un programme, trois fiches de jeu.** La fiche contient les formats, les chemins et les limites. Aucune page ne
   doit contenir « si c'est 2K16 ».
2. **Le mod garde sa recette** : jeu d'origine, catcheur, tenue, réglages, version de l'outil. Après une correction,
   un bouton « Mettre à jour mes mods » les refait. Sur WWE '12, les joueurs doivent tout refaire à la main.
3. **Un mod dit ce qu'il change, pas un fichier entier.** Sinon deux mods qui touchent le même fichier s'effacent.
   Le mélange se fait au lancement du jeu.
4. **Le jeu n'est jamais modifié.** Retirer un mod remet tout comme avant.
5. **Les mêmes mods marchent dans les trois launchers**, avec le jeu visé écrit dedans.
6. **Blender dans les deux sens** dès que les tenues marchent : exporter puis réimporter.
7. **Messages simples** : quand ça échoue, dire quoi faire, pas seulement « erreur ».

## 5. L'ordre du travail

On ne passe à l'étape suivante que si la précédente est validée.

**Étape 0 : la preuve sans jeu. FAITE le 2026-12-29** (bilan : `docs/etape_0.md` du projet `wwe2k-mod-maker`) ; reste la
mise à jour de 2K15, sur l'autre PC. Ouvrir toutes les archives des trois jeux et les réenregistrer sans rien changer.
Il faut retrouver le même contenu partout. Noter chaque fichier qui échoue.

**Étape 1 : préparer les recomps.** Les trois : une correction du catalogue refaite proprement. 2K17 : en plus, un vrai
dossier de mods. Chaque changement se fait dans le recomp concerné.

**Étape 2 : la preuve en jeu.** Trois essais **pour chaque jeu**, un par un :
1. une archive réenregistrée sans changement : le jeu démarre et le match se joue ;
2. la même avec une image changée, de même taille ;
3. la même avec un contenu plus gros, catalogue corrigé.

**Si l'essai 1 ou 3 échoue, on règle ça avant de dessiner la moindre page.**

**Étape 3 : première version, pour les trois jeux.** Choisir le jeu, puis le catcheur, voir sa tenue en 3D, exporter
l'image, la remplacer, créer le mod, l'activer, le retirer. Avec « Vérifier mes mods ». La donner à quelques testeurs.

**Étape 4 : la suite, une chose à la fois :** tenue d'un autre jeu 2K, Blender, musiques, nouveaux catcheurs, prises
et entrées, arènes. Vidéos quand on saura les écrire.

**Mesurer les limites avant l'étape 4 :** places libres de catcheurs, tenues par catcheur, arènes, mémoire en match.
Sur WWE '12 on les a découvertes après coup (4 tenues par catcheur, 35 arènes ajoutées, place de chaque tenue).

## 6. Comment savoir que c'est réussi

- Un débutant change une image et la voit en jeu sans lire de guide.
- Retirer tous les mods redonne exactement le jeu d'origine.
- Deux mods sur deux catcheurs marchent ensemble.
- L'étape 0 est relancée à chaque nouvelle version, sur les trois jeux.

## 7. À décider par l'utilisateur

1. **Où ranger ce projet ?** Conseil : un nouveau dépôt à part, car il sert trois jeux. Partir d'une copie des parties
   utiles, sans toucher au Mod Maker de WWE '12.

Décidé le 2026-12-29 : les trois jeux dès la première version.

Où sont les jeux sur ce PC (lecture seule) : 2K15 et 2K17 en image disque dans `Desktop\WWE ISOS`, 2K16 en image
disque dans `Desktop\WWE 2K16 Recomp`. Les mises à jour de 2K16 et 2K17 sont dans le dossier `userdata\title_update`
de chaque recomp.

**Deux PC (utilisateur, 2026-12-29) :** le recomp 2K15 à jour est sur son **autre PC** ; 2K16 et 2K17 sont sur celui-ci.
La copie `Documents\wwe2k15-pc` d'ici est ancienne : ne pas la modifier.
- Étape 0 : tout se fait ici, l'image disque de 2K15 suffit. Sa mise à jour (elle a son propre catalogue) n'a pas été
  trouvée ici : à contrôler plus tard sur l'autre PC.
- Étapes 1 et 2 pour 2K15 (catalogue, essais en jeu) : sur l'autre PC. Le Mod Maker y arrive par son dépôt GitHub, quand
  l'utilisateur aura donné son accord pour le créer, ou par une copie du dossier.

À respecter : aucune donnée de jeu dans le dépôt ni dans les zips ; licence GPL-3.0 comme les autres ; crédit à Kaiko
(formats des archives, import `.fbx`) et aux autres auteurs repris dans `THIRD_PARTY.md`.

## 8. Texte à coller pour démarrer la première conversation

```
On commence un Mod Maker commun pour WWE 2K15, 2K16 et 2K17 PC. Lis d'abord
Documents\WWE12-PC\wwe12-pc\docs\plan_mod_maker_2k.md.
Les trois jeux avancent ensemble. Fais seulement l'étape 0 : un outil qui ouvre chaque archive des trois jeux (en lecture seule), la réenregistre en
mémoire et compare. Réutilise port\src\modmaker\svrfmt de WWE '12, avec les crédits. Ne modifie aucun fichier du
jeu, ne dessine aucune page. Donne-moi ensuite, pour chaque jeu : combien de fichiers passent, lesquels échouent
et pourquoi. Réponds en français simple.
```
