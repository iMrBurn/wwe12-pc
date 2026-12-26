---
name: lancer-essai
description: Lancer un essai en jeu de WWE '12 PC pour l'utilisateur (session Main), lire le journal et transmettre le résultat. À utiliser quand une session annonce « prêt » ou que l'utilisateur demande de lancer le jeu.
---

# Lancer un essai

Ne pas lancer si l'utilisateur est parti ou a demandé d'attendre.

1. Vérifier qu'aucune compilation ni aucun jeu ne tourne (`cl`, `link`, `ninja`, `cmake`, `msbuild`, `clang`,
   `wwe12*`). N'arrêter que les programmes qu'on a soi-même lancés.
2. Lancer le `.bat` de `tools/dev/` indiqué par la session, avec `Start-Process`. Pour deux essais dans un même
   jeu, lancer `wwe12.exe` directement avec les options des deux `.bat` et un journal commun (un `.bat` peut
   aussi copier un fichier d'essai : le faire). Les séparer si une session le demande.
3. Données : `Documents\wwe12_test` (a une sauvegarde). Ne pas toucher à `Documents\wwe12`.
4. Lire tout de suite dans le journal que l'option est bien active (fichier servi, paquet écrit). Un paquet
   `WWE12PCMODS` « kept as it was » veut dire qu'un mod retiré est encore dedans : rien de neuf n'y entre.
5. Dire à l'utilisateur quoi faire et ce qu'il doit voir, en quelques lignes, sans jargon.
6. À son « fini » : lire le journal, puis transmettre à la session concernée ce qu'il a vu et les lignes utiles.
   En cas de plantage sans ligne d'erreur, regarder le journal d'événements Windows (Application, id 1000).
