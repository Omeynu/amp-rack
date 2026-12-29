# Building from source

## Requirements

- Windows 10 or 11
- Visual Studio 2022 or its Build Tools, with the **Desktop development with C++** workload
- CMake 3.24 or later
- NSIS 3, only to build the installer

CMake downloads JUCE at a pinned commit.

## Build and test

```bat
cmake -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --target Rack RackTests --parallel
ctest --test-dir build -C Release --output-on-failure
```

The app is `build\Rack_artefacts\Release\Rack.exe`.

## Build the installer

```bat
makensis /DVERSION=0.3.0 /DEXE=%CD%\build\Rack_artefacts\Release\Rack.exe /DSORTIE=%CD%\build\Rack-setup.exe paquets\rack.nsi
```

## Try the app without a commercial plugin

The repository includes fake plugins for testing:

```bat
cmake -B build -DRACK_FAUX_PLUGINS=ON -DRACK_DOSSIER_PRESETS=C:/path/to/presets
cmake --build build --config Release
```

Copy the resulting `.vst3` files into your VST3 folder.

## Code layout

Names and comments are in French.

| Files | Role |
|---|---|
| `src/Main.cpp` | window, plugin loading, menus |
| `src/Onglets.h`, `src/Commandes.h` | plugin tabs, top bar |
| `src/Panneau.h`, `src/Filtres.h` | preset list and filters |
| `src/Presets.h` | reads and analyzes presets, applies them to a plugin |
| `src/Plugins.h`, `src/Icones.h`, `src/IconeWindows.cpp` | plugin detection, names, icons |
| `src/Studio.h`, `src/Audio.h` | audio engine: loops, metronome, recording |
| `src/Sessions.h`, `src/Pedalier.h` | sessions, export, MIDI pedals |
| `src/VueStudio.h`, `src/Reglages.h`, `src/Style.h` | Studio row, audio settings, look |
| `src/Cadrage.h` | window size around the plugin |
| `src/Accordeur.h`, `src/VueAccordeur.h` | tuner: pitch detection and tunings, display |

The audio thread runs `Studio::traiter`. Code called from there must never allocate memory, take a lock or wait.
