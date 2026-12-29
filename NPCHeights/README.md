# NPC Heights

Gives people natural height variety, plus a height slider for you.

- Each person's height comes from their own IDs, so it is the same every time. Nothing is written to the save.

## Building

With [w64devkit](https://github.com/skeeto/w64devkit), from `Source`:

```
g++ -std=c++17 -O2 -s -shared -static -o NPCHeights.dll NPCHeights.cpp -lole32
```

Install as `Data/SKSE/Plugins/NPCHeights.dll`. Needs [SKSE64](https://skse.silverlock.org/).

The `.psc` scripts compile with the Creation Kit's Papyrus compiler and need the SKSE and SkyUI SDK script sources. Make the small `.esp` that starts the settings page with [`Tools/make_plugin.py`](../Tools/make_plugin.py).

## License

MIT, see `LICENSE`.
