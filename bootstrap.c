#include <errno.h>
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#define LINE_CAP 4097
#define STAGE_CAP 256
#define EXPR_CAP 32768
#define TEXT_CAP 4096
#define LIST_CAP 256
#define INPUT_CAP 4096
#define FUNCTION_CAP 64
#define TRANSFORM_CAP 256
#define STATEMENT_CAP 10000

typedef enum {
    OP_ADD,
    OP_SUBTRACT,
    OP_MULTIPLY,
    OP_DIVIDE,
    OP_GREATER,
    OP_LESS,
    OP_EQUAL,
    OP_NOT_EQUAL,
    OP_CHOOSE
} Operation;

typedef struct {
    Operation operation;
    int64_t first;
    int64_t second;
} Transform;

typedef struct {
    char name[64];
    Transform transforms[TRANSFORM_CAP];
    size_t transform_count;
} Function;

typedef struct {
    Function functions[FUNCTION_CAP];
    size_t function_count;
    size_t statement_count;
    int uses_fold;
} Compiler;

static Compiler compiler_state;

static void report_error(size_t line_number, const char *message) {
    fprintf(stderr, "alir-bootstrap: line %zu: %s\n", line_number, message);
}

static char *trim(char *text) {
    while (*text == ' ' || *text == '\t' || *text == '\r' || *text == '\n') {
        text++;
    }
    size_t length = strlen(text);
    while (length > 0 &&
           (text[length - 1] == ' ' || text[length - 1] == '\t' ||
            text[length - 1] == '\r' || text[length - 1] == '\n')) {
        text[--length] = '\0';
    }
    return text;
}

static int parse_i64(const char *text, int64_t *result) {
    char *end = NULL;
    errno = 0;
    intmax_t value = strtoimax(text, &end, 10);
    if (text == end || errno == ERANGE || value < INT64_MIN || value > INT64_MAX) {
        return 0;
    }
    while (*end == ' ' || *end == '\t') {
        end++;
    }
    if (*end != '\0') {
        return 0;
    }
    *result = (int64_t)value;
    return 1;
}

static int append_text(char *buffer, size_t capacity, const char *text) {
    size_t used = strlen(buffer);
    size_t length = strlen(text);
    if (length >= capacity - used) {
        return 0;
    }
    memcpy(buffer + used, text, length + 1);
    return 1;
}

static int append_integer(char *buffer, size_t capacity, int64_t value) {
    char literal[64];
    int length;
    if (value == INT64_MIN) {
        return append_text(buffer, capacity, "(-9223372036854775807LL - 1LL)");
    }
    length = snprintf(literal, sizeof(literal), "%lldLL", (long long)value);
    return length > 0 && (size_t)length < sizeof(literal) &&
           append_text(buffer, capacity, literal);
}

static int parse_call(char *stage, const char **name, char **arguments) {
    char *open = strchr(stage, '(');
    size_t length = strlen(stage);
    if (open == NULL || length < 3 || stage[length - 1] != ')') {
        return 0;
    }
    stage[length - 1] = '\0';
    *open = '\0';
    *name = trim(stage);
    *arguments = trim(open + 1);
    return 1;
}

static int checked_multiply(int64_t left, int64_t right, int64_t *result) {
    if (left > 0) {
        if ((right > 0 && left > INT64_MAX / right) ||
            (right < 0 && right < INT64_MIN / left)) {
            return 0;
        }
    } else if (left < 0) {
        if ((right > 0 && left < INT64_MIN / right) ||
            (right < 0 && left < INT64_MAX / right)) {
            return 0;
        }
    }
    *result = left * right;
    return 1;
}

static int split_stages(char *source, char **stages, size_t *stage_count,
                        size_t line_number) {
    char *cursor = source;
    int in_string = 0;
    int escaped = 0;
    *stage_count = 0;
    for (char *scan = source; *scan != '\0'; scan++) {
        if (in_string) {
            if (escaped) escaped = 0;
            else if (*scan == '\\') escaped = 1;
            else if (*scan == '"') in_string = 0;
            continue;
        }
        if (*scan == '"') {
            in_string = 1;
            continue;
        }
        if (scan[0] == '-' && scan[1] == '>') {
            if (*stage_count == STAGE_CAP) {
                report_error(line_number, "too many pipeline stages");
                return 0;
            }
            *scan = '\0';
            stages[(*stage_count)++] = trim(cursor);
            scan++;
            cursor = scan + 1;
        }
    }
    if (in_string || escaped) {
        report_error(line_number, "unterminated text literal");
        return 0;
    }
    if (*stage_count == STAGE_CAP) {
        report_error(line_number, "too many pipeline stages");
        return 0;
    }
    stages[(*stage_count)++] = trim(cursor);
    for (size_t i = 0; i < *stage_count; i++) {
        if (*stages[i] == '\0') {
            report_error(line_number, "empty pipeline stage");
            return 0;
        }
    }
    return 1;
}

