#include <ctype.h>
#include <dlfcn.h>
#include <errno.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#include <readline/history.h>
#include <readline/readline.h>

static bool compile_shared_object(const char *source_path, const char *library_path) {
    pid_t compiler = fork();
    if (compiler == -1) {
        perror("fork");
        return false;
    }
    if (compiler == 0) {
        // Earlier definitions are resolved by dlopen and all return int.
        execlp("gcc", "gcc", "-shared", "-fPIC", "-Wno-implicit-function-declaration",
               "-o", library_path, source_path, (char *)NULL);
        perror("gcc");
        _exit(127);
    }

    int status;
    pid_t waited;
    do {
        waited = waitpid(compiler, &status, 0);
    } while (waited == -1 && errno == EINTR);
    if (waited == -1) {
        perror("waitpid");
        return false;
    }
    return WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

static void *compile_and_load_source(const char *code, int visibility) {
    char directory[] = "/tmp/crepl.XXXXXX";
    if (mkdtemp(directory) == NULL) {
        perror("mkdtemp");
        return NULL;
    }

    char source_path[sizeof(directory) + sizeof("/input.c")];
    char library_path[sizeof(directory) + sizeof("/input.so")];
    snprintf(source_path, sizeof(source_path), "%s/input.c", directory);
    snprintf(library_path, sizeof(library_path), "%s/input.so", directory);

    bool source_written = false;
    FILE *source = fopen(source_path, "w");
    if (source == NULL) {
        perror(source_path);
    } else {
        source_written = fprintf(source, "%s\n", code) >= 0;
        if (!source_written) {
            perror(source_path);
        }
        if (fclose(source) == EOF) {
            perror(source_path);
            source_written = false;
        }
    }

    void *library = NULL;
    if (source_written && compile_shared_object(source_path, library_path)) {
        library = dlopen(library_path, RTLD_NOW | visibility);
        if (library == NULL) {
            fprintf(stderr, "%s\n", dlerror());
        }
    }

    unlink(source_path);
    unlink(library_path);
    rmdir(directory);
    return library;
}

static bool has_function_body(const char *definition) {
    bool has_parameter_list = false;
    const char *token;

    while ((token = strpbrk(definition, "({/=;")) != NULL) {
        switch (*token) {
        case '(':
            has_parameter_list = true;
            definition = token + 1;
            break;
        case '{':
            return has_parameter_list;
        case '/':
            if (token[1] != '*') {
                return false;
            }
            const char *end = strstr(token + 2, "*/");
            if (end == NULL) {
                return false;
            }
            definition = end + 2;
            break;
        default:
            // An initializer or a declaration ends the search before a body.
            return false;
        }
    }
    return false;
}

bool compile_and_load_function(const char *function_def) {
    if (!has_function_body(function_def)) {
        fprintf(stderr, "Expected a function definition.\n");
        return false;
    }

    // Keep successful definitions loaded for subsequent inputs.
    return compile_and_load_source(function_def, RTLD_GLOBAL) != NULL;
}

bool evaluate_expression(const char *expression, int *result) {
    const char format[] = "int __crepl_eval(void) {\n    return (\n%s\n    );\n}";
    size_t capacity = sizeof(format) + strlen(expression);
    char *code = malloc(capacity);
    if (code == NULL) {
        perror("malloc");
        return false;
    }
    snprintf(code, capacity, format, expression);
    void *library = compile_and_load_source(code, RTLD_LOCAL);
    free(code);
    if (library == NULL) {
        return false;
    }

    dlerror();
    int (*evaluate)(void) = (int (*)(void))dlsym(library, "__crepl_eval");
    const char *error = dlerror();
    if (error != NULL) {
        fprintf(stderr, "%s\n", error);
        dlclose(library);
        return false;
    }

    *result = evaluate();
    dlclose(library);
    return true;
}

static void handle_line(const char *line, bool interactive) {
    const char *input = line;
    while (isspace((unsigned char)*input)) {
        input++;
    }
    if (*input == '\0') {
        return;
    }
    if (interactive) {
        add_history(line);
    }

    bool is_definition = strncmp(input, "int", 3) == 0 &&
                         !isalnum((unsigned char)input[3]) && input[3] != '_';
    if (is_definition) {
        puts(compile_and_load_function(input) ? "OK." : "Error.");
    } else {
        int result;
        if (evaluate_expression(input, &result)) {
            printf("= %d.\n", result);
        } else {
            puts("Error.");
        }
    }
    fflush(stdout);
}

int main(void) {
    if (isatty(STDIN_FILENO) && isatty(STDERR_FILENO)) {
        rl_outstream = stderr;
        using_history();

        char *line;
        while ((line = readline("crepl> ")) != NULL) {
            handle_line(line, true);
            free(line);
        }
        clear_history();
        return EXIT_SUCCESS;
    }

    char *line = NULL;
    size_t capacity = 0;
    ssize_t length;
    while ((length = getline(&line, &capacity, stdin)) != -1) {
        if (length > 0 && line[length - 1] == '\n') {
            line[length - 1] = '\0';
        }
        handle_line(line, false);
    }
    if (!feof(stdin)) {
        perror("getline");
        free(line);
        return EXIT_FAILURE;
    }
    free(line);
    return EXIT_SUCCESS;
}
