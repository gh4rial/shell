#include <windows.h>
#include <assert.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "shell.h"

#define DEFAULT_PATH_BUF_SIZE 128
#define DEFAULT_STRING_CAPACITY 32
#define DEFAULT_STRING_ARRAY_CAPACITY 8
#define DEFAULT_STRING_VIEW_ARRAY_CAPACITY 8

#define string_view_from_strlit(strlit) (String_View){ .data = (strlit), .len = sizeof((strlit)) - 1 }

String string_copy_cstr(const char *cstr)
{
    String result = {0};
    string_append_many(&result, cstr, strlen(cstr));
    return result;
}

String_View string_view_from_parts(const char *data, size_t len)
{
    String_View result = {0};
    result.data = data;
    result.len = len;
    return result;
}

String_View string_view_from_cstr(const char *cstr)
{
    return string_view_from_parts(cstr, strlen(cstr));
}

void string_view_advance(String_View *str_view, size_t step)
{
    assert(step <= str_view->len);
    str_view->data += step;
    str_view->len -= step;
}

bool string_view_eq(String_View str_view, String_View other)
{
    if (str_view.len != other.len) {
        return false;
    }

    for (size_t i = 0; i < str_view.len; i++) {
        if (str_view.data[i] != other.data[i]) {
            return false;
        }
    }

    return true;
}

String_View string_view_trim_left(String_View str_view)
{
    String_View result = {0};
    size_t i = 0;
    for (; i < str_view.len; i++) {
        if (str_view.data[i] != ' ' && str_view.data[i] != '\t') {
            break;
        }
    }
    result.data = str_view.data + i;
    result.len = str_view.len - i;
    return result;
}

String_View string_view_slice(String_View str_view, size_t start, size_t end)
{
    assert(start <= end);
    assert(end <= str_view.len);

    String_View result = {0};
    result.data = str_view.data + start;
    result.len = end - start;
    return result;
}

String_View string_as_string_view(String str)
{
    String_View result = {0};
    result.data = str.data;
    result.len = str.len;
    return result;
}

void string_reserve(String *str, size_t additional)
{
    size_t required = str->len + additional + 1;

    if (required <= str->cap) {
        return;
    }

    size_t new_cap = (str->cap) ? str->cap : DEFAULT_STRING_CAPACITY;
    while (required > new_cap) {
        new_cap *= 2;
    }

    char *new_data = realloc(str->data, new_cap);
    if (!new_data) {
        perror("realloc");
        assert(false);
    }

    str->data = new_data;
    str->cap = new_cap;
}

void string_append(String *str, char ch)
{
    string_reserve(str, 1);
    str->data[str->len++] = ch;
    str->data[str->len] = '\0';
}

void string_append_many(String *str, const char *append, size_t len)
{
    string_reserve(str, len);
    memcpy(&str->data[str->len], append, len);
    str->len += len;
    str->data[str->len] = '\0';
}

void string_view_to_string(String *str, String_View str_view)
{
    string_append_many(str, str_view.data, str_view.len);
}

void string_append_cstr(String *str, const char *cstr)
{
    string_append_many(str, cstr, strlen(cstr));
}

void string_append_string(String *str, String append)
{
    string_append_many(str, append.data, append.len);
}

String_View string_view_peek_till(String_View full, char till)
{
    String_View result = {0};
    result.data = full.data;
    size_t i = 0;
    for (; i < full.len; i++) {
        if (full.data[i] == till) {
            break;
        }
    }
    result.len = i;
    return result;
}

String_View string_view_peek_word(String_View full)
{
    String_View result = {0};

    result.data = full.data;
    size_t i = 0;
    for (; i < full.len; i++) {
        if (full.data[i] == ' ' || full.data[i] == '\t') {
            break;
        }
    }
    result.len = i;
    return result;
}

String_View string_view_take_word(String_View *full)
{
    String_View result = {0};
    *full = string_view_trim_left(*full);
    result.data = full->data;

    size_t i = 0;
    for (; i < full->len; i++) {
        if (full->data[i] == ' ' || full->data[i] == '\t') {
            break;
        }
    }
    result.len = i;
    full->data += i;
    full->len -= i;
    return result;
}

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
    for (size_t i = 0; i < path_dirs.len; i++) {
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
            free(full_path);
            continue;
        }

        result.app_path = full_path;
        result.pss = PATH_SEARCH_OK;
        return result;
    }

    free(full_path);
    result.pss = PATH_SEARCH_FILE_NOT_FOUND;
    return result;
}

