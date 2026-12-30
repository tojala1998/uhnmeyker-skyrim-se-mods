# EdgeBinder

Native DualSense and DualSense Edge support without Steam Input: rumble, Fn buttons and back buttons.

- Reads the controller over USB or Bluetooth and hands it to the game as its gamepad. If it cannot, the game's own controller input is left alone.
- Every function can have two controller buttons, and each stick has its own dead zone slider.
- The controller report layout and rumble format follow SDL's `SDL_hidapi_ps5.c` (zlib license, see `NOTICE.md`).
- The PlayStation button icons and the controls-menu page are not here: they are built from SkyUI's and the game's own files.
  The download works without them, but menus show Xbox icons.

## Building

With [w64devkit](https://github.com/skeeto/w64devkit), from `Source`:

```
g++ -std=c++17 -O2 -s -shared -static -o EdgeBinder.dll EdgeBinder.cpp -municode -lole32 -lcfgmgr32 -lhid
```

Install as `Data/SKSE/Plugins/EdgeBinder.dll`. Needs [SKSE64](https://skse.silverlock.org/).

The `.psc` scripts compile with the Creation Kit's Papyrus compiler and need the SKSE and SkyUI SDK script sources. Make the small `.esp` that starts the settings page with [`Tools/make_plugin.py`](../Tools/make_plugin.py).

`test3.cpp` tests the controller reading and needs neither the game nor a controller. Build it like the DLL, without `-shared`, `-municode` and with `-o test3.exe`.

## License

MIT, see `LICENSE`.
