# Données de jeu autorisées dans le dépôt (exceptions)

Règle générale (voir `CLAUDE.md`) : aucune donnée de jeu sur GitHub ni dans un zip. Les exceptions ci-dessous
ont été décidées par l'utilisateur, qui assume le risque DMCA. Toute nouvelle exception demande son accord
explicite, pour une fonction précise, et se note ici.

| Données | Où | Décision |
|---|---|---|
| Icône de l'exe (logo du jeu) | exe | |
| Icônes de boutons de la version PS3 | `port/res/ps3_buttons.bin` (dépôt + exe) | 2026-10-17, en connaissant le risque DMCA |
| Animations et images du I Quit de WWE '13 | `port/res/iquit13.bin` (dépôt + exe) | 2026-11-15 : « on s'en fout du DMCA, je prends le risque » (pour que tous les joueurs aient le mode sans mod) |
| Ce dont le Special Guest Referee a besoin dans WWE '13 (animations, images) | dépôt + exe | 2026-11-16 : « je t'autorise à prendre tout ce que t'as besoin dans wwe 13 pour mettre dans le 12 (comme pour le i quit) » |
| Montée sur la table des commentateurs (1400 / 1403 / 1401 de WWE '13, renumérotées 1578 / 1581 / 1582) | `port/res/iquit13.bin` | 2026-12-14 : « faut importer par défaut les données de wwe 13, comme on a fait pour le i quit et special guest » |
| Chute de la table des commentateurs (1410 / 1411 de WWE '13 → 1583 / 1584) | `port/res/iquit13.bin` | 2026-12-14 |
| Arène ECW de SvR 2011 (arène ajoutée faite par le Mod Maker, jouée comme Fatal 4-Way : arène, bannière, écran VS, plaques d'entrée, transition ; ~12 Mo) | `port/res/ecw_svr11.bin` (dépôt + exe, ressource 103 ; `tools/pack_ecw_svr11.py`) | 2026-12-24 : « peux-tu me mettre l'arène de ECW de svr 2011 sur WWE 12 par défaut ? […] je te donne l'autorisation », puis choix « embarquée dans l'exe pour tous » |
| Les 17 entrées avec mallette Money in the Bank de WWE 2K25 (celles du mod de BryanCisf), converties pour WWE '12, et la scène d'encaissement de la mallette en plein match | Entrées : `port/res/mitb_2k25.bin` (dépôt + exe, ressource 104 ; `tools/pack_mitb_entrances.py` ; ~4 Mo compressé). Scène d'encaissement : `port/res/cashin_2k25.bin` (dépôt + exe, ressource 105 ; `tools/pack_cash_in_scene.py` ; ~77 Ko compressé, mouvements et caméra seulement) | 2026-12-25 : « on ajoute dans le jeu comme Bryan a fait pour svr 2011. » puis, prévenu que tout le dépôt peut être retiré (DMCA) : « j'accepte le risque. », et « La scène d'encaissement en plein match elle aussi j'accepte de la mettre. » |
| Les 19 scènes d'entrée de l'Elimination Chamber de WWE 2K19, converties pour WWE '12 (mouvements du squelette, trajet et caméra seulement ; aucun modèle, image ni son) | `port/res/chamber_2k19.bin` (dépôt + exe, ressource 106 ; `tools/pack_chamber_scenes.py` ; ~2 Mo compressé) | 2027-01-02 : « Je confirme : les scènes Chamber de 2K19 vont dans l'exe, j'accepte le risque DMCA pour le dépôt. » (ces scènes-là uniquement) |
| Mods faits à partir d'un disque de jeu (`private=1` : reprises d'autres WWE, PS2) dans DISCOVERY et le dépôt des mods de la communauté | dépôt `wwe12-community-mods` (pas l'exe) ; accepté par le launcher, Android et le Mod Maker (avertissement) | 2026-12-27 : « oui j'accepte et je prends le risque que le dépot peut etre retiré. » |

Le 2026-12-14, l'utilisateur a ajouté que cela vaut aussi pour les autres jeux WWE (« et même dans d'autres
jeux WWE »), toujours au cas par cas, pour une fonction précise et en le notant ici.
