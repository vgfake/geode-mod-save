# Autosave Sync (v0.1, not yet tested in game)

## Build it (free, on GitHub)
1. Make a GitHub account and a new repository.
2. Upload everything in this folder, keeping the folders. Check that
   `.github/workflows/build.yml` is there (it is a hidden folder; if it is missing,
   use Add file > Create new file, type that path and paste the contents).
3. Open the Actions tab and wait for the build to finish.
4. Download the `autosave-sync` artifact and unzip it to get the `.geode` file.

## Install
- PC: put the `.geode` file in `Geometry Dash/geode/mods`.
- iPhone: import the `.geode` file through the Geode launcher.
Log into the same GD account on both.

## First test
Before installing, press Save in Settings > Account on your main device,
and copy CCGameManager.dat and CCLocalLevels.dat somewhere safe.
Then check that progress and your created levels survive a round trip.

## Restore a backup
Backups are in the mod's save folder under `backups` (1 is newest).
Close the game and copy both files back into the GD save folder.