static int parse_text_literal(const char *source, char *text, size_t capacity) {
    size_t output_length = 0;
    if (*source != '"') {
        return 0;
    }
    source++;
    while (*source != '\0' && *source != '"') {
        unsigned char character = (unsigned char)*source++;
        if (character == '\\') {
            character = (unsigned char)*source++;
            if (character == 'n') character = '\n';
            else if (character == 'r') character = '\r';
            else if (character == 't') character = '\t';
            else if (character != '\\' && character != '"') return 0;
        }
        if ((character < 0x20 && character != '\n' && character != '\r' &&
             character != '\t') || character > 0x7e ||
            output_length + 1 >= capacity) {
            return 0;
        }
        text[output_length++] = (char)character;
    }
    if (*source != '"') {
        return 0;
    }
    source++;
    while (*source == ' ' || *source == '\t') source++;
    if (*source != '\0') {
        return 0;
    }
    text[output_length] = '\0';
    return 1;
}

static int append_c_string(char *buffer, size_t capacity, const char *text) {
    if (!append_text(buffer, capacity, "\"")) return 0;
    for (; *text != '\0'; text++) {
        char escaped[3] = {0, 0, 0};
        const char *piece = escaped;
        switch (*text) {
        case '"': escaped[0] = '\\'; escaped[1] = '"'; break;
        case '\\': escaped[0] = '\\'; escaped[1] = '\\'; break;
        case '\n': escaped[0] = '\\'; escaped[1] = 'n'; break;
        case '\r': escaped[0] = '\\'; escaped[1] = 'r'; break;
        case '\t': escaped[0] = '\\'; escaped[1] = 't'; break;
        default: escaped[0] = *text; break;
        }
        if (!append_text(buffer, capacity, piece)) return 0;
    }
    return append_text(buffer, capacity, "\"");
}

static int is_identifier(const char *text) {
    if (*text < 'a' || *text > 'z') {
        return 0;
    }
    for (text++; *text != '\0'; text++) {
        if ((*text < 'a' || *text > 'z') &&
            (*text < '0' || *text > '9') && *text != '_') {
            return 0;
        }
    }
    return 1;
}

static int find_function(const char *name, const Compiler *compiler) {
    for (size_t i = 0; i < compiler->function_count; i++) {
        if (strcmp(name, compiler->functions[i].name) == 0) {
            return (int)i;
        }
    }
    return -1;
}

static int append_transform(Transform *transforms, size_t *count,
                            Transform transform, size_t line_number) {
    if (*count == TRANSFORM_CAP) {
        report_error(line_number, "expanded transform list exceeds fixed limit");
        return 0;
    }
    transforms[(*count)++] = transform;
    return 1;
}

static int parse_transform_stage(char *stage, Transform *transforms,
                                 size_t *transform_count,
                                 const Compiler *compiler,
                                 size_t line_number) {
    const char *name;
    char *arguments;
    Transform transform = {0};
    int64_t value;

    if (parse_call(stage, &name, &arguments)) {
        if (strcmp(name, "pilih") == 0) {
            char *comma = strchr(arguments, ',');
            if (comma == NULL) {
                report_error(line_number, "pilih expects two integer arguments");
                return 0;
            }
            *comma = '\0';
            if (!parse_i64(trim(arguments), &transform.first) ||
                !parse_i64(trim(comma + 1), &transform.second)) {
                report_error(line_number, "pilih expects two signed 64-bit integer arguments");
                return 0;
            }
            transform.operation = OP_CHOOSE;
        } else {
            if (!parse_i64(arguments, &value)) {
                report_error(line_number, "operation expects one signed 64-bit integer argument");
                return 0;
            }
            transform.first = value;
            if (strcmp(name, "tambah") == 0) transform.operation = OP_ADD;
            else if (strcmp(name, "kurang") == 0) transform.operation = OP_SUBTRACT;
            else if (strcmp(name, "kali") == 0) transform.operation = OP_MULTIPLY;
            else if (strcmp(name, "bagi") == 0) transform.operation = OP_DIVIDE;
            else if (strcmp(name, "lebih_dari") == 0) transform.operation = OP_GREATER;
            else if (strcmp(name, "kurang_dari") == 0) transform.operation = OP_LESS;
            else if (strcmp(name, "sama_dengan") == 0) transform.operation = OP_EQUAL;
            else if (strcmp(name, "beda_dengan") == 0) transform.operation = OP_NOT_EQUAL;
            else {
                report_error(line_number, "unsupported numeric operation");
                return 0;
            }
        }
        return append_transform(transforms, transform_count, transform, line_number);
    }

    if (!is_identifier(stage)) {
        report_error(line_number, "invalid transform or function name");
        return 0;
    }
    int index = find_function(stage, compiler);
    if (index < 0) {
        report_error(line_number, "unknown function (define it before use)");
        return 0;
    }
    const Function *function = &compiler->functions[index];
    if (function->transform_count > TRANSFORM_CAP - *transform_count) {
        report_error(line_number, "expanded transform list exceeds fixed limit");
        return 0;
    }
    for (size_t i = 0; i < function->transform_count; i++) {
        transforms[(*transform_count)++] = function->transforms[i];
    }
    return 1;
}

