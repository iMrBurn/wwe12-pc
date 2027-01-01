# Étude : le modding de Kaiko dans SvR 2011 PC 2.3.0, et ce qui sert à WWE '12 (2027-01-01)

Demande de l'utilisateur relayée par la Main. Lecture seule : rien compilé, rien lancé, aucun code repris.
Source : `github.com/KaikoClanworth1/wwe-svr2011-pc`, v2.3.0 (licence MIT), lu en ligne. Si on reprend quelque chose :
crédit « Copyright (c) 2026 KaikoClanworth1 and the SvR 2011 PC port contributors » dans `THIRD_PARTY.md`.

Marques : **[vu]** = lu dans le code ou mesuré ; **[déduit]** = raisonnement, à vérifier.

## En bref

1. **Kaiko n'a pas agrandi la mémoire du jeu.** Quand une petite place réservée est pleine, il prend le morceau manquant
   ailleurs dans les 512 Mo. Chaque gros mod est pesé, et un mod trop lourd est écarté avec un message.
2. **On a déjà la base équivalente, et plus de place** : `wwe12_mem_unbound` (méthode de Jarrod), ON sur PC depuis la 2.0.
   Un catcheur de test énorme (corps 3,62 Mo, cheveux 5,02 Mo) a déjà joué un match chez nous le 2026-12-13.
3. **Le blocage de Jamie vient de notre Mod Maker.** Il refuse toute tenue plus lourde que celle d'origine. C'est une
   précaution : aucune preuve trouvée que le jeu l'exige.
4. **Conseil** : d'abord un essai en jeu, puis lever la limite des catcheurs. Les arènes ensuite, à part.

## 1. Comment il a levé ses limites [vu]

### Catcheurs

| | Avant (2.1.5) | Maintenant |
|---|---|---|
| Place d'un modèle en match | 768 Ko par catcheur (192 pages de 4 Ko) | 1 600 pages (6,25 Mo) ; 1 024 sur un Android de moins de 6 Go |
| Si c'est plein | plantage au chargement | le morceau est pris ailleurs (`caw_limits.cpp`, `FallbackBlock`, 192 Mo au plus en tout) |

- Crochet sur la demande de mémoire graphique du jeu (`model_mem.cpp`, `sub_82158C70`) et sur sa libération
  (`sub_82158940`). Le même secours sert à d'autres places pleines : arène, armes, fichiers, animations.
- Une partie du modèle (corps, cheveux...) ne doit pas dépasser 2 048 pages, sinon le dessin plante ; ses outils
  s'arrêtent à 1 900.
- Trop lourd quand même : le jeu retire le sang, puis laisse la tenue de côté et le note dans `left_out.txt`.
- Un gros mod porte `needs=2.1.6`, pour qu'une ancienne version l'écarte au lieu de planter.
- Un chargement bloqué 90 s faute de mémoire se termine par un message clair.

**Ses chiffres à prendre avec prudence.** Son code parle d'environ 130 000 points, ses notes de 85 000 (55 000 sur
téléphone), un de ses documents de 70 000. Testé chez lui : 6 catcheurs de 1 489 pages en match à 6, 60 images/s en 1080p.
L'import FBX à 85 000 points est marqué « pas encore testé » dans ses propres notes.

### Arènes

- Jusqu'à la 2.2.9 : refus ou réduction au-delà de 350 000 points. En 2.3.0 : simple avertissement, et **le jeu pèse
  l'arène au chargement** (`arena_room.cpp`) ; trop lourde, il remet la sienne avec un message.
- Plafond PC : 1 150 000 points, 4 000 objets, fichier de 62 Mo. Essai à 1 111 922 points : 60 images/s, 28 à 53 Mo libres.
- Il a fallu aussi tripler la file de dessin au-delà de 900 objets et découper les objets de plus de 65 535 coins.
- Les images en haute résolution livrées à part (`.dds`) ne prennent rien dans les 512 Mo.

## 2. Chez nous : où est vraiment la limite

### Catcheurs

- **Mod Maker [vu]** : `superstar_page.h` et les reprises réduisent les images, puis refusent, dès que la tenue dépasse la
  taille de celle de la base (`Fit`). On notait déjà « raison à vérifier » dans `etude_textures_corps_resolution_2_0.md`.
- **Le jeu [vu]** : les places des modèles et cheveux (tas 18-23, 24-26, 30-35) sont petites, mais réglables au démarrage
  (`wwe12_heap_grow`). Depuis `wwe12_mem_unbound`, les agrandir ne prend plus de place au reste. La mémoire graphique
  pleine se replie sur 184 Mo.
- **Ce qui manque [vu]** : ces places ne s'agrandissent pas toutes seules. L'essai du gros catcheur les avait à +8 Mo par
  une option de lancement ; un joueur ne les a pas.

Mesures (taille une fois dépliée) :

