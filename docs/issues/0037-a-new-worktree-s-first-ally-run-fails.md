---
id: 0037
title: A new worktree's first Ally run fails
status: open
symptom: z3dmods install/run --host ally from a fresh worktree stops on env-assets, xdg-data and decomp git paths
tags: tooling,ally
created: 2026-12-06
updated: 2026-12-06
---

Found 2026-12-06 by the lawn lane, its first `--host ally` run from a worktree (wf_d655f761-127-11). Worked around by hand on the Ally; the tool is not fixed.

## Observed vs expected

`tools/z3dmods/harness_host.py`, a worktree's first install or run on the Ally:
- the worktree's `env-assets` is a symlink, which rsync sends as a dangling link, so `mkdir src/env-assets` fails;
- `xdg-data/azahar-emu` links to `<mirror>/data`, which nothing creates;
- a worktree's `decomp/*/.git` points into the main checkout's `.git/worktrees/`, absent on the Ally, so `symbols.generate` fails at `git rev-parse`;
- a run needs `PORT_ASSETS_DIR` set by hand, because the default path assumes the main checkout.

Expected: any checkout installs and runs on the Ally with no hand steps.
- `tools/z3dmods/config.py`: `port_assets` defaults to a path under the main checkout, wrong for a
  worktree (found again by the skips lane, 2026-12-06, which also hit the three above).
