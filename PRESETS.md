# Single-module presets · SDK 2.2

An `.aypreset` is one **sound** for one already chosen processor. The
same envelope works for an instrument or an effect. It does not choose a
binary, carry a filesystem path, grant a permission, identify a track or
replace a project. A SoundFont is a bank, not a preset.

## Save and recall

Use the C++20 [codec](include/ayaori/aypreset.hpp) on a control thread.
It depends on the SDK headers only. A host should read **at most**
`ayaori::preset::max_bytes` and reject oversized, empty or non-regular
files before allocating. Supply a canonical ID from a verified descriptor,
not one guessed from a file name. For an instrument without media, or a
stereo effect, omit the last argument to both calls.

~~~cpp
#include <aypreset.hpp>
namespace ap = ayaori::preset;

// Example: already approved instrument and independently verified bank.
const ap::Media bound{"sf2", bank->key()};
const auto file = ap::encode(module.metadata().id, active.save(), bound);
const auto patch = ap::decode(file, module.metadata().id, bound);
// Give a NEW, inactive instance of that same processor the bank first,
// then load patch.state. Check both results and save the canonical state
// before publishing the replacement as one Undo action.
~~~

The codec throws on malformed input. `required_media(file, id)` validates
the envelope and returns only its required type and digest. A missing
binding is **not** a wildcard. Ask the user to relink the original bank;
never silently select a file of the same name or search unrelated folders.
Resolve only approved project/package media and validate the actual bytes
with the correct processor. Never ignore an internal digest mismatch.
`decode(file, id, actualBinding)` returns state only on an exact match.
Verify the same target, module, revision and media again before publishing.
Do not apply partially loaded data to a live track. The checksum detects
corruption, not authorship. Native code still needs independent approval.

## Wire format: AYP3, version 1

All offsets below are bytes. Fixed-width integers are little-endian.
There is no padding, native struct dump, implicit terminator or path.

| Offset | Bytes | Meaning |
| --- | ---: | --- |
| 0 | 4 | ASCII `AYP3`, distinct from the project and `AYP2` pair |
| 4 | 1 | Container version 1 |
| 5 | 1 | Schema 1: complete opaque AyPlug ABI 2 processor save() payload |
| 6 | 2 | Flags and reserved, both zero for a reference preset |
| 8 | 1 | ID length N, 1–127; same lower-case reverse-DNS grammar as the manifest |
| 9 | 1 | 0 = no media, 1 = SF2, 2 = NRB, 3 = Kinu, 4 = another opaque processor bank |
| 10 | 2 | Reserved, zero |
| 12 | 4 | State length S, 1–131,072 (unchanged `AY_MAX_STATE`) |
| 16 | N | Exact canonical ASCII processor ID |
| 16 + N | M | M = 0 if no media; otherwise 64 lowercase hex characters, SHA-256 of bank bytes |
| 16 + N + M | S | Undecorated module state, with that module's own schema and validation |
| 16 + N + M + S | 64 | Lowercase hex SHA-256 of all preceding bytes |

Maximum size: 131,343 bytes. Reject other versions, schemas, flags, kind
codes, reserved bits, trailing bytes, bad counts, altered hashes and
anything for a different processor or bank. These rules apply before
trying the module's own state parser. The host chooses the supported type:
`org.ayaori.ivory-cart` → `sf2`, `org.ayaori.noref` → `nrb`,
`org.ayaori.kinu` → `kinu`; the reference CLI uses `bank` for another
explicitly bound opaque format. There is no implicit media requirement
for effects or non-bank instruments.

## Offline factory migration and existing projects

- Build the intended processor from trusted sources. For each factory
  sound select a fresh instance, apply its **author-owned** original
  settings using a build-time tool and, if needed, bind the original
  validated playback bank. Get its complete canonical `save()` result
  and run `encode`. A renamed legacy file is not a valid new preset.
  Do not auto-import raw patches, old text wrappers or other file types
  in the production preset reader.
- Package supplied `Presets/*.aypreset` as read-only data inside the
  `.ayplug` directory. Ship only independently licensed factory media
  when required, deduplicated by digest. Keep raw takes, projects, user
  banks and unlicensed audio out of the package. Verify each generated
  preset with a fresh process, matching bank and a representative phrase.
  Cross-building processors does not make target executables runnable;
  use an approved native generator and check state portability separately.
