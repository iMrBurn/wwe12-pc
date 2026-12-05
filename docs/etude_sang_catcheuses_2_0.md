# Sang des catcheuses (2.0) : étude

Demande d'iMrBurn (via la Main, 2026-11-28 / 30) : les catcheuses ne saignent pas, même avec BLOOD activé. Étude en
lecture seule, **rien n'est codé ni compilé**. [PROUVÉ] = lu ou vu en jeu ; [PROBABLE] / [À TROUVER] sinon.
L'issue #78 (aucun sang sur Android, pour personne) est un problème de rendu, pas celui-ci.

## Ce qu'on sait déjà (octobre 2026, `wwe12_blood.cpp`, `docs/savoir_acquis.md`)

- L'option BLOOD est l'octet **0x8322660D** (bloc de réglages `sub_82684BE8()` + 0x57720 + 69, 1 = activé), écrit par
  `sub_82DEC528`. En match, il **n'est pas lu** (piège PAGE_GUARD `wwe12_blood_trap`) : seul le MATCH CREATOR le lit
  (`sub_825910F8`, `sub_82591750` : First Blood grisé si BLOOD = 0). [PROUVÉ]
- `sub_82783808` (mise en place d'un match d'un autre mode que l'exhibition : histoires / RTWM) le recopie dans
  l'entrée de règles du match (52 octets, `sub_827829B0` = [gest+556] + (type × 10 + sous-type) × 52) : +32 = « pas de
  sang », sauf si [gest+647] le force. [PROUVÉ]
- Le test « homme / femme » n'est **pas** dans ces lectures de l'option : il est dans le code du saignement en match,
  pas encore trouvé. [PROUVÉ par l'absence]
- Une catcheuse est marquée dans sa fiche CHAR (octet 0xEE, bit 0 ; vrai pour les 11 catcheuses, faux pour les
  12 hommes vérifiés, `wwe12_superstar_mods.cpp`). [PROUVÉ]

## Ce que cette lecture ajoute (2026-11-30)

- **Les textures de sang** : « bloodface », « bloodface_n », « blood01-03 », « 2Blood » sont dans les pièces de visage
  communes `pac\edit\edNN.pac` (26 fichiers ; les `ch\chNNN.pac` des superstars sont compressés, leurs noms ne se
  voient pas). Le sang semble donc un calque commun posé sur le visage, pas une texture propre à chaque catcheur :
  **les catcheuses auraient de quoi l'afficher** si le jeu le leur demandait. [PROBABLE, à voir en jeu]
- Le lecteur de l'octet 0xEE n'est pas trouvé par une lecture simple (la fiche est recopiée ailleurs en mémoire) : les
  lectures de +238 trouvées (`sub_826862D8`, `sub_82A5D5F8`…) ne sont pas encore reliées au sang. [À TROUVER]

## Plan proposé (sondes d'abord, comme pour les 8 catcheurs)

0. **Sonde 1 (1 séance, 1 essai à jouer)** : pendant un match Extreme Rules homme contre homme, photographier la
   mémoire des deux acteurs toutes les secondes et noter l'octet qui change quand le sang apparaît (l'« état
   saigne » de l'acteur ; le saignement est visible, donc facile à dater). Astuce d'iMrBurn : MATCH CREATOR >
   WIN CONDITION > FIRST BLOOD = ON pour saigner vite.
1. **Sonde 2 (1 séance, 1 essai)** : piège matériel DR2 (`wwe12_pin_trap` + `wwe12_watch_addr`, déjà utilisé) sur cet
   octet : il donne la fonction qui fait saigner. Le test « catcheuse » est juste avant (un branchement sur l'octet
   0xEE ou sur la classe du personnage).
2. **Essai (1 séance)** : un crochet qui laisse passer les catcheuses à ce test, derrière une clé (proposée :
   `wwe12_diva_blood`, défaut à décider par iMrBurn), puis un match Extreme Rules entre deux catcheuses.
3. Si le calque ne se voit pas sur leur visage (modèle de tête différent), il faudra regarder le rendu (session
   Rendu) : plus long.

**Effort estimé** : 3 à 4 séances avec 2 à 3 essais à jouer, si la sonde 1 trouve l'octet. **Risques** : moyen, on touche
au code du match (le saignement peut aussi tester la catcheuse ailleurs : coups au visage, scènes) ; un mauvais
crochet ne fait que donner du sang, sans toucher aux sauvegardes. À noter : un plantage au
chargement suivant un match First Blood a été vu 3 fois en octobre (`sub_82488DE0`), confié à Rendu à l'époque : à
surveiller pendant les essais.
