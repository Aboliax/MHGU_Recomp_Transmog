# MHGU Recomp Transmog

A Forge plugin for [MHGU Recomp](https://github.com/morerokk/MHGURecomp) (Monster Hunter Generations Ultimate on PC) that changes how your hunter looks, from the game's own menus. It ships no game files: your gear, its textures and the menu font are read from your own running game.

- **Transmog**: wear any set's look over your real gear, piece by piece. Search by monster, item or gear name, mix male and female or Blademaster and Gunner pieces, and give your weapon another look. A set can be previewed once the Smithy lists it, and worn once you own the piece.
- **Gear Painting**: pick parts of your armor and weapon with a pointer, put them into up to 10 zones, and give each zone its own color or pigment.
- **Pigments**: make up to 100 color cycles of your own, with up to 8 colors each, and set the strength, hold time and fade of every step.
- **Customization**: name, gender, face, skin, eyes, features, voice, hairstyle, clothing, and sliders for the body's shape.

Only looks change. Your gear's stats, skills and records stay as they are.

You open it at any Item Box, under **Change Appearance**, or you prefer to talk to someone, at **Shellmage** in the Hunters' Pub. It works online too, with limited testing done so far: other players who have this mod see your whole look, and everyone else sees your real gear.

## Pictures

**Shellmage**, the wizard in the Hunters' Pub, opens every page:

![A hunter talking to Shellmage, a wizard with a big hat, a staff and a cigar](images/shellmage.jpg)

**Transmog**, with male and female pieces mixed on one hunter. (The added sets in this list come from other mods. You see the sets your own game has.)

![Transmog page: a list of armor sets, the hunter wearing the look, and the pieces chosen](images/transmog.jpg)

**Gear Painting**, with a piece split into zones:

![Gear Painting page: a body armor piece in red and green, with the tools, zones and color field](images/painting.jpg)

Every zone has its own color. The Whiteout shader makes it the color you picked, and Invert swaps light and dark first:

![The same long sword with no color, red with Whiteout off, red with Whiteout, and red with Whiteout and Invert](images/whiteout.jpg)

(Invert swaps the white and black values of the pixels, so pieces that start off very dark can be heavily covered while maintaining the texture somewhat)

**Match color** changes only the pixels near a color you pick. On this Dreadking set the red became green, and the metal, leather and horns kept their own colors:

![A hunter in Dreadking armor with a long sword, its red parts recolored bright green](images/recolored.jpg)

**Glow** on the long sword from before:

![A long sword with a glowing red blade](images/glow.jpg)

**Pigments** that run through colors of your choice:

![Pigments page: a rainbow pigment with its eight colors](images/pigments.jpg)

**Customization**, here with a skin color of your own:

![Customization page: name, gender, face, skin, hair and more](images/customization.jpg)

**Body shape** has sliders and two presets, the game's own shape and one after Monster Hunter Online:

![A hunter from the front and the side, with the default shape and with the Online preset](images/body.jpg)

## What you need

- **MHGU Recomp on Windows.** Tested with version 0.22.2. Newer versions have not been tested yet.
- The game at version 1.4.0. The mod's own menus are in English. Set and gear names come from your game, and only the English game has been tested.

The plugin is made for the recomp and has not been tested on a Switch or an emulator.

## Install

Your *game folder* below is the one with `mhgurecomp.exe` in it. Close the game first.

### 1. The mod

1. Download the newest `MHGU-Transmog` zip from [Releases](https://github.com/Aboliax/MHGU_Recomp_Transmog/releases/latest) and unpack it into your game folder. It holds a `mods` and an `engine_modules` folder.
2. Check the result. You should end up with `mods\zone-painter\romfs\nativeNX\plugins\zonepaint.nro`, and Shellmage's files in `mods\zone-painter\romfs\nativeNX\npc\shellmage`.
3. If you have a `mods\load_order.txt`, add a line `zone-painter` to it. Only listed mods load when that file exists. If you don't have one, there is nothing to do.

### 2. The Whiteout shader (optional, recommended)

Without the shader, a color is multiplied into the armor's own picture, so red on blue armor turns almost black. The shader turns the painted zone gray first, so the color you pick is the color you get. It also does **Invert** and **Glow**.

1. The zip already put its files in place. You should have `engine_modules\whiteout\whiteout.dll`.
2. Open `engine_modules\enabled.txt` in Notepad. If it doesn't exist, make a new text file with that name in `engine_modules`.
3. Add these lines, one name per line, and save:

   ```
   whiteout
   padtype
   ```

4. Start the game.

To check it, open Gear Painting: **Whiteout** should read On or Off. If it is gray and reads **No shader**, the shader isn't loaded. Open `log.txt` in the game folder and look for `[whiteout]`:

| In `log.txt` | What it means |
|---|---|
| `[whiteout] 0.7 started` | It is running. |
| no `[whiteout]` line at all | The name is missing from `enabled.txt`, or the DLL is in the wrong folder. Check that Notepad didn't save the list as `enabled.txt.txt`. |
| `[whiteout] port ... has no shader functions I know, not started` | This version of the recomp isn't supported by the shader. |

**The mod works without the shader.** Whiteout, Invert and Glow are then switched off in the menus, and colors tint the armor instead. Zones keep their settings, so they look right again once the shader is there.

`padtype` is a second, separate module. It shows the buttons of the controller you are using (PlayStation, Xbox or Switch) and makes the painter run faster on detailed armor. Leave its line out if you don't want it.

Engine modules are native Windows code that runs with the game's rights, so only install ones you trust. The source of both is in this repo.

## Use

Go to an Item Box and pick **Change Appearance**. The list there opens **Transmog**, **Gear Painting**, **Pigments** and **Customization**. In the Hunters' Pub, Shellmage opens the same four pages: he stands near the stairs, by the Item Box. In town, L3 + R3 opens Gear Painting directly.

In Gear Painting:

| Control | Does |
|---|---|
| Left stick / mouse | Moves the pointer |
| Bottom button / click | Paints a part. On a part that is already in the zone, takes it off again |
| Right stick / right drag | Turns the piece |
| L2, R2 / wheel | Zoom |
| L1, R1 | Zone before, next zone |
| Left button | Undo |
| Top button | Next tool |
| L3 | Tap: copy the settings of all zones. Hold: paste them on another piece. On a keyboard Ctrl + C and Ctrl + V |

- **Island** paints a whole connected part, **Triangle** one triangle at a time.
- **Suggest zones** makes a first guess for the whole piece, by the colors of its textures and the shape of its parts. Set how many zones you want with **-** and **+**, then fix what it got wrong with Island and Triangle. Undo takes the whole guess back.
- **Copy** and **Paste** carry the settings of all zones over to another piece: colors, pigments, glow and the other switches. What is painted on the piece stays as it is. Undo takes a paste back.
- **Whiteout** gives a clean color, **Invert** does the same with light and dark swapped, and **Glow** adds light in the zone's color.
- **Match color** recolors only the pixels near a color you pick inside a zone, for example just the trim, and leaves the rest alone or gives it a second color. It needs the shader module.
- **Colors only** hides the textures so the zones stand out.

## Good to know

- The Item Box list's own rows (clothing, hairstyle, features, eye color) moved to the Customization page. **Change Armor Pigment** is left out, because a zone's color replaces it.
- Online play has had limited testing so far, with two players. Players who both have version 0.28 or newer see each other's transmog, painted zones, pigments, glow, matched colors, body shape, and the pigments on skin, hair and clothing. Two hunters can wear the same piece with different paint. It arrives a few seconds after you meet, and hunters may vanish for a moment while painted pieces load.
- Whatever the other player's game doesn't have, it leaves out and shows as the game would: real gear for a model it doesn't know, plain colors without the shader module, and the original hunter for players without the mod. With version 0.26 on one side, only the transmog is shared.
- If your look uses a piece from another mod, players who don't have that mod see your real piece instead.
- Shellmage's model and animation were made for this mod. His sunglasses are the game's own Shadow Shades, loaded from your game while you are in the Pub. If you don't want him there, delete the `npc` folder of the mod; everything else keeps working.
- Everything is kept in files of its own beside your save: `zonepaint.bin`, `pigments.bin`, `looks.bin`, `custom.bin` and `bodyshape.ini`. Name, gender, face and the other choices the game itself offers are written to your normal save.
- Version 0.28 saves `zonepaint.bin` in a newer format that older versions can't read. Keep a copy if you may want to go back.
- To uninstall, delete `mods\zone-painter` and the `whiteout` and `padtype` folders, and take their lines out of `load_order.txt` and `enabled.txt`.

## Build it yourself

| Folder | Makes | Needs |
|---|---|---|
| `src/painter` | `zonepaint.nro` | Linux or WSL, Python 3, Zig 0.16 (`ZIG=/path/to/zig sh build.sh`) |
| `src/whiteout` | `whiteout.dll` | clang for Windows (MSYS2 ucrt64), `sh build.sh` |
| `src/padtype` | `padtype.dll` | the same |

## Credits

- [MHGU Recomp](https://github.com/morerokk/MHGURecomp) by Rokk. `engine_module_api.h` is taken from it (MIT License, see `src/whiteout/LICENSE-MHGURecomp.txt`).
- [Forge](https://github.com/Fexty12573/forge) by Fexty, the plugin API this mod uses.
- Layered Gear by popzol gave the idea of layered looks for MHGU. No code of it is used here.

## License

MIT, see [LICENSE](LICENSE). Use it, change it and share it as you like.

This is a fan project. It is not connected with or endorsed by Capcom.
