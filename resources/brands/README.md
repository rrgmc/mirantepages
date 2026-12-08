# Brand logos

`simple-icons.json` holds the brand logos that items can show as their icon. It comes from [Simple Icons](https://simpleicons.org), version 16.40.0, taken from its npm package `simple-icons`.

Simple Icons publishes its data and icons under the [CC0 1.0 Universal](https://creativecommons.org/publicdomain/zero/1.0/) licence. The logos themselves are trademarks of their owners. Showing one does not mean that its owner endorses Mirante Pages. Some owners publish guidelines for using their logo; Simple Icons links them in its data.

The file is compact JSON: `{"version": "...", "icons": [[slug, title, hex, path], ...]}`, sorted by slug. Each `path` is one SVG path in a 0 0 24 24 view box.

## Rebuilding it

1. In a new, empty folder, run `npm pack simple-icons@<version>` and `tar xzf simple-icons-<version>.tgz`. Do not run `npm install`.
2. From the repository, run `task brand-icons SIMPLE_ICONS_DIR=<that folder>/package`, which runs `tools/make-brand-icons.mjs`.
3. Update the version in this file, and commit both files.
