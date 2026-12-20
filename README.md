# PDC-VST

A VST3 host plugin that keeps time-dependent effects in step after latent plugins. It hosts a chain of plugins and feeds each one a sidechain, MIDI triggers and song position delayed by the latency ahead of it.

See the [problem statement](docs/problem-statement.md) for the full background and design, and the [project journal](docs/journal.md) for a dated record of everything done, decided and found.

## Install

Download `PDC-<version>-Windows-x64.zip` from [Releases](https://github.com/DazzF/PDC-VST/releases), quit your DAW, and copy the `PDC.vst3` folder into `C:\Program Files\Common Files\VST3`. In Live it appears under Plug-Ins › OTG › PDC; click PDC's gear, then **Rescan**, to list your effects. Windows 64-bit only for now. The release binary includes JUCE and is distributed under AGPLv3 (see [Licence](#licence)).

## Layout

| Folder | Contents |
| --- | --- |
| `docs/` | Problem statement, research, test plans and decision records |
| `docs/research/` | Dated research notes, one per question |
| `docs/test-plans/` | Hands-on tests in Live 12 and other hosts |
| `docs/decisions/` | Architecture decision records (ADRs) |
| `src/host/` | Host mode: hosts the chain and applies per-plugin timing |
| `src/sender/` | Sender mode (v2): sends audio from trigger tracks to the host |
| `src/common/` | Code shared by both modes (timing, delay lines, registry) |
| `profiles/` | Host profile data files (wording, defaults, chain direction per DAW) |
| `tests/` | Unit and timing tests |
| `tools/` | Build scripts and measurement helpers |

## Building

Needs CMake 3.22+ and a C++20 compiler (Visual Studio 2026 Build Tools on Windows, Xcode on macOS). JUCE 8.0.13 is downloaded automatically, or point `PDC_JUCE_DIR` at a local copy.

```powershell
cmake -S . -B build -G "Visual Studio 18 2026" -A x64 -DPDC_JUCE_DIR=C:/Development/JUCE-8.0.13
cmake --build build --config Debug
.\build\tests\PdcTests_artefacts\Debug\PdcTests.exe
```

The VST3 is written to `build/PdcHost_artefacts/<config>/VST3/PDC.vst3`. Copy it to `C:\Program Files\Common Files\VST3`, or point Live's VST3 Plug-In Custom Folder at that build folder. Live lists it as **PDC** by **OTG** (Plug-Ins › OTG). It was called "PDC Host" by "PDC-VST" until 2026-12-18; the VST3 class ID did not change, so sets saved with the old name still load it. The docs still call it PDC Host.

## Status

Scaffold. The chain, per-slot timing correction and unit tests work. Plugins are chosen from a scanned list of VST3 effects, grouped by vendor and searchable; a gear opens Settings, where **Rescan** reads the plugins in a separate helper process (PDCScanner, shipped inside `PDC.vst3`) so a plugin that crashes cannot take Live down ([ADR 0002](docs/decisions/0002-plugin-catalog-and-settings.md)). The host lists each slot's latency and offsets, and saves and recalls its chain with the Live Set; plugins that are not installed are kept as pass-through placeholders so their settings are not lost. Slots can be bypassed (latency kept, so timing does not change), removed, and reordered by dragging. **Tested in Live 12.4.17 with Pro-MB → ShaperBox 3: all 12 v1 acceptance checks pass** ([TP-06](docs/test-plans/TP-06-reference-case-with-host.md)); the tempo-sync offset Live leaves after latent plugins is corrected to within ±1 sample ([TP-04](docs/test-plans/TP-04-shifted-song-position.md)). Changes inside the host (adding, removing, reordering, bypassing, or editing a hosted plugin) mark the Live set as modified. Not done yet: the horizontal rack layout, host profiles, and macOS testing. The design is in [ADR 0001](docs/decisions/0001-graph-with-slot-wrappers.md).

## Licence

PDC Host's own source code is under the [MIT licence](LICENSE). It is built with [JUCE](https://juce.com), which is not part of this repository and has its own licence (AGPLv3, or a commercial JUCE licence): anyone distributing a built PDC binary must meet JUCE's terms. JUCE includes the Steinberg VST3 SDK, which is under its own licence.
