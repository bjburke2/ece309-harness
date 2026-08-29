#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_INPUT_LEN 256
#define MAX_HISTORY 5

// Dynamic structure for history entries
typedef struct {
    char *user_input;
    char *model_response;
} Turn;

typedef struct {
    Turn turns[MAX_HISTORY];
    int count;
    int head;
} ContextManager;

void init_context(ContextManager *ctx) {
    ctx->count = 0;
    ctx->head = 0;
    for (int i = 0; i < MAX_HISTORY; i++) {
        ctx->turns[i].user_input = NULL;
        ctx->turns[i].model_response = NULL;
    }
}

// Safely clear allocated memory inside the ring buffer
void free_context(ContextManager *ctx) {
    for (int i = 0; i < MAX_HISTORY; i++) {
        if (ctx->turns[i].user_input != NULL) {
            free(ctx->turns[i].user_input);
            ctx->turns[i].user_input = NULL;
        }
        if (ctx->turns[i].model_response != NULL) {
            free(ctx->turns[i].model_response);
            ctx->turns[i].model_response = NULL;
        }
    }
}

void add_context(ContextManager *ctx, const char *input, const char *response) {
    // Free old memory at current slot if context ring is overwriting previous entries
    if (ctx->turns[ctx->head].user_input != NULL) {
        free(ctx->turns[ctx->head].user_input);
    }
    if (ctx->turns[ctx->head].model_response != NULL) {
        free(ctx->turns[ctx->head].model_response);
    }

    // Allocate fresh memory for new turns
    ctx->turns[ctx->head].user_input = strdup(input);
    ctx->turns[ctx->head].model_response = strdup(response);

    ctx->head = (ctx->head + 1) % MAX_HISTORY;
    if (ctx->count < MAX_HISTORY) {
        ctx->count++;
    }
}

int execute_math_tool(const char *input, double *result) {
    double a, b;
    char op;
    if (sscanf(input, "calc %lf %c %lf", &a, &op, &b) == 3) {
        switch (op) {
            case '+': *result = a + b; return 1;
            case '-': *result = a - b; return 1;
            case '*': *result = a * b; return 1;
            case '/': 
                if (b != 0) { *result = a / b; return 1; }
                return -1;
            default: return 0;
        }
    }
    return 0;
}

void mock_model_generate(const char *input, char *output, size_t out_size) {
    double tool_res;
    int tool_status = execute_math_tool(input, &tool_res);

    if (tool_status == 1) {
        snprintf(output, out_size, "[Tool Result]: %g", tool_res);
    } else if (tool_status == -1) {
        snprintf(output, out_size, "[Tool Error]: Division by zero.");
    } else if (strstr(input, "hello") != NULL || strstr(input, "Hello") != NULL) {
        snprintf(output, out_size, "Hello! How can I assist you with your harness today?");
    } else {
        snprintf(output, out_size, "Echo model output: %s", input);
    }
}

int main(void) {
    char input_buf[MAX_INPUT_LEN];
    char response_buf[512];
    ContextManager context;
    
    init_context(&context);

    while (1) {
        printf("> ");
        if (fgets(input_buf, sizeof(input_buf), stdin) == NULL) {
            break;
        }

        input_buf[strcspn(input_buf, "\r\n")] = 0;

        if (strcmp(input_buf, "exit") == 0) {
            break;
        }

        if (strlen(input_buf) == 0) {
            continue;
        }

        mock_model_generate(input_buf, response_buf, sizeof(response_buf));
        add_context(&context, input_buf, response_buf);
        printf("%s\n", response_buf);
    }

    // Clean up all dynamically allocated memory before program exit
    free_context(&context);
    return 0;
}