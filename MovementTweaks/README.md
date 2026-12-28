# Movement Tweaks

Walk speed choice, press-once sprint, steady sprint view, and a shield that comes off with your weapon.

- Three walk speeds for the player only.
- Sprint can be press-once or hold, set separately for keyboard and controller. Pulling back on the stick or stopping cancels it.
- Third-person sprint no longer changes the view, and Toggle POV reacts to a quick tap.
- Every part has a switch in the Mod Configuration Menu.
- `x65_sprintfix.psc` is an empty stand-in for the script in the Nexus mod "Hold to Sprint", so the two do not both handle sprinting. It contains none of that mod's code.

## Building

With [w64devkit](https://github.com/skeeto/w64devkit), from `Source`:

```
g++ -std=c++17 -O2 -s -shared -static -o MovementTweaks.dll MovementTweaks.cpp -lole32
```

Install as `Data/SKSE/Plugins/MovementTweaks.dll`. Needs [SKSE64](https://skse.silverlock.org/).

The `.psc` scripts compile with the Creation Kit's Papyrus compiler and need the SKSE and SkyUI SDK script sources. The small `.esp` that starts the settings page is not in this repo yet.

The tests run against your own copy of the game: set `SKYRIM_EXE` to the full path of `SkyrimSE.exe` first.

## License

MIT, see `LICENSE`.
