# Underwear Under Clothes

Hides separate underwear pieces while regular clothes are worn over them.

- Code only. It contains no clothing, models or textures.

## Building

With [w64devkit](https://github.com/skeeto/w64devkit), from `Source`:

```
g++ -std=c++17 -O2 -s -shared -static -o UnderwearUnderClothes.dll UnderwearUnderClothes.cpp -lole32
```

Install as `Data/SKSE/Plugins/UnderwearUnderClothes.dll`. Needs [SKSE64](https://skse.silverlock.org/).

The `.psc` scripts compile with the Creation Kit's Papyrus compiler and need the SKSE and SkyUI SDK script sources. Make the small `.esp` that starts the settings page with [`Tools/make_plugin.py`](../Tools/make_plugin.py).

## License

MIT, see `LICENSE`.
