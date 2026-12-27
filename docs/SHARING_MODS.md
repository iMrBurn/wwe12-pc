# Sharing your mods

Players can share the mods they make (`.svrmod` files) on the community repository on GitHub:
**https://github.com/iMrBurn/wwe12-community-mods**. Other players then find them in the launcher's DISCOVERY tab.
Share only mods you made yourself.

## 1. Get the folder ready

1. Open the **WWE '12 Mod Maker** and go to **CHECK MODS**.
2. Click **Share a mod (.svrmod)...** and pick your mod.
3. The Mod Maker checks that it can be shared. It says so in red when it can't, for example:
   - a mod over 50 MB is too big for a repository.
   A mod made from a game disc (a port from another game) gets a warning: it holds game data.
   From 25 MB it warns you: GitHub's web page won't take the file, so it has to go in a release of the repository
   (ask its keepers).
4. Fill in the name, your author name, the version, a few tags and a short description.
5. Pick the thumbnail: one of the mod's pictures, or **Choose a picture...** for one of yours.
6. Click **Make the folder to upload**. The Mod Maker makes your mod's folder in `Documents\wwe12\shared_mods\`
   and opens `shared_mods`. The folder holds:
   - the mod;
   - `preview.jpg`, the thumbnail (256 px at most);
   - `index_entry.json`, the mod's card for the repository: name, author, size, SHA-256 checksum...

   `HOW_TO_SHARE.txt`, beside the folders, has these steps in short. The Mod Maker then asks whether to open the
   repository's upload page in your browser.

## 2. Send it

1. Sign in to GitHub. A free account is enough.
2. Open the upload page: https://github.com/iMrBurn/wwe12-community-mods/upload/main/mods
3. Drag your mod's folder onto the page. Its files go to `mods/<folder name>/`.
4. Choose **Create a new branch for this commit and start a pull request**. Paste the content of the folder's
   `index_entry.json` in the pull request's description.

## 3. Review

The repository's keepers look at the pull request. They check the mod and its card, then add the card to the
repository's `index.json`. Once it is merged, the mod shows in DISCOVERY for everyone.

The launcher only installs a mod whose file matches the card's size and SHA-256 checksum. If you change your mod
later, make the folder again: the card changes with it.
