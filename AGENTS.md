# Working rules for NetMon

Adapted from `../PocketPCB/AGENTS.md`. The specification is `tz.ru.md`.

## Language

Everything written into the project is English: code, identifiers, comments, `CHANGELOG.md`, `README.md`, commit messages, this file; only the specification is Russian. The conversation with the author is in Russian. UI strings are English in the code, wrapped in `tr()`, are as short as they can be, carry no punctuation at their ends, and are translated into every declared locale (uk, ru) in the same change.

## Scope and criticism

- Do what was asked and nothing beside it. Anything extra is proposed in one sentence and waits for a yes.
- When the approach looks wrong, say so before writing code, with the reason.
- A question is a question: it wants an answer, not an edit.

## Committing

- The author gave a standing permission here: each finished feature or fix is committed at once, on its own, with a one-line message.
- Every commit carries its `CHANGELOG.md` entry, newest on top of `## Unreleased`: `- <letter>: One short sentence`.
- `build_number.txt` is the author's: never edit it by hand, but stage it when a build has left it dirty.
- The branch is `main`. After committing, stop: the author pushes.

## Building and tests

Do not build, run tests or install, not even to check that it compiles. The author builds with `./00-Make.sh`.

## Layout

- `src/core`: logic without widgets, covered by tests.
- `src/net`: the ping and the schedule of the requests.
- `src/gui`: the window and the map.
- `src/app`: `main()`.
- What depends on the system (ping, keeping the screen on) stays behind one interface, for Linux and Windows.
- No duplication: a value, a function or a message lives in one place.
