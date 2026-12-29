# Quiet HUD

Health, magicka and stamina bars fade as soon as they are full; optional hidden crosshair, which can come back while you aim a bow or crossbow.

- `build.py` patches the `hudmenu.swf` from your own SkyUI install. The patched file is not included.
- Usage: `python build.py <your hudmenu.swf> <output.swf>`


The `.psc` scripts compile with the Creation Kit's Papyrus compiler and need the SKSE and SkyUI SDK script sources. Make the small `.esp` that starts the settings page with [`Tools/make_plugin.py`](../Tools/make_plugin.py).

## License

MIT, see `LICENSE`.
