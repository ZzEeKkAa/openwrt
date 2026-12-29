# CR1000A OpenWrt

Fork of OpenWrt for the Verizon CR1000A (`qualcommax/ipq807x`), with as few changes
to upstream as possible. Read before you plan or change something:

- `cr1000a/docs/plan.md`: remaining PRs, their order, sources and tests
- `cr1000a/docs/hardware.md`: ports, GPIOs, protected memory, fuses, boot
- `cr1000a/docs/drivers.md`: origin of each driver and what to compare with

## Safety

- Never write to the eMMC or the U-Boot environment from a script without checking
  the board name and the target partition. Never reformat the stock `data` partition.
- Never read fuses outside `0x124` and `0x238` to `0x24b` directly, and never write
  any fuse.
- Reserved memory must not overlap the regions in `hardware.md`.

## Pull requests

- Base branch is `cr1000a`, in `ZzEeKkAa/openwrt`. It changes only by PR.
- One purpose, under 500 changed lines without tests. Only imported NSS files and
  the switch module may be larger.
- The PR contains its tests and builds without the PRs that follow. Code that arrives
  in pieces stays switched off until the last PR of its group.
- The description starts with `Depends on:` and has the comparison table of
  `.github/pull_request_template`. Give evidence, or write "expected, not measured".
  Speed, stability and temperature need a test on the router. An unexplained
  downgrade blocks the PR.
- Copy no Verizon code.
- If the plan or a dependency changes, update `plan.md` in the same PR.
- Clean history: rebase and merge. Messy history: squash.
- A sync with OpenWrt has a branch named `pr/sync-openwrt-<date>` and always needs a
  merge commit, so that OpenWrt's commits keep their hashes. Update the pinned version
  in `plan.md` in the same PR.
- After the merge, delete the PR branch on GitHub and locally. If another open PR is
  based on it, change the base of that PR to `cr1000a` and rebase only its own commits:
  `git rebase --onto origin/cr1000a <last commit of the merged branch>`.

## Commits and files

- One module per commit, so that it can go upstream alone. Subject of at most 60
  characters with OpenWrt's prefix, such as `qualcommax: qca_ppe: ...`, and a
  `Signed-off-by`. Work from others keeps its author and `Signed-off-by`.
- Patch file names contain the module, because the labels depend on them. Every changed
  file needs a label in `.github/labeler.yml`, or CI fails.
- Refresh kernel patches with `make target/linux/refresh`.
- PRs, commits and files never mention local paths. Link to GitHub instead.

Run `tests/run.sh` before a push, and `tests/kunit/run.sh` if the change has KUnit
tests. Both need no OpenWrt build.
