#define _POSIX_C_SOURCE 200809L

#include <ctype.h>
#include <errno.h>
#include <inttypes.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define VARIANT_STR "2-5-17-2"

typedef struct Node {
    char *email;
    struct Node *prev;
    struct Node *next;
} Node;

typedef struct {
    Node *head;
    Node *tail;
    size_t size;
} List;

static void list_init(List *list) {
    list->head = NULL;
    list->tail = NULL;
    list->size = 0;
}

static void list_free(List *list) {
    Node *cur = list->head;
    while (cur != NULL) {
        Node *next = cur->next;
        free(cur->email);
        free(cur);
        cur = next;
    }
    list_init(list);
}

static bool list_push_front(List *list, const char *email) {
    Node *node = (Node *)calloc(1, sizeof(Node));
    if (node == NULL) {
        return false;
    }
    node->email = strdup(email);
    if (node->email == NULL) {
        free(node);
        return false;
    }

    node->next = list->head;
    if (list->head != NULL) {
        list->head->prev = node;
    } else {
        list->tail = node;
    }
    list->head = node;
    list->size++;
    return true;
}

static bool list_push_back(List *list, const char *email) {
    Node *node = (Node *)calloc(1, sizeof(Node));
    if (node == NULL) {
        return false;
    }
    node->email = strdup(email);
    if (node->email == NULL) {
        free(node);
        return false;
    }

    node->prev = list->tail;
    if (list->tail != NULL) {
        list->tail->next = node;
    } else {
        list->head = node;
    }
    list->tail = node;
    list->size++;
    return true;
}

static bool list_pop_front(List *list) {
    if (list->head == NULL) {
        return false;
    }
    Node *old = list->head;
    list->head = old->next;
    if (list->head != NULL) {
        list->head->prev = NULL;
    } else {
        list->tail = NULL;
    }
    free(old->email);
    free(old);
    list->size--;
    return true;
}

static bool list_pop_back(List *list) {
    if (list->tail == NULL) {
        return false;
    }
    Node *old = list->tail;
    list->tail = old->prev;
    if (list->tail != NULL) {
        list->tail->next = NULL;
    } else {
        list->head = NULL;
    }
    free(old->email);
    free(old);
    list->size--;
    return true;
}

static Node *list_get(List *list, size_t index) {
    if (index >= list->size) {
        return NULL;
    }
    Node *cur = list->head;
    for (size_t i = 0; i < index; ++i) {
        cur = cur->next;
    }
    return cur;
}

static bool list_swap_by_index(List *list, size_t a, size_t b) {
    if (a >= list->size || b >= list->size) {
        return false;
    }
    if (a == b) {
        return true;
    }

    Node *na = list_get(list, a);
    Node *nb = list_get(list, b);
    if (na == NULL || nb == NULL) {
        return false;
    }

    char *tmp = na->email;
    na->email = nb->email;
    nb->email = tmp;
    return true;
}

static bool valid_local_char(char c) {
    if (isalnum((unsigned char)c) != 0) {
        return true;
    }
    return strchr(".!#$%&'*+/=?^_`{|}~-", c) != NULL;
}

static bool is_valid_email(const char *s) {
    if (s == NULL || *s == '\0') {
        return false;
    }

    const char *at = strchr(s, '@');
    if (at == NULL || at == s || strchr(at + 1, '@') != NULL) {
        return false;
    }

    for (const char *p = s; p < at; ++p) {
        if (!valid_local_char(*p)) {
            return false;
        }
    }

    const char *domain = at + 1;
    if (*domain == '\0') {
        return false;
    }

    if (domain[0] == '.' || domain[0] == '-') {
        return false;
    }

    bool has_dot = false;
    size_t label_len = 0;
    for (const char *p = domain;; ++p) {
        char c = *p;
        if (c == '\0' || c == '.') {
            if (label_len == 0) {
                return false;
            }
            if (p[-1] == '-') {
                return false;
            }
            if (c == '.') {
                has_dot = true;
                label_len = 0;
                continue;
            }
            break;
        }

        if (!(isalnum((unsigned char)c) || c == '-')) {
            return false;
        }
        if (label_len == 0 && c == '-') {
            return false;
        }
        label_len++;
    }

    return has_dot;
}

static bool parse_u32_le(const unsigned char *buf, size_t len, uint32_t *out) {
    if (len < 4) {
        return false;
    }
    *out = (uint32_t)buf[0] | ((uint32_t)buf[1] << 8) | ((uint32_t)buf[2] << 16) | ((uint32_t)buf[3] << 24);
    return true;
}

static uint16_t parse_u16_le(const unsigned char *p) {
    return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}

