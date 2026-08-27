#include <windows.h>
#include <assert.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    char **items;
    size_t size;
    size_t capacity;
} String_Array;

void print_win32_error(const char *operation, DWORD error)
{
    char *msg;
    if (!FormatMessage(
            FORMAT_MESSAGE_ALLOCATE_BUFFER|FORMAT_MESSAGE_FROM_SYSTEM|FORMAT_MESSAGE_IGNORE_INSERTS,
            NULL,
            error,
            0,
            (LPSTR)&msg,
            0,
            NULL
            )) {
        fprintf(stderr, "%s: error code %lu\n", operation, error);
        fprintf(stderr, "Note: FormatMessage failed\n");
        return;
    }
    fprintf(stderr, "%s failed (%lu): %s", operation, error, msg);
    LocalFree(msg);
}

void print_last_error(const char *operation)
{
    print_win32_error(operation, GetLastError());
}

typedef struct {
    enum {
        PATH_SEARCH_OK,
        PATH_SEARCH_ERROR,
        PATH_SEARCH_FILE_NOT_FOUND,
        PATH_SEARCH_PATH_BUF_TOO_SMALL,
    } pss;
    size_t required_path_size;
    const char *app_path; // borrowed pointer
} Path_Search_Result;

Path_Search_Result search_app_in_path_win32(const char *app_name, char *path_buf, size_t path_buf_size)
{
    Path_Search_Result result = {0};
    DWORD path_size = SearchPathA(NULL, app_name, ".exe", path_buf_size, path_buf, NULL);
    if (!path_size) {
        DWORD error = GetLastError();
        if (error != ERROR_FILE_NOT_FOUND && error != ERROR_PATH_NOT_FOUND) {
            print_win32_error("SearchPathA", error);
            result.pss = PATH_SEARCH_ERROR;
            return result;
        }
        result.pss = PATH_SEARCH_FILE_NOT_FOUND;
        return result;
    } else if (path_size > path_buf_size) {
        result.pss = PATH_SEARCH_PATH_BUF_TOO_SMALL;
        result.required_path_size = path_size;
        return result;
    }

    result.pss = PATH_SEARCH_OK;
    result.app_path = path_buf;

    return result;
}

Path_Search_Result search_app_in_path(const char *app_name, String_Array path_dirs)
{
    Path_Search_Result result = {0};
    char *full_path = NULL;

    size_t app_name_len = strlen(app_name);
    for (size_t i = 0; i < path_dirs.size; i++) {
        size_t path_dir_len = strlen(path_dirs.items[i]);

        // one for the path separator ('\\') and one for the NUL terminator
        full_path = malloc(app_name_len+path_dir_len+2);
        if (!full_path) {
            perror("malloc");
            result.pss = PATH_SEARCH_ERROR;
            return result;
        }

        memcpy(full_path, path_dirs.items[i], path_dir_len);
        full_path[path_dir_len] = '\\';
        memcpy(&full_path[path_dir_len+1], app_name, app_name_len);
        full_path[path_dir_len+1+app_name_len] = '\0';

        DWORD file_attrs = GetFileAttributes(full_path);
        if (file_attrs == INVALID_FILE_ATTRIBUTES) {
            DWORD error = GetLastError();
            if (error != ERROR_FILE_NOT_FOUND && error != ERROR_PATH_NOT_FOUND) {
                print_win32_error("GetFileAttributes", error);
                free(full_path);
                result.pss = PATH_SEARCH_ERROR;
                return result;
            }
            continue;
        }

        result.app_path = full_path;
        result.pss = PATH_SEARCH_OK;
        return result;
    }

    if (full_path) {
        free(full_path);
    }
    result.pss = PATH_SEARCH_FILE_NOT_FOUND;
    return result;
}

void sa_free(String_Array *sa)
{
    if (!sa->items) {
        return;
    }
    for (size_t i = 0; i < sa->size; i++) {
        free(sa->items[i]);
    }
    free(sa->items);
    sa->items = NULL;
    sa->size = 0;
    sa->capacity = 0;
}

