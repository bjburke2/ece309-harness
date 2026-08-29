/*
 * harness.c
 * ECE 309 Project 1: An LLM Mini-Harness in C
 *
 * A minimal LLM agent harness that:
 *   1. Runs a terminal-based core loop reading user input
 *   2. Manages a bounded conversation history (last MAX_TURNS turns)
 *   3. Calls a "mock model" function that simulates an LLM response
 *   4. Supports tool execution: a calculator tool the mock model
 *      invokes when it detects a math request (since LLMs are not
 *      reliable at arithmetic on their own).
 *
 * Standard C only: <stdio.h>, <string.h>, <stdlib.h>, <ctype.h>
 * Compiles with: gcc harness.c -o harness
 */

#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <ctype.h>

/* ---------- Configuration constants ---------- */
#define MAX_TURNS      5      /* how many past turns we remember   */
#define MAX_LINE       512    /* max length of one line of input   */
#define MAX_RESPONSE   1024   /* max length of a model response    */

/* ---------- Context management ---------- */

/* One "turn" = one user message + one model response */
typedef struct {
    char user_input[MAX_LINE];
    char model_response[MAX_RESPONSE];
} Turn;

/* Fixed-size ring buffer holding the last MAX_TURNS turns.
 * We allocate this on the heap with malloc to practice explicit
 * memory management (and to give the AI-generated test script
 * something meaningful to check for leaks). */
typedef struct {
    Turn *turns;      /* array of MAX_TURNS Turn structs (heap) */
    int   count;      /* how many turns have been filled so far */
    int   next_slot;  /* index where the next turn will be written */
} ConversationHistory;

/* Allocate and zero-initialize the conversation history */
ConversationHistory *history_create(void) {
    ConversationHistory *h = malloc(sizeof(ConversationHistory));
    if (!h) {
        fprintf(stderr, "Fatal: could not allocate ConversationHistory\n");
        exit(EXIT_FAILURE);
    }
    h->turns = calloc(MAX_TURNS, sizeof(Turn));
    if (!h->turns) {
        fprintf(stderr, "Fatal: could not allocate turn buffer\n");
        free(h);
        exit(EXIT_FAILURE);
    }
    h->count = 0;
    h->next_slot = 0;
    return h;
}

/* Free everything we allocated for the history (no leaks) */
void history_destroy(ConversationHistory *h) {
    if (!h) return;
    free(h->turns);
    free(h);
}

/* Record a new turn, overwriting the oldest turn once we exceed
 * MAX_TURNS (simple circular buffer behavior). */
void history_add(ConversationHistory *h, const char *user_input,
                  const char *model_response) {
    Turn *slot = &h->turns[h->next_slot];

    strncpy(slot->user_input, user_input, MAX_LINE - 1);
    slot->user_input[MAX_LINE - 1] = '\0';

    strncpy(slot->model_response, model_response, MAX_RESPONSE - 1);
    slot->model_response[MAX_RESPONSE - 1] = '\0';

    h->next_slot = (h->next_slot + 1) % MAX_TURNS;
    if (h->count < MAX_TURNS) {
        h->count++;
    }
}

/* Print the stored history in chronological order (oldest first) */
void history_print(const ConversationHistory *h) {
    if (h->count == 0) {
        printf("(no conversation history yet)\n");
        return;
    }
    printf("---- Conversation history (last %d turns) ----\n", h->count);
    int start = (h->count < MAX_TURNS) ? 0 : h->next_slot;
    for (int i = 0; i < h->count; i++) {
        int idx = (start + i) % MAX_TURNS;
        printf("[%d] You: %s\n", i + 1, h->turns[idx].user_input);
        printf("    Bot: %s\n", h->turns[idx].model_response);
    }
    printf("-----------------------------------------------\n");
}

/* ---------- Tool execution: calculator ---------- */

/* Very small calculator tool. Supports "NUM OP NUM" where OP is
 * one of + - * /  (e.g. "3 + 4", "10 / 2").
 * Returns 1 on success and writes the result string into 'out',
 * or returns 0 if the input could not be parsed as a calculation. */
