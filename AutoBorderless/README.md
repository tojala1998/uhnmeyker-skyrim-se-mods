# Auto Borderless

Borderless window at the main screen's current size, with nothing written to the ini files.

- With [SSE Display Tweaks](https://www.nexusmods.com/skyrimspecialedition/mods/34705) installed, it also sets a frame rate limit at each start: just under the refresh rate on a VRR screen, 60 otherwise.
- For a lower limit of your own, put `AutoBorderless.txt` next to the plugin with the line `highest frame rate = 80`.
- Needs Intel's `igcl_api.h` (Intel Graphics Control Library) next to the source to build. It is Intel's file, so it is not included.

## Building

With [w64devkit](https://github.com/skeeto/w64devkit), from `Source`:

```
g++ -std=c++17 -O2 -s -shared -static -o AutoBorderless.dll AutoBorderless.cpp -lole32 -lshell32 -ldxguid
```

Install as `Data/SKSE/Plugins/AutoBorderless.dll`. Needs [SKSE64](https://skse.silverlock.org/).

## License

MIT, see `LICENSE`.
