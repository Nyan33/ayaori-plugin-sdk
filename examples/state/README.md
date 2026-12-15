# Edit a complete patch without handing the editor a live processor

This example links the C Reed instrument and a widget-free C companion
to a small C++20 control-thread host. It opens a snapshot, atomically
mutes Reed and changes its tone, renders a real note, undoes both changes
in one step, then renders again. It rejects a truncated patch, an edit
from a different instance and a stale edit even when Undo restored the
old bytes. The base editor still opens without this service.

Build the installed `examples/state` folder **with its sibling Reed.c**:

~~~sh
KIT=/absolute/path/to/installed
cmake -S "$KIT/share/AyaoriSDK/examples/state" -B build -DCMAKE_PREFIX_PATH="$KIT"
cmake --build build --config Release
./build/state_editor_contract
~~~

On Visual Studio x64 use `build/Release/state_editor_contract.exe`.
From the SDK source tree, `cmake -P verify.cmake` also exercises an
installed copy. These are control-thread calls, not a DAW or a window.
A live host must prepare a new graph in isolation, atomically publish
the result and retire the old graph away from the render callback.

See the [protocol](../../CONTRACT.md#whole-patch-editor-service-sdk-22)
in the SDK source tree. No project paths, media importer or module loader
are exposed by [Panel.c](Panel.c). [Exercise.cpp](Exercise.cpp) links a
known processor directly; do not infer consent from a patch.
