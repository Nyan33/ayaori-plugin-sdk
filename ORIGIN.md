# Origin

The first standalone kit is extracted from Ayaori's
[SDK 2 baseline](https://github.com/Nyan33/ayaori/tree/1728e80a157984c5d9645f9ab9895ece0aaeb5c8/native/sdk)
with the accompanying four public headers and portable utility code.
The extracted build does not depend on a checkout of Ayaori.
The ABI, examples, and licensing are unchanged; the old ABI 1 demo
loader remains in Ayaori, not in this kit.

This migration leaves the existing Ayaori branch intact so current
clients can build against either verified source. Maintainers should
pin a kit tag or commit before changing consuming build definitions.
