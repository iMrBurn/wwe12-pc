# Étude : WWE 2K19 comme source du Mod Maker de WWE '12

2026-12-29, demande de l'utilisateur. **Lecture prouvée hors jeu ; rien dans le Mod Maker, rien vu dans WWE '12.**
Son 2K19 (Steam, PC) a été ouvert en lecture seule. Complète la partie (g) de `etude_entrees_mallette_2_0.md`.

## Résultat

- **Décompression : réglée.** 2 523 morceaux sur 2 523 décompressés (152 fichiers de `pac/ch` sur environ 1 000).
- **Corps, squelette, points et une partie des images lus** ; deux catcheurs dessinés en 3D dans un essai à part.

## Format (`pac/ch/chNNNNN.pac`)

- HSPC puis SHDC en **petit-boutiste**. SHDC : +0x0C l'unité, +0x1C la table (en unités), +0x38 le nombre d'enfants ;
  la table = {u32 numéro, u32 place depuis la SHDC en octets, u32 taille, 0}.
- Enfant « OODL » : +0x0C « KRKN », +0x10 taille décompressée, +0x14 taille compressée, flux à +0x18 (Oodle Kraken).
  Certains enfants contiennent encore un « ZLIB » une fois décompressés.
- Numéros des enfants vus : 0 corps, 10 normales, 12 couleurs (`all_color`, `head`, `head_f`), 10005 (sans doute les
  cheveux), 20002 (sans doute les cils).
- **Modèle JBOY : grand-boutiste, en-tête et fiches de maillage de 0xB8 octets comme WWE '12.** Points de 28 octets, UV,
  bandes de triangles (type `0x06000000`) lus tels quels. Unité cm, y vers le bas, bras écartés.
- **Différences** : jusqu'à 7 os par point ; palette d'os de la fiche vide (le lien point → os est donc à trouver) ;
  433 et 728 os, dont le visage et beaucoup d'os de cheveux ; noms neufs (`J_Hips`, `J_Spine1`, `J_Shoulder_L`,
  `J_Knee_L`, `Hair_bNN`...) à relier aux nôtres ; matières `yCS_skin / gear / hair / eye / eyeOv`.
- **Poids** : 28 129 et 36 702 points, contre environ 9 000 pour un catcheur de WWE '12. `all_color` 4096 x 2048,
  `head` 1024 x 1024.

## ooz (décompresseur libre)

https://github.com/powzix/ooz, commit 0503806, Powzix, **GPL-3** (compatible avec la nôtre). Téléchargé avec l'accord de
l'utilisateur. Relu : lit et décompresse ; ne charge la DLL Oodle que pour compresser ou comparer, parties à ne pas
prendre. À savoir avant de l'intégrer :
- son auteur prévient qu'il n'est pas protégé contre un fichier abîmé ou piégé : vérifier les tailles et garder une
  marge ; ne lire que le jeu du joueur, pas un fichier reçu d'un inconnu ;
- seulement `Kraken_Decompress` et ses dépendances ; crédit dans `THIRD_PARTY.md` ;
- **l'accord de l'utilisateur pour le mettre dans le Mod Maker reste à demander.**

La DLL Oodle du jeu n'est pas signée : pas exécutée, et pas nécessaire.

## La suite

1. Relier points et os, relier les noms d'os aux nôtres, puis passer par la voie de l'import `.fbx` (`SourceToAttire`),
   qui sait déjà poser un corps, l'alléger et ranger ses images. Contrôle : aperçu 3D du Mod Maker.
2. 2K19 dans MES DISQUES : un dossier de jeu PC, pas une image disque Xbox 360. Noms et portraits.
3. Essai en jeu d'un catcheur sans cheveux, puis avec cheveux.
4. Plus tard : musique, vidéo (Bink 2), entrée, puis prises.

Les mods tirés de 2K19 contiennent des données du jeu : pour l'usage du joueur, jamais dans le dépôt ni dans un zip.
