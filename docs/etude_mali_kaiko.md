# Étude : les téléphones Mali, ce que fait Kaiko et ce qui nous manque (2027-01-01)

Demande de l'utilisateur relayée par la Main. Lecture seule : rien compilé, rien lancé, aucun code repris.
Source : `github.com/KaikoClanworth1/wwe-svr2011-pc`, v2.3.0 (licence MIT), lu en ligne ; son résumé est `docs/MALI_GPU.md`.

Marques : **[vu]** = lu dans le code ou dans un ticket ; **[déduit]** = raisonnement, à vérifier sur un téléphone.

## En bref

1. **Mali, ce sont deux cas.** Les modèles assez récents passent déjà nos contrôles (un Poco X7 Pro, Mali-G720, marche :
   #34). Les vieux pilotes sont refusés au démarrage. Mali-G52, la puce de #105 et #114, est dans le second cas.
2. **Kaiko fait tourner ces vieux pilotes**, sans pilote à ajouter. Son idée : chaque dessin reçoit une petite liste de ses
   propres textures, au lieu d'une table géante de 65 536 textures que ces pilotes ne savent pas gérer. Il l'appelle
   « compact tables ». Il note 57 à 60 images/s sur un Galaxy A51 (Mali-G72), image réduite de moitié.
3. **C'est la pièce qui nous manque, et on en a déjà la moitié** : notre version DirectX 11 lie les textures dessin par dessin.
4. **Conseil** : faire ce mode, le vérifier sur PC en Vulkan, puis le donner aux joueurs de #105 et #114. Ne rien promettre.

## 1. Où ça bloque chez nous [vu]

`port/src/reblue/gpu/device.cpp` (vers la ligne 463) refuse un GPU Vulkan sans `descriptorIndexing` ou `bufferDeviceAddress`.
Ce refus est voulu : sans eux, nos shaders ne lisent rien et l'écran reste noir. Ils demandent :

- la table géante : 65 536 textures, modifiée pendant qu'elle sert (`bindless_allocator.h`, `device_pipelines.cpp`) ;
- les constantes lues par adresse mémoire de 64 bits (`RawBufferLoad` et `uint64_t` dans `shader_common.h` de XenosRecomp).

| Ticket | Téléphone | Ce qu'on sait |
|---|---|---|
| #105 (ouvert) | Galaxy A06, Helio G85, Android 15 | Ne s'ouvre pas. Pas de journal. Sûrement le refus ci-dessus **[déduit]** |
| #114 (ouvert) | Galaxy A22, Helio G80, Mali-G52 | Pilote d'origine : refusé. Avec le pilote PanVK r11 : 32 à 45 images/s, son, match, mais **image noire** |
| #68 (fermé) | Helio G100, Mali-G57 | Écran noir, 4 « sets » au lieu de 5. Corrigé en 1.3.0, jamais confirmé |
| #50 (fermé) | iQOO Neo7, Mali-G610 | Plantage juste après la première image. Cause inconnue |
| #34 (fermé) | Poco X7 Pro, Mali-G720 | **Marche** depuis l'alpha 6 (textures converties) |

### L'image noire de #114 : ce que dit le journal

Journal `wwe12_006.log` (jeu 2.0.0, PanVK r11, 71 secondes), lu le 2027-01-01 avec l'accord de l'utilisateur.

- **La cause très probable** : le pilote annonce « update-after-bind sampled images per stage **0** (the game uses 196608) »,
  et 256 textures au plus par étape **[vu]**. Notre table géante est modifiée pendant qu'elle sert : le pilote ne le permet
  pas. Les textures écrites dedans ne sont sans doute jamais lues **[déduit]**.
- **Le jeu et le compteur d'images** lisent tous deux cette table (`imgui_overlay_drawer.cpp`) : cela explique que les
  deux soient noirs **[déduit]**.
- **Notre contrôle laisse passer ce cas [vu]** : `plume_vulkan.cpp` (ligne 4094) vérifie trois fonctions, mais pas le droit
  de modifier la table en service, ni sa limite.
- **L'anticrénelage est écarté** : les 32 pipelines du jeu décrits dans le journal sont en `samples 1` **[vu]**. C'était la
  première piste du joueur.
- **Vitesse** : 26 à 31 ms par image, tout en travail du processeur ; attente du GPU 0 à 0,1 ms **[vu]**. Comme l'image est
  noire, cela ne dit rien de la vitesse du GPU. Le processeur seul limite déjà vers 32 à 38 images/s : viser **30** images/s.
- La dernière ligne (`vkCreateSwapchainKHR` en échec, surface perdue) arrive à la fin du journal, sans doute quand
  l'appli est quittée **[déduit]**. Ce n'est pas la cause du noir.

## 2. Ce que fait Kaiko, et nous

| Sujet | Kaiko 2.3.0 [vu] | Nous |
|---|---|---|
| Pas de *descriptor indexing* | « compact tables » : 13 textures 2D, 1 3D, 2 cubes, 16 samplers par dessin, gardés en cache (`e791096a`) | **Manque** |
| Pas d'adresses 64 bits | Constantes lues dans un tampon ordinaire, 3 « sets » au lieu de 5 (`69a2957e`) | **Manque** |
| Textures BC (DXT) refusées | Décodées par le processeur | Fait (`wwe12_bc_decode.cpp`) |
| Textures 16 bits que Mali ne lisse pas | Converties en 16 bits flottants | **Manque** (`format.cpp` les crée telles quelles). Effet chez nous inconnu |
| Réglages « téléphone lent » | 30 images/s, rendu à 50 %, textures basses, ni ombres, ni faisceaux, surface 720 lignes | Réglages à la main, pas de mode Mali |
| PowerVR (moto g54) | Pilote utilisé par un seul fil (`2fe6fc36`), « potential fix » | Manque, aucun joueur ne l'a signalé |
| Attente du GPU finie trop tôt (Mali-G72) | Vérifie le temps et reprend l'attente | À comparer. Vu chez lui seulement avec un outil de mesure |
| Rapport du GPU dans le journal | Fonctions, limites, formats | En partie (`plume-android-driver.patch`) |
| Faux Mali pour tester | `vulkan_simulate_mali`, sur PC ou autre téléphone | Seulement le décodage des textures (`wwe12_bc_decode`) |

À ne pas reprendre :

- Ses réglages de l'émulateur (`vulkan_require_*`, `vulkan_force_*`) : son jeu garde un rendu émulé, le nôtre est natif.
- PanVK dans l'APK : trop jeune (image noire chez nous). Le joueur peut déjà le charger depuis le launcher.

**À garder en tête** : Kaiko écrit encore « Mali GPUs aren't supported yet » dans son launcher et « still rough » dans son
README. Sa page Mali date d'octobre et dit « nobody on the team has a Mali phone » ; les mesures sur le A51 sont de décembre.

## 3. Travail proposé, dans l'ordre

| Lot | Contenu | Taille | Risque |
|---|---|---|---|
| 1 | **Mode compact** : 2e version SPIR-V des 726 shaders, liste de textures par dessin, constantes dans un tampon, nos propres shaders (copie, gamma, compteur) aussi | **Gros** : environ 550 lignes ajoutées chez Kaiko pour ses deux commits | Moyen, voir dessous |
| 2 | Interrupteur de test sur PC + GPU décrit en entier dans le journal + contrôle de la table au démarrage (droit de la modifier en service, limites) : il choisit le mode compact, ou donne un message clair au lieu d'un écran noir | Petit | Faible, mais ne doit refuser aucun téléphone qui marche aujourd'hui |
| 3 | Textures 16 bits converties | Petit | Faible |
| 4 | Réglages « téléphone lent » proposés (pas imposés) sur Mali | Petit | Faible |
| Plus tard | PowerVR sur un seul fil | Moyen | Seulement si un joueur le signale |

Le lot 1 a deux appuis : `d3d11_slots.cpp` (quelles textures pour quel dessin) et `tools/convert_shaders_d3d11.py` (deuxième
version de tous les shaders). Il reste à écrire la partie Vulkan et les constantes.

**Risques du lot 1**

- **Adreno et PC** : aucun si le mode ne s'allume que sur un GPU refusé aujourd'hui, ou qui n'accepte pas notre table (#114).
  Les autres gardent leur chemin actuel.
- **Limite de 16 textures par dessin** : chez Kaiko les shaders en prennent 12 au plus. À compter sur les nôtres **avant** de coder.
- **Vitesse** : ses 57 à 60 images/s sont pour SvR 2011. Rien ne dit que WWE '12 fera pareil sur un Mali-G52.
- **Mémoire** : les textures décodées prennent 4 à 8 fois plus de place. Le Galaxy A06 existe avec peu de mémoire.
- **Taille de l'APK** : une deuxième série de shaders, à mesurer.

## 4. Comment l'essayer sans téléphone

1. **Sur ce PC** : `wwe12.exe` en Vulkan avec le mode compact forcé. Images comparées au mode normal (menu, entrée, match).
   C'est l'essai le plus utile : il prouve que le mode dessine juste.
2. **Sur l'émulateur Android** : même chose avec l'APK, pour le lancement et le launcher.
3. **Par les joueurs** : APK d'essai aux auteurs de #105 et #114. Celui de #114 est très précis et peut tester le pilote
   d'origine **et** PanVK : si les deux s'affichent, la piste de la table géante est confirmée.

Les points 1 et 2 ne prouvent ni la vitesse, ni l'absence de défaut propre au pilote Mali. Seul le point 3 le dira.
Publier un APK d'essai ou répondre dans les tickets demande le « pousse » de l'utilisateur.

## 5. Crédit

Si on reprend la méthode ou du code : `THIRD_PARTY.md` et en tête du fichier, « Copyright (c) 2026 KaikoClanworth1 and the
SvR 2011 PC port contributors », licence MIT. L'auteur de #114 mérite un merci dans les notes.

## À décider par l'utilisateur

Lancer le lot 1 (avec 2 et 3) ? Candidat pour la 2.2 ; rien n'est codé sans son accord.
