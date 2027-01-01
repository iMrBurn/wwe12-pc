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
- **accord de l'utilisateur pour le mettre dans le Mod Maker : donné** (« oui vas-y ») ; fait : `third_party/ooz`.

La DLL Oodle du jeu n'est pas signée : pas exécutée, et pas nécessaire.

## Dans le Mod Maker (2027-01-01) : `port/src/modmaker/twok19.h`

Vérifié hors jeu : 253 catcheurs, 473 tenues converties sans échec (environ 1,5 s chacune), toutes dans la place d'une
tenue de WWE '12, une trentaine comparées à leur portrait officiel. **Pas encore vu en jeu.**

- Liste et noms, portrait (BC7 1024 x 1024, décodé par la carte graphique) ; tenues `...2` ring, `...4` entrée. Une
  entrée sans cheveux prend ceux de la tenue de ring.
- Maillage : +0x60 = numéro de sa pièce (pas dans l'ordre) ; palette d'os dans une table à part (en-tête +0x54), 1 ou
  2 octets par os (+0xA4, bit 0x80). **Cheveux et barbes : deux UV par point (16 octets)**, le premier est celui de
  l'image ; reconnu à l'écart entre +0x70 et +0x74.
- **Pièces à part** : 24998 (body de Carmella, collants de Bianca Belair) ; 26 et 27 (peignoir de Rick Rude, coudières du
  Rock) ; 22xxx = ce que le jeu montre ou cache en route, `M_SubDisp_...` affiché au départ (manteau et chapeau
  d'Undertaker, robe de Charlotte), `M_SubHide_...` caché, `S_...` ombre.
- Images : dans le fichier (10, 12) ou ailleurs (20 : nom -> `txNNNNN.pac` et numéro) ; communes dans `chcommon.pac` ;
  noms sans majuscules. Une image absente : celle du nom de la pièce (`M_Mask` -> `mask`). Transparence des cheveux =
  alpha de la normal map. **`facepaint`** = le visage peint, posé selon son alpha (Goldust, Usos, Balor démon).
- Squelette : articulations à d'autres endroits que WWE '12 (poitrine, clavicules) : tronc gardé en place, membres
  étirés (`smooth_joints`) ; os de muscles sans équivalent : poids de la peau de la base autour (`LooseBones`).
- Taille mesurée sur le corps et les chaussures seulement (une traîne faussait Charlotte et Asuka de 5 %).
- Base chauve : les matières de cheveux de ch100, lues dans le jeu du joueur (`hair_donor::Model`).
- Cheveux jamais allégés ; le corps garde au moins 9 000 points.
- Trouvé en route : l'allègement (`Decimate`) pouvait ne jamais finir sur un triangle dont deux coins sont au même
  point (Daniel Bryan). Corrigé, vaut aussi pour les modèles `.fbx` et PS2.

Manque encore : peinture de corps des variantes `_p2`, larmes, quelques petits accessoires dont l'image n'est pas dans
le fichier (le Mod Maker le dit). Le sexe du catcheur vient de la base choisie.

## Premier essai en jeu (2027-01-01) : plantage à l'écran de choix, cause trouvée

Stone Cold, base 261. « write of guest 0x00000000 » dès la sélection (`test_stonecold.log`).

- **Cause : corps trop lourd une fois déplié.** 1 351 848 octets, alors que la place des modèles du jeu (tas 18-23) fait
  1 088 Ko (1 114 112). Les catcheurs ajoutés qui marchent : 1 070 984 au plus. Même signature que l'arbitre d'arène du
  2026-12-23 (place refusée, puis écriture à 0). Non tracé bloc par bloc : ce journal n'avait pas la sonde des tas.
- **D'où ça vient** : le réglage de points de 2K19 est à 16 000 par défaut (`k19_budget_`) ; refait hors jeu à 16 000, le
  corps a exactement la même taille. Le contrôle ne portait que sur la taille **compressée** de la tenue, pas dépliée.
- À 12 000 points : 971 876 octets pour Stone Cold, 918 000 à 944 000 pour sept autres (Rollins, Charlotte, Goldust, Balor,
  Undertaker, Asuka, Velveteen Dream). Tous sous la limite.

## Allègement automatique (2027-01-01) : `port/src/modmaker/model_fit.h`

- **Où le jeu plante** : `sub_82837228` (création du tampon de triangles d'un maillage), mémoire refusée puis écriture à 0.
  Le refus passe par `sub_827D3770` -> `sub_827D3600` (appel depuis 827D37DC), que `wwe12_heap_probe` ignore exprès :
  rien dans le journal. Le poids du corps reste l'explication la plus probable, à confirmer en jeu.
- **Limites** : les plus lourds des catcheurs ajoutés installés. Corps 1 053 000 octets dépliés (Skip Sheffield), cheveux
  635 000 (Darren Young).
- **Comment** : d'abord des bandes de triangles courtes (les nôtres prenaient 6 indices par triangle) : sans perte, 13 à
  31 % de moins sur Kaval et Sheffield. Puis des sommets fusionnés là où l'écart est le plus petit sur tout le corps.
  Visage et mains gardés le plus longtemps ; yeux et coutures entre maillages intacts. Refus avec message sinon.
- **Partout** : 2K19, FBX, PS2, SvR, WWE '13, jeux 2K, fichier .pac. Un modèle sous la limite garde ses octets.
- **Hors jeu** : les 473 tenues de 2K19 passent, corps de 12 104 à 13 837 sommets (médiane 12 596), 1 s au plus. 51 perdent
  aussi un peu de cheveux. À l'image, presque aucune différence.
- **Réserve** : les corps allégés ont plus de sommets que ceux déjà installés (11 217 au plus). Si l'essai plante encore, c'est
  le nombre de sommets qui compte, et pas seulement les octets : baisser la limite.

**Des places plus grandes dans le jeu ?** Possible sur PC : le catcheur de test de Jay (corps 3,62 Mo, cheveux 5,02 Mo) a
joué avec +8 Mo par place (`wwe12_heap_grow`, `wwe12_mem_unbound`). Pas conseillé maintenant : le gain se voit à peine, et un
mod plus lourd planterait sur Android et sur les versions déjà sorties. À garder pour plus tard, seulement quand un mod
installé le demande.

## La suite

1. Essai en jeu d'un catcheur sans cheveux, puis avec cheveux.
2. Plus tard : musique, vidéo (Bink 2), entrée, puis prises.

Les mods tirés de 2K19 contiennent des données du jeu : pour l'usage du joueur (`private=1`), jamais dans le dépôt ni
dans un zip.
