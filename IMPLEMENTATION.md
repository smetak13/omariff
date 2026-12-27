# Omariff — Implementation Plan

Each task below is designed to be completed by **one fresh agent session** in isolation.

### Rules for Implementing Agents
1. Read `SPEC.md` and this file first, then implement **only the single requested task**.
2. **Do not write automated tests** (per user decision to save tokens).
3. Follow Omarchy conventions: C++20 + Qt 6 Quick Material, flat `src/` directory, live Omarchy theme & Hyprland rounding, no blocking calls on the GUI thread, no unnecessary comments.
4. Verify your task before finishing:
   - `bin/build` compiles cleanly with zero warnings.
   - `/usr/lib/qt6/bin/qmllint --unqualified disable src/*.qml` passes (ignoring the known `layoutDirection` starter warning if present).
   - For UI tasks, run `omarchy agent look app -- ./build/omariff` (dark + `--theme catppuccin-latte` light) and inspect the rendered screenshot.
5. Mark the completed task `[x]` in this file and commit your work with a concise imperative commit message.

---

- [x] **Task 1: Project Scaffold, CMake & Omarchy Shell**
  - **Goal**: Bootstrap the native C++/Qt Quick Omarchy project with all required library links and a working themed window.
  - **Steps**:
    1. Run `/home/simon/.gemini/config/skills/omarchy-make-app/scaffold omariff "Omariff" --no-build` in a temporary directory and copy the generated files into `~/Work/projects/omariff` (preserving `SPEC.md` and `IMPLEMENTATION.md`).
    2. Remove `tests/`, `bin/test`, `.github/workflows/test.yml`, and `src/i18n/da.json` (English-only, no test suite per `SPEC.md`).
    3. Update `CMakeLists.txt` to:
       - Find Qt6 components: `Core`, `Gui`, `Qml`, `Quick`, `QuickControls2`, `Multimedia`, `Network`, `DBus`, `Svg`.
       - Find `pkg-config` libraries: `fluidsynth`, `rubberband`, `fftw3`, `libzip`.
       - Keep `src/` flat (glob or explicit list in `CMakeLists.txt`), C++20, warnings enabled.
    4. Replace the starter counter UI in `src/Main.qml` and `src/backend.{h,cpp}` with a clean `Omariff` shell (top bar with app title + placeholder Home/Player stack), live Omarchy `Theme`, and Hyprland rounding.
    5. Create a clean guitar/pick SVG icon in `share/omariff.svg` and update `share/omariff.desktop`.
    6. Install to `~/.local` via `cmake --install build --prefix ~/.local`.
  - **Verify**: `bin/build`, `qmllint`, and `omarchy agent look app -- ./build/omariff` (default + `--theme catppuccin-latte`).

---

- [x] **Task 2: Canonical `TabDocument` Model, Local Library & Recent 10 History**
  - **Goal**: Build the core data structures, JSON persistence, tuning utilities, and local library/history manager.
  - **Files**: `src/tabmodel.{h,cpp}`, `src/library.{h,cpp}`, wire into `src/backend.{h,cpp}`.
  - **Details**:
    - Implement `Note`, `Beat`, `Measure`, `Track`, `SyncPoint`, and `TabDocument` structs matching the JSON schema in `SPEC.md`.
    - Add tuning helpers: MIDI note -> name (`E2`, `A2`, ...), common tuning presets (Standard E, Eb, D Standard, Drop D, Drop C, 7-string, 4/5-string Bass), and `tuningLabel(tuning, transposeSemitones)`.
    - Add `createBlankDocument(title, artist, tempo, timeSigNum, timeSigDen, instrument, tuning, isDrums)` generating 4 empty measures.
    - Implement `Library`:
      - Reads/writes `~/.local/share/omariff/tabs/<id>.json` atomically via `QSaveFile` (`setDirectWriteFallback(false)`).
      - Supports `isFavorite` (starring any tab copies it locally into `tabs/` so it appears in **Favorites** offline) and `isCustom` (created, imported, or edited tabs appear in **My Tabs**).
      - Maintains `~/.local/share/omariff/history.json` capped at the **10 most recently viewed tabs** (deduplicated by `id`, most recent first).
      - Exposes `favoriteTabs`, `myTabs`, and `recentTabs` (`QVariantList` with `NOTIFY` signals) and `openLocalTab`, `toggleFavorite`, `saveCurrentTab`, `deleteLocalTab`, `createNewTab` via `Backend`.
  - **Verify**: `bin/build` clean.

