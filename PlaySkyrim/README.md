# Play Skyrim

Starts modded Skyrim through a portable Mod Organizer 2 without showing it, then closes it.

- A Windows program, not a mod. Put it in the Mod Organizer folder.

## Building

With [w64devkit](https://github.com/skeeto/w64devkit), from `Source`:

```
g++ -std=c++17 -O2 -s -static -o PlaySkyrim.exe PlaySkyrim.cpp -municode -mwindows -ladvapi32 -lshell32 -lgdi32
```

## License

MIT, see `LICENSE`.
