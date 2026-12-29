# Display Settings

Highest frame rate, VRR, V-Sync and the kind of window, set in the game. It replaces Auto Borderless.

- Borderless window at the main screen's current size, a normal window or exclusive fullscreen, with nothing written to the game's ini files.
- With [SSE Display Tweaks](https://www.nexusmods.com/skyrimspecialedition/mods/34705) installed, it sets the frame rate limit: just under the refresh rate on a VRR screen, 60 otherwise, or a number of your own.
- The frame rate limit changes right away. V-Sync and the kind of window need a restart.
- The mouse pointer and the Windows key work normally when you switch to another window.
- Settings: Mod Configuration > Display Settings, or `DisplaySettings.txt`.
- Coming from Auto Borderless: remove it first. Never use both.
- Needs Intel's `igcl_api.h` (Intel Graphics Control Library) next to the source to build. It is Intel's file, so it is not included.

## Building

With [w64devkit](https://github.com/skeeto/w64devkit), from `Source`:

```
g++ -std=c++20 -O2 -s -shared -static -o DisplaySettings.dll DisplaySettings.cpp -lole32 -lshell32 -ldxguid
```

Needs [SKSE64](https://skse.silverlock.org/), SkyUI and PapyrusUtil.

The `.psc` script compiles with the Creation Kit's Papyrus compiler and needs the SKSE, SkyUI SDK and PapyrusUtil script sources. Make the `.esp` with [`Tools/make_plugin.py`](../Tools/make_plugin.py).

## License

MIT, see `LICENSE`.
