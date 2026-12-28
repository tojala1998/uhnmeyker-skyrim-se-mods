# Save on Alt+F4

Alt+F4 quicksaves, waits until the save is written, then closes the game.

- If the game cannot save, it stays open. Pressing F4 again within 2 seconds, with Alt still held, quits without saving.

## Building

With [w64devkit](https://github.com/skeeto/w64devkit), from `Source`:

```
g++ -std=c++17 -O2 -s -shared -static -o SaveOnAltF4.dll SaveOnAltF4.cpp -lole32 -lshell32
```

Install as `Data/SKSE/Plugins/SaveOnAltF4.dll`. Needs [SKSE64](https://skse.silverlock.org/).

## License

MIT, see `LICENSE`.
