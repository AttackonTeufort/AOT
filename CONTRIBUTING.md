# Contributing

Pull requests and issues are welcome at [github.com/AttackOnTeufort/AOT](https://github.com/AttackOnTeufort/AOT).

## Licenses of what you send

- **Code** (`.sp`, `.inc`, `tools/`, `web/`, `site/`, `docs/` source): GPL-3.0-or-later, the same as the rest of AOT.
- **Docs text and art**: CC BY-SA 4.0, see [`LICENSE-CONTENT.md`](./LICENSE-CONTENT.md).
- By opening a pull request you agree that your change is shared under those licenses, and that you wrote it or have the right to share it.

Every new `.sp` or `.inc` file starts with:

```
// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
```

## Missions and other people's work

- Send only missions you wrote, or ones whose author agreed to have them in AOT. Keep the author's credit line at the top of the file.
- Add a row for the file to [`THIRD_PARTY.md`](./THIRD_PARTY.md) with the mission name, author and where it was first released.
- Code copied from another project needs a license that works with GPL-3.0-or-later (MIT, BSD, Apache-2.0, LGPL, GPL). Name it in `THIRD_PARTY.md`. Code with no license can't be taken; write your own version instead.
- No files from TF2 itself beyond what `THIRD_PARTY.md` already lists.

## Before you open a pull request

```
bun tools/ci.ts
```

It builds the plugin with SourceMod 1.12 and 1.13, checks every map file and mission, and runs the tests. To see waves run, point `bun tools/host-check.ts --server <srcds folder>` at a stopped test server, never a server people play on.

Changes players will notice get a line in `CHANGELOG.md`. More in [Build from source](https://aot.titan.tf/docs/build/).

## Working on an issue

`status:in-progress` means somebody is working on the issue **right now**. [Issues being worked on now](https://github.com/AttackOnTeufort/AOT/issues?q=is%3Aopen+label%3Astatus%3Ain-progress).

- Put the label on when you start, with a one-line comment: who, and what comes first.
- Take it off when you stop, get blocked or finish. Use `status:blocked` with the reason when the issue waits on something.
- After 24 hours with no comment, commit, pull request or label change on the issue, the label comes off by itself ([`stale-in-progress.yml`](./.github/workflows/stale-in-progress.yml)).

## Reporting a mission credit

If your mission is in AOT and the credit is wrong, or you want it removed, [open an issue](https://github.com/AttackOnTeufort/AOT/issues). It is fixed in the next release.
