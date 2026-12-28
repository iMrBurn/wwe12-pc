# Étude : refaire une tenue à partir d'images

Idée de l'utilisateur, 2026-12-28. **Étude seulement : rien n'est codé, rien n'a été essayé.** Pas pour la 2.1.
Exemples regardés : la planche « Mama Benjamin » (photos télé à côté du modèle 3D, quatre robes) et la planche
« Trish Stratus » (23 tenues). On ne sait pas avec quels outils elles ont été faites.

## En bref

- **Oui, c'est possible**, et le plus simple marche déjà : garder la forme d'une tenue du jeu et **repeindre son image**.
- Sur les deux planches, le corps semble rester le même d'une tenue à l'autre : c'est surtout l'image du tissu qui
  change (motif, couleur), et parfois la forme (col, manches, robe, pantalon large).
- **Changer la forme** demande Blender. Notre Mod Maker sait relire un modèle `.fbx`, mais il ne sait pas encore
  **donner** un catcheur du jeu à Blender. C'est le premier outil à faire.
- Une IA aide bien pour le tissu et les logos. Elle ne fait pas encore toute la tenue seule.

Deux mots à connaître : le **modèle** est la forme en 3D ; la **texture** est l'image à plat collée dessus, comme un
patron de couture.

## 1. Ce que le Mod Maker sait faire aujourd'hui

### A. Changer l'image (page SUPERSTARS)

- Voir les images de la tenue et le catcheur en 3D, « Exporter en PNG... », retoucher, « Remplacer... ».
- Régler la brillance et la teinte de chaque partie (« Matières »).
- Mettre le résultat à la place d'une tenue, ou en nouvelle tenue (4 par catcheur au plus).
- **Limites :** la forme ne change pas (un short reste un short) ; l'image est remise à la taille de celle du jeu ;
  si la tenue devient trop lourde, ses plus grosses images sont réduites de moitié (le Mod Maker le dit).

### B. Prendre la forme ailleurs

Porter une tenue d'un autre jeu WWE (Mes disques) qui a déjà la bonne coupe, puis faire A dessus. Pas besoin de Blender.

### C. Importer un modèle 3D `.fbx` (« Un modèle 3D (.fbx)... »)

| Ce qu'il accepte | Ce qu'il faut savoir |
|---|---|
| Un personnage **entier avec son squelette** : Blender (Rigify), Mixamo, VRChat / Unity, 3ds Max, Unreal | Sans squelette, ou si hanches, bras, tête et pieds ne sont pas reconnus : refusé |
| Ses images, dans le fichier ou à côté | Toutes sont rangées dans **une seule image**, de la taille de celle de la base : elles perdent en finesse |
| Jusqu'à 12 000 points par défaut (réglable de 4 000 à 30 000 ; un catcheur du jeu en a environ 9 000) | Au-dessus, le détail est réduit tout seul |
| Peau, tissu, cheveux, yeux | Devinés d'après le **nom** des morceaux (« pants », « shirt », « hair », « eye »...) : bien les nommer, en anglais |

- **Il remplace tout le corps, tête comprise.** On ne peut pas importer seulement une robe.
- Le visage bouge très peu et les cheveux ne bougent pas ; une robe suit les jambes, elle ne flotte pas.
- Un motif répété (la même petite image en mosaïque) passe mal : il faut une image peinte en entier.
- **Déjà vu en jeu** pour un nouveau catcheur. **Jamais essayé en jeu** sur la tenue d'un catcheur existant.

## 2. Premier essai, pas à pas (sans Blender)

But : une tenue dont **seul le tissu** change. Choisir un haut ou un pantalon simple, pas une robe.

