# BabyWeek workspace instructions

Read `docs/AGENTS.md`, `docs/CLAUDE.md` and
`docs/BABYWEEK-REFACTOR-PLAN.md` before implementation.
The current branch implements the approved BabyWeek software candidate.
Read `docs/BABYWEEK-VALIDATION.md` for completed checks and pending physical acceptance.

## User scope for the planned refactor

The user requires the existing Baby Week visuals and portrait/landscape support,
button-operated configuration, internal persistence, and no SD-card dependency.
These explicit requirements supersede the upstream SD-only product constraint
for this refactor. Preserve the existing layer ownership and hardware contracts.
Do not describe planned behavior as implemented. The execution plan was approved on 2026-12-04; stay within that scope.

Use the original PlatformIO/ESP-IDF 5.4.1 application toolchain. The locally
downloaded Seeed reference checkout is under `build/reference/codecraft-ai-hardware`;
its ESP-IDF 6.0.2 target is a separate example, not this application's toolchain.
Do not run `codecraft new` over this existing repository.

## Code navigation

Prefer `mcp__fast_context__fast_context_search` for code understanding,
exploratory search and natural-language code location. If unavailable, report
the concrete failure and continue with `rg` and source reads. Do not retrieve
unrelated credentials to repair the search tool.

## Git and credentials

Preserve upstream history and unrelated changes. Work on topic branches, record
focused commits, and review before merging. Do not push, publish or merge unless
authorized. Check GitHub CLI authentication using `gh auth status` in a host
environment with macOS Keychain access. A sandbox authentication failure is not
proof of invalid credentials. Authenticated Git/gh writes also require that
host environment. Never print or set GH_TOKEN/GITHUB_TOKEN to bypass Keychain.

## Device and evidence

Identify the device and port before authorized writes. Do not flash or erase as
part of environment setup. Keep baseline tests, native builds, host UI previews
and physical observations distinct. Keep private dates, build output, local
reference repositories and virtual environments out of commits.
