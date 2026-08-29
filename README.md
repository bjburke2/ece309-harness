# ECE 309 Project 1 — LLM Mini-Harness in C

A minimal LLM agent harness written in standard C (POSIX-compatible). It
simulates the core responsibilities of an agent harness: running a
terminal loop, managing bounded conversation context, and dispatching
tool calls that the "model" itself can't reliably do (arithmetic).

## Features

- **Core loop** — reads user input from stdin with `fgets`, passes it to
  a mock model, prints the response, and shuts down safely on `exit` or
  EOF.
- **Context management** — a heap-allocated circular buffer stores the
  last **5** turns (user input + model response). Older turns are
  evicted automatically once the buffer is full. Type `history` at any
  prompt to view it.
- **Tool execution** — a built-in calculator tool. Typing a message
  containing `calc <a> <op> <b>` (e.g. `calc 12 * 4`) routes the request
  to `tool_calculator()` instead of the mock model's text rules,
  mirroring how a real harness dispatches LLM tool calls.
- **No external dependencies** — only `<stdio.h>`, `<string.h>`,
  `<stdlib.h>`, `<ctype.h>`.

## Build

```bash
gcc harness.c -o harness
```

## Run

```bash
./harness
```

Example session:

```
> hello
Hello there! I'm your mock LLM. How can I help you today?
> calc 12 * 4
[tool:calculator]  12 * 4 = 48
> history
---- Conversation history (last 2 turns) ----
[1] You: hello
    Bot: Hello there! I'm your mock LLM. How can I help you today?
[2] You: calc 12 * 4
    Bot: [tool:calculator]  12 * 4 = 48
-----------------------------------------------
> exit
Goodbye!
```

## Automated Testing

```bash
bash test.sh
```

`test.sh` compiles the harness, pipes scripted input into it, and checks:
- The hardcoded greeting fires on "hello"
- The calculator tool returns correct results
- Conversation history records and caps at 5 turns (oldest evicted first)
- `exit` shuts the program down cleanly
- Memory is not leaked (via `valgrind`, if installed; otherwise a manual
  allocation/free review is printed)

## Project Structure

```
ece309_harness/
├── harness.c            # main harness source (core loop, context, tool)
├── test.sh               # automated test script
├── vibe_coding_log.md     # SDD prompts + AI iteration log
└── README.md              # this file
```

## Design Notes (Specification Driven Development)

- **State machine**: `start -> prompt -> read line -> (exit? / history? / model+tool call) -> loop`,
  with EOF also treated as a safe shutdown trigger.
- **Memory safety**: `ConversationHistory` and its `Turn` array are each
  allocated exactly once (`history_create`) and freed exactly once
  (`history_destroy`), called unconditionally before `main` returns —
  verified by the leak check in `test.sh`.
- **Tool routing**: the mock model treats `calc <expr>` as a tool-call
  trigger rather than trying to "reason" about arithmetic itself, matching
  the assignment's requirement that the harness handle tasks (like math)
  the LLM is not designed to do reliably.
