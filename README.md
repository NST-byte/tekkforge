# TEKKFORGE

Hardtekk Kick- & Snare-Synth als VST3-Instrument (JUCE 9, CMake, C++20).

Aktueller Stand: **Phase 1** – Projekt-Setup, Bus-Layout (4 Stereo-Outs), MIDI-Mapping,
sample-genaues Timing, versionierter State, skalierbares UI-Grundgeruest. Klangerzeugung sind
Test-Blips, die echten Engines kommen ab Phase 2.

## Ordnerstruktur

```
tekkforge/
├─ CMakeLists.txt          Build-Definition, holt JUCE per FetchContent
├─ CMakePresets.json       Presets: vs2022 (Windows), linux (nur Gegencheck)
├─ README.md
├─ src/
│  ├─ PluginProcessor.*    Audio-Thread, Routing, MIDI, State
│  ├─ PluginEditor.*       UI
│  ├─ params/              Parameter-IDs + Layout (APVTS)
│  ├─ engine/              DSP-Engines (Phase 1: TestBlipEngine)
│  └─ ui/                  LookAndFeel, spaeter eigene Komponenten
└─ tests/                  Unit-Tests (ab Phase 2)
```

Geplant ab den naechsten Phasen: `src/dsp/` (Oszillatoren, Envelopes, Filter, Distortion,
Oversampling – UI-unabhaengig), `src/engine/` (KickEngine, SnareEngine, ReverseBassEngine,
RollEngine), `src/presets/`, `src/ui/components/`, `tests/`.

## Einmalig installieren

1. **Visual Studio 2022** (Community reicht). Im Installer Workload
   **"Desktopentwicklung mit C++"** anhaken. Da sind MSVC, Windows SDK und CMake schon drin.
2. **Git for Windows**: https://git-scm.com/download/win (Standardoptionen sind ok).

Pruefen – im Startmenue **"Developer PowerShell for VS 2022"** oeffnen:

```powershell
cmake --version
git --version
```

Beides muss eine Version ausgeben. CMake muss mindestens 3.22 sein.

## Bauen

Alle Befehle in der **Developer PowerShell for VS 2022**, im Projektordner
(da, wo `CMakeLists.txt` liegt), z.B.:

```powershell
cd C:\dev\tekkforge
```

**1. Configure** – erzeugt die VS-Solution in `build\` und laedt JUCE 9.0.6 runter
(nur beim ersten Mal, dauert ein paar Minuten):

```powershell
cmake --preset vs2022
```

**2. Build (Release)** – kompiliert VST3 + Standalone:

```powershell
cmake --build --preset release
```

Optional Debug-Build (langsamer, aber mit Asserts):

```powershell
cmake --build --preset debug
```

Man kann statt Schritt 2 auch `build\TEKKFORGE.sln` in Visual Studio oeffnen und dort bauen.

## Wo landet was

- VST3: `build\Tekkforge_artefacts\Release\VST3\TEKKFORGE.vst3` (das ist ein Ordner, als Ganzes kopieren)
- Standalone: `build\Tekkforge_artefacts\Release\Standalone\TEKKFORGE.exe`

## In FL Studio einbinden

**Variante A – manuell kopieren** (PowerShell **als Administrator**, im Projektordner):

```powershell
Copy-Item -Recurse -Force "build\Tekkforge_artefacts\Release\VST3\TEKKFORGE.vst3" "C:\Program Files\Common Files\VST3\"
```

**Variante B – automatisch nach jedem Build**: Developer PowerShell als Administrator starten und
einmal neu configuren:

```powershell
cmake --preset vs2022 -DTEKKFORGE_COPY_AFTER_BUILD=ON
```

Danach kopiert jeder `cmake --build --preset release` die .vst3 automatisch.

**Wichtig:** FL muss beim Kopieren geschlossen sein (oder das Plugin darf nicht geladen sein),
sonst ist die Datei gesperrt.

Dann in FL: **Options → Manage plugins → Find plugins** (bzw. "Find installed plugins").
TEKKFORGE taucht unter Generators auf (Hersteller TEKKFORGE). Stern setzen, damit es im
Plugin-Browser bzw. "Add" im Channel Rack erscheint.

## pluginval (optional, ab jetzt jederzeit)

pluginval von https://github.com/Tracktion/pluginval/releases runterladen, dann in PowerShell
im Ordner von `pluginval.exe`:

```powershell
.\pluginval.exe --strictness-level 5 --validate-in-process "C:\Program Files\Common Files\VST3\TEKKFORGE.vst3"
```

Am Ende muss `SUCCESS` stehen.

## Installer (automatisch über GitHub)

Bei jedem Push auf `main` baut GitHub Actions (`.github/workflows/build.yml`) auf einem
Windows-Server VST3 + Standalone, lässt pluginval drüberlaufen und erzeugt mit Inno Setup
(`installer/tekkforge.iss`) eine `TEKKFORGE-Setup-<Version>.exe`.

Die Setup.exe liegt danach unter **Releases** im Repo (Tag `v<Version>` aus `CMakeLists.txt`).
Neue Version = `project(TEKKFORGE VERSION x.y.z ...)` in `CMakeLists.txt` hochzählen.

Der Installer kopiert die VST3 nach `C:\Program Files\Common Files\VST3\TEKKFORGE.vst3`,
optional die Standalone-App nach `C:\Program Files\TEKKFORGE`, und trägt einen Deinstaller
unter "Apps & Features" ein.
