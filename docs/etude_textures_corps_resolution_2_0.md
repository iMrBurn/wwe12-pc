# Étude : corps moins net chez un catcheur porté de SvR 2011 (2026-12-07)

Signalement de RATOG (Discord) : un catcheur porté de SvR 2011 avec le Mod Maker a le visage net dans les deux jeux,
mais le corps (maillot LeBron Lakers : texte et logo) est flou dans WWE '12. Étude en lecture seule : pas de code,
pas de jeu lancé, pas de fichier du joueur.

Mesures faites sur les fichiers du jeu avec un petit outil du bloc-notes (`texlist`) :
`ch100`, `ch103`, `ch150` de WWE '12 et `ch100`, `ch103` de SvR 2011.

## 1. Ce que le Mod Maker écrit pour un catcheur porté de SvR 2011

Code : `port_svr.h` (portage de la tenue), `new_star_page.h` (mise en place), `arena_edit.h` (`Fit`, `DropTopMip`).

| Texture | SvR 2011 | Ce que le Mod Maker écrit |
|---|---|---|
| `color` (enfant 12) : **une seule image pour la tête ET le corps** | 2048x1024 DXT5, 12 mips, 2,8 Mo | 2048x1024 **DXT1**, 12 mips, 1,4 Mo. L'image est décodée puis encodée à nouveau en DXT1 par notre encodeur, car la base de WWE '12 est en DXT1. La taille est gardée. |
| `normal` (enfant 10) | 1024x1024 DXT5, 11 mips | Gardée telle quelle. |
| `Mask1`, `Mask2` (13, 14) | 2048x1024 non compressées, 1 mip, 4 Mo chacune | Copiées telles quelles. |
| Textures en plus nommées par le modèle (`textures`, copiées par `PortAttire`) | Selon le mod | Copiées telles quelles. |

Puis **`Fit`** : la place autorisée est la taille de la tenue de la base dans le jeu (`budget = w.root.kids[0].stored.size()`).
Tant que la tenue portée est plus grosse, la plus grosse texture perd son premier niveau, donc **sa largeur et sa
hauteur sont divisées par 2**. Le Mod Maker le dit à l'écran : « Réduites de moitié pour tenir dans la place d'une
tenue : <noms> ».

**Le fond du problème :** une tenue de WWE '12 fait **2,1 à 3,4 Mo** (ch150 : 2,1 ; ch103 : 3,35 ; ch100 : 3,4). Une
tenue de SvR 2011 fait **4,0 à 4,8 Mo** (ch100 : 4,0 ; ch103 : 4,8). Le passage en DXT1 gagne environ 1,4 Mo. Selon
la base choisie, la tenue peut donc encore dépasser, et les plus grosses textures sont alors divisées par 2.

Ordre de réduction actuel (la plus grosse d'abord) :
1. les textures en plus du mod, si elles sont grosses ;
2. `normal` (1 398 256 octets, 8 octets de plus que `color`) ;
3. puis `color` ;
4. `Mask1` et `Mask2` ne peuvent pas être réduites (1 seul niveau) et passent.

## 2. Les catcheurs d'origine de WWE '12

Les trois catcheurs mesurés ont exactement la même chose :
- `color` 2048x1024 DXT1 (12 mips) ;
- `normal` 1024x1024 DXT5 ;
- `Mask` 512x512 DXT1 ;
- `Mask1` et `Mask2` 2048x1024 non compressées.

**Les tailles de WWE '12 et de SvR 2011 sont les mêmes** (2048x1024 pour la tête et le corps) : le jeu n'a pas
d'emplacement de corps plus petit. La seule limite trouvée est la **place de la tenue** dans le fichier (le jeu la
réserve ; le Mod Maker ne la dépasse jamais, mais la raison n'est notée dans aucune doc : à vérifier).

## 3. D'où vient la perte

| Piste | Verdict |
|---|---|
| **Mod Maker : réduction de moitié par `Fit`** | **Cause la plus probable.** La tenue de SvR est plus grosse que la place de WWE '12. Si le mod a son maillot dans une texture à part (courant pour un catcheur fait par un moddeur), c'est elle, la plus grosse, qui est réduite en premier, et pas l'image de la tête : cela colle avec « visage net, maillot flou ». **Non prouvé sans son fichier.** |
| Mod Maker : DXT5 → DXT1 | Petite perte : l'image est compressée une 2e fois par un encodeur simple. Taille gardée, donc pas de flou de moitié, mais des petits textes peuvent baver un peu. |
| Mod Maker : mauvais nombre de mips | Non : la chaîne complète est refaite (`si.mips > 1`). |
| Jeu : emplacement de corps plus petit | Non : 2048x1024 comme SvR. |
| Notre rendu : biais de mip (`svr_match_guest_mips`) | Non. Il s'applique de la même façon à toutes les textures, d'origine ou portées, seulement au-dessus de 720p, pour prendre les mêmes niveaux que la Xbox. Il ne peut pas rendre le corps plus flou que le visage. |

## 4. Corrections possibles (par effort)

1. **Demander au joueur** (0 j) :
   - son `.svrmod` (ou le fichier SvR 2011 de son catcheur) ;
   - le catcheur de base choisi ;
   - s'il a vu « Réduites de moitié… » et les noms affichés ;
   - la taille de sa texture de maillot dans le mod source.
   Ça prouve ou écarte la piste 1.
2. **Conseil sans code** (0 j) : prendre comme base un catcheur de WWE '12 dont la tenue est grosse (ex. ch100 : 3,4 Mo
   au lieu de ch150 : 2,1 Mo). Il y a moins ou pas de réduction.
3. **DXT5 → DXT1 sans perte** (½ j) : recopier les blocs de couleur du DXT5 au lieu de décoder puis réencoder. Les
   blocs de couleur des deux formats sont les mêmes ; il suffit d'inverser les deux couleurs quand elles sont dans le
   mauvais ordre. On ne réencode que là où la transparence compte (cheveux, cils).
4. **Meilleur ordre de réduction** (½-1 j) : réduire d'abord ce qui se voit le moins (`normal`, sang, cube), et l'image
   `color` (visage + corps) seulement en dernier. Afficher dans la liste des bases la place de chaque tenue.
5. **Plus de place pour une tenue** (plusieurs jours, risqué) : il faut toucher au code du jeu qui réserve la place
   d'une tenue (à étudier d'abord). À étudier seulement si 3 et 4 ne suffisent pas.

**Ordre conseillé :** 1, puis 3 et 4 ensemble (1-1½ j, Mod Maker seul, sans test en jeu de notre part : à faire
vérifier par le joueur ou l'utilisateur).

## 5. Fait (2026-12-07, GO de la Main)

- Points 4 (ordre) et affichage codés, Mod Maker compilé, **non testés en jeu** :
  - `Fit(..., colour_last)` réduit `color` (tête + corps) en dernier, pour un catcheur créé ou porté
    (`new_star_page.h`) et pour une tenue modifiée (`superstar_page.h`) ;
  - sous la base : « Place de sa tenue : X Mo » ;
  - après « Réduites de moitié… » : le conseil de prendre une base à grosse tenue.
- Point 3 (DXT5 → DXT1 sans perte) : attend le fichier de RATOG.
