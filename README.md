# Ayaori Native SDK 2.2

Build an instrument in C, put a C++ effect after it and hear the result without installing a DAW. **Reed** is an eight-voice synth with note-specific pitch glides. **Trim** has two audio inputs, independent left/right gain and a polarity switch. Both run in the same small offline host.

This is a native **AyPlug** development kit, not VST, a Windows translator or an installer for the main editor. The offline reference CLI and tests are included here; the production loader and editor belong to [Ayaori Studio](https://github.com/Nyan33/ayaori). See [ORIGIN.md](ORIGIN.md) for the initial source revision.

## Which version?

- **[v2.0.0](https://github.com/Nyan33/ayaori-plugin-sdk/tree/v2.0.0)** remains the baseline for existing DSPs and the native ABI 2 manifest. A project that pins that release does not need to migrate. The frozen ABI 1 header still belongs to the original instrument loader, not the ABI 2 CLI.
- **2.1.0** adds portable, per-module state and the optional [editor extension](examples/editor/README.md). These features require the newer headers. Use [the existing CMake target](examples/README.md) with `find_package(AyaoriSDK 2.1 REQUIRED CONFIG)` if you depend on them. Nothing here changes the numeric processor ABI or forces a graphical dependency.
- **2.2.0 in this tree** introduces [common single-module presets](PRESETS.md) and optional [indexed media](examples/media/README.md), [whole-patch](examples/state/README.md) and [generated bank](CONTRACT.md#generated-bank-editor-service-sdk-22) services. Request `find_package(AyaoriSDK 2.2 REQUIRED CONFIG)` to use them. Existing processors, manifests and ordinary editors need no changes.
- For reproducible builds, pin the exact tested source revision. The CMake package version is not a release tag, a module version or a trust grant.

## First sound

From the repository root, use a 64-bit C11/C++20 toolchain and CMake 3.20 or newer. No downloads, Qt, audio device, other repositories or SDK registration are required.

~~~sh
cmake -P verify.cmake
~~~

The script builds the host, runs CTest, installs the kit into the build directory and builds the installed examples as **separate projects**. It checks the controller, media and patch editor examples, runs an external MIDI-driven effect, and probes ToneLamp, then opens Reed and Trim. It saves the pair, starts a new process and compares two WAV files byte for byte. Open the **Listen** path printed at the end: two bars and a release tail, 204,000 stereo frames at 48 kHz. A new demo folder is created on each run.

To choose a generator or directory:

~~~sh
cmake -DOUT=build-sdk -DGENERATOR=Ninja -DJOBS=4 -P verify.cmake
~~~

Use a clean output directory when changing platforms or generators. For Visual Studio use a current MSVC x64 developer prompt and the default generator. Local native packages run **inside your process**. Build and inspect sources you trust; a manifest and a hash from an unknown package are not credentials.

## Change the sound

Linux, after the single-config build above:

~~~sh
H="$PWD/build-sdk/installed/bin/ayplug"
P="$PWD/build-sdk/consumer"
S="$P/Reed.ayplug"; F="$P/Trim.ayplug"
A="$(cat "$S.sha256")"; B="$(cat "$F.sha256")"

"$H" list "$P"
"$H" probe "$S" "$A"
"$H" probe "$F" "$B"
"$H" render "$S" "$A" "$F" "$B" dry.wav --set source 1002 0.1 --save dry.aypair
"$H" render "$S" "$A" "$F" "$B" again.wav --load dry.aypair
"$H" render "$S" "$A" "$F" "$B" move.wav --load dry.aypair \
    --at 48000 source 1002 0.95 --at 96000 insert 3002 0.25
~~~

Windows PowerShell, after the multi-config Release build:

~~~powershell
$H = (Resolve-Path build-sdk/installed/bin/ayplug.exe).Path
$P = (Resolve-Path build-sdk/consumer/Release).Path
$S = Join-Path $P Reed.ayplug
$F = Join-Path $P Trim.ayplug
$A = (Get-Content -Raw "$S.sha256").Trim()
$B = (Get-Content -Raw "$F.sha256").Trim()
& $H list $P
& $H probe $S $A
& $H render $S $A $F $B take.wav --set source 1002 0.9 --set insert 3002 0.6 --save sound.aypair
& $H render $S $A $F $B repeat.wav --load sound.aypair
Get-FileHash take.wav,repeat.wav
~~~

Pins above come from **your own local build**. A scan reads only metadata; a probe or render explicitly loads the selected binaries. Choose new output names: the host refuses an existing WAV or preset. The pair stores initial controls, not transport position, voices or later automation; pass timed edits again when repeating a performance. A pair never chooses an executable. A plugin that declines MIDI receives no example notes.

## Inspect optional capabilities (2.1+)

`ayplug probe` reports a processor's silent MIDI range and telemetry size if it offers them. The [ToneLamp walkthrough](examples/editor/README.md) shows how two note commands change a single voice. After verification, the local ToneLamp package is in `build-sdk/lamp/` (or `build-sdk/lamp/Release/` for a multi-config build). The probe never opens a companion library; a real native window needs its own host and explicit permission.

## Keep one sound with its package (2.2)

With the same local build and variables as above, choose **new** filenames.
On Windows use a writable local drive other than C:. No files or folders
are created by `paths`, and the listed paths are not a write test.

~~~sh
"$H" paths "$S"
"$H" render "$S" "$A" "$F" "$B" bright.wav --set source 1002 0.9 --save-preset source Bright.aypreset
"$H" render "$S" "$A" "$F" "$B" recall.wav --load-preset source Bright.aypreset
~~~

~~~powershell
& $H paths $F
& $H render $S $A $F $B soft.wav --set insert 3002 0.6 --save-preset insert Soft.aypreset
& $H render $S $A $F $B recall.wav --load-preset insert Soft.aypreset
~~~

For instance, this gives you `Reed.ayplug` and
`Reed.ayplug.data/org.ayaori.reed/Presets/Bright.aypreset` beside each
other. Move both folders together. Only the chosen module's initial
settings go into its file. You may load one named preset for each module
in the same render. Use `--load-factory` for a named factory preset.
For project media use `--project` and `--bank`; a SoundFont always stays
external. For Kinu and NoRef, [Save with audio](PRESETS.md#portable-banks-and-factory-recall)
explicitly adds a deduplicated playback bank beside the presets. The
preset **alone** does not include that audio. To store *both* sounds and their bank references,
keep using `--save` and `--load` with `.aypair`.

Supply a single `.aypreset` filename, not a path. Existing presets are
never replaced, uploaded or migrated. The host prints the file it opened
or created. If a folder is read-only, on C: or linked, move the installation
to writable local storage. There is no AppData fallback.
See [host-side storage](CONTRACT.md#portable-user-data-host-only).

## Write a module

Copy [examples](examples/) somewhere outside this checkout. See the [authoring guide](examples/README.md) and [ABI contract](CONTRACT.md). The installed kit includes plain C headers, a relocatable CMake config and the CLI. The reference host and catalog implementations are in this source directory.

| Job | Entry point |
| --- | --- |
| Metadata-only inventory for an app | [catalog.hpp](catalog.hpp), [catalog.cpp](catalog.cpp), [example manifest](fixtures/Reed.json) |
| ABI and optional author helpers | [ayplug_v2.h](include/ayaori/ayplug_v2.h), [aycheck_v2.h](include/ayaori/aycheck_v2.h), [aystate_v2.h](include/ayaori/aystate_v2.h) |
| Optional editor ABI, C processor and C++ host exercise | [ayeditor.h](include/ayaori/ayeditor.h), [ToneLamp](examples/editor/README.md) |
| External effects, MIDI routing and Qt companion packaging | [PulseGate](examples/effect/README.md), [CMake helper](cmake/Editor.cmake) |
| Indexed media, selection, relink and audition | [ay_editor_media_v1.h](include/ayaori/ay_editor_media_v1.h), [checks](include/ayaori/aycheck_editor_media_v1.h), [picker example](examples/media/README.md) |
| Generated playback banks, private copies, reopen and relink | [ay_editor_bank_v1.h](include/ayaori/ay_editor_bank_v1.h), [checks](include/ayaori/aycheck_editor_bank_v1.h), [reference exercise](tests/editor_bank.cpp) |
| Atomic patch replacement, stale edit detection and Undo | [ay_editor_state_v1.h](include/ayaori/ay_editor_state_v1.h), [checks](include/ayaori/aycheck_editor_state_v1.h), [Reed example](examples/state/README.md) |
| Per-package user data, explicit saves only | [plugin_data.hpp](include/ayaori/plugin_data.hpp), [storage rules](CONTRACT.md#portable-user-data-host-only) |
| Trust check, control and rendering | [host.hpp](host.hpp), [sequence.hpp](sequence.hpp) |
| Common instrument/effect presets | [aypreset.hpp](include/ayaori/aypreset.hpp), [file format and migration](PRESETS.md) |
| Asynchronous project banks and preset pair | [media.hpp](media.hpp), [preset.hpp](preset.hpp) |
| Tests, including callback allocation instrumentation | [tests](tests/) |

### Sample-based instruments

For a module implementing the optional media contract, import the **bank file in that module's own format**, not an executable or an arbitrary WAV. Use an existing local project folder. Replace the source and its pin in the shell example with your trusted sampler build.

~~~sh
KEY="$("$H" import "$PROJECT" "$BANK_FILE")"
"$H" render "$S" "$A" "$F" "$B" sample.wav --project "$PROJECT" \
    --bank source "$KEY" --save sampler.aypair
"$H" render "$S" "$A" "$F" "$B" recalled.wav --project "$PROJECT" --load sampler.aypair
~~~

Copy the project's media directory as well as the preset. The hash identifies content, not authority to load code. The instrument decides how to validate the bank and which keys it responds to.

A GUI can optionally show indexed programs with the [media editor service](CONTRACT.md#media-editor-service-sdk-22). Its availability is independent of the processor's existing bank support. A console host can bind a bank without loading a companion.

### Platforms

Build **per target**. The CMake helper supports Linux x86-64/arm64, Windows x64, Android arm64. Android development builds can cross-compile without an APK:

~~~sh
cmake -S . -B build-sdk-arm64 -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE="$ANDROID_NDK_HOME/build/cmake/android.toolchain.cmake" \
  -DANDROID_ABI=arm64-v8a -DANDROID_PLATFORM=android-26 \
  -DANDROID_STL=c++_static -DANDROID_SUPPORT_FLEXIBLE_PAGE_SIZES=ON \
  -DCMAKE_BUILD_TYPE=Release
cmake --build build-sdk-arm64 --parallel 2
~~~

This builds target modules and a command-line host only. It does not install an application or grant permission to execute files on a phone. An Android app should ship reviewed matching modules with the build. Do not copy a Windows DLL or run a desktop module scan on Android.

### License

The kit, host, C helpers, examples and documentation are [GPL-3.0-only](LICENSE). No separate proprietary SDK exception is granted here. If redistributing these examples or a kit binary, provide the matching source, scripts, text of the license and notices; a package directory is a local build product, not a complete distribution. Preserve third-party rights separately. Your own audio does not automatically acquire the code's license.
