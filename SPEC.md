# Omariff — Specification

## 1. Overview

**Omariff** (`omariff`) is a native Omarchy desktop guitar tablature player and editor inspired by Songsterr and Guitar Pro.

- **Repository path**: `~/Work/projects/omariff`
- **Binary / Wayland App ID / `.desktop` name**: `omariff`
- **Display name**: `Omariff`
- **Stack**: C++20, Qt 6 Quick (Material style), CMake
- **Target OS**: Arch Linux / Omarchy (Hyprland + PipeWire)

## 2. Scope & Omarchy Conventions

- **Native Omarchy look & feel**:
  - Live Omarchy theme from `~/.local/state/omarchy/current/theme/colors.toml` (both dark and light themes; `Material.accent`, `Material.background`, `Material.foreground`, `theme.accentForeground`).
  - Live Hyprland window corner rounding (`decoration:rounding` via `hyprctl` + Hyprland event socket `configreloaded`).
  - `QGuiApplication` (never `QApplication`) with `app.setDesktopFileName("omariff")`.
  - Native file dialogs via `xdg-desktop-portal` (`org.freedesktop.portal.FileChooser`), never `QFileDialog` or `QtQuick.Dialogs`.
  - Installed into user app launcher via `cmake --install build --prefix ~/.local`.
- **Architecture split**:
  - C++ owns all state, file I/O, networking, audio synthesis, DSP, and subprocesses (`QObject` with `Q_PROPERTY … NOTIFY` and `Q_INVOKABLE`).
  - QML owns layout, visual chrome, and keyboard `Shortcut`s (window context).
  - All blocking work (network requests, `yt-dlp`, `ffmpeg`, `rubberband`, GP import, audio synthesis, microphone pitch detection) runs off the GUI thread.
  - Lazy-load Qt Multimedia audio devices (`QAudioSink` / `QAudioSource`) on first playback or tuner open so app startup stays under 0.5 seconds.
  - Atomic saves using `QSaveFile` with `setDirectWriteFallback(false)`.
- **Explicitly skipped (personal app)**:
  - No automated test suite (skip `tests/` and `ctest`). Verify each task with `bin/build`, `qmllint`, and `omarchy agent look app`.
  - English-only UI (skip 50-language i18n catalogs).
  - No `omarchy-pkgs` PKGBUILD publishing yet (local `cmake --install` only).

## 3. System Dependencies

All verified installed on Arch / Omarchy:

- **Build & Qt**: `base-devel`, `cmake`, `qt6-base`, `qt6-declarative`, `qt6-multimedia`, `qt6-svg`, `qt6-wayland`
- **MIDI synth**: `fluidsynth` (`pkg-config fluidsynth`), `soundfont-fluid` (`/usr/share/soundfonts/FluidR3_GM.sf2`)
- **Audio time-stretching**: `rubberband` (`pkg-config rubberband`)
- **Tuner DSP**: `fftw` (`pkg-config fftw3`)
- **GP7/8 archive parsing**: `libzip` (`pkg-config libzip`)
- **Original audio download/decode**: `yt-dlp`, `ffmpeg`, PipeWire

## 4. Canonical Data Model (`TabDocument`)

Every tab — whether fetched from Songsterr, imported from Guitar Pro, or created from scratch — is normalized into one canonical `TabDocument` struct and persisted as JSON.

### Storage Locations

- **My Tabs**: `~/.local/share/omariff/tabs/<id>.json`
- **Recent History (max 10)**: `~/.local/share/omariff/history.json`
- **Audio cache**: `~/.cache/omariff/audio/<videoId>.wav`

### JSON Schema (`TabDocument`)

