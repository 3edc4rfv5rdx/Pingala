# Working rules for Pingala

Adapted from `../PocketPCB/AGENTS.md`, `../NetKit/AGENTS.md` and `../NetKit/CLAUDE.md`. The specification is `tz.ru.md`.

## Language

Everything written into the project is English: code, identifiers, comments, `CHANGELOG.md`, `README.md`, commit messages, this file; only the specification is Russian. The conversation with the author is in Russian. UI strings are English in the code, wrapped in `tr()`, are as short as they can be, carry no punctuation at their ends, and are translated into every declared locale (uk, ru) in the same change.

## Scope and criticism

- Do what was asked and nothing beside it. Anything extra is proposed in one sentence and waits for a yes.
- When the approach looks wrong, say so before writing code, with the reason.
- A question is a question: it wants an answer, not an edit. A remark that states a fact is no request either.
- Take the wording literally. When it reads two ways, ask in one line before editing. A new decision replaces the old rule entirely.
- Diagnose out loud before fixing; for a UI decision, show the variants and wait for a pick.
- Finish the whole behaviour: cancel, stop, retry, offline and error paths. An error the user would meet is shown with its cause, never swallowed.
- Nothing is deleted except on the author's command.

## Committing

- The author gave a standing permission here: each finished feature or fix is committed at once, on its own, with a one-line message.
- The message is the subject line only: no body, no trailers.
- `README.md` says in a few lines what the program does: a commit that adds something significant edits it too.
- A feature is committed together with its description in `help/` in all three languages and its line in `FEATURES.md`.
- Exactly the intended changes: no chmod, no side tweaks.
- Every commit carries its `CHANGELOG.md` entry, newest on top of `## Unreleased`: `- <letter>: One short sentence`.
- `build_number.txt` is the author's: never edit it by hand, but stage it when a build has left it dirty.
- The branch is `main`. After committing, stop: the author pushes.

## Building and tests

Do not build, run tests or install, not even to check that it compiles. The author builds with `./00-Make.sh`. "Not built" in a word is enough, with no offer to build.

A finished change comes with the one or two things to look at to see it working. Reports are short: the outcome, no lists of mechanics or files.

## UI

- Large type; no grey text.
- Buttons must be seen: filled, not a thin outline or grey on grey.
- Menu labels never read as variants of each other.

## Audits

`ADD/tofixN.md`: verify each finding against the code first, fix only the confirmed ones, one commit each, then mark the heading `## FIXED <short hash> — …` in a second small commit. Items of a plain todo list get a leading `+`.

## Layout

- `src/core`: logic without widgets, covered by tests.
- `src/net`: the ping and the schedule of the requests.
- `src/gui`: the window and the map.
- `src/app`: `main()`.
- What depends on the system (ping, keeping the screen on) stays behind one interface, for Linux and Windows.
- No duplication: a value, a function or a message lives in one place. Qt groups `tr()` strings by class, so a message several classes need is one shared function.
- Temporary debug logging starts with `>>> `.
