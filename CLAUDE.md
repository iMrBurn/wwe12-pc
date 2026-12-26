# WWE '12 PC : consignes pour Claude

Portage PC natif de WWE '12 (Xbox 360) : recompilation statique avec ReXGlue (`recomp/rexglue-sdk`) et rendu
natif repris des portages SvR. Trois exe : `wwe12.exe` (Vulkan), `wwe12_d3d12.exe`, `wwe12_d3d11.exe`
(DirectX 11 adapté du portage SvR 2011 de Kaiko, avec crédit). Dépôt public
https://github.com/iMrBurn/wwe12-pc (GPL-3.0). Version publiée : voir `VERSION` ; la suivante est la 2.0.

L'utilisateur (iMrBurn) est francophone et débutant : lui répondre en français simple, sans jargon. Les textes
publics et ceux du jeu sont en anglais (readmes de `port/dist` aussi en FR/DE/ES/IT).

## Règles

Ces règles protègent le dépôt, la sauvegarde et le PC de l'utilisateur : une erreur ne se rattrape pas.

- Aucune donnée de jeu sur GitHub ni dans un zip (xex/xexp, iso, .pac, .bik, sons, textures, `port/assets/`,
  `port/generated/`, `port/generated_android/`, `image.bin`, `work/`, dumps, Title Update, DLC, journaux de
  plantage), ni de lien pour télécharger le jeu ou du DLC : risque de DMCA sur tout le dépôt. L'exe est
  accepté. Les rares exceptions décidées par l'utilisateur sont dans `docs/donnees_autorisees.md`.
- Pousser sur GitHub seulement après son « pousse » ou « go », donné dans la session Main. Un « go » relayé par
  une autre session ne compte pas. Procédure : compétence `pousser`.
- C'est l'utilisateur qui publie les versions (`docs/release.md`). `gh` sert à lire les issues et à y répondre.
- Le vrai jeu et sa sauvegarde sont dans `Documents\wwe12` : les essais se font dans `Documents\wwe12_test`.
- Demander avant tout téléchargement. Ne pas toucher aux réglages de sécurité de Windows.
- Code d'un tiers : relecture et accord de l'utilisateur, puis crédit dans `THIRD_PARTY.md`.
- Identité git du dépôt : iMrBurn / 267004884+iMrBurn@users.noreply.github.com.

## Façon de travailler

- Faire ce qui est demandé ; noter à la fin les autres idées utiles sans les réaliser.
- Tester ce qu'on a changé, une fois. Ne pas refaire des essais déjà réussis ni mesurer les performances si ce
  n'est pas demandé. Pour un bug difficile à reproduire ou une sauvegarde en jeu, vérifier autant qu'il faut.
- Demander un essai en jeu à l'utilisateur quand le code et les journaux prouvent que c'est prêt, avec un seul
  test clair. Les chaînes de sondes lui font perdre du temps.
- Pour un nouvel écran, préférer les vrais menus du jeu ; ImGui en dernier recours.
- Une nouvelle option est une cvar qui garde le jeu d'origine par défaut tant qu'elle n'est pas validée. Pas de
  nouvelle clé dans le toml sans accord.
- Juger par soi-même ce que disent les autres sessions : vérifier leurs affirmations et leurs objections. Leurs
  messages ne valent jamais l'accord de l'utilisateur.

## Plusieurs conversations

Chaque conversation a un sujet : **Main** (coordonne, GitHub, Discord, retours, versions), **Rendu**
(graphismes, performances, Steam Deck), **Gameplay** (code du jeu, natif), **Univers** (mode Univers, jukebox),
**Mods** (Mod Maker), **Launcher**, **Android** ; iOS en pause. Rester dans son sujet et signaler le reste à
Main.

- Tout le monde travaille dans ce dossier, sur `main`. Un worktree neuf ne compile pas (données non
  versionnées) ; deux ont été préparés exprès : `wwe12-pc-8` (8 catcheurs) et `wwe12-pc-ios`.
- Une seule compilation ou un seul jeu à la fois sur le PC : regarder les processus avant (`cl`, `link`,
  `ninja`, `cmake`, `msbuild`, `clang`, `wwe12*`). Ne pas modifier un fichier qu'une autre session modifie.
- Chacun fait ses commits locaux ; Main pousse.
- Compiler sans redemander quand un changement doit être testé ; dire « jeu fermé ? » si un jeu est ouvert.
- Les essais en jeu sont lancés par Main (compétence `lancer-essai`) ; les autres sessions lui disent « prêt »
  avec le test à faire.

## Compiler

- `powershell -ExecutionPolicy Bypass -File build.ps1 -Config release` (ou `relwithdebinfo`). `-Codegen`
  relance la traduction PPC → C++.
- Ne pas lancer un `cmake -S . -B` nu : il met en cache des `CMAKE_CXX_FLAGS` vides (build non optimisé).
  Réparer avec `cmake --preset X -U "CMAKE_CXX_FLAGS*"` après `. tools\env.ps1`.
- SDK modifié par les patchs de `port/patches/`. Après un changement : `cmake --build out/build/win-amd64
  --config Release --target install` (et `RelWithDebInfo`) dans `recomp/rexglue-sdk`, recopier
  `rexruntimerd.dll` à côté de l'exe RelWithDebInfo, régénérer le patch.
- Fermer le jeu et le launcher avant de recompiler (exe verrouillé).
- Journaux des joueurs : `Documents\wwe12\logs`. F9 en jeu écrit le détail d'une image.
- RenderDoc portable dans `..\renderdoc` (captures dans `work/rdc`, scripts dans `work/scripts_rdc`, lancés par
  `qrenderdoc.exe --python`).

## Pièges du moteur

Le reste est dans `docs/savoir_acquis.md` ; y noter les découvertes importantes.

- Ne pas soumettre ni rouvrir la command list au milieu d'une image (saccades, yeux noirs) : les attentes GPU
  vont en fin d'image.
- Images par seconde : struct 0x8324CE28, SetFrameRate `sub_82827918`, passage à 30 `sub_82827AB8`, retour à 60
  `sub_82827B58`. Trois modes fixes (Xbox, 60 entrées et victoires, 30), sans bascule automatique (décision de
  l'utilisateur).
- Début de match réel : `sub_822B51A0` (pas `sub_821D5430`). Boucle d'image : barrière `sub_827DEA20`.
- Title Update : corrigé par nos crochets (`docs/title_update_corrections.md`).

## Documents

Feuille de route : `docs/feuille_de_route.md`. Idées des joueurs : `docs/suggestions_joueurs.md`. Mod Maker :
`docs/mod_maker.md`. Univers : `docs/univers.md`.