static int parse_transform_list(char *source, Transform *transforms,
                                size_t *transform_count,
                                const Compiler *compiler,
                                size_t line_number) {
    char *stages[STAGE_CAP];
    size_t stage_count;
    if (!split_stages(source, stages, &stage_count, line_number)) {
        return 0;
    }
    *transform_count = 0;
    for (size_t i = 0; i < stage_count; i++) {
        if (!parse_transform_stage(stages[i], transforms, transform_count,
                                  compiler, line_number)) {
            return 0;
        }
    }
    return 1;
}

static int parse_function_declaration(char *line, Compiler *compiler,
                                      size_t line_number) {
    size_t length = strlen(line);
    if (length < 6 || strncmp(line, "fungsi", 6) != 0 ||
        (line[6] != ' ' && line[6] != '\t' && line[6] != '\0')) {
        return 0;
    }
    char *declaration = trim(line + 6);
    char *equals = strchr(declaration, '=');
    if (equals == NULL) {
        report_error(line_number, "function definition must use fungsi name = transforms");
        return -1;
    }
    *equals = '\0';
    char *name = trim(declaration);
    char *body = trim(equals + 1);
    if (!is_identifier(name) || *body == '\0') {
        report_error(line_number, "invalid function definition");
        return -1;
    }
    static const char *reserved_names[] = {
        "tambah", "kurang", "kali", "bagi", "lebih_dari", "kurang_dari",
        "sama_dengan", "beda_dengan", "pilih", "panjang", "baca_byte",
        "baca_lipat", "jumlahkan", "cetak", "fungsi", "ulang", "gabung", "huruf_kecil",
        "huruf_besar", "potong", "diawali", "mengandung"
    };
    int reserved = 0;
    for (size_t i = 0; i < sizeof(reserved_names) / sizeof(reserved_names[0]); i++) {
        if (strcmp(name, reserved_names[i]) == 0) {
            reserved = 1;
            break;
        }
    }
    if (reserved || find_function(name, compiler) >= 0) {
        report_error(line_number, "function name is reserved or already defined");
        return -1;
    }
    if (compiler->function_count == FUNCTION_CAP) {
        report_error(line_number, "function table exceeds fixed limit");
        return -1;
    }
    Function definition = {0};
    size_t name_length = strlen(name);
    if (name_length >= sizeof(definition.name) ||
        !parse_transform_list(body, definition.transforms,
                              &definition.transform_count, compiler, line_number)) {
        if (name_length >= sizeof(definition.name)) {
            report_error(line_number, "function name exceeds 63-byte limit");
        }
        return -1;
    }
    memcpy(definition.name, name, name_length + 1);
    compiler->functions[compiler->function_count++] = definition;
    return 1;
}

