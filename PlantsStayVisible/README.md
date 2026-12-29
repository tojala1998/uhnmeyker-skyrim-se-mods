# Plants Stay Visible

Stops tall plants vanishing while they are still on screen.

- The game measures a clump of plants without its height. This corrects that.

## Building

With [w64devkit](https://github.com/skeeto/w64devkit), from `Source`:

```
g++ -std=c++17 -O2 -s -shared -static -o PlantsStayVisible.dll PlantsStayVisible.cpp -lole32
```

Install as `Data/SKSE/Plugins/PlantsStayVisible.dll`. Needs [SKSE64](https://skse.silverlock.org/).

The test runs against your own copy of the game: give it the full path of `SkyrimSE.exe` and where its `.text` section starts in the file (`objdump -h`, usually 00000400 or 00000600).

## License

MIT, see `LICENSE`.
