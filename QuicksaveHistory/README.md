# Quicksave History

Keeps the last few quicksaves for each character instead of one.

- It deletes only its own extra copies, never your normal saves.

## Building

With [w64devkit](https://github.com/skeeto/w64devkit), from `Source`:

```
g++ -std=c++17 -O2 -s -shared -static -o QuicksaveHistory.dll QuicksaveHistory.cpp -lole32 -lshell32
```

Install as `Data/SKSE/Plugins/QuicksaveHistory.dll`. Needs [SKSE64](https://skse.silverlock.org/).

## License

MIT, see `LICENSE`.