```json
{
  "id": "uuid-or-songsterr-12345",
  "title": "Song Title",
  "artist": "Artist Name",
  "source": "local | songsterr | imported",
  "isFavorite": false,
  "isCustom": false,
  "songsterrSongId": 0,
  "songsterrRevisionId": 0,
  "youtubeVideoId": "",
  "syncPoints": [
    { "measureIndex": 0, "timeSec": 0.42 }
  ],
  "tracks": [
    {
      "name": "Lead Guitar",
      "instrument": 30,
      "isDrums": false,
      "tuning": [64, 59, 55, 50, 45, 40],
      "capo": 0,
      "volume": 1.0,
      "muted": false,
      "solo": false,
      "measures": [
        {
          "tempo": 120,
          "timeSigNum": 4,
          "timeSigDen": 4,
          "marker": "Intro",
          "beats": [
            {
              "duration": 8,
              "dotted": false,
              "tuplet": 0,
              "rest": false,
              "palmMute": false,
              "notes": [
                {
                  "string": 0,
                  "fret": 12,
                  "tie": false,
                  "ghost": false,
                  "hammerOn": false,
                  "slide": false,
                  "bend": false,
                  "vibrato": false
                }
              ]
            }
          ]
        }
      ]
    }
  ]
}
```

- `tuning`: MIDI note numbers ordered high string to low string (e.g. 6-string Standard E = `[64, 59, 55, 50, 45, 40]`; 4-string Standard Bass = `[43, 38, 33, 28]`).
- `instrument`: General MIDI program number (`0`–`127`, e.g., `24` Nylon, `25` Steel, `27` Clean Electric, `29` Overdrive, `30` Distortion, `33` Fingered Bass, `34` Picked Bass). Ignored when `isDrums: true` (always MIDI Channel 10).
- **Drum tracks (`isDrums: true`)**: `string` maps to 6 canonical visual lanes (`0` Crash `49`, `1` Ride `51`, `2` Hi-Hat `42`/`46`, `3` Snare `38`, `4` Toms `48`/`45`/`41`, `5` Kick `36`), and `fret` stores the GM percussion MIDI note number.
- `duration`: denominator (`1`, `2`, `4`, `8`, `16`, `32`). `tuplet`: `0` (normal) or `3` (triplet).

## 5. Features & User Flows

### 5.1 Home Screen & Navigation

- **Home View** contains:
  - **Local Tab Search Bar** with `All` / `Bands` / `Songs` scope pills (intelligent partial & multi-token search across `~/.local/share/omariff/tabs/` and `~/Tabs` if present, distinguishing matching bands with drill-down from matching songs).
  - **Recent Tabs (last 10)** — the 10 last viewed tabs (`~/Tabs` GP files, imported GP files, favorites, or local tabs).
  - **Favorites** — any tab the user starred/favorited (automatically stored locally in `~/.local/share/omariff/tabs/` for offline access).
  - **My Tabs** — user-created tabs, explicitly imported GP files, and user-edited copies of tabs (with open, favorite toggle, and delete actions).
  - **New Tab** button (dialog: title, artist, tempo, time signature, initial instrument + tuning) and **Import GP** button.
- Clicking any tab opens the full-width **Player / Editor View** (with a **Favorite ★** toggle button in the top bar).
- **Back to Home** button and **`Ctrl+K` Quick Switcher Overlay** (searches Favorites, My Tabs, Recent 10, Bands, and Songs from anywhere).

### 5.2 Tab Sources & Importers

1. **Local Tab Library Indexer (`~/Tabs` + `~/.local/share/omariff/tabs/`)**:
   - Scans `~/Tabs` asynchronously on a background thread (if the folder exists), indexing `.gp3`, `.gp4`, `.gp5`, and `.gp` files using the existing `<bucket>/<Band Name>/<Band - Song>.gp*` folder structure (and flat/2-level layouts).
   - Combines indexed `~/Tabs` entries with saved local tabs in `~/.local/share/omariff/tabs/` (deduplicated by deterministic ID, preferring cached local copies).
   - Intelligent partial & multi-token search with accent/apostrophe normalization, distinguishing **Bands** (click to browse all songs for that band) from **Songs**, with `All` / `Bands` / `Songs` scope filtering.
   - Opening a tab from `~/Tabs` imports it off the GUI thread, caches its normalized JSON in `~/.local/share/omariff/tabs/`, records it in Recent 10, and opens the Player view.
