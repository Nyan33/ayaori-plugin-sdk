# AyPlug ABI 2 reference

## Version boundary

ABI 1 is frozen for the first-party chip instruments. It has no audio input and uses the existing ayaori_plugin(1) entry. Never cast its table to ABI 2, even if sizes happen to match. The ABI 2 symbol is **ayaori_plugin_v2**. It accepts exactly version 2; reject every other request with a null pointer. Other ABI versions or new struct layouts require explicit negotiation, not guessing by product version. The host does not adapt VST or load a project-specified path.

All targets are 64-bit, naturally aligned platform C, 32-bit binary floats, terminated UTF-8 strings. The [C/C++ contract test](tests/layout.h) checks sizes and offsets. The immutable descriptor lives until unload. All reserved fields must be zero. No exceptions, Qt objects or C++ containers cross this boundary. Only the module destroys its own instance. A module remains loaded through its last instance; an owner retires instances off the audio thread.

## Manifest and discovery

A package is a directory named **Target.ayplug**. Its manifest.json is a flat, UTF-8 JSON object, at most 4096 bytes. Example values in [Reed.json](fixtures/Reed.json) and [Trim.json](fixtures/Trim.json) are parser fixtures, not trusted pins. Order and JSON whitespace are immaterial; all 13 properties are mandatory, unique and case sensitive. No additional properties in this revision.

| Fields | Rules |
| --- | --- |
| format, abi | String ayplug, integer 2 |
| id | At least three dot-separated lower-case ASCII segments; each starts with a letter, continues with letters/digits/hyphens, never ends with a hyphen. Maximum 127 bytes. |
| name, vendor | Single-line printable UTF-8, 1–96 bytes. The CMake writer uses a narrower ASCII build alphabet. |
| version | String of three decimal integers, each 0–65535 without leading zeroes. Not the ABI or preset version. |
| role, inputs, outputs | instrument: 0 and 2. effect: 2 and 2. Numbers, not strings. |
| midi | Boolean; either role may accept or decline note messages. |
| target | linux-x86_64, linux-arm64, windows-x86_64 or android-arm64. |
| module | Exactly Target.so or Target.dll on Windows. The basename matches the directory stem, starts with an ASCII letter, uses only letters, digits, underscore and hyphen, up to 63 characters. No relative paths. |
| sha256 | Exactly 64 lowercase hex characters, digest of the module bytes only. |

Use **catalog** on one explicit canonical directory, off-thread. It examines at most 4096 immediate entries, no recursion. It reads a bounded manifest and checks file types; it never hashes, parses or loads module binaries. Show names as plain text, not markup. Status and reason codes distinguish candidates from incompatible, duplicate, malformed and legacy entries. A duplicate ID on one target cannot be auto-selected. ABI 1 labels are only provided for the existing Nessie and Ginny package identities; use their original loader.

**A successful scan is not permission to load.** Supply an explicit canonical local package path and an independent trusted SHA-256 from the build you controlled. The reference loader rechecks the manifest, module digest (maximum 32 MiB), ABI, callbacks, identity and parameter table. Native code can run at library open, before descriptor validation. Use immutable, private build directories free from outside writers; this is not a security sandbox, signature, race-proof deployment mechanism or validator of system dependencies. A hash file supplied by someone else is not trust. Do not automatically load from a catalog, preset, attachment or network location.

## Audio and event contract

