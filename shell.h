#ifndef SHELL_H
#define SHELL_H

typedef struct {
    char **items;
    size_t len;
    size_t cap;
} String_Array;

typedef struct {
    const char *data;
    size_t len;
} String_View;

typedef struct {
    char *data;
    size_t len;
    size_t cap;
} String;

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

typedef enum {
    BUILTIN_HANDLED,
    BUILTIN_NOT_HANDLED,
    BUILTIN_EXIT
} Handle_Builtin_Result;

typedef struct {
    String cmdline;
    String cmdline_without_syntax;
    String_View program_name;
    String_View *args;
    size_t arg_count;
    String_View stdin_path;
    String_View stdout_path;
    bool has_stdin_redirect;
    bool has_stdout_redirect;
} Command_Info;

void string_view_to_string(String *str, String_View str_view);
void string_view_advance(String_View *str_view, size_t step);
String_View string_view_slice(String_View str_view, size_t start, size_t end);
String_View string_view_trim_left(String_View string_view);
String_View string_view_peek_till(String_View full, char till);
String_View string_view_take_word(String_View *full);
String_View string_view_peek_word(String_View full);

String string_from_parts(char *data, size_t len);
String string_from_cstr(char *data);
String_View string_as_string_view(String str);
void string_reserve(String *str, size_t additional);
void string_append(String *str, char ch);
void string_append_many(String *str, const char *append, size_t len);
void string_append_cstr(String *str, const char *cstr);
void string_append_string(String *str, String append);

void print_win32_error(const char *operation, DWORD error);
void print_last_error(const char *operation);

Path_Search_Result search_app_in_path_win32(const char *app_name, char *path_buf, size_t path_buf_size);
Path_Search_Result search_app_in_path(const char *app_name, String_Array path_dirs);

bool parse_command(Command_Info *cmd_info);
bool execute_external_command(Command_Info *cmd_info);

void sa_free(String_Array *sa);
bool sa_push(String_Array *sa, char *elem);
bool split(String_Array *output, const char *string, char delim);

Handle_Builtin_Result handle_builtin(const char *cmd);

#endif // SHELL_H