static bool load_list_from_file(const char *path, List *list) {
    FILE *f = fopen(path, "rb");
    if (f == NULL) {
        if (errno == ENOENT) {
            return true;
        }
        fprintf(stderr, "error: cannot open file '%s': %s\n", path, strerror(errno));
        return false;
    }

    if (fseek(f, 0, SEEK_END) != 0) {
        fprintf(stderr, "error: cannot seek file '%s'\n", path);
        fclose(f);
        return false;
    }

    long size_long = ftell(f);
    if (size_long < 0) {
        fprintf(stderr, "error: cannot get file size '%s'\n", path);
        fclose(f);
        return false;
    }

    if (fseek(f, 0, SEEK_SET) != 0) {
        fprintf(stderr, "error: cannot seek file '%s'\n", path);
        fclose(f);
        return false;
    }

    size_t size = (size_t)size_long;
    if (size == 0) {
        fclose(f);
        return true;
    }
    if (size < 4) {
        fprintf(stderr, "error: invalid file format\n");
        fclose(f);
        return false;
    }

    unsigned char *buf = (unsigned char *)malloc(size);
    if (buf == NULL) {
        fprintf(stderr, "error: out of memory\n");
        fclose(f);
        return false;
    }

    if (fread(buf, 1, size, f) != size) {
        fprintf(stderr, "error: failed to read file '%s'\n", path);
        free(buf);
        fclose(f);
        return false;
    }
    fclose(f);

    uint32_t offset = 0;
    if (!parse_u32_le(buf, size, &offset)) {
        fprintf(stderr, "error: invalid file format\n");
        free(buf);
        return false;
    }
    if (offset < 4 || (size_t)offset > size || ((size - (size_t)offset) % 2 != 0)) {
        fprintf(stderr, "error: invalid file format\n");
        free(buf);
        return false;
    }

    size_t index_count = (size - (size_t)offset) / 2;
    uint16_t max_index = 0;
    for (size_t i = 0; i < index_count; ++i) {
        uint16_t idx = parse_u16_le(buf + offset + 2 * i);
        if (idx > max_index) {
            max_index = idx;
        }
    }

    size_t strings_needed = (index_count == 0) ? 0 : (size_t)max_index + 1;
    char **strings = (char **)calloc(strings_needed, sizeof(char *));
    if (strings_needed > 0 && strings == NULL) {
        fprintf(stderr, "error: out of memory\n");
        free(buf);
        return false;
    }

    size_t pos = 4;
    for (size_t i = 0; i < strings_needed; ++i) {
        size_t end = pos;
        while (end < (size_t)offset && buf[end] != '\0') {
            end++;
        }
        if (end >= (size_t)offset) {
            fprintf(stderr, "error: invalid file format\n");
            for (size_t j = 0; j < i; ++j) {
                free(strings[j]);
            }
            free(strings);
            free(buf);
            return false;
        }

        size_t len = end - pos;
        strings[i] = (char *)malloc(len + 1);
        if (strings[i] == NULL) {
            fprintf(stderr, "error: out of memory\n");
            for (size_t j = 0; j < i; ++j) {
                free(strings[j]);
            }
            free(strings);
            free(buf);
            return false;
        }

        memcpy(strings[i], buf + pos, len);
        strings[i][len] = '\0';
        pos = end + 1;
    }

    for (size_t i = 0; i < index_count; ++i) {
        uint16_t idx = parse_u16_le(buf + offset + 2 * i);
        if (!list_push_back(list, strings[idx])) {
            fprintf(stderr, "error: out of memory\n");
            for (size_t j = 0; j < strings_needed; ++j) {
                free(strings[j]);
            }
            free(strings);
            free(buf);
            return false;
        }
    }

    for (size_t i = 0; i < strings_needed; ++i) {
        free(strings[i]);
    }
    free(strings);
    free(buf);
    return true;
}

static bool save_list_to_file(const char *path, const List *list) {
    FILE *f = fopen(path, "wb");
    if (f == NULL) {
        fprintf(stderr, "error: cannot create file '%s': %s\n", path, strerror(errno));
        return false;
    }

    if (list->size == 0) {
        fclose(f);
        return true;
    }

    if (list->size > UINT16_MAX) {
        fprintf(stderr, "error: too many elements for uint16 indexes\n");
        fclose(f);
        return false;
    }

    uint64_t strings_size = 0;
    for (Node *cur = list->head; cur != NULL; cur = cur->next) {
        strings_size += (uint64_t)strlen(cur->email) + 1;
    }

    uint64_t offset64 = 4 + strings_size;
    if (offset64 > UINT32_MAX) {
        fprintf(stderr, "error: file is too large\n");
        fclose(f);
        return false;
    }
    uint32_t offset = (uint32_t)offset64;

    unsigned char h[4];
    h[0] = (unsigned char)(offset & 0xFF);
    h[1] = (unsigned char)((offset >> 8) & 0xFF);
    h[2] = (unsigned char)((offset >> 16) & 0xFF);
    h[3] = (unsigned char)((offset >> 24) & 0xFF);

    if (fwrite(h, 1, 4, f) != 4) {
        fprintf(stderr, "error: write failed\n");
        fclose(f);
        return false;
    }

    for (Node *cur = list->head; cur != NULL; cur = cur->next) {
        size_t len = strlen(cur->email) + 1;
        if (fwrite(cur->email, 1, len, f) != len) {
            fprintf(stderr, "error: write failed\n");
            fclose(f);
            return false;
        }
    }

    uint16_t idx = 0;
    for (Node *cur = list->head; cur != NULL; cur = cur->next) {
        (void)cur;
        unsigned char b[2] = {(unsigned char)(idx & 0xFF), (unsigned char)((idx >> 8) & 0xFF)};
        if (fwrite(b, 1, 2, f) != 2) {
            fprintf(stderr, "error: write failed\n");
            fclose(f);
            return false;
        }
        idx++;
    }

    if (fclose(f) != 0) {
        fprintf(stderr, "error: close failed\n");
        return false;
    }
    return true;
}

