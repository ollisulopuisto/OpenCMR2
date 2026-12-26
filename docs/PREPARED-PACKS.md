# Prepared packs on an iPad or Android phone

The 3D trees, the animated crowds and the better textures come from packs that Python tools make from your own game
([SCENERY-PACK.md](SCENERY-PACK.md)). A phone or tablet cannot run those tools, so a computer writes the packs into one
folder, `Packs`, and you copy that. It is made from your own copy of the game: keep it private.

## On the computer

```sh
opencmr2 --data /path/to/cmr2 --asset-upgrades --export-packs ~/Desktop
```

This prepares the packs as usual (nothing is made twice), writes `~/Desktop/Packs` and exits without starting the game.
Export with the options you play with: those that need a pack (tree wind, 3D hedges, smooth outlines...) go along.
An existing `Packs` folder is never replaced; move or delete it first.

- `--export-packs-size light` (default): tree pictures at most 512 pixels. About 940 MB, 3,400 files.
- `--export-packs-size full`: as on the computer. About 1.7 GB.
- Leave a kind out by not asking for it, for example `--textures uprez --export-packs DIR` for the textures alone (330 MB).

Road packs (`--roads curved`, `finland1`) and replacement cars are not exported.

## iPad and iPhone

1. Connect the device to the Mac. In Finder choose the device, then **Files**.
2. Drag `Packs` onto **OpenCMR2**, so that it lies beside `Data`, not inside it. Delete an older `Packs` there first.
3. Close OpenCMR2 if it is open, and start it again.

## Android

1. Copy `Packs` to the phone, for example to Download.
2. OpenCMR2 > **Effects** > **Import scenery pack**, and choose `Packs` or the folder it is in.
3. The app makes a copy of its own; the one in Download can be deleted then. **Remove pack** deletes the app's copy.

## Turning it off

**Options > Graphics > Screen > Prepared Packs** (only there when a folder was found). It counts from the next stage on
and is remembered (`video.prepared_packs`, `--prepared-packs 0|1`). Without the folder, or with it turned off, the game is
as it was. To compare frame rates, turn on the OSD in the advanced graphics options and drive the same stage both ways.

An option saved in `opencmr2.ini` or given on the command line comes before the one in the folder. On a computer the folder
is used only when named: `--packs-dir PATH/Packs`.

## Memory

What the packs add at most per stage, in MB, with the high texture setting: every tree, crowd and texture of the stage's own
archives, counted twice because the game keeps one copy itself and one for the graphics chip. Pictures are loaded when first
seen, so most stages need less. Computed from the packs of 24 December 2026, not measured on a device.

| Country | light | full |
| --- | --- | --- |
| UK | 340 | 770 |
| Kenya | 310 | 710 |
| Finland | 280 | 440 |
| France | 220 | 310 |
| Australia | 180 | 370 |
| Italy | 180 | 340 |
| Greece | 170 | 380 |
| Sweden | 120 | 230 |
| Japan | 110 | 230 |

The shapes of the trees are small beside that, a few MB. A device closes a game that takes too much memory; if that happens, use
`light`, or the textures alone.

## The list, packs.tsv

UTF-8 lines with tabs, `\n` at the end, written by `--export-packs`:

```
OPENCMR2-PACKS-1
option  video.tree_wind  1
file    <bytes>  <SHA-256>  scenery/manifest.tsv
sha256  <SHA-256 of everything above this line>
```

`scenery/` and `textures/` are the packs themselves. At every start the game (src/platform/prepared_packs.cpp) refuses the
whole folder, says why, and goes on with the original scenery when

- the first line names another version, or the last line does not fit the rest;
- a path is not below `scenery/` or `textures/`, contains `..`, a drive or a backslash, or leads through a link;
- a file is missing or has another size, or one of the packs' own `.tsv` lists has other contents;
- an option is not one of those that need a pack, or not 0 or 1.

The contents of pictures and shapes are not compared at every start, only their size; the Android import compares them once.
The better textures are also checked against the game's own table when they are loaded. After an update of the game with other
textures those that no longer fit stay original: export again.