| | Corps | Cheveux |
|---|---|---|
| Tenues du jeu regardées (ch103, ch110, ch338) | 0,64 à 0,76 Mo, environ 8 000 points | 0,11 à 0,42 Mo |
| Le fichier de Jamie (59 000 points) | **2,48 Mo**, 31 705 points | **2,32 Mo**, 27 613 points |
| Le gros catcheur de test, qui a marché | 3,62 Mo | 5,02 Mo |
| Seuils relevés par Jay avant `mem_unbound` | environ 1,08 Mo | environ 2,3 Mo |

Donc le fichier de Jamie est **plus léger que ce qui a déjà marché**, à condition d'agrandir les places [déduit].

**À surveiller :** nos curseurs d'import vont jusqu'à 30 000 points, et la vérification regarde la taille compressée, pas
la taille dépliée. Une tenue acceptée avec un corps de plus de ~14 000 points pourrait donc dépasser les 1,08 Mo de Jay. On
ne sait pas si ce seuil existe encore depuis `mem_unbound` : le même essai le dira.

### Arènes

- Arène remplacée : taille d'origine. Arène ajoutée : 12,5 Mo, à cause du tas 12 (environ 18,7 Mo).
- Ce tas est lui aussi agrandissable maintenant sans prendre aux autres [vu]. Jusqu'où une arène suit, avec sa file de
  dessin et ses nombres d'objets, n'est **pas mesuré** chez nous. Ses chiffres ne se copient pas : autre jeu.

## 3. Ce qui se transpose

Efforts en séances de travail, à la louche.

| Idée | Effort | Risque | Avis |
|---|---|---|---|
| **A. Essai en jeu** d'un gros catcheur, sans puis avec les places agrandies (`tools/dev/lancer_test_jay.bat` existe déjà) | presque rien | aucun | **En premier** |
| **B. Places agrandies toutes seules** selon la plus grosse tenue installée, comme déjà fait pour l'arbitre d'arène | 1 | moyen : tous les matchs avec gros mods | Oui si A réussit |
| **C. Mod Maker : nouvelle limite** sur la taille dépliée, avertissement au lieu du refus, images plus réduites pour rien | 1 | faible ; une ancienne version du jeu planterait, donc il faut la même marque `needs=` | Oui, avec B |
| **D. Tenue trop lourde écartée avec un message** au lieu d'un plantage | 1 | faible | Oui, avec B |
| **E. Réduire aussi les modèles** (corps, cheveux) d'un fichier tout prêt | 1 | faible | Utile pour Android |
| **F. Arènes au-delà de 12,5 Mo** | 2 à 4, avec essais | élevé (chargements, file de dessin) | Plus tard, étude à part |

Limites qui restent : 65 535 points par morceau de modèle, et un match à 6 gros catcheurs coûte en images par seconde.
**Android et iPhone** : `mem_unbound` y est OFF, donc rien ne change là-bas (garder la limite actuelle).

## 4. Ce qu'il a et qu'on n'a pas

| Chez Kaiko | Chez nous | Intérêt |
|---|---|---|
| **Armes** : son propre modèle 3D, sons, prise en main, jusqu'à 42 | Seulement les images | Bon, gros travail (plusieurs séances) |
| **Nouveaux titres**, aussi par équipes, champions gardés à côté de la sauvegarde ; encore incomplet chez lui (pas en ligne, des écrans sans eux) | Remplacer un des 23 titres | Bon ; l'idée « à côté de la sauvegarde » contourne notre blocage. Gros travail |
| **Blender aller-retour** en un bouton (catcheur, arène, arme), testé sur Blender 5.2 seulement | Import FBX seulement | Très bon pour les moddeurs ; commencer par « Exporter vers Blender » |
| **Discovery** : envoi depuis le jeu, reprise des téléchargements, votes ; il a son serveur | Discovery par dépôt GitHub, sans envoi direct | Un serveur à nous : coût et modération. Non conseillé |
| **Mod Maker sur Android** | PC seulement | Gros, à part |
| Arènes : hauteur de scène, tables des commentateurs ; pièces de coulisses | Non | Moyen |
| Source WWE 2K24, expressions du visage d'autres jeux | 2K19 au plus récent | Jeux protégés depuis 2K22 : non |

## 5. Conseil

Commencer par **A**, un seul essai : un catcheur lourd en match, d'abord sans agrandir les places, puis avec. Si ça passe,
faire **B + C + D** ensemble : cela règle le cas de Jamie et évite les images réduites pour rien. Ensuite, au choix de
l'utilisateur : Blender, armes ou titres.

## 6. Prises et entrées portées : ses correctifs, et nous

Ajout demandé par la Main le même jour. Comparé en **lisant** son code et le nôtre : rien n'a été rejoué. Lus : ses notes
2.1.2 à 2.3.0 et sa liste de changements 2.3.0. Beaucoup de ses correctifs sont marqués chez lui « potentiel » ou
« pas encore testé » : ce ne sont pas des preuves.