---

- [x] **Task 3: Home Screen UI, Quick Switcher (`Ctrl+K`) & Shortcuts Overlay**
  - **Goal**: Build the full-width Home view, navigation between Home and Player views, `Ctrl+K` quick-search overlay, New Tab dialog, and `F1`/`?` shortcuts overlay.
  - **Files**: `src/Main.qml`, `src/HomeView.qml`, `src/QuickSearchOverlay.qml`, `src/ShortcutsOverlay.qml`, `src/NewTabDialog.qml`, `src/resources.qrc`.
  - **Details**:
    - `HomeView.qml`: Top search bar (for Songsterr search, wired in Task 4), action buttons (`New Tab`, `Import GP`), **Recent Tabs** section (last 10 viewed), **Favorites** section (starred local copies), and **My Tabs** section (saved/edited/created tabs with open, favorite toggle, and delete confirmation).
    - `NewTabDialog.qml`: Title, artist, tempo, time signature, instrument preset (Guitar / Bass / Drums), tuning preset.
    - `QuickSearchOverlay.qml`: `Ctrl+K` modal popup filtering Favorites + My Tabs + Recent 10 + online results (hooked to Songsterr in Task 4).
    - `ShortcutsOverlay.qml`: `F1` / `?` overlay showing the keyboard shortcuts table from `SPEC.md`.
    - Respect Omarchy UI conventions: `theme.radius`, `Material.roundedScale: theme.radius`, `theme.accentForeground`, single-key shortcuts disabled when text fields have focus.
  - **Verify**: `bin/build`, `qmllint`, `omarchy agent look app -- ./build/omariff` (dark + `--theme catppuccin-latte` + `--keys "F1"`).

---

- [x] **Task 4: Local-First Tab Indexer & Intelligent Band/Song Search**
  - **Goal**: Index `~/Tabs` (if present) alongside `~/.local/share/omariff/tabs/` on a background thread and provide fast partial search distinguishing bands and songs.
  - **Files**: `src/tabindex.{h,cpp}`, wire into `src/backend.{h,cpp}`, `src/library.h`, `src/HomeView.qml`, `src/QuickSearchOverlay.qml`, `src/Main.qml` (remove `src/songsterrclient.{h,cpp}`).
  - **Details**:
    - Scan `~/Tabs` asynchronously on a `QThread` (never block GUI thread) for `.gp3`, `.gp4`, `.gp5`, and `.gp` files, extracting band and song names from the existing `<bucket>/<Band Name>/<Band - Song>.gp*` folder structure.
    - Normalize text (case-insensitive, diacritic-insensitive, apostrophe-insensitive) and rank partial/multi-token matches across both `~/.local/share/omariff/tabs/` and `~/Tabs`.
    - Distinguish **Bands** vs **Songs** with `All` / `Bands` / `Songs` scope pills and band drill-down (clicking a band lists all of its songs).
    - Opening a `~/Tabs` entry checks `~/.local/share/omariff/tabs/<deterministicId>.json` first; if not cached, parses via `GpImporter` off the GUI thread, caches the JSON locally, records it in Recent 10, and opens Player view.
    - Wire `Ctrl+K` `QuickSearchOverlay.qml` to search Favorites, My Tabs, Recent 10, Bands, and Songs.
  - **Verify**: `bin/build`, `qmllint`, `omarchy agent look app -- ./build/omariff` (dark + `--theme catppuccin-latte`).

