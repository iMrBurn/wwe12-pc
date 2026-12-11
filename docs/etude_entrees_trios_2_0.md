# Entrées de TRIO portées (étude, 2026-12-11)

Suggestion de Jay (Discord MMC, 2026-12-09) : les entrées de tag team portées d'autres jeux arrivent dans la liste TAG
TEAM de Créer une entrée, mais **les entrées de trio portées** (The Shield, The New Day...) **n'arrivent pas dans la liste
des trios**. Sa capture montre cette liste : MNM, SPIRIT SQUAD, nWo, F.B.I., THE HART DYNASTY, LEGACY.

Étude **en lecture seule** : rien n'a été compilé ni lancé. Légende : **PROUVÉ** = lu dans le code / les fichiers du
jeu ; *PROBABLE* = à confirmer en jeu.

## En bref

1. **WWE '12 a bien des trios et une liste à eux.**
   - Le disque a 6 entrées de trio, **770-775**, dans `pac/evt/Nyujyo9.pac` (noms lus en partie : 771 « …ad_Trio », 774 « …ynasty »).
     **PROUVÉ** (lecture des EVP).
   - Les 6 noms de la capture sont les textes TRIO 01-06 (8305-8311) que nous renommons (`wwe12_preset_names.cpp`).
   - La liste est choisie par `sub_829F0F88` : sorte 2 pour une entrée de catcheur seul ; si l'entrée éditée est une
     équipe (+76 = 3), **sorte 3** ou **sorte 4** selon +80. **PROUVÉ** (code).
   - Sorte 3 = TAG TEAM (700-756, journal du 2026-11-15). La sorte 4 est *très probablement* les trios (770-775).
2. **Pourquoi les trios portés n'y sont pas : deux raisons dans notre code. PROUVÉ.**
   - Le Mod Maker croit que WWE '12 n'a pas de trios (`star_port.h` : « 770-799 are trios, which WWE '12 hasn't »). Une
     entrée de trio de WWE '13 / 2K (770-799 dans ces jeux) est donc portée comme une **entrée solo** (numéro 100-499) :
     `TagEntrance` ne garde que 700-769.
   - Le crochet de la liste (`sub_829F9F90`, `wwe12_arena_pages.cpp`) n'ajoute les entrées des mods qu'aux listes qui
     contiennent 139 / 602 (catcheurs seuls) ou des 700-769 (tag team). La liste des trios (770-775) ne reçoit **rien**.
3. **Ce qu'est une entrée de trio dans WWE '12** (lu sur 770-775, comparé aux tags 700-756). **PROUVÉ.**
   - Tag team : le catcheur en objet 0, **le partenaire en objet 4**, une ceinture (objet 12 = 5009).
   - Trio : le catcheur en objet 0, **les deux partenaires en objets 4 et 5**, **deux ceintures** (objets 12 et 13 = 5009).
     C'est la même mise en page, avec une personne et une ceinture de plus.
4. **Faisable, risque faible à moyen, environ une demi-journée** (+ un test en jeu). Les sources : WWE '13 et 2K14-2K17
   (The Shield, The Wyatt Family, The New Day...), par la même voie que les tags (`star_port::PortChamp`). Les jeux
   SvR ne passent pas par cette voie (`PortChamp` les refuse) : pas de trio SvR pour l'instant.

## 1. Numéros

- Disque : tags 700-756 (trous : 709, 716-719, 731, 733-734, 737-749), trios 770-775. Tout le groupe Nyujyo9 « I ».
- Aujourd'hui, le Mod Maker sert les tags portés en **769→757**, puis **799→770**, en sautant les numéros du disque
  (`Exists12`). Le crochet met tout ce qui est en 700-799 dans la liste TAG TEAM.
  - La doc disait « 770-799 : aucun EVP du disque ». C'est faux : 770-775 existent. `Exists12` les protégeait déjà.
