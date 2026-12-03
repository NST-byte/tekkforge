# TEKKFORGE

Hardtekk Kick-FX als VST3-Effekt (JUCE 9, CMake, C++20). Kommt als Insert auf den Mixer-Kanal
der Kick: Saturation, Distortion, EQ, Transient, Length, Clipper in einem Plugin.

Aktueller Stand: **Phase 2 (v0.3.0)** – FX-Rack mit Saturation (Tape/Tube/Transistor),
Distortion A + B (Soft Clip, Hard Clip, Overdrive, Foldback, Wavefolder, Rectify, Bitcrush) und
Clipper (Ceiling, Softness, Clip-Anzeige). Kennlinien mit Anti-Aliasing (ADAA) zusaetzlich zum
Oversampling, Transferkurve live im UI. Dazu aus Phase 1: Input/Output/Mix, knackfreier Bypass,
Oversampling 1x–8x mit korrektem Latenz-Reporting, Peak/RMS-Meter.

Default beim Laden: Saturation, Distortion A und Clipper an, Distortion B aus.

## Ordnerstruktur

```
tekkforge/
├─ CMakeLists.txt          Build-Definition, holt JUCE per FetchContent
├─ CMakePresets.json       Presets: vs2022 (Windows), linux (nur Gegencheck)
├─ README.md
├─ .github/workflows/      GitHub Actions: Windows-Build, pluginval, Installer, Release
├─ installer/              Inno-Setup-Skript
├─ src/
│  ├─ PluginProcessor.*    Host-Anbindung: Parameter, Latenz, State, Meter
│  ├─ PluginEditor.*       UI
│  ├─ params/              Parameter-IDs + Layout (APVTS)
│  ├─ dsp/                 DSP ohne UI-Abhaengigkeit
│  │  ├─ TekkEngine.*        komplette Kette: Gain, Oversampling, Rack, Mix, Bypass
│  │  ├─ OversamplingStage.* 1x/2x/4x/8x, linearphasig, Latenz gemessen
│  │  ├─ modules/            Rack-Module: Saturation, Distortion (A/B), Clipper
│  │  ├─ Shapers.h           Kennlinien + Stammfunktionen (ADAA)
│  │  ├─ DistortionCore.h    Kennlinie/Bitcrush mit knackfreiem Typwechsel
│  │  ├─ DspHelpers.h        Tilt-Filter, DC-Blocker, Dry/Wet pro Modul
│  │  ├─ FxModule.*          gemeinsames Interface aller Rack-Module (+ knackfreies Ein/Aus)
│  │  ├─ FxRack.*            Module in umstellbarer Reihenfolge
│  │  └─ DelayLine.h         Latenzkompensation fuer das Dry-Signal
│  └─ ui/                  LookAndFeel, Meter, Rack-Liste, Modul-Ansicht, Transferkurve
└─ tests/                  Unit-Tests (Konsolen-App TekkforgeTests)
```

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
TEKKFORGE taucht unter **Effects** auf (Hersteller TEKKFORGE). Stern setzen, dann ist es im
Mixer in jedem Insert-Slot ueber das Slot-Menue auswaehlbar.

Falls noch der alte Phase-1-Generator in der Plugin-Datenbank steht: der ist mit dem neuen
Plugin-Code ein anderes Plugin und nach dem Scan verwaist. In Manage plugins einfach entfernen.

## Unit-Tests

Werden beim normalen Build mitgebaut (abschaltbar mit `-DTEKKFORGE_BUILD_TESTS=OFF`).
Ausfuehren in der Developer PowerShell im Projektordner:

```powershell
.\build\TekkforgeTests_artefacts\Release\TekkforgeTests.exe
```

Am Ende muss `ALLE TESTS OK` stehen.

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
