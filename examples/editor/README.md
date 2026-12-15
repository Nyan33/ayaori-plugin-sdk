# ToneLamp · optional editor extension 1

ToneLamp is an ABI 2 mono-voice instrument with stereo output. MIDI 24
selects a sine and 25 adds a second harmonic. These are silent switches,
not pitches. Play 69, change the switch and listen for the colour change.
Off releases the playing note, not the switch. Panic and reset clear both.
Level is a regular automatable parameter (ID 2001). Neither the held key nor
the selected switch is written to the preset.

## Try it without a DAW

Copy this directory into a clean folder and point CMake at an installed
SDK **2.1 or later in the 2.x series**. Use an absolute installation path.

~~~sh
KIT=/absolute/path/to/installed
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="$KIT"
cmake --build build --config Release
P="$PWD/build/ToneLamp.ayplug"
"$KIT/bin/ayplug" probe "$P" "$(cat "$P.sha256")"
./build/editor_contract
~~~

For a default Visual Studio x64 build in PowerShell:

~~~powershell
$kit = 'D:\SDK\installed'
cmake -S . -B build -A x64 "-DCMAKE_PREFIX_PATH=$kit"
cmake --build build --config Release
$p = (Resolve-Path build/Release/ToneLamp.ayplug).Path
& "$kit/bin/ayplug.exe" probe $p (Get-Content -Raw "$p.sha256").Trim()
& ./build/Release/editor_contract.exe
~~~

Only use those shortcuts for a **local build you made and trust**.
Probe reports command MIDI 24..25 and two telemetry bytes. The SDK's
ordinary Reed and Trim examples still work without either export.

- [ToneLamp.c](ToneLamp.c) is the processor. Its package contains no UI.
- [Controller.c](Controller.c) is a widget-free example of the companion's
  lifetime and control callbacks, not a native window.
- [Exercise.cpp](Exercise.cpp) links the controller directly to a tiny test
  host. It checks switching visibility, commit, rollback, end of preview
  and meter hand-off. No external editor, GPU or Qt is required or loaded.

The SDK's CLI never opens a GUI. A desktop host can display generic
parameters when there is no compatible companion or its loading has
not been approved.

## Data flow

Include `<ayeditor.h>` from the installed `Ayaori::SDK` target. This
64-bit C interface is **additive**. Its negotiation number 1 is **not**
the instrument ABI 1. Keep exporting `ayaori_plugin_v2(2)`. Never enlarge
`AyPluginV2`, reinterpret an ABI 1 table or add keys to `manifest.json`.

Each optional entry is a separate, externally visible C symbol. Match
the corresponding entry typedef, request `AY_EDITOR_ABI_V1`, return
null for unsupported versions, keep tables and identifiers valid until
unload, and zero reserved fields. The CMake plugin helper already defines
`AY_BUILD_V2` for the DSP. A real companion must also export its entry
(e.g. `extern "C" AY_V2_EXPORT const AyEditorV1* ayaori_editor_v1(uint32_t);`
in a C++ module defining `AY_BUILD_V2` and including both headers).

| Approved module | Optional symbol | Result |
| --- | --- | --- |
| Processor | `ayaori_keys_v1` | `AyKeysV1`: one inclusive range of ordinary MIDI command keys, 0 to 127. |
| Processor | `ayaori_telemetry_v1` | `AyTelemetryV1`: processor ID, exact byte count (1–256) and a bounded snapshot callback. |
| Separate companion | `ayaori_editor_v1` | `AyEditorV1`: matching processor ID, meter byte count or zero, window lifetime callbacks. |

Query extensions off the audio thread, only after approving and validating
the processor. The source-level reference host exposes `Module::keys()`
and `Module::telemetry()`; absent or incompatible descriptors are ignored.
A command is a timed MIDI note, not a second track, scale degree or pitch
slide. Keep its absolute number when transposing or snapping music.
Order commands before attacks at the same sample. For a seek, restore the
performance that led to that point (for example by rendering from the
beginning on a worker), not just the preset.

Call `Instance::capture()` immediately after successful processing, on
the same thread, without racing control operations. Zero means no complete
snapshot. Publish only the exact byte count by value using a bounded
handoff. Never send the instance, its pointers or live audio buffers to the
window. ToneLamp uses byte 0 for bright mode and byte 1 for an active
voice. This two-byte format is private to this example, not a host mapping.
A companion that needs meters must agree with the DSP's byte count.

On the UI thread, supply a live `AyEditorHostV1`. Its callback context must
outlive `destroy`. Copy any asset while `create` runs; never retain its
borrowed pointer. Keep the created window hidden until `show`. A second
show raises it. Close hides it and must be repeatable. Cancel incomplete
edits and release that panel's preview on close. Destroy once with the
UI loop still alive, before unloading the companion, never reentrantly
from a callback. Neither toolkit objects nor exceptions cross the ABI.

Read values in the processor's plain units. Emit
`BEGIN(old) → SET(value)* → END(final)` for a single undo step or
`CANCEL(old)` to revert. The host owns the patch. Preview uses nonzero
editor-local IDs with positive velocity to start, zero to stop. A real
host allocates noncolliding voice IDs and keeps preview ownership separate
from transport. The exercise only tracks ownership; it has no audio device.

## Optional Studio sidecar

The following is the desktop **qt6-widgets** profile, not a requirement
for a valid ABI 2 processor. Build the companion separately with a compatible
Qt runtime, platform and architecture. The core packaging helper produces
only the DSP and its normal manifest. For a genuine window attach a
[companion module](../effect/README.md) with `ayaori_add_editor` (SDK 2.2).
Optionally include an original self-contained GLB. The result has a separate
`editor.json` in the same `Target.ayplug/` directory. Do not copy the
headless exercise there. Illustrative field names (the bracketed digests
below are **not valid pins**):

~~~json
{
  "format": "ayeditor",
  "abi": 1,
  "id": "org.example.instrument",
  "backend": "qt6-widgets",
  "processorSha256": "<DSP digest>",
  "module": "InstrumentEditor.so",
  "sha256": "<companion digest>",
  "asset": "resources/instrument/panel.glb",
  "assetSha256": "<asset digest>"
}
~~~

Use exactly these nine fields for an editor with a model. SDK 2.2 also
defines a **seven-field** form: omit **both** `asset` and `assetSha256`
for editors with no model, passing a null asset pointer and zero bytes.
Do not use empty strings, placeholders, or either field alone. Older hosts
may not recognize this form; the DSP manifest and editor C ABI are unchanged.
Both forms fit in at most 4096 UTF-8 bytes. The ID and processor digest must agree with the main manifest. Use a distinct simple
editor basename, matching the DSP suffix (`.dll` on Windows, `.so` on
Linux). Under `resources/` allow up to five subfolders and one `.glb`;
use ASCII letters, digits, underscores and hyphens in names. Keep each
binary and asset between 1 byte and 32 MiB. Hash the final bytes separately
with SHA-256, 64 lowercase hex characters each. Moving to a different
build requires fresh validation and consent.

A directory scan is metadata-only. Show the path, ID and independent
fingerprints before loading code. Approve a companion and its artwork
separately from the processor. A manifest, sidecar or checksum shipped by
an unknown source is not proof of trust. Use canonical, immutable local
copies, reject links and mismatches, and never let a project choose an
executable. Native modules execute in-process, even at library open.
This contract is not a sandbox, an installer or a signature scheme.

Example and SDK: GPL-3.0-only. No graphical assets are included.