- One instance, one owner. Create at 8000–192000 Hz. In the base table only process and reset run on the audio thread. An opted-in snapshot callback has the same processing-thread restrictions. No allocation, release, I/O, UI calls, locks, logging, waits or lazy resource preparation there. All other operations, including serialization, binding and destruction, require exclusive access on a control/worker thread.
- Each block contains 1–256 frames, absolute start position, distinct stereo interleaved binary32 buffers, and 0–256 sorted events. Input is read-only and null only for an instrument. Output is fully overwritten. Validate before mutating state. Return AY_OK on success, AY_INVALID for bad input and AY_BUSY for bounded overload. The host silences a valid distinct output on failure. The reference chain stops until explicitly restarted.
- Each event occurs **before** frame i, where 0 ≤ i < frames. Relative frame offsets restart every block; never round each delta independently. Ties in the reference scheduler use panic, note-off, automation, command note-on (if declared), ordinary note-on, glide and then original order. Simultaneous commands use ascending MIDI number, so the highest is last. Preflight rejects more than 256 events in any 256-frame window. Use positive gates. The Notes helper translates chronological, complete three-byte MIDI Note On and Off, including velocity-zero Off and FIFO overlap pairing. It rejects non-note messages. It is not a hardware MIDI adapter, SMF parser or CC router.
- AY_ON: MIDI channel 0–15 in lane, unique nonzero placement ID, absolute MIDI pitch 0–127, velocity (0,1]. AY_OFF uses matching lane and ID; releasing a stolen voice must not release its replacement. AY_GLIDE requires both MIDI and GLIDE flags: change just that voice toward the absolute pitch over a positive frame duration without restarting its envelope. Reed interpolates linearly in semitones, carries the move across blocks and omits partials above Nyquist. Other than AY_ON velocity and AY_GLIDE duration, those two fields are zero.
- AY_PARAMETER: lane AY_GLOBAL, stable nonzero ID, finite **plain units** inside the descriptor range. Up to 192 unique global parameters, lanes mask zero. Discrete values must be integral. Only AY_AUTOMATE descriptors accept events; apply an exact step and hold it. Independent sample offsets allow curves to be compiled by the host. A time reset clears voices and tails, not controls. Restore initial automation explicitly when looping.
- AY_PANIC: lane AY_GLOBAL and remaining data fields zero. Clear voices and tails immediately. Raw chip writes, lane masks, macros and the chip-specific editor are ABI 1 features, not ABI 2 features. This base table provides no extra buses, latency compensation, GUI objects or cross-process isolation.

## Optional extensions in SDK 2.1

[ayeditor.h](include/ayaori/ayeditor.h) defines editor extension **1** for
processor ABI **2**. These version numbers are independent. The four base
headers, entry points and 13 manifest fields are unchanged. Extra symbols
are negotiated separately, never appended to the processor table.

The reference host exposes `Module::keys()` and `Module::telemetry()` only
after explicitly loading an approved processor. `Instance::capture()` copies
a complete snapshot after processing or returns zero. An absent, unknown
or invalid optional table is not a reason to reinterpret the base ABI.
The CLI does not open a companion. See [the editor guide](examples/editor/README.md)
for gesture ownership, telemetry lifetime, the optional separate Studio
sidecar and instructions for independent approval of each binary.

## External effect profile (SDK 2.2)

ABI 2 already supports stereo inserts, including optional MIDI input.
The same editor v1 callbacks serve instruments and effects. The 13-field
DSP manifest is unchanged. An effect does not need a bank, an editor, or
an asset. The existing nine-field sidecar stays valid; editors with no
3D resource can omit both asset fields, never just one. The seven-field
profile uses null/zero at create. See the [companion and MIDI-routing
example](examples/effect/README.md). Never treat UI approval as implicit
in processor approval, or require fallback to a separate editor process.

## Media editor service (SDK 2.2)

