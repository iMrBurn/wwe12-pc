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
2. **Prise manquante = catcheur figé.** Le filet existe (`wwe12_motion_guard`, coupé). Marche sur un catcheur seul. Reste
   la prise à deux : à vérifier dans un match avec une vraie prise, puis l'allumer.
3. **Numéros gardés.** Un petit fichier retient le numéro donné à chaque prise de chaque mod, pour qu'une liste de coups
   enregistrée ne change pas quand on ajoute un mod (idée de Kaiko, crédit). Message s'il n'y a plus de place.
4. **Mod retiré ou prises coupées.** Une superstar créée qui utilisait la prise doit revenir à une prise du jeu.
5. **CREATE A MOVE-SET avec beaucoup de prises.** Vérifier hors jeu la place et les noms, puis un seul essai.
6. **Placement.** Certaines prises finissent à 1 ou 2 m (AJ Styles 2K17). Mieux choisir le modèle, ou ne pas ajouter la
   prise quand l'écart est trop grand. C'est la partie la plus longue.

Étapes 2 à 5 : environ 3 à 4 séances, risque moyen. Étape 6 : à estimer après l'essai A. Les prises ajoutées restent coupées
tant que l'utilisateur n'a pas validé.

## Essai A : les cordes (un seul match)

Un catcheur avec des prises ajoutées est installé, prises ajoutées allumées, données de `wwe12_test`.

1. Match simple avec deux catcheurs **du jeu**, pas celui du mod (le bug touchait tout le monde).
2. Envoyer l'adversaire dans les cordes trois fois. **Attendu : il rebondit.** Avant, il traversait le ring.
3. Lui faire un Gut Kick. **Attendu : il marche normalement.**

Si c'est bon : étape 2. Sinon : on garde la coupure et on cherche dans les données du pack, hors jeu.

À préparer avant (pas de code) : refaire le mod d'essai avec le Mod Maker actuel, car un ancien mod n'a pas les données
corrigées, et contrôler hors jeu que les données des prises du jeu restent identiques.
