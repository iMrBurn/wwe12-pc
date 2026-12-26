# Préparer une version

L'utilisateur publie lui-même la version sur le site de GitHub.

1. Changer `VERSION`, compiler en release, puis `tools/package.ps1` → `dist/WWE12-PC-v<ver>.zip`.
2. Écrire `dist/RELEASE_NOTES_v<ver>.md` (anglais). Coller à la fin le contenu de `dist/SHA256-v<ver>.txt`
   (empreintes du zip et des exe).
3. Garder `dist/symbols-v<ver>/` (`wwe12.map` + `wwe12.exe`) : il sert à traduire les `hang_trace` /
   `crash_trace` des joueurs. La 0.7.0 n'a pas sa carte.
4. À exclure du zip : `dxcompiler.dll`, `dxil.dll`, `wwe12_prelink.exe`, `fxc`, `d3dcompiler`. Aucune DLL
   Microsoft (les shaders sont prélinkés).
5. Le tag GitHub est `v<VERSION>` : le launcher s'en sert pour la mise à jour automatique, qui garde
   `wwe12.toml`, `game/` et `mods/` (vérifiée par l'utilisateur, 0.5.0 → 0.5.1).

Les exe ne sont pas signés : Windows Defender les a signalés à tort en 0.6.0. Un faux positif se soumet à
Microsoft par l'utilisateur ; la signature de code reste à envisager.