---

- [x] **Task 5: Guitar Pro Importer (`.gp3`, `.gp4`, `.gp5`, `.gp`) & Native File Picker**
  - **Goal**: Import local Guitar Pro files via the native `xdg-desktop-portal` file picker.
  - **Files**: `src/filepicker.h`, `src/portalfilepicker.{h,cpp}`, `src/gpimporter.{h,cpp}`, wire into `src/backend.{h,cpp}` and `HomeView.qml`.
  - **Details**:
    - Implement `PortalFilePicker` over D-Bus (`org.freedesktop.portal.FileChooser`) following Omacut's pattern (handles portal timeout/cancellation gracefully).
    - Implement `GpImporter` running on a worker thread (`QtConcurrent::run` or `QThread`):
      - `.gp3` / `.gp4` / `.gp5`: Binary Guitar Pro parser (header, version, title/artist, tempo, measure headers, tracks with tuning/channel/drums, beats/notes/durations/effects).
      - `.gp` (GP7/8): Open ZIP with `libzip`, extract `Content/score.gpif`, parse XML with `QXmlStreamReader` (tracks, bars, voices, beats, notes, rhythms, automations/tempo, techniques).
    - Normalize into `TabDocument` with `source = "imported"`, save to My Tabs, add to Recent 10, and open in Player view. Report parse errors cleanly in the UI.
  - **Verify**: `bin/build`, `qmllint`.

---

- [x] **Task 6: Custom Tab Canvas (`TabCanvas`) & Player View Chrome**
  - **Goal**: Render crisp, Songsterr-style multi-measure tablature and build the Player toolbar/controls.
  - **Files**: `src/tabcanvas.{h,cpp}`, `src/PlayerView.qml`, `src/resources.qrc`, register `TabCanvas` in `src/main.cpp`.
  - **Details**:
    - `TabCanvas` (`QQuickPaintedItem`) inside a vertical `Flickable`:
      - Responsive row layout wrapping measures to available width.
      - Draws string lines (4–8 pitched strings or 6 labeled drum lanes), tuning clef/labels, measure numbers, section markers, time signature, tempo.
      - Draws fret numbers (or drum symbols) with background mask, rhythm stems/beams/dots/triplets/rests, and technique markings (`PM`, `H/P`, `/`, `b`, `~`, `(n)`, ties).
      - Highlights active playhead beat and auto-scrolls the `Flickable` smoothly as playback advances.
      - Supports mouse click to seek to a measure/beat, and **mouse drag across measures** to set whole-measure loop selection (`loopStartMeasure`..`loopEndMeasure`) with accent highlight.
    - `PlayerView.qml`:
      - Top bar: Back to Home, Song Title / Artist, Track selector dropdown, Mixer button, Favorite (`★`) toggle button, Edit Mode toggle (`E`), Tuner toggle (`T`), Save button (`Ctrl+S`).
      - Bottom transport/practice bar: Play/Pause (`Space`), Stop, Audio source toggle (`Original` / `MIDI`), Metronome toggle (`M`), Count-in selector (`Off` / `1 bar` / `2 bars`), Loop toggle (`L`), Speed control (`25%`–`200%`) + Gradual Speedup popover (`Start %`, `+Step %`, `Target %`), Transpose control (`-12`..`+12` with tuning label).
  - **Verify**: `bin/build`, `qmllint`, `omarchy agent look app -- ./build/omariff` (dark + light themes).

---

