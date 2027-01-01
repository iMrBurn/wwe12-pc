# Étude : des promos dans le mode Univers (2027-01-01)

Demande de l'utilisateur, relayée par la Main (candidat 2.2) : « ajouter des possibilités de promo dans le mode Univers ».
Des joueurs demandent aussi des promos personnalisées et le choix des chants du public.
Lecture seule : rien codé, rien compilé, rien essayé en jeu.

Marques : **[vu]** = lu dans le code, les données ou des notes vérifiées ; **[déduit]** = raisonnement, à vérifier en jeu.

## En bref

1. **WWE '12 a déjà les promos**, mais seulement dans Create a Story : 18 scènes PROMO, 2 interviews, 10 scènes de GM,
   16 rencontres en coulisses. Les phrases sont du texte à l'écran, sans voix. Aucune donnée d'un autre jeu n'est nécessaire.
2. **L'Univers ne les joue jamais.** Ses scènes à lui (117) sont des attaques, des interventions et des après-match, sans paroles.
3. **Kaiko a ouvert la voie dans SvR 2011 2.3.0** : il joue une scène de Create a Story, avec ses propres phrases, avant ou
   après un match d'exhibition. Il ne l'a **pas** fait pour les matchs de l'Univers.
4. **Les chants sont là aussi** : Create a Story propose 269 chants et 35 réactions, dont une réaction « YES! ».
5. **Conseil** : un seul essai d'abord, une promo avant un match de l'Univers. S'il réussit, les propositions 2 et 3
   deviennent réalistes. S'il échoue, on n'aura perdu qu'un essai.

## 1. Ce que le jeu a déjà [vu]

| Source | Contenu | Utilisable pour une promo ? |
|---|---|---|
| Univers (`m.pac` UN00) | 117 scènes courtes dans l'arène, 4 au plus par match | Non, aucune parole |
| Create a Story (`RSC0-3.pac`) | 197 scènes dans la bibliothèque, acteurs au choix, texte libre | **Oui** |
| Road to WrestleMania (`Season0-6.pac`) | cinématiques de l'histoire du jeu | Non : écrites pour des catcheurs et une histoire précis [déduit] |
| Scènes ajoutées (2.0) | celles de WWE '13, 2K14 et 2K15, faites par le joueur depuis son disque | Plus tard ; l'utilisateur préfère celles de WWE '12 dans l'Univers |

Les scènes les plus utiles :

| Besoin | Scènes |
|---|---|
| Un catcheur seul au micro dans le ring | 4025 TAUNT, 4203 CHANGE OF HEART, 4021 LADDER |
| Une Diva au micro | 4027 DIVA |
| Interview | 4018 (un catcheur), 4019 (une équipe), avec un intervieweur |
| Équipe ou clan | 4026 TAG TAUNT (2), 4049 (3), 4043 et 4050 (4) |
| Face-à-face en coulisses | 4000 et 4010 NO FORGIVENESS, 4032 WARNING |
| Vol de ceinture | 4037 TITLE THEFT |
| GM | 4005 LISTENING, 4007 DISAGREE, 4200 CONTRACT SIGNING, 4201 (signature interrompue) |
| Après un match | 4156 HAND SHAKE, 4157 BITTER, 4150 NOT DONE, 4160 TITLE WIN |

Chaque page d'une scène peut aussi lancer un son : musique, chant, réaction du public ou phrase des commentateurs (par
exemple « Reaction: Betrayal », « Post Match: Savage Beating »).

## 2. Ce que fait Kaiko 2.3.0 [vu]

Source : `github.com/KaikoClanworth1/wwe-svr2011-pc`, v2.3.0, licence MIT, lu en ligne (`port/src/exhib_scenes.cpp`,
`exhib_story.cpp`, `port/docs/CUTSCENE_PORTING.md` §11 et 12).

- **EXHIBITION SCENES** (0 à 100, à 0 au départ) : avant le match, il lance une petite histoire d'une seule scène, fabriquée en
  mémoire, puis revient au match normal. Les 11 scènes d'avant-match ont été vues jusqu'au bout chez lui. Après un match, elles
  ont été vues en essai, pas encore tirées par le réglage.
