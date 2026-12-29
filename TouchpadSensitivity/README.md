# Touchpad Sensitivity

For playing Skyrim on a laptop's own touchpad. Made for the few seconds without a mouse, or longer.

- Turns the camera faster with the touchpad, from 100% to 1000%. Menus, a mouse and Windows stay as they are.
- Keeps the touchpad working while you press keys. Windows normally ignores it for a moment after each key press.
- That second part is a small helper program. It changes the setting only while Skyrim is in front, never saves it in Windows, and puts yours back when you switch away, quit or crash.
- Settings: Mod Configuration > Touchpad Sensitivity.

## Building

With [w64devkit](https://github.com/skeeto/w64devkit), from `Source`:

```
g++ -std=c++20 -O2 -s -shared -static -o TouchpadSensitivity.dll TouchpadSensitivity.cpp -lole32 -lshell32 -luser32
g++ -std=c++20 -O2 -s -static -mwindows -municode -o "TouchpadSensitivity helper.exe" touchpad.cpp
```

Install both in `Data/SKSE/Plugins`. Needs [SKSE64](https://skse.silverlock.org/) and game version 1.7.104.

The `.psc` script compiles with the Creation Kit's Papyrus compiler and needs the SKSE, SkyUI SDK and PapyrusUtil script sources. Make the small `.esp` that starts the settings page with [`Tools/make_plugin.py`](../Tools/make_plugin.py).

## License

MIT, see `LICENSE`.