int tool_calculator(const char *expr, char *out, size_t out_size) {
    double a, b, result;
    char op;

    /* Try to parse "a OP b" with optional surrounding spaces */
    if (sscanf(expr, " %lf %c %lf", &a, &op, &b) != 3) {
        return 0;
    }

    switch (op) {
        case '+': result = a + b; break;
        case '-': result = a - b; break;
        case '*': result = a * b; break;
        case '/':
            if (b == 0.0) {
                snprintf(out, out_size, "Error: division by zero");
                return 1;
            }
            result = a / b;
            break;
        default:
            return 0; /* not a recognized operator */
    }

    snprintf(out, out_size, "%g", result);
    return 1;
}

/* Detect whether the user is asking for a calculation. We look for
 * the keyword "calc" (case-insensitive) followed by an expression,
 * e.g. "calc 3 + 4". */
int extract_calc_expression(const char *input, char *expr_out, size_t expr_size) {
    const char *keyword = "calc";
    size_t klen = strlen(keyword);
    size_t ilen = strlen(input);

    for (size_t i = 0; i + klen <= ilen; i++) {
        int match = 1;
        for (size_t j = 0; j < klen; j++) {
            if (tolower((unsigned char)input[i + j]) != keyword[j]) {
                match = 0;
                break;
            }
        }
        if (match) {
            /* Copy everything after "calc" as the expression */
            strncpy(expr_out, input + i + klen, expr_size - 1);
            expr_out[expr_size - 1] = '\0';
            return 1;
        }
    }
    return 0;
}

/* ---------- Mock model ---------- */

/* Simulates an LLM. This does NOT call any real API -- it uses
 * simple rules so the harness can be tested deterministically.
 * It also decides when to invoke the calculator tool, mimicking
 * how a real agent harness routes model output to tool calls. */
void mock_model(const char *user_input, char *response_out, size_t out_size) {
    char expr[MAX_LINE];
    char calc_result[128];

    /* Tool-use path: does the input look like a calculation request? */
    if (extract_calc_expression(user_input, expr, sizeof(expr))) {
        if (tool_calculator(expr, calc_result, sizeof(calc_result))) {
            snprintf(response_out, out_size,
                     "[tool:calculator] %s = %s", expr, calc_result);
            return;
        } else {
            snprintf(response_out, out_size,
                     "I detected a calculation request but could not parse "
                     "the expression '%s'. Try the format: calc 3 + 4", expr);
            return;
        }
    }

    /* Plain text rules */
    char lower[MAX_LINE];
    size_t n = strlen(user_input);
    if (n >= MAX_LINE) n = MAX_LINE - 1;
    for (size_t i = 0; i < n; i++) {
        lower[i] = (char)tolower((unsigned char)user_input[i]);
    }
    lower[n] = '\0';

    if (strstr(lower, "hello") != NULL) {
        snprintf(response_out, out_size,
                 "Hello there! I'm your mock LLM. How can I help you today?");
    } else if (strstr(lower, "history") != NULL) {
        snprintf(response_out, out_size,
                 "(Tip: type 'exit' to quit, or 'calc <a> <op> <b>' for math.)");
    } else {
        /* Default: echo the input back */
        snprintf(response_out, out_size, "You said: \"%s\"", user_input);
    }
}

/* ---------- Core loop ---------- */

int main(void) {
    char line[MAX_LINE];
    char response[MAX_RESPONSE];

    ConversationHistory *history = history_create();

    printf("=== ECE 309 Mini LLM Harness ===\n");
    printf("Type a message, 'calc <a> <op> <b>' for the calculator tool,\n");
    printf("'history' to view context, or 'exit' to quit.\n\n");

    while (1) {
        printf("> ");
        fflush(stdout);

        if (fgets(line, sizeof(line), stdin) == NULL) {
            /* EOF (e.g. Ctrl+D or piped input ran out) -> shut down safely */
            printf("\n[EOF detected, shutting down]\n");
            break;
        }

        /* Strip trailing newline */
        size_t len = strlen(line);
        if (len > 0 && line[len - 1] == '\n') {
            line[len - 1] = '\0';
        }

        /* Safe shutdown trigger */
        if (strcmp(line, "exit") == 0) {
            printf("Goodbye!\n");
            break;
        }

        /* Special command: dump history without calling the model */
        if (strcmp(line, "history") == 0) {
            history_print(history);
            continue;
        }

        /* Skip empty lines without recording them */
        if (strlen(line) == 0) {
            continue;
        }

        mock_model(line, response, sizeof(response));
        printf("%s\n", response);

        history_add(history, line, response);
    }

    history_destroy(history);
    return 0;
}
