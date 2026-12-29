# Faster Start (unfinished)

An experiment: a shorter wait before Skyrim's window opens when it runs through Mod Organizer 2. **It does not speed anything up yet**, so there is no download.

- Skyrim lists every loose file before it opens a window, and Mod Organizer answers slowly. The idea is to answer from a list made straight from the mod folders.
- What works: making that list, and recording what the game asks for ("watch", which changes nothing).
- What does not: the function it answers for turned out not to be the one doing the slow listing.

## Building

With [w64devkit](https://github.com/skeeto/w64devkit), from `Source`:

```
g++ -std=c++17 -O2 -s -shared -static -o FasterStart.dll FasterStart.cpp -lole32 -lshell32
```

## License

MIT, see `LICENSE`.