static int apply_transform(const Transform *transform, int64_t *minimum,
                           int64_t *maximum, char *expression,
                           size_t expression_capacity, size_t line_number) {
    int64_t next_minimum = 0;
    int64_t next_maximum = 0;
    const char *operator = NULL;
    char next_expression[EXPR_CAP] = "";
    int64_t argument = transform->first;

    switch (transform->operation) {
    case OP_ADD:
        if ((argument > 0 && *maximum > INT64_MAX - argument) ||
            (argument < 0 && *minimum < INT64_MIN - argument)) {
            report_error(line_number, "addition overflows signed 64-bit integer");
            return 0;
        }
        next_minimum = *minimum + argument;
        next_maximum = *maximum + argument;
        operator = "+";
        break;
    case OP_SUBTRACT:
        if ((argument < 0 && *maximum > INT64_MAX + argument) ||
            (argument > 0 && *minimum < INT64_MIN + argument)) {
            report_error(line_number, "subtraction overflows signed 64-bit integer");
            return 0;
        }
        next_minimum = *minimum - argument;
        next_maximum = *maximum - argument;
        operator = "-";
        break;
    case OP_MULTIPLY: {
        int64_t first;
        int64_t second;
        if (!checked_multiply(*minimum, argument, &first) ||
            !checked_multiply(*maximum, argument, &second)) {
            report_error(line_number, "multiplication overflows signed 64-bit integer");
            return 0;
        }
        next_minimum = first < second ? first : second;
        next_maximum = first > second ? first : second;
        operator = "*";
        break;
    }
    case OP_DIVIDE:
        if (argument == 0) {
            report_error(line_number, "division by zero");
            return 0;
        }
        if (*minimum == INT64_MIN && argument == -1) {
            report_error(line_number, "division overflows signed 64-bit integer");
            return 0;
        }
        next_minimum = *minimum / argument;
        next_maximum = *maximum / argument;
        if (next_minimum > next_maximum) {
            int64_t temporary = next_minimum;
            next_minimum = next_maximum;
            next_maximum = temporary;
        }
        operator = "/";
        break;
    case OP_GREATER:
        next_maximum = 1;
        operator = ">";
        break;
    case OP_LESS:
        next_maximum = 1;
        operator = "<";
        break;
    case OP_EQUAL:
        next_maximum = 1;
        operator = "==";
        break;
    case OP_NOT_EQUAL:
        next_maximum = 1;
        operator = "!=";
        break;
    case OP_CHOOSE:
        next_minimum = transform->first < transform->second
                           ? transform->first : transform->second;
        next_maximum = transform->first > transform->second
                           ? transform->first : transform->second;
        if (!append_text(next_expression, sizeof(next_expression), "((") ||
            !append_text(next_expression, sizeof(next_expression), expression) ||
            !append_text(next_expression, sizeof(next_expression), ") ? ") ||
            !append_integer(next_expression, sizeof(next_expression), transform->first) ||
            !append_text(next_expression, sizeof(next_expression), " : ") ||
            !append_integer(next_expression, sizeof(next_expression), transform->second) ||
            !append_text(next_expression, sizeof(next_expression), ")")) {
            report_error(line_number, "generated expression exceeds fixed compiler limit");
            return 0;
        }
        break;
    }

    if (transform->operation != OP_CHOOSE) {
        next_expression[0] = '\0';
        if (!append_text(next_expression, sizeof(next_expression), "((") ||
            !append_text(next_expression, sizeof(next_expression), expression) ||
            !append_text(next_expression, sizeof(next_expression), ") ") ||
            !append_text(next_expression, sizeof(next_expression), operator) ||
            !append_text(next_expression, sizeof(next_expression), " ") ||
            !append_integer(next_expression, sizeof(next_expression), argument) ||
            !append_text(next_expression, sizeof(next_expression), ")")) {
            report_error(line_number, "generated expression exceeds fixed compiler limit");
            return 0;
        }
    }
    if (strlen(next_expression) >= expression_capacity) {
        report_error(line_number, "generated expression exceeds fixed compiler limit");
        return 0;
    }
    memcpy(expression, next_expression, strlen(next_expression) + 1);
    *minimum = next_minimum;
    *maximum = next_maximum;
    return 1;
}

static int parse_integer_list(char *source, int64_t *values, size_t *count,
                              size_t line_number) {
    size_t length = strlen(source);
    if (length == 0 || source[0] != '[') return 0;
    char *end = source + length;
    while (end > source && (end[-1] == ' ' || end[-1] == '\t')) end--;
    if (end == source || end[-1] != ']') {
        report_error(line_number, "invalid integer-list literal");
        return -1;
    }
    end[-1] = '\0';
    char *cursor = trim(source + 1);
    *count = 0;
    if (*cursor == '\0') return 1;
    for (;;) {
        if (*count == LIST_CAP) {
            report_error(line_number, "integer list exceeds fixed 256-item limit");
            return -1;
        }
        char *comma = strchr(cursor, ',');
        if (comma != NULL) *comma = '\0';
        if (!parse_i64(trim(cursor), &values[(*count)++])) {
            report_error(line_number, "integer list expects signed 64-bit literals");
            return -1;
        }
        if (comma == NULL) break;
        cursor = trim(comma + 1);
        if (*cursor == '\0') {
            report_error(line_number, "integer list has an empty item");
            return -1;
        }
    }
    return 1;
}

