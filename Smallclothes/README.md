# Smallclothes

Everyday underwear for the people of Skyrim, collected from several mods and made to work together: plain bras and briefs, tank tops and shorts, linen, some lace, and boxers for men.

With all the mods below you get 100 women's sets, 39 men's boxers and 108 single pieces to mix yourself.

- When you take someone's clothes, they have underwear on. Women get women's sets, men get boxers, and one person in ten goes without.
- Everyone has a set of their own, picked from the whole collection. It stays the same through reloads and inventory resets, and every new game shuffles who wears what.
- Underwear stays on under clothes and armor, and is hidden there so it doesn't poke through. This works for you, followers and everyone else.
- Every item has its own inventory picture, in its own color. A set's picture shows the top and the bottom.
- The women's pieces fit the CBBE 3BA body and follow body changes from OBody or RaceMenu.
- Settings: Mod Configuration > Smallclothes. You can switch the hiding off, or keep underwear visible with a certain outfit. F2 opens the settings from the game; you can change the key.

## Why you build it yourself

The models and textures belong to the people who made them, so they can't be shared here. Instead you download their mods from Nexus, and a script turns your downloads into one mod. It takes a few minutes and doesn't change your downloads or your installed mods.

**The mod it makes is for your own game. Please don't upload it**, because it contains other people's work.

## What you need