- [x] **Task 7: MIDI Playback Engine, Track Mixer & Practice Controls**
  - **Goal**: Implement sample-accurate FluidSynth MIDI playback, track mixer, metronome, count-in, looping, speed, gradual speedup, and transpose.
  - **Files**: `src/midiengine.{h,cpp}`, `src/TrackMixerDrawer.qml`, wire into `src/backend.{h,cpp}` and `PlayerView.qml`.
  - **Details**:
    - Initialize `fluid_synth_t` lazily on first playback with `/usr/share/soundfonts/FluidR3_GM.sf2` (report clear UI error if missing).
    - Render stereo float PCM via `fluid_synth_write_float` in a custom `QIODevice` feeding `QAudioSink` (no blocking on GUI thread, sample-accurate playhead).
    - Schedule all tracks' notes with GM program changes, Channel 10 for drums, per-track Mute/Solo/Volume, and `transposeSemitones` (`-12`..`+12`, pitched tracks only).
    - Implement metronome clicks (woodblock/click synth on accented beat 1 + regular beats) and count-in (`Off / 1 bar / 2 bars`, plays once on Play, not between loop repeats).
    - Implement whole-measure looping, speed scaling (`25%`–`200%`), and gradual speedup (auto-increment speed by `stepPct` on each loop wrap up to `targetPct`).
    - Build `TrackMixerDrawer.qml` showing all tracks with instrument name, Mute, Solo, and Volume slider.
  - **Verify**: `bin/build`, `qmllint`, `omarchy agent look app`.

---

- [x] **Task 8: Original Audio (YouTube via `yt-dlp`) & `librubberband` Sync Engine**
  - **Goal**: Play original YouTube audio synced to the tab playhead, with pitch-preserved speed changes and gradual speedup.
  - **Files**: `src/audiosyncengine.{h,cpp}`, wire into `src/backend.{h,cpp}` and `PlayerView.qml`.
  - **Details**:
    - Download & decode asynchronously via `QProcess` (holding `QEventLoopLocker` if needed, cancellable when switching tabs):
      - If `youtubeVideoId` is set, download `https://www.youtube.com/watch?v=<videoId>`.
      - Otherwise fall back to `yt-dlp ytsearch1:"<artist> <title> audio"`.
      - Decode via `ffmpeg` to `~/.cache/omariff/audio/<cacheKey>.wav` (44.1kHz stereo float PCM) and reuse cache on subsequent opens.
    - Map audio timestamps <-> `(measure, beat)` using Songsterr `syncPoints` (piecewise-linear interpolation; linear tempo fallback when no `syncPoints`).
    - Stream decoded PCM through `RubberBand::RubberBandStretcher` (`OptionProcessRealTime`) into `QAudioSink` so speed (`25%`–`200%`) and gradual speedup work without changing pitch.
    - Support count-in before original audio starts, optional metronome click mixed on top, and whole-measure looping.
    - Enforce transpose rule: whenever `transposeSemitones != 0`, automatically switch playback to MIDI and disable Original Audio with a tooltip/status note.
  - **Verify**: `bin/build`, `qmllint`.

---

- [x] **Task 9: Practical Tab Editor & Undo/Redo**
  - **Goal**: Full keyboard-and-mouse tab editing for pitched instruments and drums, with undo/redo and atomic save.
  - **Files**: `src/tabeditor.{h,cpp}`, `src/TrackPropertiesDialog.qml`, update `src/tabcanvas.{h,cpp}`, `src/PlayerView.qml`, `src/backend.{h,cpp}`.
  - **Details**:
    - Command-based Undo/Redo stack (`Ctrl+Z` / `Ctrl+Shift+Z`) + dirty state computed by comparing current document against last saved snapshot.
    - Edit Mode (`E`) cursor rendering on `TabCanvas` + click/arrow/Tab navigation.
    - Pitched editing: digits `0`–`9` (multi-digit `0`–`24` with 500ms buffer), `Delete`/`Backspace`, durations `1`–`6`, `.` dotted, triplet toggle, technique toggles (`P` PM, `H` H/P, `S` slide, `B` bend, `V` vibrato, `L` tie, `G` ghost).
    - Drum editing: click or `Enter`/`X` toggles hit on `(beat, lane)`.
    - Measure operations toolbar/shortcuts: insert measure before/after, delete measure, copy/paste measure.
    - `TrackPropertiesDialog.qml`: edit song title/artist, measure tempo/time signature, track name/instrument/tuning, and add/remove tracks (Guitar, Bass, Drums, Keys).
    - `Ctrl+S` saves to My Tabs (promoting Songsterr tabs to local editable copy); unsaved-changes guard on Back / Close / Quit (`Ctrl+Q`).
  - **Verify**: `bin/build`, `qmllint`, `omarchy agent look app`.