static int emit_number(FILE *output, int validate_only, int64_t value,
                       size_t line_number) {
    if (!validate_only) {
        char literal[64] = "";
        if (!append_integer(literal, sizeof(literal), value) ||
            fprintf(output, "    printf(\"%%\" PRId64 \"\\n\", (int64_t)(%s));\n",
                    literal) < 0) {
            report_error(line_number, "failed writing generated C");
            return 0;
        }
    }
    return 1;
}

static int compile_text_pipeline(char **stages, size_t stage_count,
                                 FILE *output, size_t line_number,
                                 int validate_only) {
    char text[TEXT_CAP];
    if (!parse_text_literal(stages[0], text, sizeof(text))) {
        report_error(line_number, "invalid or oversized ASCII text literal");
        return 0;
    }
    size_t transform_end = stage_count - 1;
    if (transform_end > 1) {
        char *last = stages[transform_end - 1];
        char probe[LINE_CAP];
        const char *name;
        char *arguments;
        if (strcmp(last, "panjang") == 0) {
            transform_end--;
        } else {
            size_t last_length = strlen(last);
            if (last_length >= sizeof(probe)) {
                report_error(line_number, "text output stage exceeds fixed limit");
                return 0;
            }
            memcpy(probe, last, last_length + 1);
            if (parse_call(probe, &name, &arguments) &&
                (strcmp(name, "byte") == 0 || strcmp(name, "diawali") == 0 ||
                 strcmp(name, "mengandung") == 0)) {
                transform_end--;
            }
        }
    }

    for (size_t i = 1; i < transform_end; i++) {
        char *stage = stages[i];
        const char *name;
        char *arguments;
        if (parse_call(stage, &name, &arguments)) {
            if (strcmp(name, "gabung") == 0) {
                char suffix[TEXT_CAP];
                size_t current_length = strlen(text);
                if (!parse_text_literal(arguments, suffix, sizeof(suffix)) ||
                    current_length + strlen(suffix) >= sizeof(text)) {
                    report_error(line_number, "invalid or oversized gabung text");
                    return 0;
                }
                memcpy(text + current_length, suffix, strlen(suffix) + 1);
            } else if (strcmp(name, "potong") == 0) {
                char *comma = strchr(arguments, ',');
                int64_t start;
                int64_t length;
                size_t current_length = strlen(text);
                if (comma == NULL) {
                    report_error(line_number, "potong expects start and length");
                    return 0;
                }
                *comma = '\0';
                if (!parse_i64(trim(arguments), &start) ||
                    !parse_i64(trim(comma + 1), &length) ||
                    start < 0 || length < 0 ||
                    (uint64_t)start > current_length ||
                    (uint64_t)length > current_length - (size_t)start) {
                    report_error(line_number, "text slice is outside literal bounds");
                    return 0;
                }
                memmove(text, text + (size_t)start, (size_t)length);
                text[(size_t)length] = '\0';
            } else {
                report_error(line_number, "unsupported text transform");
                return 0;
            }
        } else if (strcmp(stage, "huruf_kecil") == 0) {
            for (char *character = text; *character != '\0'; character++) {
                if (*character >= 'A' && *character <= 'Z') *character += 'a' - 'A';
            }
        } else if (strcmp(stage, "huruf_besar") == 0) {
            for (char *character = text; *character != '\0'; character++) {
                if (*character >= 'a' && *character <= 'z') *character -= 'a' - 'A';
            }
        } else {
            report_error(line_number, "unsupported text transform");
            return 0;
        }
    }

    if (transform_end == stage_count - 1) {
        char literal[TEXT_CAP * 2 + 3] = "";
        if (!append_c_string(literal, sizeof(literal), text)) {
            report_error(line_number, "generated text literal exceeds fixed limit");
            return 0;
        }
        if (!validate_only &&
            fprintf(output, "    printf(\"%%s\\n\", %s);\n", literal) < 0) {
            report_error(line_number, "failed writing generated C");
            return 0;
        }
        return 1;
    }

    char *terminal = stages[transform_end];
    if (strcmp(terminal, "panjang") == 0) {
        return emit_number(output, validate_only, (int64_t)strlen(text), line_number);
    }
    const char *name;
    char *arguments;
    if (!parse_call(terminal, &name, &arguments)) {
        report_error(line_number, "invalid text output stage");
        return 0;
    }
    if (strcmp(name, "byte") == 0) {
        int64_t index;
        size_t text_length = strlen(text);
        if (!parse_i64(arguments, &index) || index < 0 ||
            (uint64_t)index >= text_length) {
            report_error(line_number, "text byte index is outside literal bounds");
            return 0;
        }
        return emit_number(output, validate_only, (unsigned char)text[index],
                           line_number);
    }
    if (strcmp(name, "diawali") == 0 || strcmp(name, "mengandung") == 0) {
        char needle[TEXT_CAP];
        if (!parse_text_literal(arguments, needle, sizeof(needle))) {
            report_error(line_number, "invalid text search literal");
            return 0;
        }
        int matches = strcmp(name, "diawali") == 0
                          ? strncmp(text, needle, strlen(needle)) == 0
                          : strstr(text, needle) != NULL;
        return emit_number(output, validate_only, matches ? 1 : 0, line_number);
    }
    report_error(line_number, "unsupported text output");
    return 0;
}