bool sa_push(String_Array *sa, char *elem)
{
    if (sa->size >= sa->capacity) {
        sa->capacity = sa->capacity ? 2*sa->capacity : 8;
        char **tmp = realloc(sa->items, sa->capacity*sizeof *tmp);
        if (!tmp) {
            fprintf(stderr, "push: out of memory\n");
            return false;
        }
        sa->items = tmp;
    }
    sa->items[sa->size++] = elem;
    return true;
}

bool split(String_Array *output, const char *string, char delim)
{
    size_t word_len = 0;
    size_t string_len = strlen(string);
    for (size_t i = 0; i <= string_len; i++) {
        if (i == string_len || string[i] == delim) {
            if (!word_len) {
                continue;
            }

            char *word = malloc(word_len+1);
            if (!word) {
                fprintf(stderr, "split: out of memory\n");
                return false;
            }

            memcpy(word, &string[i-word_len], word_len);
            word[word_len] = '\0';

            if (!sa_push(output, word)) {
                free(word);
                return false;
            }

            word_len = 0;
            continue;
        }

        word_len++;
    }

    return true;
}

int main(void)
{
    int exit_status = 1;

    // resources
    String_Array sa = {0};
    String_Array path_dirs = {0};
    Path_Search_Result path_result = {0};
    char *path_heap_buf = NULL;

    char *path;
    if (!(path = getenv("PATH"))) {
        fprintf(stderr, "Error: could not find path\n");
        goto cleanup;
    }

    if (!split(&path_dirs, path, ';')) {
        fprintf(stderr, "split: could not split path\n");
        goto cleanup;
    }

    STARTUPINFO si;
    ZeroMemory(&si, sizeof si);
    si.cb = sizeof si;

    PROCESS_INFORMATION pi;
    ZeroMemory(&pi, sizeof pi);

    char buf[512];

    printf("> ");
    while (fgets(buf, sizeof buf, stdin)) {
        sa.size = 0;

        size_t buf_len = strlen(buf);
        if (buf[buf_len-1] == '\n') {
            buf[buf_len-1] = '\0';
            buf_len--;
        }

        if (!split(&sa, buf, ' ')) {
            fprintf(stderr, "Error: could not split input\n");
            goto cleanup;
        }

        //path_result = search_app_in_path(sa.items[0], path_dirs);

        char path_stack_buf[512];
        char *path_buf = path_stack_buf;
        size_t path_buf_size = sizeof path_stack_buf;

        for (;;) {
            path_result = search_app_in_path_win32(sa.items[0], path_buf, path_buf_size);

            if (path_result.pss != PATH_SEARCH_PATH_BUF_TOO_SMALL) {
                break;
            }

            char *new_buf = realloc(path_heap_buf, path_result.required_path_size);
            if (!new_buf) {
                perror("realloc");
                goto cleanup;
            }

            path_heap_buf = new_buf;
            path_buf = path_heap_buf;
            path_buf_size = path_result.required_path_size;
        }

        switch (path_result.pss) {
            case PATH_SEARCH_OK:
                if (!CreateProcessA(
                            path_result.app_path,
                            buf,
                            NULL,
                            NULL,
                            FALSE,
                            0,
                            NULL,
                            NULL,
                            &si,
                            &pi)) {
                    print_last_error("CreateProcess");
                    goto cleanup;
                }

                WaitForSingleObject(pi.hProcess, INFINITE);
                CloseHandle(pi.hProcess);
                CloseHandle(pi.hThread);
                break;
            case PATH_SEARCH_ERROR:
                fprintf(stderr, "search_app_in_path_win32: Could not resolve path\n");
                goto cleanup;
            case PATH_SEARCH_FILE_NOT_FOUND:
                fprintf(stderr, "Error: '%s': could not find file\n", sa.items[0]);
                break;
            case PATH_SEARCH_PATH_BUF_TOO_SMALL:
            default:
                assert(false && "unreachable");
        }

        printf("> ");
    }

    if (ferror(stdin)) {
        fprintf(stderr, "Error: could not read from stdin\n");
        goto cleanup;
    }

    exit_status = 0;

cleanup:
    free(path_heap_buf);
    sa_free(&path_dirs);
    sa_free(&sa);

    return exit_status;
}
