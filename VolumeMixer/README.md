# Volume Mixer

Makes the game louder without distorting, and brings every volume slider together on one page.

- Up to 18 dB louder for the whole game. A limiter holds back the peaks.
- Every slider the game or a mod adds is found by itself and remembered. The game only remembers eight.
- Unlocked sliders can go up to 18 dB over their usual maximum, and voices can be made louder by a percentage.
- Everything starts at 0. Boosts add up, so raise them in small steps: the game shows a warning before the whole-game boost can be moved.
- Settings: Mod Configuration > Volume Mixer, or `VolumeMixer.txt`.

## Building

With [w64devkit](https://github.com/skeeto/w64devkit), from `Source`:

```
g++ -std=c++17 -O2 -fno-rtti -s -shared -static -o VolumeMixer.dll VolumeMixer.cpp -lole32 -lshell32
```

Needs [SKSE64](https://skse.silverlock.org/), SkyUI and PapyrusUtil.

The `.psc` script compiles with the Creation Kit's Papyrus compiler and needs the SKSE, SkyUI SDK and PapyrusUtil script sources. Make the `.esp` with [`Tools/make_plugin.py`](../Tools/make_plugin.py).

## License

MIT, see `LICENSE`.