- User saves live beside the package, not inside it:
  `Name.ayplug.data/<id>/Presets/`. Never overwrite released presets or
  rewrite a user's files during startup. The CLI's `--save-preset` and
  `--load-preset` operate on this explicit user location.
- Existing ABI 1, ABI 2, module-internal state migrations, project state
  and two-module `.aypair` are unchanged. They are **not** alternative
  parsers for `.aypreset`. Older tools remain available at their own
  revisions; 2.2 does not teach a released host to read newer envelopes.

## Portable banks and factory recall

The reference host uses one file layout. Each preset names its processor
and required content by digest, never by file path:

~~~text
Kinu.ayplug/
  Presets/Crosswind.aypreset
  media/<64 lowercase hex characters>.bin
Kinu.ayplug.data/org.ayaori.kinu/
  Presets/My edit.aypreset
  media/<64 lowercase hex characters>.bin    # only on explicit export
~~~

`--load-factory source Crosswind.aypreset` chooses the exact factory
preset under the approved package. `--load-preset source "My edit.aypreset"`
chooses the user preset under its own ID. Use `insert` instead for an effect.
Never fall back between preset filenames, scan for similar names or load
native code from a preset.

For Kinu and NoRef playback content, an explicitly bound bank must match.
Without one, a factory preset resolves only `media/<digest>.bin` in its
approved package. A user preset checks the matching user media first. If
that exact file is **absent**, not damaged or linked, the same package's
factory media is also eligible. The host checks type, SHA-256, processor
`bind` and state `load` before using it. Missing or invalid input is an
error, not permission to change the instrument. For Ivory Cart, choose
and bind the original SF2 explicitly. Other bank formats also require an
explicit matching binding. SoundFonts are not factory presets.

`--save-preset` never copies playback media. To move a user-owned Kinu
or NoRef sound to another computer, use **Save with audio** deliberately:

~~~sh
KEY="$("$H" import "$PROJECT" "$BANK_FILE")"
"$H" render "$S" "$A" "$F" "$B" take.wav \
  --project "$PROJECT" --bank source "$KEY" --save-with-audio source "My edit.aypreset"
"$H" render "$S" "$A" "$F" "$B" recall.wav --load-preset source "My edit.aypreset"
~~~

The result is a **folder**, not an embedded-audio preset or ZIP. Move
the preset and its matching `media/<digest>.bin` together under the same
plug-in ID. Only the exact validated playback bank travels: not a NoRef
recording project, source takes, SF2, native code or a folder of unrelated
files. Only distribute audio you have rights to share. Banks are limited
to 384 MiB each and the reference store to 1 GiB and 4,096 entries.
Identical bytes reuse the existing object; a different file under the
same digest is never replaced. Data is published before its referencing
preset. Each file is committed separately; interrupted exports can leave
an unreferenced bank, never a partial preset. Saving an `.aypair` with
media still requires an explicitly selected project bank.

### Example: migrate a licensed Kinu factory set offline

Start with a **new empty writable staging folder**, trusted native DSPs and
a source folder containing only selected, licensed factory playback banks.
Set `H` to the installed CLI, `S` to the staged absolute Kinu package,
`F` to the absolute Trim package, `A` and `B` to their independently verified
hashes, `PROJECT` to the staging project and `FACTORY` to the source folder.
Use absolute paths. For Kinu the bound playback bank initializes its sound;
other instruments may require a dedicated *offline* parameter conversion.

~~~sh
set -eu
for bank in "$FACTORY"/*.kinu; do
  stem=$(basename "$bank" .kinu)
  key=$("$H" import "$PROJECT" "$bank")
  "$H" render "$S" "$A" "$F" "$B" "$PROJECT/$stem.wav" \
    --project "$PROJECT" --bank source "$key" --save-with-audio source "$stem.aypreset"
done
data="$S.data/org.ayaori.kinu"
test ! -e "$S/Presets" && test ! -e "$S/media" || exit 1
cp -R "$data/Presets" "$data/media" "$S/"
for patch in "$S"/Presets/*.aypreset; do
  stem=$(basename "$patch" .aypreset)
  "$H" render "$S" "$A" "$F" "$B" "$PROJECT/$stem-recall.wav" \
    --load-factory source "$stem.aypreset"
  cmp "$PROJECT/$stem.wav" "$PROJECT/$stem-recall.wav"
done
~~~

Package **only** the approved plugin and its checked factory directories,
not the staging project, source takes, WAV checks or user data tree. Keep
the target-specific processor, companion and sidecar pins for each build.