static int compile_list_pipeline(char **stages, size_t stage_count,
                                 FILE *output, size_t line_number,
                                 int validate_only) {
    int64_t values[LIST_CAP];
    size_t count;
    int parsed = parse_integer_list(stages[0], values, &count, line_number);
    if (parsed <= 0) return 0;
    if (stage_count != 3 || strcmp(stages[2], "cetak") != 0) {
        report_error(line_number, "integer-list pipeline must be [values] -> operation -> cetak");
        return 0;
    }
    if (strcmp(stages[1], "panjang") == 0) {
        return emit_number(output, validate_only, (int64_t)count, line_number);
    }
    if (strcmp(stages[1], "jumlah") == 0) {
        int64_t sum = 0;
        for (size_t i = 0; i < count; i++) {
            if ((values[i] > 0 && sum > INT64_MAX - values[i]) ||
                (values[i] < 0 && sum < INT64_MIN - values[i])) {
                report_error(line_number, "integer-list sum overflows signed 64-bit integer");
                return 0;
            }
            sum += values[i];
        }
        return emit_number(output, validate_only, sum, line_number);
    }
    const char *name;
    char *arguments;
    if (parse_call(stages[1], &name, &arguments) &&
        strcmp(name, "byte") == 0) {
        int64_t index;
        if (!parse_i64(arguments, &index) || index < 0 ||
            (uint64_t)index >= count) {
            report_error(line_number, "array index is outside the static list");
            return 0;
        }
        return emit_number(output, validate_only, values[index], line_number);
    }
    report_error(line_number, "unsupported integer-list operation");
    return 0;
}