2. **Guitar Pro Importer**:
   - Native portal file picker filtering `*.gp3 *.gp4 *.gp5 *.gp`.
   - Binary parser for `.gp3`, `.gp4`, `.gp5`.
   - ZIP + XML parser (`libzip` + `QXmlStreamReader`) for `.gp` (GP7/8 `Content/score.gpif`).
   - Imported tabs are saved to My Tabs and added to Recent 10 History.

### 5.3 Tab Viewer (`TabCanvas`)

- Custom `QQuickPaintedItem` inside a vertical `Flickable` for smooth 60fps rendering.
- Wraps measures into rows matching the viewport width.
- Renders:
  - Measure numbers, section markers (`Intro`, `Chorus`), time signature changes, tempo markings (`♩=120`).
  - String lines (4–8 strings for pitched instruments, 6 labeled lanes for drums).
  - Crisp fret numbers (or drum symbols: `x` cymbals/hi-hat, `o` snare/toms/kick) with background halo so string lines don't cut through digits.
  - Rhythm stems, beams, dots, triplets, rests.
  - Technique markings: `PM` bracket, `H`/`P` arcs, `/` slides, `b` bends, `~` vibrato, `(n)` ghost notes, tie curves.
  - Active playhead vertical highlight + auto-scroll keeping the active row visible.
  - **Mouse-drag loop selection**: dragging across measures highlights a whole-measure range (`loopStartMeasure`..`loopEndMeasure`).

### 5.4 Practical Tab Editor

- Toggleable **Edit Mode** (`E`).
- Cursor highlights the active `(measure, beat, string)` cell; click or use arrow keys / Tab to move.
- **Pitched tracks**:
  - Type digits `0`–`9` to enter frets `0`–`24` (second digit within ~500ms combines, e.g. `1` then `2` -> `12`).
  - `Delete` / `Backspace` clears the note (or marks beat as rest if empty).
  - Duration keys: `1` (whole), `2` (half), `3` (quarter), `4` (8th), `5` (16th), `6` (32nd); `.` toggles dotted; `T` (in edit mode) or toolbar toggles triplet.
  - Techniques: `P` palm mute, `H` hammer-on/pull-off, `S` slide, `B` bend, `V` vibrato, `L` tie, `G` ghost note.
- **Drum tracks**:
  - Click or press `Enter` / `X` on a `(beat, lane)` cell to toggle the lane's default GM drum hit (or cycle variations like closed/open hi-hat).
- **Structure & Metadata**:
  - Insert measure after/before, delete measure, copy/paste measure.
  - Track/Song properties dialog: edit title, artist, tempo, time signature, tuning (presets + per-string MIDI note), instrument, add/remove tracks (guitar, bass, drums, keys, etc.).
- **Undo / Redo**: Full command stack (`Ctrl+Z` / `Ctrl+Shift+Z`).
- **Save**: `Ctrl+S` saves atomically to `~/.local/share/omariff/tabs/<id>.json` (editing a Songsterr tab saves a local copy into My Tabs). Prompts before discarding unsaved edits.

### 5.5 Dual Playback Engine

- **Source Toggle**: `Original Audio` (default when `transpose == 0` and YouTube audio is available) vs `MIDI`.
- **Transpose Lock**: Whenever `transposeSemitones != 0`, playback automatically switches to and locks on `MIDI` (with a clear UI indicator that original audio requires 0 transpose).