- Skyrim Special Edition **1.7.104**. The two SKSE plugins only load on this version.
- [SKSE64](https://skse.silverlock.org/), Address Library, SkyUI and PapyrusUtil.
- [CBBE](https://www.nexusmods.com/skyrimspecialedition/mods/198), [CBBE 3BA](https://www.nexusmods.com/skyrimspecialedition/mods/30174) and [BodySlide](https://www.nexusmods.com/skyrimspecialedition/mods/201), installed.
- Windows and [Python](https://www.python.org/downloads/) 3.10 or newer, with numpy: `python -m pip install numpy`

## Step 1: get the pieces

Download these from Nexus. Keep the file names as they are, because the script finds them by the Nexus number in the name.

| Pieces | Mod | Files to download | Install it too? |
|---|---|---|---|
| Puts underwear on people | [Underwear.dll](https://www.nexusmods.com/skyrimspecialedition/mods/99021) | main file | **Yes.** The game needs it |
| Men's boxers | [El Men's Underwear](https://www.nexusmods.com/skyrim/mods/80618) (old Skyrim) | the **Equip Ver** file | No |
| Lace, and the shapes the pictures are based on | [Vintage Underwear](https://www.nexusmods.com/skyrimspecialedition/mods/95907) | the main file **and** Vintage Underwear Bodyslide Files | No |
| Plain bras and briefs in 13 colors | [Caliente's Beautiful Bodies Edition](https://www.nexusmods.com/skyrim/mods/2666) (old Skyrim) | v3.4f **and** CBBE CalUndies Monthly Retextures | No |
| Tank tops and shorts in 14 colors | [Tank Top and Shorts](https://www.nexusmods.com/skyrimspecialedition/mods/118173) | main file | No |
| Linen top and pants | [Basic Linen Underwear](https://www.nexusmods.com/skyrimspecialedition/mods/170572) | main file | No |
| 11 lace sets | [Lingerie Set](https://www.nexusmods.com/skyrimspecialedition/mods/35815) | Lingerie Set CBBE Curvy **and** Lingerie Set - 3BA - BodySlide Physics | **Yes**, see below |

The first three are always needed. You can skip the other four by naming them in `leave_out` in step 2.

- **"Old Skyrim" mods:** never install these in Special Edition. The script converts what it needs.
- **Lingerie Set:** install both files and keep its plugin on. Then open BodySlide and build `Lingerie Set - Bra 3BA`, `Bra Black 3BA`, `Pantie 3BA` and `Pantie Black 3BA` with the same preset as your body and **Build Morphs** ticked. Only its bras and panties are used.

## Step 2: build

1. Download `Smallclothes` from the [latest release](https://github.com/tojala1998/uhnmeyker-skyrim-se-mods/releases/latest) and unpack it. Don't install that zip in your mod manager.
2. In the `Build` folder, copy `settings.example.json` to `settings.json` and open it in Notepad. Write folders with `/`, not `\`.

   | Setting | What to put there |
   |---|---|
   | `downloads` | The folder with the files from step 1 |
   | `bodyslide` | The mod folders of BodySlide, CBBE and CBBE 3BA. Without a mod manager that stages them separately, just the game's `Data` folder |
   | `game_data` | The game's `Data` folder |
   | `work` | A new folder for the script to work in. It needs about 3 GB, and you can delete it afterwards |
   | `leave_out` | What you don't want: `"caliente"`, `"tank"`, `"linen"`, `"vintage"`, `"lingerie"`. `[]` for nothing |
   | `body_presets` | Folders or `.xml` files with the BodySlide presets people have in your game. The clothes are adjusted so those bodies don't poke through. `[]` uses CBBE's own |
   | `build_preset` | The preset your body was built with. Keep `- Zeroed Sliders -` if OBody or RaceMenu shapes the bodies in your game |
   | `goes_without_one_in` | `10` means one person in ten has no underwear |
   | `extra_sets` | Sets from any other mod, see below |

3. Open a terminal in the `Build` folder and run `python build.py`. BodySlide opens for a moment by itself. If something is missing, the script stops and says what it is.
4. Install the `Smallclothes.zip` it makes in your work folder.

Decide on `leave_out` before you play. Changing it later changes the item numbers, so items in an existing save turn into other items.

## Step 3: load order

- Smallclothes must **win over Underwear.dll**, because it replaces that mod's `Underwear.ini`. In Mod Organizer 2, put it lower in the left list. In Vortex, make it load after.
- Turn on `Smallclothes.esp`, `Smallclothes - None.esp` and `Smallclothes Settings.esp`. If you use the Lingerie Set, its plugin goes above them.
- Turn off `Underwear.esp` only if you know nothing else uses it. It does no harm.

To get an item yourself, open the console and type `help "undergarments -" 4` for sets, `help "bra -" 4` for tops or `help "underwear -" 4` for bottoms, then `player.additem <number> 1`.

## Adding a set from another mod

You can add any set that has a separate top and bottom model for your body.

1. Install the mod, and if it has BodySlide files, build the set with **Build Morphs** ticked.
2. Find the finished models under `meshes`, in BodySlide's output folder or in the mod itself. You want the two that end in `_1.nif`. Their `_0.nif` partners must be next to them.
3. Add the set to `extra_sets`:

   ```json
   "extra_sets": [
     {
       "name": "Cotton Blue",
       "folders": ["C:/Games/Mod Organizer 2/mods/BodySlide Output", "C:/Games/Mod Organizer 2/mods/Some Underwear Mod"],
       "top": "clothes/someunderwear/bra_1.nif",
       "bottom": "clothes/someunderwear/panty_1.nif"
     }
   ]
   ```

4. Run `python build.py collect` and install the new zip over the old one.

The set joins the mix, so some people now wear it and everyone else keeps their own. It gets under-clothes hiding, and shows up as a set and as two single pieces. The script moves it to the right equipment slots and makes the pictures. If it can't make a picture, add `"top_picture"` and `"bottom_picture"` with the mod's own ground models, which often end in `_gnd.nif`.

Good to know:

- Add new sets at the end of the list. Then the items you already have keep their numbers.
- Leave the other mod switched on, because the textures are still read from it.
- You get the color the model itself uses. Colors that a mod adds through its plugin aren't picked up.
- A top and bottom in a single model can't be split.
- These sets aren't adjusted to your `body_presets`, so check them on a few people.

To only **hide** another mod's pieces under clothes, you don't need the script. Rename the items in xEdit so the name starts with `Bra - `, `Underwear - `, `Garter Belt - ` or `Stockings - `. They must not use the body slot (32).

## If something is wrong

- **Nobody gets this underwear:** look in `Documents/My Games/Skyrim Special Edition/SKSE/UnderwearBySex.log`. It should count your sets and end with `ready`. No log means the plugin didn't load, usually because of the game version.
- **People have the plain underwear of Underwear.dll:** Smallclothes doesn't win over it, see step 3.
- **A missing or purple item:** run `python build.py check`. It looks for every model and texture.
- **`resetinventory` does nothing:** click the person in the console first, so their name or number shows. They get their outfit back, and their own set again when you take their clothes.

## Known limits

- The hiding switch and the "keep visible with this outfit" choices count for everyone, not only for you.
- The gray Caliente set looks darker than its name.
- Women who have their own special body outside CBBE 3BA may not fit the clothes.

## Building the plugins

You don't need this if you use the release. With [w64devkit](https://github.com/skeeto/w64devkit), from `Source`:

```
g++ -std=c++17 -O2 -w -s -shared -static -o UnderwearBySex.dll UnderwearBySex.cpp -lshell32 -lole32
g++ -std=c++17 -O2 -w -s -shared -static -o UnderwearUnderClothes.dll UnderwearUnderClothes.cpp -lshell32 -lole32
```

Put both in `Mod/SKSE/Plugins` next to the `Build` folder, with `UnderwearUnderClothes.txt`. The settings script compiles with the Creation Kit's Papyrus compiler and needs the SKSE, SkyUI SDK and PapyrusUtil script sources. [`Tools/release.py`](../Tools/release.py) does all of this.

## Credits

The clothing is the work of the authors of the mods in step 1: thank you, and please endorse them. Smallclothes only contains code. It builds on Underwear.dll, which does the actual dressing.

## License

MIT for everything in this folder, see `LICENSE`. The other mods keep their own terms.
