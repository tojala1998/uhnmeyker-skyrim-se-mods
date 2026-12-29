# SmoothMoves

Movement fixes for your character: smoother sprint starts, walk speeds, a sprint button that works your way and a steadier camera. It used to be called Movement Tweaks.

- A sprint starts at the place in the stride your legs are already in. Skyrim always starts it from the same spot, which looks like a jolt.
- No more head jump when a shorter character starts to sprint. Below a height of about 0.97 the game mixed in its slowest walk by mistake.
- Three walk speeds and a sprint speed, for the player only.
- Sprint can be press-once or hold, set separately for keyboard and controller. Pulling back on the stick or stopping ends it.
- Third-person sprint no longer changes the view, and the camera can bob less.
- The run key and Always Run can't get stuck after Alt+Tab, and Toggle POV reacts to a quick tap.
- Settings: Mod Configuration > SmoothMoves, or `SmoothMoves.txt`.
- Coming from Movement Tweaks: remove it first. The shield option is now its own mod, Shield Comes Off With Weapon.
- `x65_sprintfix` is an empty stand-in for the script in the Nexus mod "Hold to Sprint", so the two do not both handle sprinting. It contains none of that mod's code.

## Building

With [w64devkit](https://github.com/skeeto/w64devkit), from `Source`:

```
g++ -std=c++17 -O2 -s -shared -static -o SmoothMoves.dll SmoothMoves.cpp -lole32 -lshell32
```

Needs [SKSE64](https://skse.silverlock.org/), Address Library, SkyUI and PapyrusUtil.

The `.psc` scripts compile with the Creation Kit's Papyrus compiler and need the SKSE, SkyUI SDK and PapyrusUtil script sources. Make the `.esp` with [`Tools/make_plugin.py`](../Tools/make_plugin.py).

The tests run against your own copy of the game: set `SKYRIM_EXE` to the full path of `SkyrimSE.exe` first, and run them from `Source`.

## License

MIT, see `LICENSE`.
