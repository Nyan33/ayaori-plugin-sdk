# A program picker without shipping a bank

This headless exercise connects a C11 companion to a C++20 host. It
pages through 257 synthetic programs and tracks preview ownership, not
audio output. It does not open a window or install any plug-in.

## Run it

With an installed Ayaori SDK 2.2, from a copy of this directory:

~~~sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=/absolute/path/to/installed
cmake --build build --config Release
./build/media_editor_contract
~~~

On Windows, give CMake the path to your installation and run
`build\Release\media_editor_contract.exe` for a multi-config generator.
The repository's `cmake -P verify.cmake` also builds and runs this
example from the newly installed kit.

## Adapt it

- **[Panel.c](Panel.c)** provides an ordinary editor and the extra
  `ayaori_editor_media_v1` factory. Both return handles governed by the
  same editor descriptor. The panel asks the host for visible rows only,
  never a project path, byte buffer or processor pointer.
- **[Exercise.cpp](Exercise.cpp)** implements the four callbacks. It
  simulates a picker choice and digest check, a modal prompt where the
  original bank disappears, faulty rows, a changed generation mid-page
  and a close during preview. Applications must implement the actual
  dialog, validation, transaction, audition and teardown themselves.
- For a real companion, use `<ay_editor_media_v1.h>` from `Ayaori::SDK`.
  Export the symbol with C linkage and platform visibility, in addition
  to `ayaori_editor_v1`. Its type is `AyCreateMediaEditorV1`. The two
  linked functions in the exercise are not a redistributable UI module.

The processor still accepts immutable bytes through its usual ABI 2
`bind` callback. Use the existing editor gesture API for a committed
program change. Do not select or persist a program just to audition it.
No menu, project or catalog entry grants executable trust. Approve the
processor, actual editor and graphical asset independently before use.
