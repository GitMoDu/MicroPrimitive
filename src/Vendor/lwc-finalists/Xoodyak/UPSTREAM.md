# Xoodyak upstream

These files are vendored from [lwc-finalists](https://github.com/rweather/lwc-finalists), directory `src/individual/Xoodyak`.

- Upstream revision: `77b23e672543df736bdcc8577590e8957fe0c58c`
- License: MIT
- Copyright: 2021 Southern Storm Software, Pty Ltd.
- License text: [local COPYING](../COPYING); [upstream COPYING](https://github.com/rweather/lwc-finalists/blob/77b23e672543df736bdcc8577590e8957fe0c58c/COPYING)
- Local modification: `internal-hmac.h` uses the remaining key length directly when processing a key block, correcting reads and hangs for keys of 33 to 64 bytes.

Each imported source and assembly file includes its own copyright and permission notice. Preserve those notices when modifying or redistributing the files.
