# 0002: Choose plugins from a scanned catalog, with a settings page for scanning

Status: accepted · Dec 18, 2026

## Context

Until now, **Load plugin…** opened a file chooser and the user had to find each `.vst3` on disk. That is slow and unlike any DAW. The user asked for a gear icon that opens a settings page modelled on Ableton Live's (Settings › Plug-Ins), with, for now, only the option to scan for plugins, and for plugins to be chosen from what was scanned. Some users have hundreds of plugins, so choosing must offer search.

Decisions taken with the user on 2026-12-18:

| Question | Choice |
| --- | --- |
| How to choose a plugin | Grouped by vendor, **with search** |
| Where settings appear | In the PDC window (the gear swaps the chain view for settings; Done goes back) |
| First scan | Only when the user clicks Rescan; Load plugin… points to Settings until then |

## Decision

1. **Plugin catalog** (`pdc::PluginCatalog`), one per process, shared by every PDC instance (`juce::SharedResourcePointer`).
   - Holds a `juce::KnownPluginList` saved to `%APPDATA%\OTG\PDC\plugins.xml` (macOS: `~/Library/Application Support/OTG/PDC/plugins.xml`), with the time of the last scan. Scan once; every set and instance uses it.
   - **Rescan** scans the standard VST3 folders (`VST3PluginFormat::getDefaultLocationsToSearch`). Plugins already listed whose files have not changed since are kept without being read again; new and changed files, and files that failed last time, are read. The new list replaces the old one when done, so removed plugins disappear.
   - **Out-of-process scanning** (revised 2026-12-18, see below): each plugin file is read by **PDC Scanner** (`PDCScanner.exe`, `src/scanner/ScannerMain.cpp`), a small helper program shipped inside `PDC.vst3` (Windows: beside the plugin binary in `Contents/x86_64-win`; macOS: `Contents/Helpers/PDCScanner.app`). PDC runs `PDCScanner --scan <file> <output.xml>`; the helper loads the plugin, writes its descriptions and exits. A crash, a non-zero exit code, no output, or more than 60 s counts as a failed file. A plugin that crashes or hangs takes down the helper, never the DAW.
   - Up to 4 helpers run at once. A timer on the message thread starts them and collects their results, so PDC never waits on a plugin and its window stays responsive.
   - Files that failed are counted in the status line and saved in the list for information; every Rescan tries them again.
   - PDC itself is left out of the list (it cannot host itself).
2. **Settings page** in the PDC window, opened by a gear icon at the top right. Layout follows Ableton: section heading with a rule (**Plug-In Sources**), label on the left and control on the right. One row for now: **Rescan Plug-Ins [Rescan]**, with a status line (count, failures, last scan time, or progress and the plugin being scanned).
3. **Plugin picker:** **Load plugin…** opens a panel with a search box (focused) and a list. It offers **effects only** (added 2026-12-19 at the user's request): instruments are scanned and kept in the list but not offered, as PDC hosts an effect chain, and Settings says how many are not shown.
   - Empty search: vendors (with plugin counts); clicking one shows its plugins, with a row back to all vendors.
   - Typing: every plugin whose name or vendor contains all the typed words, shown as "Name — Vendor". Enter loads the selected (or first) match; arrow keys move the selection.
   - No scan yet: the panel says so and offers to open Settings.
4. The chain still saves each plugin's full `PluginDescription`, so loading from the catalog changes nothing in saved state.

## Consequences

- Loading a plugin no longer needs the file system; the file chooser is removed.
- PDC ships two binaries: the plugin and PDC Scanner. An installer, and code signing on macOS, must include the helper. If it is missing, Settings says so and no scan runs.
- Each file costs a process start, so a first scan takes longer than in-process; later scans read only what changed.
- Custom scan folders, other formats, and a full rescan of unchanged files are not offered yet; they fit as further rows on the same settings page.

## Revision 2026-12-18: why the scan left the DAW's process

The first version scanned inside the DAW, one file per timer tick, with JUCE's dead-man's-pedal file as a crash guard. In Live the first Rescan crashed Live (access violation). Two causes:

1. **Overlapping scans.** Sylenth1 runs a message loop while it loads, so the scan timer fired again and started loading the next plugin (iZotope Tonal Balance Control 3) before Sylenth1 had finished; the crash guard held both files at once. A re-entry guard fixed that.
2. **Plugins that crash when read in a host.** With the guard in place, a scan outside Live still crashed once on each of 7 plugins: Sylenth1, BEATMAKER, and Steinberg Retrologue, Padshop, HALion Sonic, Groove Agent SE and Backbone. In-process, each would crash Live once before the crash guard skipped it.

Live and other DAWs read plugins in a separate process for this reason, and PDC now does the same.