**Le point principal : nos prises ajoutées sont coupées par défaut** (`wwe12_added_moves = false`). Un joueur qui n'y
touche pas ne peut pas avoir les bugs marqués (1). Les entrées portées, elles, sont actives.

### Touché

| Correctif de Kaiko | Chez nous |
|---|---|
| Catcheur figé sur une prise manquante : libéré après 1 s | **Touché.** Notre filet existe (`wwe12_motion_guard`, son idée) mais il est coupé. Vu marcher sur un catcheur seul. **Jamais vu sur une prise à deux** : à essayer avant de l'allumer. |
| Entrées de 2K15 : le sol du ring de 2K15 vient avec (dalle grise dans le ring) | **Très probablement touché.** C'est l'objet 2755, dans 55 entrées sur 138 selon lui. WWE '12 ne l'a pas, notre outil copie tout objet manquant, et rien n'écarte celui-là. Pas encore vu en jeu. Correction simple : ne jamais le prendre. |
| Deux mods sur le même numéro de prise (1) | **À moitié.** Le second reçoit déjà un numéro libre (`SpreadNewMoves`). Mais ce numéro n'est pas gardé : ajouter ou retirer un mod peut le changer, et un moveset enregistré jouerait alors une autre prise. S'il n'y a plus de numéro libre, le premier gagne, sans message. |

### Pas touché

| Correctif de Kaiko | Pourquoi |
|---|---|
| Prises 2K14 aux corps pliés (bras calculés comme des jambes) | Chaque bras est calculé sur sa propre chaîne, bras, avant-bras, main (`yanm_ik.h`), depuis le 2026-11-08. |
| Prises 2K14 jouées plusieurs fois | Le modèle doit avoir exactement les mêmes parties que la prise (`model_moves.h`). Sinon elle n'est pas ajoutée. |
| Catcheurs convertis avec la taille, les prises et les commentaires de Big Show | Chez lui, l'ancien choix restait en mémoire. Chez nous, la base est écrite dans le mod, et refusée si elle n'existe pas. **Une petite faille proche** : rouvrir un projet dont la base a disparu garde la base affichée avant, sans le dire. |
| Petites personnes qui flottent, entrées WWE '12 à 2K14 | Erreur de traduction vers 2011. Nos entrées gardent les commandes d'origine. |
| Casquettes et lunettes qui ne suivent pas la tête | Même raison. |
| Feux d'artifice absents | On reprend déjà la table qui les lance (`GMEV`) et les effets. |
| Retirer un mod laisse son moveset au suivant | La fiche du jeu est remise quand le mod part. |
| Sol décalé, entrées SvR 2006 et 2007 | Déjà corrigé (décalage de 12). |

### À essayer

| Correctif de Kaiko | Ce qu'on ne sait pas |
|---|---|
| CREATE A MOVE-SET : noms illisibles et plantage (1) | Chez lui, de gros packs débordent de la place des aperçus. Les nôtres n'ont pas d'aperçu, donc risque faible. Pas essayé avec beaucoup de prises. |
| Superstar créée qui garde une prise dont le mod est parti ou coupé (1) | Nos catcheurs reviennent à la prise de base, mais rien trouvé pour les superstars créées. Gel possible. |
| Entrées PS2 (HCTP, SYM, JBI) : gens mal placés autour du ring | Il remplit les places vides des personnes qui attendent ; pas trouvé chez nous pour ces trois jeux. Se voit seulement dans un vrai match, pas dans l'aperçu. |
| Entrées d'équipe : plantage si la fiche d'une personne manque | Même famille de jeu, notre fonction équivalente n'est pas cherchée. Aucun cas connu chez nous. |
| Feux d'artifice 2K16 et 2K17 | On met des effets d'un autre jeu à la place. Un effet peut manquer ; Kaiko retire ces lignes. |
| Objets transparents (casquette de Cena 2K14) | Pas de traitement chez nous, et pas de plainte connue. À regarder à l'occasion. |
| Petites personnes dans une entrée 2K15 à 2K17 | Ces jeux ont deux valeurs que Kaiko non plus ne comprend pas. |

### Conseil

1. **Petites corrections sûres, sans attendre** : ne plus prendre l'objet 2755 ; prévenir quand la base d'un projet a
   disparu. Moins d'une séance pour les deux.
2. **Un seul essai en jeu** : une entrée 2K15 qui a cet objet, pour voir la dalle avant et après.
3. **Garder les prises ajoutées coupées.** Aucun de ses correctifs n'explique notre vrai problème (un catcheur envoyé dans
   les cordes traverse le ring). Si on les rallume un jour : d'abord des numéros gardés d'une fois sur l'autre et le
   retour à la prise de base pour les superstars créées.
