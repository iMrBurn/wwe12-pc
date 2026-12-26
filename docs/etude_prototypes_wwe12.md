# Étude des prototypes de WWE '12 (2026-12-11, session Prototypes)

Lecture seule. Aucun exécutable des prototypes lancé, aucune donnée du jeu dans le dépôt. Outils d'étude (lecteur
EPAC/PACH/BPE en Python, réutilisant `tools/yukes_bpe.py` et `tools/dev/strpac.py`) et résultats bruts dans le dossier
temporaire de la session, hors dépôt. **Étude inachevée** (limite d'usage atteinte) : voir « Reste à faire ».

## Inventaire

| | BLUS30841 (PS3) | SVR12Preview (Xbox 360) | Final Xbox 360 (`port/assets`) |
|---|---|---|---|
| Date des fichiers | 6 août 2011 | **mars 2011** (xex du 30/03/2011 ; dossier daté 2012) | — |
| Taille / fichiers | 3,5 Go, 299 | 2,1 Go, 180 (copie partielle) | — |
| Exécutable | aucun (pas d'EBOOT) | `SVR12_Preview.xex` | `default.xex` |
| Arènes `bg/` | 59 | 5 | 35 |
| Catcheurs `ch/` | 79 (identiques au final) | 27 | 79 |

Le format des archives est le même partout (EPAC, PACH, BPE ; les prototypes stockent souvent sans compression ;
données gros-boutistes dans les deux consoles). La PS3 a les **mêmes modèles de catcheurs octet pour octet** que la
360 : ses données sont directement lisibles par nos outils.

Fichiers propres aux prototypes : `pac/plist360.h` (liste de fichiers prévue, en texte), `PRChecker/9999.pac`,
`_screenshot.pac`, `fr.pac` (FRRM), `ch/Copy of ch332.pac`, `evt/Season7-9.pac` (vides), `evtdsc3.pac` (PS3, 73 scènes),
`car/carTest.pac` (PS3).

## Ce qui diffère du jeu final

### PS3, août 2011 : presque final
- **Textes** : 63 numéros seulement absents du final (noms de shows de l'Univers 27831-27851, rien de neuf). Le reste
  = textes PS3 (trophées, HDD, PlayStation Network) et renommages : TOUGHNESS → DURABILITY, « 1980's WWE Championship »
  → Undisputed, « Old ECW » → Classic ECW, « WCW Light Heavyweight » → World Heavyweight (WCW), « Money in the Bank
  (6-man) ».
- **Arènes en plus** : `bg24` PROP CHECK, `bg25` WWE APPROVAL, `bg26` AUDIENCE CHECK (arènes de test, noms 40026-40028
  déjà dans le final) ; **`bg100`-`bg122` = une 2e version de chacune des 23 arènes bg00-bg22**, plus légère (6-7,5 Mo
  au lieu de 9-10), sans les morceaux 16-21 et avec d'autres morceaux 101-114. Rôle *supposé* : version allégée pour
  la mémoire de la PS3 (beaucoup de catcheurs ?). À vérifier : piste pour `docs/etude_plus_de_6_catcheurs.md`.
- **Armes** (`bgEtc.pac` STG/WPON) : **62 modèles en PS3 et dans la préversion, 28 dans le final** (STG3/WPON : 62
  partout). Numéros en plus : 21, 27, 28, 35-37, 40-45, 65-67, 73-84, 86, 91-93, 100, 112, 150. Pas encore relié aux
  types d'armes (texte de réglage, voir `etude_foule_armes_et_table_commentateurs_2_0.md`).
- Entrées : 2 scripts en plus (EVPI/EVZI 580 et 900), `gm.pac` GMGA 0054-0058 / 0072-0075, SOBJ 2455, ETEX 2290,
  vidéos MOV M030-M033 / MOVV M028-M030 (non regardées).
- `misc.pac` : 37 entrées **CNTS** (5 langues × CA, CE, CS, PT, RS, SC, SH + GDAT/SDAT, ~1,6 Mo chacune) absentes du
  final. Contenu pas encore ouvert.
- Animations (`m.pac`) : rien de plus que le final (le final en a 15 de plus).

### Préversion, mars 2011 : beaucoup de SvR 2011 encore dedans
- **Textes** : ~4 600 numéros absents du final. Surtout des restes de SvR 2011 (Story Designer, Paint Tool, villes
  d'origine, système d'endurance, catégories FATAL-4-WAY, déblocages de SvR 2011), le titre « WWE SMACKDOWN VS. RAW
  2012 », l'arène « SVR12 TRAININGFACILIT », DRUID ARENA, une bande-annonce Univers « TONIGHT / THIS SUNDAY / %d WEEKS
  AWAY » (27100-27231), « LADDER MATCH SPECIALIST », « 30-MAN ROYAL RUMBLE », un Road to WrestleMania différent
  (« Force Orton to Quit », « Steal the WWE Title », « Parking Lot Brawl »).
- **Effectif** (CHAR/DAT) : places de **MVP (135), Finlay (158), JTG (165), Bret Hart (177)**, vides dans le final ;
  Jericho (104), Shawn Michaels (145), Batista (160), Alicia Fox (297) à des places qui ont changé. Seul modèle réel d'un
  catcheur coupé dans la copie : `ch104` (Jericho, ancien). `ch174` et `ch313` : modèles complets, fiche vide, **non
  identifiés**. `ch50/58/69` = un même modèle bouche-trou.
- **Entrées** : ancien format (groupes EVT*), pas celui du final (EVP*/EVZ*) : pas réutilisable tel quel.
- **Animations** : 464 numéros absents du final (dont les blocs 36500-36633, 32000-32469, 35000-35005, 25100-25104,
  11425-11560). *Supposé* : venus de SvR 2011, à confirmer en comparant avec son `m.pac`.
- Menus : `matchHD` (anciennes pages M00I-M66I), `menuHD` RWBG 0000-0029 et des visages SSFA de catcheurs coupés
  (0104, 0118, 0122, 0145, 0174…).

### Table des commentateurs
Les animations **1571-1583 ne sont dans aucun des deux prototypes** (ni 36005). Rien à récupérer ici pour la montée
sur la table (confirme l'étude du 2026-12-11).

## Réutilisable dans le portage (estimation)

| Piste | Intérêt | Difficulté | Estimation |
|---|---|---|---|
| 34 armes en plus (WPON PS3) | nouvelles armes en match | moyenne : relier les modèles au texte de réglage, ajouter à la liste comme les arènes portées | 2-3 séances, après identification (½ séance) |
| bg100-122 allégées (PS3) | piste mémoire pour plus de catcheurs / petits PC | à étudier : trouver quand la PS3 les charge (pas d'EBOOT ici) | ½ séance d'étude, suite inconnue |
| bg24-26 arènes de test | curiosité (arènes jouables via le Mod Maker, arènes portées) | faible, même format | 1 séance |
| ch174 / ch313 + Jericho ancien | catcheurs « cachés » via le Mod Maker (type superstar) | moyenne (fiche à créer) | 1-2 séances après identification |
| CNTS (PS3) | inconnu | ouvrir d'abord | ½ séance |
| Textes coupés | bandeau Univers « TONIGHT / WEEKS AWAY », 6-man MITB | idée, pas de données | — |

Tout ce qui sert passerait par le Mod Maker depuis les fichiers du joueur (comme les autres jeux), jamais dans le dépôt.

## Reste à faire
- Ouvrir CNTS, les WPON en plus (types), les scripts Lua `MScript` (12 changés), GMEV/GMGA, `evtdsc3`.
- Identifier ch174 / ch313 (aperçu dans le Mod Maker, session Mods).
- Comparer les animations de la préversion avec `m.pac` de SvR 2011 pour séparer restes et vraies coupes.
- Ceintures : aucun dossier `belt/` dans la préversion copiée ; pas encore regardé dans le reste.
