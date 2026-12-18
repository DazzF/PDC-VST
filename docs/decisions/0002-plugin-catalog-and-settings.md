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
   - **Rescan** scans the standard VST3 folders (`VST3PluginFormat::getDefaultLocationsToSearch`) into a fresh list that replaces the old one when done, so removed plugins disappear. Most VST3s are read from their `moduleinfo.json` without loading them; the rest must be loaded. The scan runs **on the message thread, one plugin file per timer tick**, because many plugins may only be loaded there: a first version scanned on a background thread and Sylenth1 crashed the process (2026-12-18). The UI stays responsive between files; a slow plugin briefly holds it.
   - **Crash guard:** the scan uses JUCE's dead-man's-pedal file (`scan-in-progress.txt` beside the list). If a plugin crashes Live during a scan, the next scan blacklists it instead of crashing again. Plugins that fail or are blacklisted are counted in the status line.
   - PDC itself is left out of the list (it cannot host itself).
2. **Settings page** in the PDC window, opened by a gear icon at the top right. Layout follows Ableton: section heading with a rule (**Plug-In Sources**), label on the left and control on the right. One row for now: **Rescan Plug-Ins [Rescan]**, with a status line (count, failures, last scan time, or progress and the plugin being scanned).
3. **Plugin picker:** **Load plugin…** opens a panel with a search box (focused) and a list.
   - Empty search: vendors (with plugin counts); clicking one shows its plugins, with a row back to all vendors.
   - Typing: every plugin whose name or vendor contains all the typed words, shown as "Name — Vendor". Enter loads the selected (or first) match; arrow keys move the selection.
   - No scan yet: the panel says so and offers to open Settings.
4. The chain still saves each plugin's full `PluginDescription`, so loading from the catalog changes nothing in saved state.

## Consequences

- Loading a plugin no longer needs the file system; the file chooser is removed.
- Scanning runs inside the DAW's process. The crash guard limits the damage to one crash per bad plugin; an out-of-process scanner would need a helper executable and is left for later.
- Custom scan folders, other formats, and clearing the blacklist are not offered yet; they fit as further rows on the same settings page.
