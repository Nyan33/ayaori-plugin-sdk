# Origin

The first standalone kit is extracted from Ayaori's
[SDK 2 baseline](https://github.com/Nyan33/ayaori/tree/1728e80a157984c5d9645f9ab9895ece0aaeb5c8/native/sdk)
with the accompanying four public headers and portable utility code.
The extracted build does not depend on a checkout of Ayaori.
At extraction the ABI, examples and licensing were unchanged; the old ABI 1 demo
loader remains in Ayaori, not in this kit.

This migration leaves the existing Ayaori branch intact so current
clients can build against either verified source. Maintainers should
pin a kit tag or commit before changing consuming build definitions.

## Optional SDK 2.1 additions

The 2.1 line builds on [the 2.0.0 baseline](https://github.com/Nyan33/ayaori-plugin-sdk/tree/v2.0.0).
The four existing C headers and the base packaging helpers stay unchanged.
The optional editor protocol and processor queries match the shared
desktop host interface. The portable save helper is host-side C++20, not
a new DSP dependency. ToneLamp and its callback exercise are standalone
examples. No application checkout, product code or artwork is required.
All new SDK material keeps the kit's GPL-3.0-only terms.
