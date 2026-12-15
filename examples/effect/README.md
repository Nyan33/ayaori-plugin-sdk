# PulseGate: an external stereo effect with optional MIDI and editor

PulseGate normally mutes stereo input, opens on note-on and closes after
the last overlapping note-off. Its `Gate` switch (stable ID 4101) selects
Through (0) or Gated (1). The hard edges make this a timing exercise, not a
production noise gate. It tracks up to 32 simultaneous note placements;
excess note-ons are ignored. It has **no bank** and needs no editor to run.

## Build from the installed SDK

Use two new, local build directories. With an installation prefix in
`KIT`, the DSP alone needs CMake 3.20, a C11 compiler and the SDK:

~~~sh
cmake -S "$KIT/share/AyaoriSDK/examples/effect" -B gate -DAyaoriSDK_DIR="$KIT/lib/cmake/AyaoriSDK" -DCMAKE_BUILD_TYPE=Release
cmake --build gate --config Release
~~~

For a real modeless Qt Widgets editor, use a matching Qt 6.5+ desktop
development kit and C++20 at **build** time:

~~~sh
cmake -S "$KIT/share/AyaoriSDK/examples/effect" -B gate-ui -DAY_EFFECT_QT_EDITOR=ON -DAyaoriSDK_DIR="$KIT/lib/cmake/AyaoriSDK" -DCMAKE_BUILD_TYPE=Release
cmake --build gate-ui --config Release
ctest --test-dir gate-ui -C Release --output-on-failure
~~~

The optional test uses Qt's offscreen platform, checks the packaged
companion against a separate trusted build, opens it, clicks Gate, checks
a rejected edit, closes and reopens the same handle. It is not a Studio
installation or live device test. The companion uses normal QWidget
painting, no GPU, external viewer, helper process or 3D resource. At
runtime the *desktop host* must supply compatible Qt libraries and the
platform plugin. Do not copy a second Qt runtime into the instrument.

For your own target, create the processor with `ayaori_add_plugin` and
the editor as a separate `MODULE`, then attach it in the same directory:

~~~cmake
add_library(PulseGateEditor MODULE Editor.cpp)
target_link_libraries(PulseGateEditor PRIVATE Qt6::Widgets)
ayaori_add_editor(PulseGate TARGET PulseGateEditor)
# For an editor that consumes one self-contained model instead:
# ayaori_add_editor(MySynth TARGET MySynthEditor ASSET artwork/Panel.glb)
~~~

The helper links Ayaori::SDK, sets `AY_BUILD_EDITOR`, and ships the editor
in the processor bundle with the [7- or 9-field sidecar](../editor/README.md#optional-studio-sidecar).
In the companion include `ay_editor_export.h` and place `AY_EDITOR_EXPORT`
on each C entry point. Never define `AY_BUILD_V2` there: it would also
request a processor export on Windows. Do not link the processor into
the editor. Build into a clean directory before distributing a bundle;
the packager never deletes unrelated files. Hash final bytes after any
signing or stripping. A hash binds bytes, not authorship or trust.

## Render through the installed CLI

Substitute absolute paths and independently trusted DSP pins. Only for
these locally built examples, the adjacent `.sha256` files are convenient
copies of those pins. A multi-configuration generator may add `Release/`.
With `S` and `A` pointing to Reed and its DSP hash:

~~~sh
G="$PWD/gate/PulseGate.ayplug"
"$KIT/bin/ayplug" render "$S" "$A" "$G" "$(cat "$G.sha256")" cue.wav \
  --insert-note 12000 12000 0 64 110 --insert-note 23000 13000 1 69 100 \
  --at 48000 insert 4101 0
~~~

The effect gets two notes independently of the instrument phrase. The
first 12,000 samples are silent, the gate stays open through the overlap
until sample 36,000, and automation passes the continuous signal from
48,000. The five values are sample start, length in samples, MIDI channel
0–15, key 0–127, velocity 1–127; the release must lie inside this test cue.
Sending notes to a non-MIDI effect is rejected. Notes are performances,
not preset state.

## Host mapping for MIDI-follow pitch effects

* Filter the FX picker by the validated effect role, not by whether a
  processor receives MIDI. Feed distinct stereo input and output buffers
  on the selected insert. An effect is never an instrument track.
* Route matching-port MIDI Out notes only to explicitly connected
  MIDI-capable instances. The host resolves ports; the ABI event lane
  is a channel, **not** a port. Use collision-free placement IDs, stable
  same-sample order and block-local offsets. Send the appropriate releases
  or panic when a routing source disappears. Disable leaves no stuck note.
* Publish parameters and project state for the specific slot, not the
  plugin ID alone. Keep slot enable, wet/dry, order, latencies and port
  routing in the host. A companion may update controls via the existing
  editor v1 gestures. It does not own the audio graph or live instance.
* Opening a slot should show or raise that slot's separately approved
  companion. Closing the window must not unload the processor. No editor,
  no trust or a rejected sidecar must leave the approved DSP and generic
  parameter controls available; never require a bank or a 3D asset.
