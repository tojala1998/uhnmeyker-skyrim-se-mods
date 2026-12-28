# Auto Borderless

Borderless window at the main screen's current size, with nothing written to the ini files.

- Needs Intel's `igcl_api.h` (Intel Graphics Control Library) next to the source to build. It is Intel's file, so it is not included.

## Building

With [w64devkit](https://github.com/skeeto/w64devkit), from `Source`:

```
g++ -std=c++17 -O2 -s -shared -static -o AutoBorderless.dll AutoBorderless.cpp -lole32 -lshell32 -ldxguid
```

Install as `Data/SKSE/Plugins/AutoBorderless.dll`. Needs [SKSE64](https://skse.silverlock.org/).

## License

MIT, see `LICENSE`.
