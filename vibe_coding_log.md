# Vibe Coding Log

This log documents the Specification Driven Development (SDD) process used
to generate `harness.c`, `test.sh`, and supporting files with AI assistance,
per the ECE 309 Project 1 requirements.

## Architectural Rules Given to the AI

Before any code was generated, the following hard constraints were set:

1. **Language / portability**: Standard C only, must compile with
   `gcc harness.c -o harness` on a POSIX system. No external libraries —
   only `<stdio.h>`, `<string.h>`, `<stdlib.h>`, `<ctype.h>`.
2. **State machine**: An infinite loop reads one line at a time via
   `fgets`. Typing `exit` (or hitting EOF) must break the loop and shut
   down safely — no dangling allocations.
3. **Context management**: Must store at least the last 5 conversation
   turns using explicit, safely-managed memory (heap-allocated, with a
   matching free for every malloc).
4. **Tool execution**: The harness must recognize when a request is a
   math calculation and route it to a dedicated tool function rather than
   have the "model" attempt arithmetic itself.
5. **Testability**: A separate Bash script must exercise the compiled
   binary via piped stdin (no manual interaction) and check both
   functional correctness and memory safety.
6. **Code clarity**: Heavily commented, single-file implementation
   suitable for a beginner to read and iterate on.

## Prompt 1 — Core Harness Generation

> "I need to write a simple command-line program in C that acts as a
> minimal LLM agent harness. Constraints: standard C only (`<stdio.h>`,
> `<string.h>`, `<stdlib.h>`, `<ctype.h>`), must compile with
> `gcc harness.c -o harness` on POSIX. Requirements: (1) an infinite loop
> that reads user input with `fgets` and exits safely on `exit` or EOF;
> (2) a heap-allocated conversation history that stores the last 5 turns
> (user input + response) as a circular buffer, freed exactly once at
> shutdown; (3) a mock model function with no real API calls — it should
> print a hardcoded greeting when the input contains 'hello', otherwise
> echo the input back; (4) a calculator tool function that the mock model
> calls when it detects a pattern like `calc <a> <op> <b>` for
> `+ - * /`, including divide-by-zero handling; (5) a way to print the
> stored history on request; (6) clear, line-by-line comments throughout."

**AI response**: Generated the full `harness.c` in one pass, structured
around `ConversationHistory`/`Turn` structs, `history_create` /
`history_add` / `history_print` / `history_destroy`, `tool_calculator`,
`extract_calc_expression`, `mock_model`, and `main`.

**Verification / iteration**:
- Compiled with `gcc -Wall -Wextra -std=c11 harness.c -o harness` —
  succeeded with **zero warnings** on the first pass, so no fix-up
  iteration was needed for compilation.
- Manually piped a scripted conversation (`hello`, `calc 12 * 4`,
  `calc 9 / 0`, `history`, gibberish, `exit`) through `./harness` and
  confirmed every branch (greeting, tool success, tool divide-by-zero,
  history dump, echo fallback, safe shutdown) behaved as specified.

## Prompt 2 — AI-Assisted Testing Script

> "I have a compiled C program named `harness` built from `harness.c`. It
> has these behaviors: a hardcoded greeting on input containing 'hello',
> a `calc <a> <op> <b>` calculator tool, a `history` command that prints
> up to 5 stored turns (oldest evicted first once you exceed 5), and an
> `exit` command for shutdown. Write a Bash script `test.sh` that: (1)
> recompiles the program and confirms it builds cleanly; (2) pipes
> scripted input into it via stdin (no manual interaction) and greps the
> output to check each behavior above, including that history correctly
> caps at 5 turns and evicts the oldest entry; (3) runs the binary under
> `valgrind --leak-check=full` if valgrind is available, and reports
> pass/fail on 'definitely lost: 0 bytes', with a graceful fallback note
> if valgrind isn't installed; (4) prints a pass/fail summary and exits
> non-zero if anything failed."

**AI response**: Generated `test.sh` with `pass()`/`fail()` helpers, a
compilation check, functional checks via `grep` on piped output, a
7-turn overflow test to confirm the 5-turn cap and correct eviction
order, and a `valgrind`-gated leak check with a manual-review fallback
message.

**Verification / iteration**:
- Ran `bash test.sh` — **8/8 checks passed** on the first run (no
  fix-up iteration needed).
- `valgrind` was not installable in the sandboxed dev environment used
  for this log (network restrictions blocked one of its dependency
  packages), so the leak check fell back to the manual-review path.
  Note in `harness.c`: exactly one `malloc` for `ConversationHistory`
  and one `calloc` for the `Turn` array, each freed exactly once in
  `history_destroy()`, which `main()` calls unconditionally before
  returning — this was manually re-checked against the source.
  **Action item before final submission**: re-run `bash test.sh` on a
  machine with `valgrind` installed (e.g. via VS Code's WSL/Xcode setup
  from Phase 1) to get the formal "definitely lost: 0 bytes" result.

## Summary of Human Verification Performed

- [x] Code compiles with zero warnings under `-Wall -Wextra -std=c11`
- [x] Manual interactive test of every input branch
- [x] Automated `test.sh` run, 8/8 checks passing
- [x] Source manually reviewed for malloc/free balance
- [ ] Formal `valgrind` run (pending an environment with valgrind installed)
