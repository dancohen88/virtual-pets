# Project agents

Claude Code subagents defined for this repo, in [`.claude/agents/`](../.claude/agents/). Each
does one recurring job with fixed instructions, so it is checked the same way every time.
This page records why each exists and how to tell whether it still earns its place.

One-off work (building a stage's first firmware, rigging a model) uses improvised agents
instead: a definition only pays off for a job that keeps coming back.

## Register

| Agent | Job | Run when | Added | Next review |
|---|---|---|---|---|
| [`pr-guard`](../.claude/agents/pr-guard.md) | Checks a branch before it is published: personal context, sound credits, game-core purity, device-path evidence | Before every pull request or first push of a branch | 2026-11-29 | End of Stage 6 |
| [`device-path-check`](../.claude/agents/device-path-check.md) | Records the preview tour through both render paths for both pets, diffs them, looks at the frames | Before flashing a build whose drawing changed | 2026-11-29 | End of Stage 6 |

## Reviewing an agent

At each review, answer four questions per agent and record the outcome below.

1. **Still valid?** Do its instructions match the repo today: file paths, commands, the
   checks' rules, `device-path-check`'s known baseline? Stale instructions are the usual way
   an agent quietly stops working.
2. **Performing?** How often did it run since the last review, and what did it find? A real
   catch (or a credible near miss) is the strongest evidence. A run that missed something
   later found by hand counts against it. Evidence: each session's transcript in
   `~/.claude/projects/<this project>/` records every agent launch and its report.
3. **Still required?** Is the risk still there? (For example, `pr-guard` matters while the
   repo is public; `device-path-check` matters while the device draws through dirty regions.)
   Has something else taken the job over, such as a CI check or a test?
4. **Worth its cost?** Time per run against what it caught. A check that never fires may still
   be worth it if a miss would be expensive (a private detail published); one that is slow and
   finds nothing a test would not is a candidate to retire.

Outcomes: **keep**, **revise** (say what changed), or **retire** (delete the file, move it
to the history below with the reason).

Editing an agent's file takes effect in the next session: a running session keeps the
version it first loaded.

### Review history

**2026-11-29, test runs at creation**
- `pr-guard`: run on the Stage 5 plan commit. PASS, and it reported hits by category without
  repeating private details, as intended. Keep.
- `device-path-check`: the first run flagged the `cold_40` and `cold_22` frames as new. The
  fault was in its instructions, not the build: the baseline was described in words and
  missed those beats. **Revised:** the baseline is now an exact list of frames per pet
  (`art/pack/region_baseline/`), checked by `diff_frames.py --baseline`, so the verdict no
  longer depends on the agent's judgement. The second run gave FLASH OK, with 0 new
  differences for both pets. Keep.