bool execute_external_command(Command_Info *cmd_info)
{
    bool exit_status = false;

    // resources
    char *path_buf = NULL;
    HANDLE stdin_file_handle = NULL;
    HANDLE stdout_file_handle = NULL;
    String tmp = {0};

    STARTUPINFOA si = {0};
    si.cb = sizeof si;

    PROCESS_INFORMATION pi = {0};

    if (cmd_info->stdout_path.len) {
        assert(cmd_info->stdout_path.data);

        string_view_to_string(&tmp, cmd_info->stdout_path);

        SECURITY_ATTRIBUTES security_attributes = {0};
        security_attributes.nLength = sizeof security_attributes;
        security_attributes.lpSecurityDescriptor = NULL;
        security_attributes.bInheritHandle = TRUE;

        stdout_file_handle = CreateFileA(
                tmp.data,
                GENERIC_WRITE,
                0,
                &security_attributes,
                CREATE_ALWAYS,
                FILE_ATTRIBUTE_NORMAL,
                NULL
                );
        if (stdout_file_handle == INVALID_HANDLE_VALUE) {
            stdout_file_handle = NULL; // don't cleanup
            print_last_error("CreateFileA");
            goto cleanup;
        }
    }

    if (cmd_info->stdin_path.len) {
        assert(cmd_info->stdin_path.data);

        String tmp = {0};
        string_view_to_string(&tmp, cmd_info->stdin_path);

        SECURITY_ATTRIBUTES security_attributes = {0};
        security_attributes.nLength = sizeof security_attributes;
        security_attributes.lpSecurityDescriptor = NULL;
        security_attributes.bInheritHandle = TRUE;

        stdin_file_handle = CreateFileA(
                tmp.data,
                GENERIC_READ,
                0,
                &security_attributes,
                OPEN_EXISTING,
                FILE_ATTRIBUTE_NORMAL,
                NULL
                );
        if (stdin_file_handle == INVALID_HANDLE_VALUE) {
            stdin_file_handle = NULL; // don't cleanup
            print_last_error("CreateFileA");
            goto cleanup;
        }
    }

    if (stdin_file_handle || stdout_file_handle) {
        si.dwFlags |= STARTF_USESTDHANDLES;
        si.hStdInput = stdin_file_handle ? stdin_file_handle : GetStdHandle(STD_INPUT_HANDLE);
        si.hStdOutput = stdout_file_handle ? stdout_file_handle : GetStdHandle(STD_OUTPUT_HANDLE);
        si.hStdError = GetStdHandle(STD_ERROR_HANDLE);
    }

    path_buf = malloc(DEFAULT_PATH_BUF_SIZE);
    if (!path_buf) {
        perror("malloc");
        goto cleanup;
    }
    size_t path_buf_size = DEFAULT_PATH_BUF_SIZE;

    Path_Search_Result path_result = {0};

    for (;;) {
        path_result = search_app_in_path_win32(cmd_info->program_name.data, path_buf, path_buf_size);

        if (path_result.pss == PATH_SEARCH_PATH_BUF_TOO_SMALL) {
            char *new_buf = realloc(path_buf, path_result.required_path_size);
            if (!new_buf) {
                perror("realloc");
                goto cleanup;
            }

            path_buf = new_buf;
            path_buf_size = path_result.required_path_size;
            continue;
        }

        break;
    }

    switch (path_result.pss) {
        case PATH_SEARCH_OK:
            if (!CreateProcessA(
                        path_result.app_path,
                        cmd_info->cmdline_without_syntax.data,
                        NULL,
                        NULL,
                        TRUE,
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
            fprintf(stderr, "'%s': could not find file\n", cmd_info->program_name.data);
            break;
        case PATH_SEARCH_PATH_BUF_TOO_SMALL:
        default:
            assert(false && "unreachable");
    }

    exit_status = true;

cleanup:
    free(tmp.data);
    free(path_buf);
    if (stdin_file_handle) {
        CloseHandle(stdin_file_handle);
    }
    if (stdout_file_handle) {
        CloseHandle(stdout_file_handle);
    }

    return exit_status;
}

void sa_free(String_Array *sa)
{
    if (!sa->items) {
        return;
    }
    for (size_t i = 0; i < sa->len; i++) {
        free(sa->items[i]);
    }
    free(sa->items);
    sa->items = NULL;
    sa->len = 0;
    sa->cap = 0;
}

bool sa_push(String_Array *sa, char *elem)
{
    if (sa->len >= sa->cap) {
        size_t new_cap = sa->cap ? 2*sa->cap : DEFAULT_STRING_ARRAY_CAPACITY;
        char **tmp = realloc(sa->items, new_cap*sizeof *tmp);
        if (!tmp) {
            fprintf(stderr, "push: out of memory\n");
            return false;
        }
        sa->items = tmp;
        sa->cap = new_cap;
    }
    sa->items[sa->len++] = elem;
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

Handle_Builtin_Result handle_builtin(Command_Info *cmd_info)
{
    if (string_view_eq(cmd_info->program_name, string_view_from_strlit("cd"))) {
        if (!cmd_info->args.len) {
            fprintf(stderr, "Error: need argument to change directory\n");
            return HANDLE_BUILTIN_ERROR;
        }

        String tmp = {0};
        string_view_to_string(&tmp, cmd_info->args.items[0]);

        if (!SetCurrentDirectory(tmp.data)) {
            DWORD error = GetLastError();

            if (error != ERROR_PATH_NOT_FOUND && error != ERROR_FILE_NOT_FOUND) {
                print_win32_error("SetCurrentDirectory", error);
                free(tmp.data);
                return HANDLE_BUILTIN_ERROR;
            } else {
                fprintf(stderr, "'%.*s': file not found\n", (int)cmd_info->args.items[0].len, cmd_info->args.items[0].data);
                free(tmp.data);
                return HANDLE_BUILTIN_OK;
            }
        }

        free(tmp.data);
        return HANDLE_BUILTIN_OK;
    } else if (string_view_eq(cmd_info->program_name, string_view_from_strlit("pwd"))) {
        char *dir_buf = NULL;
        DWORD dir_buf_size = 0;

        for (;;) {
            DWORD result = GetCurrentDirectory(dir_buf_size, dir_buf);
            if (!result) {
                print_last_error("GetCurrentDirectory");
                free(dir_buf);
                return HANDLE_BUILTIN_ERROR;
            } else if (result > dir_buf_size) {
                char *new_buf = realloc(dir_buf, result);
                if (!new_buf) {
                    perror("realloc");
                    free(dir_buf);
                    return HANDLE_BUILTIN_ERROR;
                }
                dir_buf = new_buf;
                dir_buf_size = result;
                continue;
            }

            break;
        }

        printf("%s\n", dir_buf);
        free(dir_buf);
        return HANDLE_BUILTIN_OK;
    } else if (string_view_eq(cmd_info->program_name, string_view_from_strlit("exit"))) {
        fprintf(stderr, "Exiting...\n");
        return HANDLE_BUILTIN_RECEIVED_EXIT;
    } else if (string_view_eq(cmd_info->program_name, string_view_from_strlit("ls"))) {
        bool show_hidden = false;
        String dir_string = string_copy_cstr(".");

        if (cmd_info->args.len > 0) {
            string_append(&dir_string, '\\');
            string_append_many(&dir_string, cmd_info->args.items[0].data, cmd_info->args.items[0].len);
        }

        string_append_cstr(&dir_string, "\\*");

        if (cmd_info->flags.len
                && string_view_eq(cmd_info->flags.items[0], string_view_from_strlit("-hidden"))) {
            show_hidden = true;
        }

        WIN32_FIND_DATAA find_file_data;

        HANDLE file_search_handle = FindFirstFileA(dir_string.data, &find_file_data);
        if (file_search_handle == INVALID_HANDLE_VALUE) {
            print_last_error("FindFirstFileA");
            free(dir_string.data);
            return HANDLE_BUILTIN_ERROR;
        }

        do {
            // TODO: add a flag to toggle hidden items
            if (!show_hidden) {
                if (!strcmp(find_file_data.cFileName, ".") || !strcmp(find_file_data.cFileName, "..")) {
                    continue;
                } else if (find_file_data.cFileName[0] == '.') {
                    continue;
                }
            }

            if (find_file_data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
                printf("\x1b[34m%s\x1b[0m\n", find_file_data.cFileName);
            } else {
                printf("%s\n", find_file_data.cFileName);
            }

        } while (FindNextFileA(file_search_handle, &find_file_data));

        DWORD error = GetLastError();
        if (error != ERROR_NO_MORE_FILES) {
            print_win32_error("FindNextFileA", error);

            FindClose(file_search_handle);
            free(dir_string.data);

            return HANDLE_BUILTIN_ERROR;
        }

        FindClose(file_search_handle);
        free(dir_string.data);

        return HANDLE_BUILTIN_OK;
    } else {
        return HANDLE_BUILTIN_COMMAND;
    }
}

bool parse_command(Command_Info *cmd_info)
{
    String_View cmdline_view = cmd_info->cmdline;

    while (cmdline_view.len > 0) {
        switch (cmdline_view.data[0]) {
            case '>':
                {
                    // skip '>'
                    if (cmd_info->has_stdout_redirect) {
                        fprintf(stderr, "Warning: stdout already redirected; overwriting\n");
                    }

                    string_view_advance(&cmdline_view, 1);

                    cmdline_view = string_view_trim_left(cmdline_view);
                    cmd_info->stdout_path = string_view_take_word(&cmdline_view);
                    cmdline_view = string_view_trim_left(cmdline_view);

                    cmd_info->has_stdout_redirect = true;
                } break;
            case '<':
                {
                    if (cmd_info->has_stdin_redirect) {
                        fprintf(stderr, "Warning: stdin already redirected; overwriting\n");
                    }

                    string_view_advance(&cmdline_view, 1);

                    cmdline_view = string_view_trim_left(cmdline_view);
                    cmd_info->stdin_path = string_view_take_word(&cmdline_view);
                    cmdline_view = string_view_trim_left(cmdline_view);

                    cmd_info->has_stdin_redirect = true;
                } break;
            case '|':
                {
                    // TODO: implement pipes
                } break;
            default:
                string_append(&cmd_info->cmdline_without_syntax, cmdline_view.data[0]);
                string_view_advance(&cmdline_view, 1);
        }
    }

    String_View cmdline_without_syntax_view = string_as_string_view(cmd_info->cmdline_without_syntax);
    cmd_info->program_name = string_view_take_word(&cmdline_without_syntax_view);

    while (cmdline_without_syntax_view.len > 0) {
        String_View tmp = string_view_take_word(&cmdline_without_syntax_view);
        if (tmp.len && tmp.data[0] == '-') {
            string_view_array_append(&cmd_info->flags, string_view_trim_left(tmp));
        } else {
            string_view_array_append(&cmd_info->args, string_view_trim_left(tmp));
        }
    }

    return true;
}

bool string_view_array_append(String_View_Array *sv_arr, String_View str_view)
{
    if (sv_arr->len >= sv_arr->cap) {
        size_t new_cap = sv_arr->cap ? sv_arr->cap*2 : DEFAULT_STRING_VIEW_ARRAY_CAPACITY;
        String_View *new_items = realloc(sv_arr->items, new_cap*sizeof *new_items);
        if (!new_items) {
            perror("realloc");
            return false;
        }
        sv_arr->cap = new_cap;
        sv_arr->items = new_items;
    }
    sv_arr->items[sv_arr->len++] = str_view;
    return true;
}

int main(void)
{
    int exit_status = 1;

    // resources
    String_Array sa = {0};
    String_Array path_dirs = {0};
    String_Array redirect_parts = {0};

    char *path;
    if (!(path = getenv("PATH"))) {
        fprintf(stderr, "Error: could not find path\n");
        goto cleanup;
    }

    if (!split(&path_dirs, path, ';')) {
        fprintf(stderr, "split: could not split path\n");
        goto cleanup;
    }

    char buf[512];
    bool quit = false;

    printf("> ");
    while (!quit && fgets(buf, sizeof buf, stdin)) {
        Command_Info cmd_info = {0};

        size_t buf_len = strlen(buf);
        if (buf_len > 0 && buf[buf_len-1] == '\n') {
            buf[buf_len-1] = '\0';
            buf_len--;
        }

        cmd_info.cmdline = string_view_from_cstr(buf);
        if (!parse_command(&cmd_info)) {
            fprintf(stderr, "Error: could not parse command\n");
            goto cleanup;
        }

        Handle_Builtin_Result hb_result = handle_builtin(&cmd_info);
        if (hb_result == HANDLE_BUILTIN_RECEIVED_EXIT) {
            quit = true;
            continue;
        } else if (hb_result == HANDLE_BUILTIN_ERROR) {
            fprintf(stderr, "Error: could not handle builtin\n");
            goto cleanup;
        } else if (hb_result == HANDLE_BUILTIN_OK) {
            printf("> ");
            continue;
        }

        if (!execute_external_command(&cmd_info)) {
            fprintf(stderr, "Error: could not execute command\n");
            goto cleanup;
        }

        //path_result = search_app_in_path(sa.items[0], path_dirs);

        free(cmd_info.cmdline_without_syntax.data);
        printf("> ");
    }

    if (ferror(stdin)) {
        fprintf(stderr, "Error: could not read from stdin\n");
        goto cleanup;
    }

    exit_status = 0;

cleanup:
    sa_free(&redirect_parts);
    sa_free(&path_dirs);
    sa_free(&sa);

    return exit_status;
}
