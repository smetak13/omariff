# Omariff

Native Omarchy desktop guitar tablature player and editor built with C++20 and Qt 6 Quick (Material style).

## Features

- **Local-first library & search**: Indexes `~/Tabs` (`.gp3`, `.gp4`, `.gp5`, `.gp`) alongside saved tabs with partial, accent-insensitive band/song search, `All` / `Bands` / `Songs` filters, Recent 10 history, Favorites, and My Tabs.
- **Guitar Pro import**: Imports `.gp3`, `.gp4`, `.gp5` binary files and `.gp` (GP7/8) archives via the native `xdg-desktop-portal` file picker.
- **Tab viewer (`TabCanvas`)**: Responsive multi-measure rendering for pitched instruments (4–8 strings) and 6-lane drums with stems, beams, rests, technique markings, playhead auto-scroll, and drag-to-loop measure selection.
- **Tab editor**: Keyboard-and-mouse editing for pitched tracks and drums, measure insert/delete/copy/paste, track and song properties dialog, full Undo/Redo, and atomic saves with an unsaved-changes guard.
- **Dual playback engine**:
  - **MIDI (`FluidSynth`)**: Sample-accurate multi-track playback with Track Mixer (mute/solo/volume), transpose (`-12` to `+12`), metronome, count-in (`Off` / `1 bar` / `2 bars`), looping, speed (`25%`–`200%`), and gradual speedup.
  - **Original audio (`yt-dlp` + `ffmpeg` + `Rubber Band`)**: Pitch-preserved time-stretched YouTube audio synced via `syncPoints` (automatically switches to MIDI when transposed).
- **Microphone tuner**: Slide-over YIN / `fftw3` pitch detector with lazy `QAudioSource` capture, Song Tuning (follows active track + transpose; falls back to Chromatic on drum tracks), Chromatic mode, microphone selector, cents needle meter, green in-tune indicator (±5 cents), and signal level bar.
- **Live Omarchy integration**: Follows Omarchy light/dark theme colors and Hyprland corner rounding live.

## System Dependencies (Arch / Omarchy)

- Build & Qt: `base-devel`, `cmake`, `qt6-base`, `qt6-declarative`, `qt6-multimedia`, `qt6-svg`, `qt6-wayland`
- Audio & DSP: `fluidsynth`, `soundfont-fluid` (`/usr/share/soundfonts/FluidR3_GM.sf2`), `rubberband`, `fftw`, `libzip`
- Original audio & runtime: `yt-dlp`, `ffmpeg`, PipeWire

## Build & Install

```bash
./bin/build
cmake --install build --prefix ~/.local
```

Run directly from the build directory with `./build/omariff` (optionally passing a `.json` tab or `.gp*` file path), or launch **Omariff** from your app launcher.

## Storage Paths

- **Saved tabs (My Tabs / Favorites / cached `~/Tabs`)**: `~/.local/share/omariff/tabs/<id>.json`
- **Recent history (max 10)**: `~/.local/share/omariff/history.json`
- **Original audio cache**: `~/.local/share/omariff/audio/<key>.wav`

## Keyboard Shortcuts

Single-key shortcuts are disabled while a text field has focus.

### Playback, Navigation & Global

| Shortcut | Action |
|---|---|
| `Space` | Play / Pause |
| `Home` / `0` (play mode) | Jump to start (or loop start) |
| `M` | Toggle metronome |
| `L` | Toggle loop |
| `T` | Toggle tuner drawer (outside Edit Mode) |
| `E` | Toggle Edit Mode |
| `Ctrl+K` | Quick-search / switch tab |
| `Ctrl+S` | Save tab to My Tabs |
| `Ctrl+N` | Create new tab |
| `Ctrl+O` | Import Guitar Pro file |
| `F1` / `?` | Show shortcuts overlay |
| `Escape` | Close overlay/drawer or exit Edit Mode |
| `Ctrl+Q` | Quit (prompts if unsaved edits) |

### Edit Mode

| Shortcut | Action |
|---|---|
| `Arrows` / `Tab` / `Shift+Tab` | Move cursor |
| `0`–`9` (pitched) | Enter fret `0`–`24` (second digit within 500 ms combines) |
| `Alt+1`–`Alt+6` (pitched) | Set beat duration: whole, half, quarter, 8th, 16th, 32nd |
| `1`–`6` or `Alt+1`–`Alt+6` (drums) | Set beat duration: whole, half, quarter, 8th, 16th, 32nd |
| `.` | Toggle dotted note |
| `T` | Toggle triplet |
| `P` / `H` / `S` / `B` / `V` / `L` / `G` | Toggle palm mute, hammer-on/pull-off, slide, bend, vibrato, tie, ghost note |
| `Enter` / `X` (drums) | Toggle drum hit |
| `Delete` / `Backspace` | Clear note or mark beat as rest |
| `Ctrl+Z` / `Ctrl+Shift+Z` | Undo / Redo |

## License

MIT — see [LICENSE](LICENSE).
