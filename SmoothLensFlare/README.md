# Smooth Lens Flare

Fades the sun's lens flare near the screen edge instead of cutting it off in one frame.

## Building

With [w64devkit](https://github.com/skeeto/w64devkit), from `Source`:

```
g++ -std=c++17 -O2 -s -shared -static -o SmoothLensFlare.dll SmoothLensFlare.cpp -lole32
```

Install as `Data/SKSE/Plugins/SmoothLensFlare.dll`. Needs [SKSE64](https://skse.silverlock.org/).

## License

MIT, see `LICENSE`.
