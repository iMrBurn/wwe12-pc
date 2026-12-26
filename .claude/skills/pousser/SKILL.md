---
name: pousser
description: Pousser les commits du dépôt WWE '12 PC sur GitHub. À utiliser dans la session Main quand l'utilisateur dit « pousse » ou « go ».
---

# Pousser sur GitHub

Seule la session Main pousse, et seulement après le « pousse » de l'utilisateur dans cette session. Le dépôt est
public : ce qui est poussé ne se retire pas vraiment, d'où le passage par un clone propre.

1. `git fetch origin`, puis `git cherry origin/main HEAD` : les lignes `+` sont les commits à pousser.
2. Écarter les commits à garder en local : ceux que la mémoire de Main désigne, et les essais pas encore validés
   en jeu (les signaler à l'utilisateur).
3. Vérifier la différence des commits retenus : noms de fichiers (aucune extension de données de jeu, voir
   `CLAUDE.md`) et lignes ajoutées (`git diff ... | Select-String '^\+.*(https?://|DLC)'`). Un résultat se lit
   avant de continuer.
4. Cloner `https://github.com/iMrBurn/wwe12-pc.git` dans un dossier neuf du dossier temporaire de la session, y
   régler l'identité git du dépôt, `git fetch <dépôt local> main`, puis `git cherry-pick` du plus ancien au plus
   récent.
5. `git push origin HEAD:main` depuis ce clone. Si le mode automatique demande de répéter l'appel, le répéter à
   l'identique une fois ; s'il est refusé, s'arrêter et le dire.
6. Dire à l'utilisateur ce qui est parti (nombre, sujets, tête de `origin/main`) et ce qui reste en local.

Le texte rouge `NativeCommandError` de PowerShell après un push réussi est normal : lire la ligne `a..b HEAD -> main`.