- Plan des numéros :
  - **trios portés : 799→776** (24 places) ;
  - **tags portés : 769→757 puis les trous 749→737, 734-733, 731, 719-716, 709** (25 places, sans toucher à 770-799).
  - Une entrée de tag déjà servie en 776-799 (il en fallait 14 installées, jamais vu) basculerait chez les trios : à
    refaire. On le dit dans les notes de version.

## 2. Plan (FAIT le 2026-12-11, voir docs/mod_maker.md ; hors jeu OK, pas vu en jeu)

1. **Mod Maker** (`star_port.h`, `entrance_add.h`) :
   - `TrioEntrance(n)` = 770-799 de la source ; `TagEntrance` reste 700-769.
   - `PortChamp(..., team)` : `team` 2 → numéros des tags (plan ci-dessus), 3 → 799→776.
   - Partenaires : `Partner12` (objet 4, modèle « General_Tag » 12502, cases copiées de l'objet 0) étendu à **l'objet 5
     pour un trio**. Une 2e ceinture (objet 13) si la source en a une.
   - *À vérifier sur un vrai trio 2K* (The Shield de 2K14) : les deux partenaires sont-ils bien en objets 4 et 5 dans la
     source ? Le comptage des objets se lit hors jeu, comme pour Enzo & Cass.
2. **Crochet du jeu** (`wwe12_arena_pages.cpp`, `sub_829F9F90`) : reconnaître la liste par ses valeurs, pas par la sorte.
   - une liste qui a des 770-799 = trios : y mettre les entrées des mods en 776-799 ;
   - une liste qui a des 700-769 = tag team : y mettre les autres entrées d'équipe des mods (700-769) ;
   - les listes de catcheurs seuls ne changent pas.
3. **Doc** : `docs/mod_maker.md`, `docs/mod_maker_limites.md` (trios : 24 places, tags : 25), correction de « aucun EVP
   du disque » en 770-799.

## 3. Tests

- Hors jeu (moi) : porter The Shield (2K14), relire l'EVP servi (personnes en 0, 4, 5 ; numéro 776-799 ; contrôles
  `old::Check`).
- En jeu (utilisateur), avec le journal `wwe12_entrance_list_log=true` :
  - Créer une entrée d'un trio : la ligne « [entrance list] ... kind 4 » doit montrer 770-775. La sorte 4 sera alors
    prouvée. L'entrée portée doit être dans la liste, sous son nom.
  - L'aperçu montre les trois membres.
  - Un match 6-Man Tag avec cette entrée : les trois entrent.
- Les tags portés restent dans la liste TAG TEAM.

## 4. Comment le jeu ouvre une entrée de TRIO (lu le 2026-12-11, après le 1er test)

Test de l'utilisateur (`trios1.log`) : une équipe de l'Univers (Slater & Gabriel + Barrett) s'est ouverte en tag :
liste sorte 3, aperçus 714 / 729 / 722. La liste sorte 4 n'a jamais été demandée. Notre crochet n'y est pour rien :
il n'a rien ajouté aux listes d'équipe.

Chaîne lue dans le code (**PROUVÉ**) :
- `sub_829F6408` : choix de l'équipe dans CRÉER UNE ENTRÉE.
  - Il compte les membres de la fiche d'équipe (`sub_82A3CA40(n°)` → `sub_82A3D7F0(fiche, 255)` ; membres = u16 en
    +2..+10, 512 = vide).
  - **3 membres ou plus → une petite fenêtre à 2 choix** (`sub_826ED188`, état 3). Moins de 3 → tag directement
    (+236 = 0).
- Le choix fait le message {mode, trio, équipe} → `sub_828CE9A8` → `sub_829F0438` → `sub_829F2E20` →
  l'éditeur `sub_829F04F0(mode +76, trio +80, équipe +84)`.
- `sub_829F0F88` : mode 3 et +80 = 1 → liste sorte 4 (trios).
- La fiche d'équipe (296 octets, 70 créées) a **deux entrées** :
  - tag : +20..+24 et le bloc +136, octet +135 bit 0 ;
  - trio : +26..+30 et le bloc +216, octet +135 bit 1.