static int compile_pipeline(char *source, FILE *output, Compiler *compiler,
                            size_t line_number, int validate_only,
                            int *uses_input) {
    char *stages[STAGE_CAP];
    size_t stage_count;
    Transform transforms[TRANSFORM_CAP];
    size_t transform_count = 0;
    char expression[EXPR_CAP] = "";
    int64_t minimum;
    int64_t maximum;
    int input = 0;

    if (!split_stages(source, stages, &stage_count, line_number) ||
        stage_count < 2 ||
        strcmp(stages[stage_count - 1], "cetak") != 0) {
        report_error(line_number, "expected a pipeline ending with cetak");
        return 0;
    }
    if (stages[0][0] == '"') {
        if (compiler->statement_count == STATEMENT_CAP) {
            report_error(line_number, "expanded program exceeds 10000 statements");
            return 0;
        }
        if (!compile_text_pipeline(stages, stage_count, output,
                                   line_number, validate_only)) {
            return 0;
        }
        compiler->statement_count++;
        return 1;
    }
    if (stages[0][0] == '[') {
        if (compiler->statement_count == STATEMENT_CAP) {
            report_error(line_number, "expanded program exceeds 10000 statements");
            return 0;
        }
        if (!compile_list_pipeline(stages, stage_count, output,
                                   line_number, validate_only)) {
            return 0;
        }
        compiler->statement_count++;
        return 1;
    }
    if (strncmp(stages[0], "baca_lipat", 10) == 0) {
        char source[LINE_CAP];
        const char *name;
        char *arguments;
        char *comma;
        int64_t count;
        int64_t initial;
        size_t source_length = strlen(stages[0]);
        if (stage_count != 3 || strcmp(stages[1], "jumlahkan") != 0) {
            report_error(line_number, "baca_lipat supports jumlahkan -> cetak");
            return 0;
        }
        if (source_length >= sizeof(source)) {
            report_error(line_number, "baca_lipat source exceeds fixed limit");
            return 0;
        }
        memcpy(source, stages[0], source_length + 1);
        if (!parse_call(source, &name, &arguments) ||
            strcmp(name, "baca_lipat") != 0 ||
            (comma = strchr(arguments, ',')) == NULL) {
            report_error(line_number, "baca_lipat expects count and initial value");
            return 0;
        }
        *comma = '\0';
        if (!parse_i64(trim(arguments), &count) ||
            !parse_i64(trim(comma + 1), &initial)) {
            report_error(line_number, "baca_lipat expects signed 64-bit integer arguments");
            return 0;
        }
        if (count < 0 || count > INPUT_CAP) {
            report_error(line_number, "baca_lipat count must be between 0 and 4096");
            return 0;
        }
        if (initial > INT64_MAX - count * 255) {
            report_error(line_number, "baca_lipat sum may overflow signed 64-bit integer");
            return 0;
        }
        if (compiler->statement_count == STATEMENT_CAP) {
            report_error(line_number, "expanded program exceeds 10000 statements");
            return 0;
        }
        compiler->statement_count++;
        compiler->uses_fold = 1;
        if (!validate_only &&
            fprintf(output,
                    "    printf(\"%%\" PRId64 \"\\n\", "
                    "(int64_t)flow_fold_sum(%lldU, ",
                    (long long)count) < 0) {
            report_error(line_number, "failed writing generated C");
            return 0;
        }
        if (!validate_only &&
            (!append_integer(expression, sizeof(expression), initial) ||
             fprintf(output, "%s));\n", expression) < 0)) {
            report_error(line_number, "failed writing generated C");
            return 0;
        }
        return 1;
    }
    if (strcmp(stages[0], "baca_byte") == 0) {
        input = 1;
        minimum = 0;
        maximum = 255;
        if (!append_text(expression, sizeof(expression), "flow_read_byte()")) {
            report_error(line_number, "generated expression exceeds fixed compiler limit");
            return 0;
        }
    } else {
        if (!parse_i64(stages[0], &minimum)) {
            report_error(line_number, "expected a signed 64-bit integer or baca_byte");
            return 0;
        }
        maximum = minimum;
        if (!append_integer(expression, sizeof(expression), minimum)) {
            report_error(line_number, "could not format integer literal");
            return 0;
        }
    }

    for (size_t i = 1; i + 1 < stage_count; i++) {
        if (!parse_transform_stage(stages[i], transforms, &transform_count,
                                   compiler, line_number)) {
            return 0;
        }
    }
    for (size_t i = 0; i < transform_count; i++) {
        if (!apply_transform(&transforms[i], &minimum, &maximum, expression,
                            sizeof(expression), line_number)) {
            return 0;
        }
    }
    if (compiler->statement_count == STATEMENT_CAP) {
        report_error(line_number, "expanded program exceeds 10000 statements");
        return 0;
    }
    compiler->statement_count++;
    *uses_input |= input;
    if (!validate_only &&
        fprintf(output, "    printf(\"%%\" PRId64 \"\\n\", (int64_t)(%s));\n",
                expression) < 0) {
        report_error(line_number, "failed writing generated C");
        return 0;
    }
    return 1;
}

static int compile_line(char *line, FILE *output, Compiler *compiler,
                        size_t line_number, int validate_only,
                        int *uses_input) {
    line = trim(line);
    if (*line == '\0' || *line == '#') {
        return 1;
    }
    int declaration = parse_function_declaration(line, compiler, line_number);
    if (declaration != 0) {
        return declaration > 0;
    }

    if (strncmp(line, "ulang(", 6) == 0) {
        char *closing = strchr(line + 6, ')');
        int64_t repetitions;
        if (closing == NULL) {
            report_error(line_number, "ulang requires a closing parenthesis");
            return 0;
        }
        *closing = '\0';
        if (!parse_i64(trim(line + 6), &repetitions) ||
            repetitions < 0 || repetitions > STATEMENT_CAP) {
            report_error(line_number, "ulang count must be between 0 and 10000");
            return 0;
        }
        char *pipeline = trim(closing + 1);
        if (*pipeline == '\0') {
            report_error(line_number, "ulang requires a pipeline");
            return 0;
        }
        for (int64_t i = 0; i < repetitions; i++) {
            char repeated_line[LINE_CAP];
            size_t length = strlen(pipeline);
            if (length >= sizeof(repeated_line)) {
                report_error(line_number, "repeated pipeline exceeds fixed line limit");
                return 0;
            }
            memcpy(repeated_line, pipeline, length + 1);
            if (!compile_pipeline(repeated_line, output, compiler,
                                  line_number, validate_only, uses_input)) {
                return 0;
            }
        }
        return 1;
    }
    return compile_pipeline(line, output, compiler, line_number,
                            validate_only, uses_input);
}