1. Réunir 2 à 4 photos nettes de la tenue : face, dos, côté, et un gros plan du motif.
2. Mod Maker > SUPERSTARS : choisir un catcheur dont la tenue a **déjà la bonne coupe**.
3. Cliquer sur la grande image de la tenue, puis « Exporter en PNG... ». Garder une copie.
4. L'ouvrir dans un logiciel d'images à calques (GIMP, Krita, Photopea, Photoshop).
5. Repérer les morceaux : peindre un carré rouge à un endroit, « Remplacer... », regarder en 3D où il tombe.
6. Sur un nouveau calque, poser le motif **seulement sur le tissu**. Ne pas toucher à la peau ni au visage (ils sont
   souvent dans la même image), ne pas déplacer les morceaux, ne pas changer la taille.
7. Garder les plis d'origine : calque du motif en mode « Multiplier ».
8. « Remplacer... », tourner le modèle en 3D, corriger les coutures sur les côtés.
9. Créer le mod **en nouvelle tenue**, pour garder l'originale, puis regarder en jeu.

Si cet essai plaît, l'étape d'après est la forme (partie 4).

## 3. Ce qu'une IA peut faire

| Travail | IA |
|---|---|
| Faire un motif de tissu propre à partir d'une photo floue | **Oui**, c'est là qu'elle aide le plus |
| Redessiner un logo ou un texte | Oui, à vérifier lettre par lettre |
| Décrire la tenue vue sur les photos (couleurs, col, bottes, accessoires) | Oui |
| Imaginer le dos quand aucune photo ne le montre | Oui, mais c'est une **invention** |
| Peindre directement l'image à plat du jeu | Peu fiable : elle déplace les morceaux, tout se décale sur le corps |
| Fabriquer un modèle 3D depuis une photo | Une ébauche : souvent trop lourde, sans bon squelette, dos inventé. À reprendre dans Blender |
| Vérifier en jeu que rien ne se traverse | **Non**, il faut regarder |

Claude peut aussi écrire les outils de la partie 4 et de petits scripts pour Blender. Aucun service d'IA n'a été essayé
ici ; il faudra l'accord de l'utilisateur avant d'en choisir un ou de télécharger quoi que ce soit.

## 4. Les outils à faire chez nous, dans l'ordre

1. **« Exporter vers Blender » (page SUPERSTARS).** Écrire la tenue choisie en `.fbx`, avec squelette et images. On
   modifie alors un corps déjà à la bonne taille, au lieu de partir de zéro.
   Bonne nouvelle : **Kaiko l'a déjà fait pour SvR 2011** (`ExportCharacterFbx` dans `char_fbx.cpp`, et `fbx_write.cpp`).
   Notre import vient déjà de ce même fichier. À adapter à WWE '12, avec relecture, accord de l'utilisateur et crédit.
   Premier contrôle : exporter, réimporter sans rien changer, et retrouver le même catcheur.
2. **Essai en jeu de l'import `.fbx` sur une tenue**, jamais fait. À passer avant de construire dessus.
3. **« Garder la tête du jeu »** : n'importer que le corps, pour garder le visage et les cheveux d'origine.
4. **Un guide de l'image à plat** : exporter avec le PNG une deuxième image montrant le contour des morceaux (bras,
   dos, jambe...). Remplace l'étape 5 du premier essai, et aide aussi une IA. Petit outil, utile à tous les joueurs.
5. **Plus tard : « Poser un motif »** : choisir une partie de la tenue et une image de tissu, le Mod Maker la pose en
   gardant les plis. C'est ce qui ferait vite des séries comme les robes de Mama Benjamin.

Les outils 1 à 3 servent à changer la forme ; les outils 4 et 5 à changer le tissu. **Conseil : faire d'abord le
premier essai à la main.** S'il plaît, commencer par l'outil 1 (la forme), ou par le 4 si le tissu suffit.

## 5. À ne pas oublier

- Un modèle exporté du jeu contient des données du jeu : il reste sur le PC du joueur, jamais sur GitHub ni dans un zip.
- Ne pas prendre le modèle d'un autre moddeur sans son accord.
- Une tenue faite sur un catcheur du jeu contient aussi ses données : voir `docs/SHARING_MODS.md` avant de partager.
