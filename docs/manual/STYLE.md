# Manual style guide

Every chapter of `docs/manual/` follows this guide. It is for the people (and agents) who write the manual, not for readers.

## The two parts

The manual has two parts. Each serves one audience fully; neither is an appendix of the other.

| Part | Chapters | Reader | Voice |
|---|---|---|---|
| **Part 1: Using FreeLFS** | 01 to 09 | Someone trying or installing FreeLFS. Knows how to use a computer; does not know Linux internals. | Task first: "To connect to Wi-Fi, open ...". Plain words. Explain a term the first time or avoid it. |
| **Part 2: Running, building and developing** | 10 to 29 | An administrator, a tester who wants to dig, or a contributor. Knows Linux and C. | Precise: names of files, programs, functions, config keys. Explain *why* a design is the way it is, briefly. |

`README.md` in `docs/manual/` gives each part a **short path**: the 3 to 5 chapters to read first, in order.

## Chapter layout

```
# N. Title

> Two or three sentences: what this chapter covers and who it is for.

## In this chapter
- [Section](#section) ...   (only when the chapter has more than 4 sections)

## Section ...

## Known limits          (Part 1: always, as a short list; Part 2: when there are any)

## See also              (2 to 5 links to other chapters or docs files)
```

- One H1 per file, numbered as the file is (`# 4. The desktop`).
- Sections are H2, subsections H3. No deeper than H3.
- Tables for reference material (settings, commands, keys). Prose for explanations and steps.
- Steps as a numbered list, one action per step.

## Words

- US English, present tense, active voice, short sentences. "Files shows ...", not "Files will show ..." or "is shown by Files".
- Second person for instructions ("open Settings"), third person for describing the system.
- No marketing ("blazing", "powerful", "seamless"), no filler ("simply", "just", "easy", "of course"), no jokes, no emoji.
- UI labels exactly as the English program shows them, in bold, with `>` for paths: **Settings > General > Language**.
  Check every label against the source (`grep -rn '"Label"' src/`). If the label is not in the source, do not write it.
- Program names: the name the start menu shows (`Name=` in `src/*/*.desktop`: Files, Settings, Software Store, Terminal,
  Web Browser, General Manager, Snappel), and the command in code font the first time in each chapter: Files (`flfiles`).
  The browser's own name is FreeBWS: "the Web Browser (FreeBWS)" the first time, then either.
- Keys as **Super**, **Ctrl+Alt+T**, **Shift+Print**.
- Commands in fenced `bash` blocks, one command per line, no `$` prompt, no output mixed in (put output in a separate
  ```` ```text ```` block if needed).
- Paths, file names, config keys, functions and package names in `code` font.

## Facts

- **Every statement must be true for the current code** in this repository. Check it against the source files named in your
  brief (`src/`, `config/`, `recipes/`, `build/`) and `docs/graph/AGENT-MAP.md`. The old chapter is a starting point for *what to
  cover*, never proof that something is true.
- If you cannot confirm a fact from the source, leave it out and list it in your report under "Could not verify".
- Never invent a feature, option, key or command.
- Numbers (RAM use, sizes, timings) only when a document in the repo measured them; say where: "about 88 MB of RAM in a 1 GB
  QEMU session (see `docs/HARDWARE.md`)".

## Honesty about status

FreeLFS is pre-alpha. Say what is tested and how, in plain words, where it matters:

- "Tested in QEMU only." / "Tested on two laptops (AMD and Intel)." / "Not tested on real hardware yet."
- "Planned" for things on the roadmap that do not exist. Put planned things only in chapter 28 (roadmap), or in a short
  "Known limits" item; never describe them as if they existed.
- Do not hide problems. Do not overstate them either.

## What not to write

- **No round names or development history** in Parts 1 and 2: no "A3", "round 23", "r19", "since A2", "added in ...",
  "fixed in ...". The manual describes the system as it is now. (Chapter 28 may name the release stages: pre-alpha, alpha,
  beta, 1.0.)
- No dates of when things were built. No commit hashes.
- No personal data: no names of people, e-mail addresses, home folder names of real users, or serial numbers. Example users
  are `tester` (live session) and `anna` / "Anna Berger" (examples).
- No copies of whole source files. Short code excerpts (under 30 lines) where they teach something.

## Links

- Relative links between chapters: `[chapter 8](08-settings-reference.md#language)`.
- Links to other docs: `[docs/CONFIG.md](../CONFIG.md)`.
- Link to a section when you mention it, once per chapter; not every mention.

## Length

Aim for clear and complete, not long. As a guide: Part 1 chapters 1500 to 3500 words, Part 2 chapters 1500 to 4500 words.
If the old chapter was longer, the new one should usually be shorter: cut repetition, history and hedging, not facts.
