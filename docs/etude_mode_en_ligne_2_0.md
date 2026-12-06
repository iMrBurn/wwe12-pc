# Étude : faire revivre le mode EN LIGNE original de WWE '12 (2.0)

Session Gameplay, 2026-12-06. Lecture seule : aucun code, aucun lancement. Sources : le code recompilé
(`port/generated/default/wwe12_recomp.*.cpp`), le runtime ReXGlue (`recomp/rexglue-sdk/src/kernel/xam/`),
`string.pac` (lu en mémoire), pages web publiques, le plan de Kaiko (`docs/ONLINE_PLAN.md` de
github.com/KaikoClanworth1/wwe-svr2011-pc).

## En bref

- Tout le code en ligne de THQ est encore dans le jeu (sessions Xbox LIVE, matchmaking, classements, voix).
- Il ne peut pas marcher aujourd'hui : notre runtime ouvre de vrais sockets Windows, mais la couche réseau
  Xbox (XNet), la connexion LIVE et les sessions sont des faux (« tout réussit, rien n'est trouvé »).
- Personne n'a relancé le jeu en ligne de WWE '12 / '13 / 2K14, ni sur PS3 ni sur 360 (rien trouvé).
- Le chemin le plus court est celui de Kaiko pour SvR 2011, repris du fork « netplay » de Xenia : chaque PC
  joue le rôle d'une Xbox, les sessions LIVE sont traitées sur place, les jeux se parlent directement en UDP.
  Kaiko a déjà fait jouer deux copies de SvR 2011 sur un même PC avec ça.

## 1. Ce que le jeu fait en ligne

Chaque fonction système a un petit relais `sub_X` vers `__imp__X`.

- **Sockets** : socket (6 appelants), bind, connect, listen, accept, send, recv, select, setsockopt,
  closesocket. Un seul `sendto` (appelé par sub_82B76258, qui traduit d'abord l'adresse Xbox avec
  XNetXnAddrToInAddr) et un seul `recvfrom` (sub_82B74CF8) : c'est le canal UDP du jeu en ligne.
- **XNet** (réseau sécurisé Xbox) : XNetStartup, XNetCreateKey, XNetConnect, XNetGetTitleXnAddr,
  XNetXnAddrToInAddr / InAddrToXnAddr, XNetQosLookup / Listen / Release (mesure du ping entre joueurs),
  XNetGetEthernetLinkStatus.
- **Sessions LIVE** (messages XGI 0x000B00xx) : créer, supprimer, rejoindre, quitter, démarrer, finir,
  modifier, arbitrage (matchs classés), recherche, migration d'hôte. Code autour de 0x82B7A000-0x82B89000.
- **Classements** : XUserReadStats, WriteStats, enumérateur de stats (sub_82B8A2A8).
- **Compte** : XamUserGetSigninState (~25 appels), CheckPrivilege, MembershipTier, écrans LIVE
  (connexion, amis, invitations, marché), voix (XamVoiceCreate / SubmitPacket).
- Pas de XStorage : le partage de créations (Community Creations) passe sans doute par les serveurs THQ
  via d'autres messages ; non trouvé, à étudier à part.
- Couche réseau du jeu : 0x82B47000-0x82BD0000 (le Title Update 2 y change ~40 fonctions, à reprendre).
- Textes du jeu : « Xbox LIVE », « ONLINE AXXESS », « SESSIONS », « [ HOST ] », « LEADERBOARD RANKING »,
  « CUSTOM SEARCH MENU », en français « MATCHMAKING SELON CLASSEMENT », « MATCHMAKING D'AMIS »,
  « LISTE DES SESSIONS », « INVITER DES AMIS ». Aucun mode « System Link » (LAN) vu : WWE '12 ne connaît
  que LIVE, donc il faut faire croire au jeu qu'il est sur LIVE.
- Le pass « Online Axxess » de THQ (code à usage unique) bloquait le jeu en ligne : à contourner aussi
  (non localisé).

### Ce que ReXGlue fait déjà (`xam_net.cpp`, `apps/xgi_app.cpp`)

- Sockets : vrais sockets Winsock ; les sockets VDP (données + voix Xbox) deviennent de l'UDP simple. **OK.**
- XNetGetTitleXnAddr : renvoie une fausse adresse locale. XNetXnAddrToInAddr / InAddrToXnAddr :
  **échouent** → le seul `sendto` du jeu s'arrête avant d'envoyer. EthernetLinkStatus = 0 (« pas de câble »).
- XNetCreateKey, XNetConnect, QosLookup… : souches qui ne posent même pas de résultat.
- Connexion : profil « connecté en local, pas à LIVE » ; CheckPrivilege refuse tout (voulu : « que les jeux
  n'essaient rien »).
- Sessions : créer / rejoindre / démarrer / stats « réussissent » sans rien faire, la recherche ne trouve
  rien ; XSessionLeave n'est pas géré (erreur).
- Voix : refusée. Rien de réseau dans `port/src` ni dans nos patchs du SDK.

## 2. Le protocole

- Les sessions sont du modèle Xbox classique : un hôte crée une session LIVE, les autres la trouvent par
  la recherche (ou une invitation), le service LIVE leur donne l'adresse Xbox (XNADDR) et la clé de la
  session ; ensuite **les consoles se parlent directement en UDP** (port 1000 VDP), LIVE ne sert plus.
  Donc un match ne passe pas par un serveur THQ : c'est du pair-à-pair.
- Ce qui passe pendant un match : **non déterminé**. Les appelants du `sendto` passent par des tables de
  fonctions, et les chaînes de debug sont dans le xex compressé. Pour savoir si c'est du « lockstep »
  (on n'envoie que les manettes, chaque jeu calcule tout) ou de l'envoi d'état, il faut une sonde sur
  sub_82B76258 pendant un vrai match en ligne (taille, rythme, contenu des paquets). Indice : les jeux de
  combat de Yuke's de cette époque sont réputés lents en ligne (« lag », délai des commandes sur un match
  sur deux dans les tests de 2011), typique d'un lockstep avec délai.
- Latence tolérée : inconnue. Le System Link des Xbox coupe après ~30 s sans réponse (wiki Xenia) ; la
  QoS (XNetQos*) mesure le ping avant de rejoindre.

## 3. Ce que font les autres (revivals)

- **PS3 (PSONE, depuis 2021)** : de faux serveurs Sony, les joueurs mettent un DNS perso dans la console.
  Jeux relancés : MotorStorm, Warhawk, Killzone 2… **aucun WWE** trouvé. RPCN (émulateur RPCS3) émule le
  matchmaking PS3 : pas de fiche WWE trouvée.
- **Xbox 360** : pas de serveur « Stealth » fiable. Insignia ne couvre que la première Xbox.
- **Xenia Canary netplay (fork d'AdrianCassar)** : le modèle le plus proche de nous. Mode LIVE : les
  sessions sont créées / cherchées sur « Xenia Web Services », un petit serveur web que chacun peut
  héberger (adresse réglable) ; mode System Link : diffusion sur le réseau local, donc VPN (Radmin,
  Hamachi) sur internet. UPnP pour héberger.
- **Kaiko, SvR 2011 PC** (`docs/ONLINE_PLAN.md`, brouillon du 2026-09-30) :
  - Player Match en pair-à-pair, **testé sur un PC** (deux copies, match synchronisé) : chaque jeu reçoit
    une adresse Xbox tirée de son IP (UDP 36000), les pairs paraissent en 10.64.x.y, les messages de
    session XGI sont traités sur place, découverte par diffusion locale + liste de pairs. Code repris du
    fork Xenia (licence BSD-3), sans la couche de sécurité XNet, voix coupée.
  - Internet : STUN (serveurs Google) pour l'adresse publique, tous les ports du jeu dans un seul port UDP ;
    sinon un relais HTTPS (trames « SVRR », 400 paquets/s max), avec des essais de liaison directe toutes
    les 2 s.
  - Community Creations : un serveur Python qui imite GameSpy (fonctionne chez lui).
  - Manque : UPnP, classements, quitter une session, modération.

## 4. Deux pistes

### A. Pair-à-pair direct, sans serveur à nous

1. Combler la couche XNet du runtime (adresse Xbox ↔ IP, connexion, QoS qui répond « bon ping »),
   l'état « connecté à LIVE », les privilèges en ligne, et le pass Online Axxess.
2. Sessions traitées sur place : créer = s'annoncer ; chercher = lister les pairs connus (diffusion
   locale, ou un fichier / une case « IP de l'ami » dans le launcher) ; rejoindre = donner leur adresse.
3. Jouer d'abord sur un réseau local ou un VPN gratuit (Radmin VPN), puis sur internet avec STUN +
   perçage NAT (sans relais, ~10-20 % des connexions échoueront : NAT stricts).

- Coût : 0 €. Pas de modération (on joue avec des amis dont on a l'adresse).
- Durée estimée : 2-4 semaines pour LAN/VPN (en reprenant le code BSD-3 du fork Xenia, comme Kaiko),
  +1-2 semaines pour STUN. Une partie peut être partagée avec Kaiko (même famille de jeux, même runtime).

### B. Serveur de remplacement (salon + relais)

- Tout A, plus un petit serveur : comptes / pseudos, liste des sessions (recherche, matchmaking,
  invitations), relais pour les NAT stricts, classements, et plus tard le partage de créations.
- Base possible : Xenia Web Services (libre, à héberger) ou le serveur de Kaiko.
- Coût : un petit VPS, **~4-10 €/mois** (Hetzner CX23 ~4 €, 20 To de trafic en Europe) ; plus si
  beaucoup de matchs passent par le relais.
- Charge : qui le paie et le garde en marche, sauvegardes, pseudos insultants, triche, bannissements,
  règles de confidentialité (adresses IP). C'est un travail continu, pas un « une fois pour toutes ».
- Durée estimée : A + 3-6 semaines.

## 5. Risques

- **Déterminisme** : si le jeu est en lockstep, les deux PC doivent calculer exactement la même chose.
  Nos réglages qui changent le déroulé doivent être identiques des deux côtés, sinon les matchs se
  désynchronisent : 60 fps en entrées / mode 30 fps, chargement turbo, prises ajoutées (Mod Maker),
  catcheurs ajoutés, Tornado, I Quit, Special Referee, Match Creator sans restrictions, corrections du
  Title Update (voie B), code natif (skinning, VMX : mêmes octets, vérifié, donc a priori sans risque).
  Il faudra une « empreinte » (version + réglages + mods) comparée avant chaque match, et refuser sinon.
- Les modes ajoutés (I Quit, SREF, Tornado) n'existent pas dans le code en ligne de THQ : à cacher en ligne
  au début.
- **Triche** : en pair-à-pair, rien n'empêche un joueur de modifier son jeu ; classements peu fiables.
- **Rythme** : notre boucle est réglée sur 60 images/s ; un PC lent qui ralentit ralentira l'autre
  (lockstep) ou se décalera (état).
- Le `sendto` du jeu passe par des tables de fonctions : la sonde du protocole demandera du temps.
- Le partage de créations, les DLC et l'Online Axxess demandent chacun leur propre étude.
- Données du jeu : rien de tout ça n'en met sur GitHub (code seulement).

## 6. Premier petit test sans risque

Une **sonde, journal seulement** (option de dev, coupée par défaut), en une seule partie solo :

1. Choisir le menu ONLINE et noter, dans le journal, chaque appel réseau / LIVE / XGI avec son résultat
   (le runtime en logue déjà une partie) : jusqu'où le jeu va, où il s'arrête (connexion LIVE ? Online
   Axxess ? recherche vide ?).
2. Aucun paquet envoyé, aucun serveur, aucun deuxième PC.

Ensuite seulement : deux copies sur un même PC (comme Kaiko), sessions traitées sur place, pour voir la
création / recherche / entrée dans un match, puis sonder les paquets du match (lockstep ou état).

Recommandation : **piste A d'abord**, en coordination avec Kaiko (même runtime, même code Xenia), et
décider de B seulement si le A marche entre deux PC.