Donc le jeu de base propose bien une entrée de trio, mais **seulement si la fiche d'équipe a 3 membres**, avec un choix
après avoir pris l'équipe. Si ce choix ne vient pas, la fiche lue par CRÉER UNE ENTRÉE n'a que 2 membres. C'est
peut-être le cas de l'ajout fait dans l'Univers, mais ce n'est pas prouvé.

## 5. Entrée À 2 d'une équipe à 3 : retour aux menus (jeu de base, lu le 2026-12-11)

Constat (`trios2.log`, retour de l'utilisateur) :
- l'éditeur de l'entrée à 2 de Slater & Gabriel (+ Barrett) s'ouvre (aperçu 720, liste TAG TEAM), puis le jeu revient
  aux menus 1,2 s après ;
- une équipe à 2 s'ouvre bien, et l'entrée à 3 de la même équipe aussi ;
- notre crochet n'a rien ajouté à la liste TAG TEAM : il n'y est pour rien.

Lu (**PROUVÉ**) : l'aperçu de l'éditeur prépare un petit match (`sub_829E9F28`, « match prepare règle 13 »).
- Il place **2 catcheurs** (3 si trio : `2 + (trio == 1)`), les premiers membres de la fiche d'équipe.
- Il donne au match **la fiche entière** : copie de 296 octets → `sub_82A35850(match, 0, fiche)`, appel en 0x829EA0A0,
  lr 0x829EA0A4. La fiche a 3 membres (u16 +2..+10, 512 = vide).
- Plusieurs fonctions du match comptent les membres de la fiche (`sub_82A3D7F0`) et en tirent la forme du match
  (`sub_8254DD80` : 3 / 4 / 5 membres → autre type ; `sub_825B0B18` remplit la liste des membres).

*PROBABLE* (pas prouvé jusqu'à l'instruction qui sort) : 2 catcheurs placés pour une fiche à 3 membres = match
incohérent, que le jeu abandonne → retour aux menus.

Correctif proposé, **non codé, non compilé** (un crochet, risque faible) :
- crochet de `sub_82A35850` ; seulement si lr = 0x829EA0A4 (l'aperçu de CRÉER UNE ENTRÉE) ;
- et seulement si le message de l'éditeur ([0x8324E1D4]) dit mode 3 (+8) et pas trio (+16 ≠ 1) ;
- alors, dans la copie de la fiche (r5), mettre les membres au-delà du 2e (+6, +8, +10) à 512.
- Seule la copie de l'aperçu change, jamais la sauvegarde.

Si le correctif n'est pas fait : **limite connue** pour les notes de version. « Une équipe de 3 ne peut pas éditer
son entrée à 2 (le jeu revient aux menus) : retirer le 3e membre le temps de l'éditer. »

**Résultat (2026-12-11, `trios3.log` + vidéo de l'utilisateur) : le crochet ne marche pas, il est retiré (c12d57c).**
- Avec le crochet, le jeu sort **plus tôt** : juste après le « match prepare » (aucun aperçu, aucune liste).
- Sans le crochet (`trios2.log`), il sortait seulement après l'aperçu 720 et la liste TAG TEAM.
- Donc vider les membres 3-5 de la copie rend la fiche incohérente pour une autre vérification. Et la vraie sortie est
  ailleurs, après la construction des listes. Cause non trouvée.
- Vidéo : équipes → Slater & Gabriel → fenêtre TAG / TRIO → TAG → retour à l'écran CUSTOM ENTRANCE. Une équipe à 2
  (Otunga & McGillicutty) ouvre l'éditeur normalement.

**Limite connue** (notes de version) : « A 3-member team can't edit its 2-man (TAG) entrance in Create an Entrance:
the game goes back to the menu. Remove the 3rd member while you edit it, then add them back. »
