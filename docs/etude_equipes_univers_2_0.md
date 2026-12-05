# Étude : les équipes de l'Univers ne font que diminuer (2.0)

Session Univers, 2026-11-29. Retour d'iMrBurn : « beaucoup d'équipes se séparent mais il n'y en a pas de nouvelles qui
se forment ». Lu dans le code traduit du jeu ; rien n'est codé.

## Comment le jeu garde les équipes

- La **table des équipes est globale** (fonctions 0x82A3xxxx, comme les fiches des catcheurs), hors du bloc Univers.
  C'est aussi elle qu'utilise EDIT TEAM.
  - `sub_82A3CF90(id, 512, 512)` : l'équipe d'un catcheur (0 = aucune).
  - `sub_82A3CE48(id, 512, 512)` : son numéro d'équipe (-1 = aucune).
  - `sub_82A3CA40(n)` : la fiche de l'équipe n (u16 nombre de membres à +0, puis jusqu'à 5 membres u16 à +2).
  - `sub_82A3D8E8` / `sub_82A3DAD8` : retirer un membre et tasser la fiche.
  - `sub_82A3C8D0(n)` : supprimer l'équipe.
- Les histoires ont 8 effets (`sub_826E8CC0`, après chaque acte joué) : relation −1 / +1, gentil / méchant (deux
  sortes), puis :
  - **effet 6 = former une équipe** (`sub_826E7AD0(vue, a, b)`). Si aucun des deux n'a d'équipe, une nouvelle est
    créée (`sub_826CECE0(vue, a, 0, b, 0)`). Si l'un en a une, l'autre la rejoint (`sub_826CC968`). Si les deux en
    ont une, rien ne se passe.
  - **effet 7 = casser une équipe** (`sub_826E7B88(vue, a, b)`) : b quitte l'équipe de a ; à 1 membre ou moins,
    l'équipe est supprimée.
- **Rien d'autre ne forme d'équipe** : seules les histoires qui ont l'effet 6 le font. Celles qui séparent (effet 7)
  sont visiblement plus nombreuses. Le stock d'équipes ne peut donc que baisser au fil des mois. C'est le jeu d'origine,
  pas notre code.
- Notre code : la « trahison » de l'Univers imprévisible (après un match par équipes perdu, 10 / 20 / 35 % selon le
  niveau) ne fait que passer les deux partenaires en rivaux (relation −5) avec la news New Rivalry. **Elle ne supprime
  pas l'équipe.** Pourtant elle compte sans doute dans ce que voit iMrBurn : une équipe dont les membres sont rivaux
  ne fait plus équipe sur les cartes. Avec l'Univers imprévisible à BEAUCOUP (son réglage, chaos = 2), les histoires
  démarrent aussi plus souvent (2e essai par jour), donc plus de séparations.
- À vérifier : le Draft (changement de marque) casse-t-il les équipes dont un membre change de show ? Rien vu dans le
  code lu ; un journal le dira (palier 1).

## Ce que je propose

**Palier 1 — journal (petit, sans réglage).**

- Crochets de journal sur `sub_826E7AD0` (formée), `sub_826E7B88` (cassée) et `sub_82A3C8D0` (supprimée), avec
  l'appelant. On saura qui casse les équipes chez iMrBurn : histoire, Draft, autre.
- Au passage, un compte des équipes par marque, une fois par semaine.

**Palier 2 — nouvelles équipes (moyen, environ 3 h).**

Une fois par semaine (au passage de semaine, comme nos news), pour RAW et SmackDown : si la marque a moins de
**N équipes** (membres tous de la marque), le jeu en forme une avec `sub_826E7AD0` (sa propre fonction, donc ses
propres fiches).

- Le duo est choisi parmi les catcheurs de la marque, du même genre, sans équipe, pas blessés, pas champions en
  solo :
  - d'abord deux **alliés** (relation +2 ou plus, fiche de relations +0..+16) ;
  - sinon deux catcheurs au hasard de la même moitié de carte (rangs proches).
- La news du jeu pour une équipe formée est à chercher (messages « formation d'équipe » vers 27400+). Sinon, une de nos
  news : « NOUVELLE ÉQUIPE : A & B ».
- Une ligne `team <a> <b> <jour>` dans `universe_stats.txt`, pour l'historique.
- Option : quand une équipe est cassée (effet 7 ou trahison), chance qu'un des deux forme vite une nouvelle équipe avec
  un allié (renouvellement).

Réglage (nouvelle clé, à valider par iMrBurn) :

- **`wwe12_universe_min_teams`** : 0 = jeu d'origine, sinon 1 à 6 équipes minimum par marque.
- Valeur par défaut à décider : 0, ou 3 si iMrBurn veut que ça marche sans rien régler.
- Il irait dans UNIVERSE OPTIONS > SUPERSTARS ET ROYAL RUMBLE, qui passerait à 3 lignes (la mise en page du jeu tient).

**Palier 3 — trahisons plus douces (petit, si iMrBurn veut).** La trahison de l'Univers imprévisible pourrait
vraiment casser l'équipe (`sub_826E7B88`), puisqu'elle a fait des rivaux, et laisser le palier 2 en refaire une.
Sinon, baisser sa chance.

## Risques

- Former une équipe avec la fonction du jeu : faible. C'est le chemin des histoires, déjà utilisé par le jeu.
- À vérifier au test :
  - l'équipe apparaît dans EDIT TEAM ;
  - elle est utilisée sur les cartes (matchs par équipes, classement des titres par équipes) ;
  - la sauvegarde la garde.
- La table est globale : une équipe formée dans l'Univers existe aussi dans les autres modes. C'est déjà le cas des
  équipes faites par les histoires du jeu.

## Fait (2026-11-29, compilé seul, pas encore testé en jeu)

- Décision d'iMrBurn : « au minimum 4-5 équipes », puis « restons sur la valeur par défaut du jeu pour pas tout casser ».
  Clé `wwe12_universe_min_teams` = **0 par défaut** (jeu d'origine), 1 à 6 dans UNIVERSE OPTIONS > SUPERSTARS ET ROYAL
  RUMBLE (3e ligne, « MINIMUM TAG TEAMS » / « ÉQUIPES MINIMUM »).
- Paliers 1 et 2 codés (`TeamsWeekly`, appelée par `UltimateDaily` une fois par semaine). Journal :
  - `[univers] teams: RAW has N team(s)` chaque semaine ;
  - `new team a & b (allies / at random)` ;
  - `a story forms / breaks a team`, `team n deleted (from ...)`.
- Seuls les hommes forment les nouvelles équipes ; une équipe par marque et par semaine. Une ligne `team a b jour` est
  écrite dans `universe_stats.txt`. Pas de news pour l'instant.
- À tester avec le réglage à 4 :
  - une nouvelle équipe chaque semaine tant qu'une marque en a moins de 4 ;
  - l'équipe apparaît dans EDIT TEAM et sur les cartes ;
  - la sauvegarde la garde.