- **Limites chez lui** : deux hommes seulement, pas de catcheurs créés, et les matchs de l'Univers sont écartés.
- **UNIVERSE SCENES** (0 à 100) : règle la fréquence des scènes propres à l'Univers.
- Aucune promo personnalisée ni aucun choix de chants trouvé dans ses notes et ses documents.
- Ses pièges, utiles pour nous : 12 phrases au plus par scène ; la dernière page attend un bouton ; quitter pendant la scène doit
  ramener au menu ; l'histoire écrase les réglages du match, qu'il faut garder puis remettre.

Si on reprend sa méthode : crédit dans `THIRD_PARTY.md`.

## 3. Comment le faire chez nous

- L'écran noir de nos essais de novembre est expliqué : le lecteur de ces scènes ne démarre que si une histoire est en train
  d'être jouée (`etude_story_designer_univers.md` §2).
- **Voie conseillée [déduit]** : celle de Kaiko, une vraie petite histoire d'une scène. Le texte des promos est rangé dans l'objet
  « histoire », vide dans l'Univers : forcer seulement le lecteur (notre ancienne idée) risque de donner une scène sans texte.
- Points d'entrée connus : lecteur d'histoires `sub_823E3220` (appelé par `sub_823E42E8`), choix de la suite `sub_8267EE48`,
  passage d'un moment à l'autre `sub_8275F990`, fabrication d'un moment `sub_8275D280`, histoire jouée à `*0x832317CC`. Les
  moments font 4056 octets, comme dans SvR 2011.
- **Le vrai risque** : l'Univers garde son match et sa carte en mémoire pendant la scène. Il faut vérifier que le match, son
  résultat et la sauvegarde ne changent pas.

Moments possibles :

| Moment | Avis |
|---|---|
| Avant un match joué | **Le premier à essayer** |
| Après un match joué | Ensuite ; le vainqueur est connu |
| Entre deux matchs, comme un segment à part | Plus long : il faut une place dans la carte du show |
| Match simulé | Pas de scène ; une news à la place |

Chaque promo ajoute un chargement, à mesurer au premier essai.

## 4. Propositions

Travail estimé à la louche, en séances ; un essai = un lancement du jeu par l'utilisateur.

### Proposition 1 : promos automatiques avant un match

L'Univers choisit parfois une promo avant un match : rivaux, champion contre prétendant, détenteur de la mallette. 6 à 8 scènes, avec
nos phrases en 5 langues. Une ligne PROMOS dans UNIVERSE OPTIONS (jamais, parfois, souvent), coupée au départ.

- Étape A, la preuve : une scène (4025) avant un match de l'Univers. 1 à 2 séances, 2 à 4 essais. Risque moyen.
- Étape B, le reste : 2 à 3 séances, 3 à 4 essais.

### Proposition 2 : promos personnalisées (plus long, après la 1)

Dans MATCH CARDS, le bouton LB ouvre déjà MATCH OPTIONS : on y ajoute une ligne PROMO. Le joueur choisit la scène, les catcheurs, écrit
ses phrases et choisit un chant.

- 3 à 5 séances, 5 à 8 essais. Risque moyen : il faut un écran pour écrire, et un fichier à côté de la sauvegarde.
- Ensuite, si l'utilisateur le souhaite : la promo change la relation entre les deux catcheurs et donne une news.

### Proposition 3 : choisir le chant d'un catcheur (à part, ne dépend pas des promos)

Dans CREATE AN ENTRANCE ou sur la fiche du Superstar : choisir un des 269 chants ou une des 35 réactions, joué pendant son entrée.

- Une première étude du son est nécessaire : on sait quels chants existent, pas encore comment en lancer un pendant une entrée.
- 2 à 3 séances, 2 à 3 essais. Risque faible à moyen.
- **À écouter** : la réaction « YES! » existe, mais rien ne dit que c'est le chant de Daniel Bryan. Sinon, un chant ajouté par le joueur
  depuis son propre fichier son serait un travail de plus.

### Ce que je déconseille pour la 2.2

- Des promos avec des voix : le jeu n'en a pas pour ces scènes.
- Les scènes de Road to WrestleMania.
- Un segment complet dans la carte du show, tant que la proposition 1 n'est pas validée.

## 5. À décider par l'utilisateur

1. Commencer par la preuve (proposition 1, étape A) : oui ou non ?
2. Les chants (proposition 3) : dans la 2.2 aussi, ou plus tard ?