static int process_file(FILE *input, FILE *output, Compiler *compiler,
                        int validate_only, int *uses_input) {
    char line[LINE_CAP];
    size_t line_number = 0;
    while (fgets(line, sizeof(line), input) != NULL) {
        line_number++;
        if (line_number == 1 && (unsigned char)line[0] == 0xEF) {
            size_t length = strlen(line);
            if (length >= 3 && (unsigned char)line[1] == 0xBB &&
                (unsigned char)line[2] == 0xBF) {
                memmove(line, line + 3, length - 3 + 1);
            }
        }
        if (strchr(line, '\n') == NULL && !feof(input)) {
            report_error(line_number, "source line exceeds fixed 4095-byte limit");
            return 0;
        }
        if (!compile_line(line, output, compiler, line_number,
                          validate_only, uses_input)) {
            return 0;
        }
    }
    if (ferror(input)) {
        fprintf(stderr, "alir-bootstrap: failed reading source file\n");
        return 0;
    }
    return 1;
}

int main(int argc, char **argv) {
    FILE *input;
    FILE *output;
    int uses_input = 0;
    int generated_uses_input = 0;
    int uses_fold = 0;
    struct stat input_status;
    struct stat output_status;

    if (argc != 3 || strcmp(argv[1], argv[2]) == 0) {
        fprintf(stderr, "Usage: %s <input.flow> <output.c>\n", argv[0]);
        return 2;
    }
    input = fopen(argv[1], "r");
    if (input == NULL) {
        perror(argv[1]);
        return 1;
    }
    if (stat(argv[1], &input_status) == 0 &&
        stat(argv[2], &output_status) == 0 &&
        input_status.st_dev == output_status.st_dev &&
        input_status.st_ino == output_status.st_ino) {
        fprintf(stderr, "alir-bootstrap: input and output refer to the same file\n");
        fclose(input);
        return 2;
    }
    memset(&compiler_state, 0, sizeof(compiler_state));
    if (!process_file(input, NULL, &compiler_state, 1, &uses_input) ||
        fseek(input, 0, SEEK_SET) != 0) {
        fclose(input);
        return 1;
    }
    uses_fold = compiler_state.uses_fold;
    memset(&compiler_state, 0, sizeof(compiler_state));
    output = fopen(argv[2], "w");
    if (output == NULL) {
        perror(argv[2]);
        fclose(input);
        return 1;
    }
    if (fputs("#include <inttypes.h>\n#include <stdint.h>\n#include <stdio.h>\n#include <stdlib.h>\n\n",
              output) == EOF) {
        fprintf(stderr, "alir-bootstrap: failed writing generated C\n");
        fclose(output);
        fclose(input);
        return 1;
    }
    if (uses_input &&
        fputs("static int64_t flow_read_byte(void) {\n"
              "    int value = getchar();\n"
              "    if (value == EOF) {\n"
              "        fputs(\"error: expected one input byte\\n\", stderr);\n"
              "        exit(EXIT_FAILURE);\n"
              "    }\n"
              "    return (int64_t)value;\n"
              "}\n\n", output) == EOF) {
        fprintf(stderr, "alir-bootstrap: failed writing generated C\n");
        fclose(output);
        fclose(input);
        return 1;
    }
    if (uses_fold &&
        fputs("static unsigned char flow_input_buffer[4096];\n"
              "static int64_t flow_fold_sum(size_t count, int64_t initial) {\n"
              "    size_t index;\n"
              "    int64_t accumulator = initial;\n"
              "    for (index = 0; index < count; index++) {\n"
              "        int value = getchar();\n"
              "        if (value == EOF) {\n"
              "            fputs(\"error: input ended before baca_lipat completed\\n\", stderr);\n"
              "            exit(EXIT_FAILURE);\n"
              "        }\n"
              "        flow_input_buffer[index] = (unsigned char)value;\n"
              "    }\n"
              "    for (index = 0; index < count; index++) {\n"
              "        accumulator += (int64_t)flow_input_buffer[index];\n"
              "    }\n"
              "    return accumulator;\n"
              "}\n\n", output) == EOF) {
        fprintf(stderr, "alir-bootstrap: failed writing generated C\n");
        fclose(output);
        fclose(input);
        return 1;
    }
    if (fputs("int main(void) {\n", output) == EOF ||
        !process_file(input, output, &compiler_state, 0, &generated_uses_input) ||
        generated_uses_input != uses_input ||
        compiler_state.uses_fold != uses_fold ||
        fputs("    return 0;\n}\n", output) == EOF ||
        fclose(output) != 0) {
        fprintf(stderr, "alir-bootstrap: failed generating C output\n");
        fclose(input);
        return 1;
    }
    if (fclose(input) != 0) {
        fprintf(stderr, "alir-bootstrap: failed closing source file\n");
        return 1;
    }
    return 0;
}
