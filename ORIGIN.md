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

## Media editor interoperability (SDK 2.2)

The SDK provides its own GPL-3.0-only declarations and examples for the
optional binary interface used by [Ivory Cart 1.0.0](https://github.com/Nyan33/ayaori-ivory-cart/tree/a41720211c8ee66a0984f7fe3b98f5490cfbc436).
The symbol, calling convention, version, record layout, numeric limits and
callback semantics intentionally match that existing client. The SDK
describes the interface with named callback types and includes its own
checks and synthetic exercise. It does not import the plug-in's AGPL-only
header, implementation, graphical resources, sound banks or build system.
Ivory Cart retains its own notices and terms. Use one declaration of the
interface per translation unit; the two headers are alternatives.


The optional whole-state and playback-bank services, canonical preset
codec and synthetic exercises are GPL-3.0-only SDK work. The original
reference SHA-256 helper now also ships as `ay_sha256.hpp`.
The SDK and Studio's GPL-3.0-only host subset share the immutable bank
read, copy, persist and non-replacing publication implementation.
No third-party plug-in sources, recordings or artwork are required.