#### MIDI Engine (`MidiEngine`)
- Uses `libfluidsynth` with `/usr/share/soundfonts/FluidR3_GM.sf2`, pulling rendered stereo float PCM into `QAudioSink` so the playhead clock stays sample-accurate.
- Supports all tracks simultaneously with per-track **Mute**, **Solo**, and **Volume** (in a toggleable Track Mixer drawer).
- Applies `transposeSemitones` (`-12`..`+12`) to all pitched tracks (drums unaffected).
- Synthesizes metronome clicks (accented beat 1 + regular beats) when metronome is enabled or during count-in.

#### Original Audio Engine (`AudioSyncEngine`)
- Resolves YouTube audio via async `yt-dlp` + `ffmpeg` into `~/.cache/omariff/audio/<videoId>.wav` (44.1kHz stereo float PCM).
  - Uses Songsterr's `youtubeVideoId` + `syncPoints` when present.
  - Falls back to `yt-dlp ytsearch1:"<artist> <title> audio"` if no `videoId` exists, using linear tempo mapping.
- Streams cached PCM through `librubberband` (`RubberBandStretcher`) into `QAudioSink` for **pitch-preserved time-stretching** at any speed (`25%`–`200%`) and during gradual speedup.
- Maps audio time <-> `(measure, beat)` via piecewise-linear interpolation over `syncPoints`, keeping the tab playhead and whole-measure loops locked to the original recording.

### 5.6 Practice Controls

- **Metronome**: Toggle on/off during playback (`M`).
- **Count-in**: `Off` / `1 bar` / `2 bars` — plays metronome clicks for 1 or 2 bars before playback starts (plays once when pressing Play, not between loop repeats).
- **Looping**: Mouse-drag across measures to select whole-measure loop range; toggle loop on/off (`L`) or clear selection.
- **Speed**: `25%`–`200%` slider + quick buttons (`50%`, `75%`, `100%`).
- **Gradual Speedup**: Toggleable trainer with `Start %` (e.g. `50%`), `Step %` per completed loop (e.g. `+1%` or `+5%`), and `Target %` (e.g. `100%`). Automatically increments speed at each loop wrap until reaching target.
- **Transpose / Tuning**: `-12` to `+12` semitones control showing the resulting tuning name (e.g. `D Standard -> E Standard (+2)`). Tab fret numbers stay identical; playback pitch and tuner targets shift by the transpose offset.

### 5.7 Built-in Microphone Tuner (`TunerEngine`)

- Toggleable drawer/overlay (`T` shortcut or toolbar button).
- Captures audio from selected microphone (`QAudioSource` + `QMediaDevices::audioInputs()`).
- Runs YIN / FFT (`fftw3`) fundamental pitch detection on a background thread.
- **Modes**:
  - **Song Tuning** (default): Displays the active track's strings shifted by the current `transposeSemitones`, automatically highlighting the closest target string.
  - **Chromatic**: Tracks any note (`C1`–`B6`).
- Shows detected note name, frequency (Hz), cents deviation (`-50`..`+50`) on a smooth needle meter, and a green in-tune indicator (within ±5 cents).

### 5.8 Keyboard Shortcuts

Single-key shortcuts are disabled whenever a text field has focus.

| Shortcut | Action |
|---|---|
| `Space` | Play / Pause |
| `Home` / `0` (play mode) | Jump to start (or loop start) |
| `M` | Toggle metronome |
| `L` | Toggle loop |
| `T` | Toggle tuner drawer (outside edit mode) |
| `E` | Toggle Edit Mode |
| `Ctrl+K` | Quick-search / switch tab |
| `Ctrl+S` | Save tab to My Tabs |
| `Ctrl+N` | Create new tab |
| `Ctrl+O` | Import Guitar Pro file |
| `Ctrl+Z` / `Ctrl+Shift+Z` | Undo / Redo (in Edit Mode) |
| `F1` / `?` | Show shortcuts overlay |
| `Escape` | Close overlay/drawer or exit Edit Mode |
| `Ctrl+Q` | Quit (prompts if unsaved edits) |