---

- [x] **Task 10: Built-in Microphone Tuner & Final Polish**
  - **Goal**: Add the live microphone tuner drawer and complete final visual & launcher polish.
  - **Files**: `src/tunerengine.{h,cpp}`, `src/TunerDrawer.qml`, `README.md`, wire into `src/backend.{h,cpp}` and `PlayerView.qml`.
  - **Details**:
    - `TunerEngine`: Lazy-opens `QAudioSource` for the selected `QAudioDevice` when the drawer opens and closes it when hidden.
    - Runs YIN / `fftw3` autocorrelation pitch detection off the GUI thread, emitting `detectedFrequency`, `detectedNote`, `centsOffset` (`-50`..`+50`), `inTune` (`|cents| <= 5`), `signalLevel`, and `closestStringIndex`.
    - Defaults to **Song Tuning** (active track's `tuning` shifted by `transposeSemitones`), with a toggle to **Chromatic** mode and a microphone device dropdown.
    - `TunerDrawer.qml`: Compact slide-over drawer (`T` shortcut) with string target pills, smooth cents needle meter, green in-tune glow, and mode/mic selectors.
    - Final pass: verify `bin/build`, `qmllint`, `omarchy agent look app` in dark and light themes (Home, Player, Mixer, Tuner, Shortcuts), reinstall via `cmake --install build --prefix ~/.local`, and write concise `README.md` with shortcuts table.
  - **Verify**: `bin/build`, `qmllint`, `omarchy agent look app` (dark + light), `cmake --install build --prefix ~/.local`.

---

- [ ] **Task 11: Modern UI Redesign (Antigravity-Inspired)**
  - **Goal**: Redesign the app UI with a sleek, modern desktop aesthetic inspired by the Antigravity desktop app while preserving live Omarchy theme tokens, dark/light support, and Hyprland corner rounding.
  - **Files**: `src/Main.qml`, `src/HomeView.qml`, `src/PlayerView.qml`, `src/TrackMixerDrawer.qml`, `src/TunerDrawer.qml`, `src/QuickSearchOverlay.qml`, `src/ShortcutsOverlay.qml`, `src/NewTabDialog.qml`, `src/TrackPropertiesDialog.qml` (and shared QML surface/control styling if introduced).
  - **Template Options** (pending user selection):
    1. **Studio Rail + Floating Pill Dock** — Left slim icon/nav rail, borderless flat layered surfaces with subtle 1px hairlines, airy Home grid, and a floating rounded transport pill dock over the tab canvas.
    2. **IDE Workspace + Unified Right Inspector** — Antigravity-style multi-pane shell with collapsible left library/track sidebar, crisp tab header tabs/breadcrumbs, central recessed canvas, and a unified tabbed right inspector (Mixer / Tuner / Properties) with a slim status bar.
    3. **Focus Deck + Command Strip** — Ultra-minimal single-canvas layout centered on a prominent `Ctrl+K`-style command strip at top, sleek segmented pill switches, spacious card shelves on Home, and a slim docked bottom audio/practice strip with expandable popovers.
  - **Verify**: `bin/build`, `qmllint`, `omarchy agent look app` (dark + `--theme catppuccin-latte` across Home, Player, Edit Mode, Mixer, Tuner, and Shortcuts), and `cmake --install build --prefix ~/.local`.
