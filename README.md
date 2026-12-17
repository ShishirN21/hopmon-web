# Hopmon (Ver 2.0) — Browser Edition

**Play free in your browser:** <https://shishirn21.github.io/hopmon-web/>

Play **Hopmon**, the classic 3D arcade action game by **Saito Games (James Saito)**, directly in your web browser for free using WebAssembly + WebGL.

## Credits & Attribution

- **Original Game:** *Hopmon* (Ver 2.0) — Copyright &copy; 2001–2009 **Saito Games** (Freeware)
- **Programming & Graphics:** **James Saito**
- **Music:** **T. Kinoshita**
- **Sound Effects:** Free sounds advocated by Gumina Takatsuki (鷹月ぐみな氏提唱のフリーサウンド, per `Manual_J.htm`)
- **Original Website:** <http://www.saitogames.com/>
- **Original Manuals:** [`Manual_E.htm`](Manual_E.htm) (English) | [`Manual_J.htm`](Manual_J.htm) (Japanese)

### Non-Ownership Disclaimer

**I do not own Hopmon or any of its original assets, code, models, levels, sounds, or music.** All rights and credit belong to **Saito Games (James Saito)** and **T. Kinoshita**. This repository hosts an unofficial browser port (`mac_port` compiled to WebAssembly/WebGL) so others can play the original freeware game in a modern web browser.

## Controls

| Key | Action |
|---|---|
| Arrow Keys | Move Hopmon / Navigate Menu |
| `Enter` | Start / Confirm |
| `Shift` or `Z` | Fire |
| `Ctrl` or `X` + Arrow Keys | Move Camera Viewpoint |
| `P` | Pause / Resume |
| `Esc` | Back / Return to Title |

Gamepads/controllers and on-screen touch controls are also supported. Level progress is saved locally in your browser's `localStorage`.

## Building the Browser Version Locally

Requires [Emscripten](https://emscripten.org/) (`emcc`):

```bash
python3 mac_port/build_web.py
```

(Or with Make: `cd mac_port && make -f Makefile.emscripten`.)

Then serve the root directory with any static HTTP server (e.g. `python3 -m http.server 8000`) and open `http://localhost:8000/`.
