# Linux & Steam Deck Guide (Proton)

Windows is the primary supported release platform for **FaberOnline**, **FaberCE** Forge, **OpenForge**, **FaberH3**, and **FaberODST**. On Linux desktop and Steam Deck, you can run the Windows releases cleanly through **Proton**.

## Running via Steam / Proton (Recommended)

1. Extract `FaberOnline-windows-release.zip` (or standalone `FaberCE-windows-release.zip`) to a normal writable folder, e.g. `~/Games/FaberOnline/`.
2. Open **Steam** (Desktop Mode on Steam Deck) → **Games** → **Add a Non-Steam Game to My Library...** → **Browse...** and select `FaberOnline.exe` (or `FaberCE.exe`).
3. Right-click the shortcut → **Properties** → **Compatibility** → check **Force the use of a specific Steam Play compatibility tool** → pick **Proton Experimental** (or the latest Proton 9/10).
4. Place your own Halo CE `maps/` (or Xbox `.iso`/`.xiso`), `custom_maps/`, and optional `mcc_maps/` into `GAME MAPS/` (for `FaberOnline`) or right beside `FaberCE.exe`.
5. Launch from Gaming Mode or Desktop Mode. Both the Hub and `FaberCE` support Xbox/Steam Deck gamepads natively via SDL3.

## Useful Tips on Steam Deck

- **Shared `GAME MAPS/`:** Install `FaberCE`, `OpenForge`, `FaberH3`, and `FaberODST` from inside `FaberOnline` so every edition reads from one `GAME MAPS/` folder and saves internal storage.
- **Steam Workshop (`976730`) path under Proton:** Inside Proton, your host `~/.local/share/Steam/steamapps/workshop/content/976730` is typically visible as `Z:\home\deck\.local\share\Steam\steamapps\workshop\content\976730`. You can set it manually in **Settings -> Workshop Dir** if auto-detection misses it.
- **Native OpenCE Linux build (non-Forge):** Developers building from source can compile the shared non-Forge C layer natively on Linux with `ninja linux` (Forge and the SDL3 `FaberOnline` Hub remain Windows-first).
- **Offline safety:** Skipping `halostats.cc` sign-in keeps everything 100% local and offline with no popups or stalls.
