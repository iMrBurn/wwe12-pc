# Plan court : que les prises et listes de coups importées marchent (2027-01-01)

But de l'utilisateur : « que les moves et listes de coups importés marchent et ne buguent pas ». Rien n'est codé ici.
Détails : `docs/prises_svr11.md`, `docs/plan_movesets.md`, `docs/etude_kaiko_2_3_0_modding.md` § 6.

## Où on en est

| | État |
|---|---|
| **Liste de coups traduite** (les prises que WWE '12 a déjà, retrouvées par leur nom) | Active, vue en jeu. C'est ce qu'ont les joueurs. |
| **Prises ajoutées** (animations que WWE '12 n'a pas) | Coupées depuis le 2026-11-10 (`wwe12_added_moves`). |

**Pourquoi coupées :** avec elles, un catcheur envoyé dans les cordes traversait le ring, et le Gut Kick de tout le monde
était cassé. La cause n'était pas connue.

**Ce qui a changé depuis :** le 2026-11-14 (3fcb77fb), une vraie erreur a été trouvée et corrigée pour le mode I Quit.
Chaque prise ajoutée décalait les données de presque **toutes les autres prises du jeu** (`m3.pac`, table 0/8 :
1 971 animations sur 2 840 dans le pack d'essai). Cela colle avec les bugs qui touchaient tout le monde. L'essai des
cordes **n'a pas été noté comme refait depuis**. C'est donc probable, pas prouvé.

## Les étapes

1. **Essai A** (ci-dessous) : sans code. Il dit si la coupure a encore une raison d'être.
2. **Trier les prises avant le match** (méthode de Kaiko, notre priorité après l'essai A). Au démarrage, pour chaque prise
   ajoutée : ses animations sont-elles toutes là, et celles qui s'enchaînent derrière existent-elles ? Sinon la prise
   n'est pas donnée et la case garde celle de la base.
3. **Mod retiré ou prises coupées.** Quand le match demande la prise d'une case et qu'elle n'existe plus, jouer la prise
   normale de cette sorte de case, **dans ce match seulement** : la liste enregistrée n'est pas changée, et la prise revient
   avec son mod.
4. **Numéros gardés.** Un petit fichier retient le numéro donné à chaque prise de chaque mod. Message s'il n'y a plus de
   place (aujourd'hui la prise du premier mod est jouée à la place, sans le dire).
5. **Le filet** (`wwe12_motion_guard`) en dernier recours : reste la prise à deux à vérifier, puis l'allumer.
6. **CREATE A MOVE-SET avec beaucoup de prises.** Vérifier hors jeu la place et les noms, puis un seul essai.
7. **Placement.** Certaines prises finissent à 1 ou 2 m (AJ Styles 2K17). Comparer nos règles à celles de Kaiko (tableau),
   ou ne pas ajouter la prise quand l'écart est trop grand. C'est la partie la plus longue.

Étape 7 : à estimer après l'essai A. Les prises ajoutées restent coupées tant que l'utilisateur n'a pas validé.

## Ce que fait Kaiko, et ce qu'on en reprend

Lu dans sa version 2.3.0 (`move_packs.cpp`, `cam_mod_moves.cpp`, `move_check.cpp`, `MOVE_PORTING.md`). Licence MIT, accord
de Kaiko : crédit dans `THIRD_PARTY.md` avec le premier code repris. Son jeu est SvR 2011 : les fichiers et les fonctions
ne sont pas ceux de WWE '12, donc on reprend la méthode et les règles, **réécrites**, pas le code tel quel.

| Chez Kaiko | Chez nous | À faire |
|---|---|---|
| Une prise dont l'animation suivante n'existe pas : l'enchaînement est effacé (`EndChainAt`). Sans cela le catcheur reste figé. | Aucun contrôle trouvé | Étape 2. D'abord trouver où WWE '12 garde cet enchaînement |
| Une prise sans animation n'est pas utilisable, sa case garde la base (`MoveUsable`, `NoMotionMove`) | Seulement au portage, pas au démarrage | Étape 2 |
| Prise d'un mod retiré : prise normale de la case, pour ce match (`MatchMove`, `CategoryDefaultMove`) | Une superstar du jeu retrouve ses prises ; rien pour une superstar créée | Étape 3. D'abord trouver la fonction de WWE '12 qui lit une case |
| Numéros gardés dans `move_ids.txt`, réservés même si le mod est coupé (`FindSharedIds`) | Renumérotés à chaque démarrage (`SpreadNewMoves`) | Étape 4 |
| Les prises des mods sont nommées « MOD: … » dans les listes | Nom simple | Étape 6, au choix de l'utilisateur |
| Enregistrement vide dans une animation : le jeu lit n'importe quoi (`DropEmptyRecords`) | Format d'animation différent | Rien à reprendre tel quel |
| « Est-ce que ça marchera en jeu ? » dans le Mod Maker (`move_check.cpp`) | `mod_doctor.h`, sans contrôle des prises | Après l'étape 2, avec les mêmes contrôles |
| Placement : les deux catcheurs tournés face à face, modèle de la même situation, jamais un contre ni une prise de cordes comme modèle | Une partie (même genre, même durée) | Étape 7, règle par règle |

Son propre bug ressemble au nôtre : une soumission insérée au milieu d'une banque décalait les animations du jeu rangées
après elle, d'où corps étirés et plantage. Il ajoute maintenant ces animations à la fin. C'est le même genre de décalage que
notre erreur de `m3.pac`. Avant l'essai A, vérifier hors jeu qu'il ne nous reste **aucune autre** table lue par la place.

## Essai A : les cordes (un seul match) : PRÊT, pas encore joué

`tools/dev/lancer_test_cordes.bat` : prises ajoutées allumées pour ce lancement seulement, données à part
(`wwe12_test\cordes`). Deux mods privés refaits avec le code actuel, les cas des bugs de novembre : Maria SvR 2009 (13 prises,
sur Chavo Guerrero) et AJ Styles 2K17 (3 prises, sur John Cena).

1. Match simple, **The Rock contre Randy Orton** (pas Cena ni Chavo : le bug touchait tout le monde).
2. Envoyer l'adversaire dans les cordes trois fois. **Attendu : il rebondit.** Avant, il traversait le ring.
3. Lui faire un Gut Kick (coup de pied au ventre). **Attendu : il marche normalement.**

Si c'est bon : étape 2. Sinon : on garde la coupure et on cherche ailleurs que dans ces tables.

### Contrôle hors jeu (2027-01-01)

Le paquet a été construit comme le jeu le fait, puis comparé animation par animation à celui du disque :

| | Animations du jeu changées |
|---|---|
| `m3.pac`, code actuel (toutes les tables) | **0** |
| `m3.pac`, code d'avant le 2026-11-14, mêmes prises | **1 880 sur 2 830** (listes 0/8), dont les deux Gut Kick (400xx, 401xx) |
| Fiches de prises (`misc.pac`) | 0 sur 1 937 (16 ajoutées) |
| Listes de coups | seulement celles de Cena et Chavo |

La cause du Gut Kick cassé est donc très probablement celle-là ; pour les cordes, c'est l'essai qui le dira. Les 16 prises ont
leur bon numéro dans leur animation et leurs listes au complet. Les packs 3 et 4 du jeu changent aussi la table 0/21 (moins
de 100 octets, même taille) : elle n'est pas rangée par animation, rien à y ajouter.