The [C binding](include/ayaori/ay_editor_media_v1.h) connects a **trusted
editor** to a host-owned bank catalog. It is not a new DSP ABI, format
sniffer, storage convention or authorization. The 13-field manifest and the existing nine-field
[editor sidecar](examples/editor/README.md#optional-studio-sidecar)
stay valid. The standalone CLI never loads editor code.

1. Independently validate the immutable processor, companion and asset
   against locally approved identities and fingerprints **before**
   loading native code. Check the base editor v1 table, ID, callbacks and
   telemetry agreement. Resolve `ayaori_editor_media_v1` only from this
   approved companion, only if the processor supports `AY_MEDIA_V2` and the
   host can provide the matching program catalog. A media flag alone
   does not define a file format or grant access to an editor.
2. When both sides opt in, pass the base host and a complete
   `AyEditorMediaV1` to this factory **instead of** ordinary create.
   Reject null or truncated tables, unknown ABI numbers and missing
   callbacks. Only access the known prefix of a larger v1 service.
   A missing extension leaves ordinary create available; never call
   an unknown factory. A refused creation yields no handle. Keep generic
   controls available independently of native UI.
3. Use the same companion's show, visible, close and destroy. Copy assets
   during construction; keep both callback contexts alive through destroy.
   All service calls are UI-thread control work. Do not destroy a panel
   reentrantly, including in file dialogs. No paths, executable references,
   live DSP pointers or borrowed sample bytes cross this service.

**Snapshot.** `header` writes a complete value. Nonzero instance and
revision together identify one snapshot. Replacing, detaching, relinking
or restoring media requires a fresh key, even after undo. Reject stale or
foreign requests at entry and again after any nested interaction. Never
reuse a key for different data. Empty means no binding; missing means
the host retains an expected content digest. Both have zero rows. Ready
has 1–65,535 unique (bank, program) addresses, bank 0–16,383 and program
0–127. Display strings must be NUL-terminated UTF-8 within fixed buffers;
label is an optional leaf name only. Render as plain text, never markup.

**Paging.** `rows` writes exactly the requested 1–128 records into a
caller-provided array. Validate the output pointer, key and
`offset < count && length <= count - offset` before writing. A failed
read never commits a partial page. Discard inconsistent snapshots. Caller
buffers are borrowed for one call. Header/rows/audition return nonzero
for success, zero for failure. The [checks](include/ayaori/aycheck_editor_media_v1.h)
cover bounded text and ranges, not object lifetime, authorization,
catalog membership or full bank validation.

**Choice.** `choose` asks the host to prompt explicitly for a new file
(0) or relink the original digest (1). Return 1 only when ready, 0 on
cancellation, -1 on failure. Reject other modes. A failed choice must not
replace the old binding. Resolve paths and verify content in the host;
stage on a worker and publish a complete validated result. A relink must
never substitute a different file merely because its name matches.

**Preview.** `audition` takes a catalog address, MIDI note 0–127 and
finite velocity in [0,1]. Start on positive velocity, stop on zero.
Use a separate temporary voice or instance. Release only this editor's
preview on close, replacement or teardown. Never overwrite selection,
transport, automation or undo for a preview. Commit a real selection
with an ordinary parameter gesture using the processor's own mapping;
the SDK reserves no magic program parameter ID.

See the [standalone C/C++ example](examples/media/README.md).

## Whole-patch editor service (SDK 2.2)

Use [state v1](include/ayaori/ay_editor_state_v1.h) for a compound change
that a single scalar gesture cannot describe, e.g. a chip preset including
its short sample. It is not a general file importer. Keep the existing
`AY_MAX_STATE` limit of 131,072 bytes, including any schema overhead.
A larger playback bank belongs to the separate media system. The service
does not expand the base ABI, change the processor's state schema or
authorize a processor or companion.

- After the same independent checks as for an ordinary editor, resolve
  `ayaori_editor_state_v1` in the approved companion. Call this factory
  instead of `create` only when both sides support the service. Missing
  support leaves ordinary parameters usable. Require both callbacks;
  a version mismatch or truncated table is not a usable service.
  Use the base editor's show/close/destroy operations and keep both host
  callback contexts alive through destroy. Never destroy from a callback.
- On the UI thread, `read` returns the complete committed state length
  (zero on failure). Query size with null destination and zero capacity.
  The next call copies to a caller buffer of at most `AY_MAX_STATE`.
  Do not partially fill a short buffer or stamp it. Take the stamp from
  the **successful copy**, not the earlier query. It contains nonzero
  host-owned instance and revision tokens, never a pointer or a track
  index. Rotate tokens on ordinary edits, undo/redo, media changes,
  reload, relink or instance replacement; never recycle them on wrap.
- `apply` takes the captured stamp, the exact old bytes and a complete
  proposed patch. Reject stale or foreign targets, open parameter
  gestures, reentrant writes and invalid lengths before mutating anything.
  Copy inputs during the call. Validate with the same approved processor
  in an isolated instance, with matching media bound first if needed.
  Recheck the stamp **and old bytes** before publication. Publish the
  processor's canonical saved state and any derived controls together.
  A legacy patch can migrate only through that processor's own validation.
- Return 1 for one committed Undo step, or a no-op with no history entry.
  Return 0 on failure; keep sound, selection, history and revision intact.
  Never retry a stale edit against fresh bytes without user action.
  Keep processing, allocation, storage, destruction and ownership distinct:
  no editor calls on the audio thread, no live DSP pointer in the editor.

[Reed walkthrough](examples/state/README.md) · [C checks](include/ayaori/aycheck_editor_state_v1.h)

## Generated bank editor service (SDK 2.2)

The [bank service](include/ayaori/ay_editor_bank_v1.h) is separate from
the indexed picker and small-state service. Use it for an editor that
**produces a whole playback bank**, such as NRB or Kinu. Do not send
raw takes, recording sessions, source paths or files of a different type.
Never grant it to a processor without `AY_MEDIA_V2` or to an editor the
user did not authorize. The processor's identity and host policy choose
which media are allowed. A flag, file extension or supplied hash is
insufficient. There is no automatic folder scan.

- Resolve `ayaori_editor_bank_v1` from the approved companion only. It
  substitutes for base `create` and uses the same lifetime. Require all
  four callbacks and a known ABI, with at least the v1 table size.
  Do not stack factories: select one compatible service for that editor,
  or use ordinary parameter controls. All calls are off the audio thread.
- `header` returns 1 for a complete snapshot or 0 for failure. Retain the
  full instance, nonzero revision, status, length and binary SHA-256.
  An empty slot has zero bytes and digest. Missing has zero bytes but
  retains its expected hash. A ready bank has 1–402,653,184 bytes and the
  digest of those exact bytes. Invalidate the snapshot on target changes,
  including ordinary edits, undo/redo, media replacement and relink.
- `read` is a private copy of ready playback content, not a borrowed
  live buffer. Supply a destination of **exactly** the announced length.
  Return 1 only for a complete copy; 0 without partial output otherwise.
  Check the digest, processor schema and sizes before using content.
  Avoid allocating the maximum up front. Apply device and format limits.
- `choose` asks the host to open a file dialog. Use mode 0 for a new
  selection and mode 1 only to restore a missing bank with the exact
  digest (1 successful, 0 cancelled, -1 rejected). On relink, bind the
  original media **before** restoring its saved state.
- `apply` proposes a new bank for an empty or ready target. Return 1 for
  success or an exact no-op, 0 on failure; never silently replace missing
  material. Check the full host-owned header and reject reentry or an
  active gesture before copying. The host privately copies, hashes and
  validates the complete playback bytes. Prepare a fresh inactive
  instance, bind, then save the matching canonical state. Do not load an
  old patch containing the previous digest onto a different bank.
  Recheck the target after any dialog or preparation, then atomically
  publish the bank and matching state as one Undo action. Rejection
  leaves the live sound and history untouched. Never retain a caller's
  buffer or expose a path, graph or processor handle in a callback.

The [C checks](include/ayaori/aycheck_editor_bank_v1.h) validate framing
and snapshot equality, not format validity. The [stopped-host test](tests/editor_bank.cpp)
exercises a real synthetic bank processor with a 2 MiB proposal, caller
buffer reuse, an intervening edit, a relink, undo and persistence.
`Bank::read` and `Bank::copy` stage immutable host data **without** writing.
Only explicit storage operations like `MediaStore::persist` publish a
validated bank. The reference store uses same-volume hard links for
non-replacing publication; unsupported filesystems fail explicitly.
Existing entries must match byte for byte, not merely by file name.

## Recall and media

save(instance, NULL, 0) reports 1–131072 bytes. Return zero for insufficient capacity. Failed load, set or bind must preserve prior state. Use an explicit schema, not a memory dump. [aystate_v2.h](include/ayaori/aystate_v2.h) demonstrates little-endian tag, version, count and stable ID/value pairs. The host's .aypair envelope records two module IDs, optional bank hashes, opaque settings and an integrity checksum. It cannot authorize binaries. It captures the settings before timed events, not live transport. The host stages a fresh pair before processing.

One optional immutable bank per instance is separate from small state. Use a single-owner project directory on a local filesystem. Import a regular selected file on the dedicated worker. It computes SHA-256, verifies a staged copy and publishes media/<64-lowercase-hex>.bin. The per-bank ceiling is 384 MiB, default project import quota 1 GiB, maximum 4096 files, up to four waiting jobs. Quotas are ceilings, **not** preallocations or promises that a phone can hold a maximum bank. Choose lower limits for limited devices. Files may be shared by digest. No external path is copied into state; a newly opened bank must match the key.

The host hands bind a read-only AyMediaV2. Copy the digest and retain only the data span: the struct pointer itself is call-scoped. Validate format, lengths, regions, PCM and matching state digest in the module. The host owns the data until the next successful bind or instance destruction. A null bank means detach. To reopen: prepare a new inactive instance on a worker, resolve and bind the bank, then load the recorded patch. On failure retain the previous active instance. Any future live graph integration must hand off a complete instance at a block boundary and reclaim the old instance on a worker. The offline example makes no concurrent graph swaps.

Single-processor files use the common [AYP3 .aypreset format](PRESETS.md)
as of SDK 2.2. The two-module pair and the processor's raw project state
remain independent. Never feed an outer envelope to `load` directly.

## Portable user data (host only)

The optional C++20 [plugin_data.hpp](include/ayaori/plugin_data.hpp) helper
is independent of the C ABI. An installed host target linked to
`Ayaori::SDK` can include `<plugin_data.hpp>`. Do not call it from an
audio callback. The plug-in does not get a path, extra callback or any
new permission. Existing ABI 1 and ABI 2 layouts and state limits stand.

- Resolve `ayaori::portable::Location::external(package, id)` only from
  verified host metadata. `directory(Kind::Presets)` yields
  `<package>.data/<id>/Presets/`, a sibling of the entire package.
  For built-ins, `Location::builtin(appDir, id)` derives
  `<appDir>/Ayaori.data/Plugins/<id>/Presets/`. Each separately installed
  copy gets its own location. Neither lookup nor scan creates a directory.
- `Kind::Files` reserves a parallel `Files/` for **explicit**, bounded
  single-file helper exports. It does not collect dependencies, migrate
  banks or create side effects on playback. A GUI host may offer an
  explicit parent via `at()`, retaining the same package and ID layout.
  Never derive a path from the contents of a preset.
- `Kind::Media` reserves the sibling `media/` for exact SHA-256 objects.
  Use `prepareMediaRoot()` only for explicit validated audio exports,
  followed by `MediaStore::persist()`; generic `saveNew` cannot write
  there. See [the portable bank profile](PRESETS.md#portable-banks-and-factory-recall).
- On a control thread, `saveNew(kind, filename, bytes)` stages one complete
  non-empty blob in the same directory and commits it without replacing
  an existing file. Use trusted local storage. Unsafe names, linked
  directories, drive-relative or UNC paths, and Windows C: are rejected.
  Errors are explicit; no alternative destination is silently selected.
  The generic helper ceiling is 512 MiB, **not** a change to the ABI:
  a state blob is still limited to `AY_MAX_STATE` (128 KiB). Keep each
  format's own lower limits and validation. This is not a filesystem sandbox.
- The example CLI's `--save-preset` wraps the opaque state after
  static edits and before timed events, publishing after processing.
  It includes the target ID, schema, integrity checksum and any media
  type and digest. It does not embed an executable path, bank data or
  hardware authorizations. The module must validate its own schema, version
  and bank identity. Supply bank bindings separately before restoring.
  The host can load at most one preset per module and save one at a time.
  Pair and single-module recall cannot be mixed in one command, nor can
  both forms of save. WAV and preset publication are separate operations.
- `ayplug paths` is metadata-only. It does not grant consent to load or
  verify module code. Rendering still requires an independent pin per
  trusted package. No per-plugin storage is written without a save request.
