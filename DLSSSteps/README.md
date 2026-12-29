# DLSS Steps

Two steps between DLAA and Quality in Community Shaders' upscaling menu: 77% and 88% of the screen's width and height.

- In the game: End > Upscaling > Upscale Preset, where they are called Ultra Quality and Ultra Quality+.
- Only for **Community Shaders 2.1.5** with its Upscaling add-on. With any other version it switches itself off.
- The two sizes can be changed in `DLSSSteps.txt`.
- Contains no code or files from Community Shaders or NVIDIA.

## Building

With [w64devkit](https://github.com/skeeto/w64devkit), from `Source`:

```
g++ -std=c++17 -O2 -s -shared -static -o DLSSSteps.dll DLSSSteps.cpp -lole32 -lshell32
```

Needs [SKSE64](https://skse.silverlock.org/).

The test runs against your own copy of Community Shaders: give it the full path of `CommunityShaders.dll`.

## License

MIT, see `LICENSE`.