static bool dump_list(const List *list, const char *out_name) {
    FILE *out = stdout;
    if (out_name != NULL) {
        out = fopen(out_name, "w");
        if (out == NULL) {
            fprintf(stderr, "error: cannot open dump file '%s'\n", out_name);
            return false;
        }
    }

    for (Node *cur = list->head; cur != NULL; cur = cur->next) {
        fprintf(out,
                "0x%016" PRIxPTR " 0x%016" PRIxPTR " 0x%016" PRIxPTR " %s\n",
                (uintptr_t)cur,
                (uintptr_t)cur->prev,
                (uintptr_t)cur->next,
                cur->email);
    }

    if (out_name != NULL) {
        fclose(out);
    }
    return true;
}

static int parse_index(const char *s, size_t *out) {
    if (s == NULL || *s == '\0') {
        return -1;
    }
    errno = 0;
    char *end = NULL;
    unsigned long long val = strtoull(s, &end, 10);
    if (errno != 0 || *end != '\0') {
        return -1;
    }
    *out = (size_t)val;
    return 0;
}

static void print_v(void) {
    printf("FIO: Unknown\n");
    printf("Group: Unknown\n");
    printf("Variant: %s\n", VARIANT_STR);
}

int main(int argc, char **argv) {
    if (argc >= 2 && strcmp(argv[1], "-v") == 0) {
        print_v();
        return 0;
    }

    if (argc != 2) {
        fprintf(stderr, "error: file name is required\n");
        return 1;
    }

    const char *filename = argv[1];
    List list;
    list_init(&list);

    if (!load_list_from_file(filename, &list)) {
        list_free(&list);
        return 1;
    }

    bool changed = false;
    char *line = NULL;
    size_t cap = 0;

    while (getline(&line, &cap, stdin) >= 0) {
        char *args[1024];
        size_t argc_cmd = 0;

        char *tok = strtok(line, " \t\r\n");
        while (tok != NULL && argc_cmd < 1024) {
            args[argc_cmd++] = tok;
            tok = strtok(NULL, " \t\r\n");
        }
        if (argc_cmd == 0) {
            continue;
        }

        if (strcmp(args[0], "push_front") == 0) {
            for (size_t i = argc_cmd; i > 1; --i) {
                if (!is_valid_email(args[i - 1])) {
                    fprintf(stderr, "error: invalid email '%s'\n", args[i - 1]);
                    continue;
                }
                if (!list_push_front(&list, args[i - 1])) {
                    fprintf(stderr, "error: out of memory\n");
                    free(line);
                    list_free(&list);
                    return 1;
                }
                changed = true;
            }
        } else if (strcmp(args[0], "push_back") == 0) {
            for (size_t i = 1; i < argc_cmd; ++i) {
                if (!is_valid_email(args[i])) {
                    fprintf(stderr, "error: invalid email '%s'\n", args[i]);
                    continue;
                }
                if (!list_push_back(&list, args[i])) {
                    fprintf(stderr, "error: out of memory\n");
                    free(line);
                    list_free(&list);
                    return 1;
                }
                changed = true;
            }
        } else if (strcmp(args[0], "pop_front") == 0) {
            if (list_pop_front(&list)) {
                changed = true;
            }
        } else if (strcmp(args[0], "pop_back") == 0) {
            if (list_pop_back(&list)) {
                changed = true;
            }
        } else if (strcmp(args[0], "swap") == 0) {
            if (argc_cmd != 3) {
                fprintf(stderr, "error: swap requires 2 indexes\n");
            } else {
                size_t a = 0;
                size_t b = 0;
                if (parse_index(args[1], &a) != 0 || parse_index(args[2], &b) != 0) {
                    fprintf(stderr, "error: bad indexes\n");
                } else if (!list_swap_by_index(&list, a, b)) {
                    fprintf(stderr, "error: index out of range\n");
                } else if (a != b) {
                    changed = true;
                }
            }
        } else if (strcmp(args[0], "dump") == 0) {
            if (argc_cmd > 2) {
                fprintf(stderr, "error: dump requires 0 or 1 argument\n");
            } else {
                const char *out_name = (argc_cmd == 2) ? args[1] : NULL;
                if (!dump_list(&list, out_name)) {
                    free(line);
                    list_free(&list);
                    return 1;
                }
            }
        } else if (strcmp(args[0], "exit") == 0) {
            break;
        } else {
            fprintf(stderr, "error: unsupported command '%s'\n", args[0]);
        }
    }

    free(line);

    if (changed && !save_list_to_file(filename, &list)) {
        list_free(&list);
        return 1;
    }

    list_free(&list);
    return 0;
}
