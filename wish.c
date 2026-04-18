#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
#include <fcntl.h>
#include <ctype.h>
 
char error_message[30] = "An error has occurred\n";
char *path[256];
int path_count = 0;
 
void print_error() {
    write(STDERR_FILENO, error_message, strlen(error_message));
}
 
char *find_executable(char *cmd) {
    static char full_path[1024];
    for (int i = 0; i < path_count; i++) {
        snprintf(full_path, sizeof(full_path), "%s/%s", path[i], cmd);
        if (access(full_path, X_OK) == 0) return full_path;
    }
    return NULL;
}
 
char *trim(char *str) {
    while (isspace((unsigned char)*str)) str++;
    if (*str == '\0') return str;
    char *end = str + strlen(str) - 1;
    while (end > str && isspace((unsigned char)*end)) end--;
    *(end + 1) = '\0';
    return str;
}
 
void execute_command(char *cmd_str) {
    cmd_str = trim(cmd_str);
    if (strlen(cmd_str) == 0) return;
 
    char *redir_file = NULL;
    char *redir_ptr = strchr(cmd_str, '>');
 
    if (redir_ptr != NULL) {
        *redir_ptr = '\0';
        char *after = trim(redir_ptr + 1);
        if (strlen(after) == 0 || strchr(after, '>') != NULL) { print_error(); return; }
        char *tmp = strdup(after);
        char *tok = strtok(tmp, " \t");
        char *second = strtok(NULL, " \t");
        if (second != NULL) { free(tmp); print_error(); return; }
        redir_file = strdup(tok);
        free(tmp);
        cmd_str = trim(cmd_str);
    }
 
    char *args[256];
    int argc = 0;
    char *cmd_copy = strdup(cmd_str);
    char *token = strtok(cmd_copy, " \t");
    while (token != NULL && argc < 255) { args[argc++] = token; token = strtok(NULL, " \t"); }
    args[argc] = NULL;
 
    if (argc == 0) { free(cmd_copy); if (redir_file) free(redir_file); return; }
 
    if (strcmp(args[0], "exit") == 0) {
        if (argc != 1) print_error();
        else exit(0);
        free(cmd_copy); if (redir_file) free(redir_file); return;
    }
 
    if (strcmp(args[0], "cd") == 0) {
        if (argc != 2) print_error();
        else if (chdir(args[1]) != 0) print_error();
        free(cmd_copy); if (redir_file) free(redir_file); return;
    }
 
    if (strcmp(args[0], "path") == 0) {
        for (int i = 0; i < path_count; i++) free(path[i]);
        path_count = 0;
        for (int i = 1; i < argc; i++) path[path_count++] = strdup(args[i]);
        free(cmd_copy); if (redir_file) free(redir_file); return;
    }
 
    char *exec_path = find_executable(args[0]);
    if (exec_path == NULL) { print_error(); free(cmd_copy); if (redir_file) free(redir_file); return; }
 
    pid_t pid = fork();
    if (pid < 0) {
        print_error();
    } else if (pid == 0) {
        if (redir_file != NULL) {
            int fd = open(redir_file, O_WRONLY | O_CREAT | O_TRUNC, 0644);
            if (fd < 0) { print_error(); exit(1); }
            dup2(fd, STDOUT_FILENO);
            dup2(fd, STDERR_FILENO);
            close(fd);
        }
        execv(exec_path, args);
        print_error();
        exit(1);
    } else {
        waitpid(pid, NULL, 0);
    }
 
    free(cmd_copy);
    if (redir_file) free(redir_file);
}
 
void execute_line(char *line) {
    line = trim(line);
    if (strlen(line) == 0) return;
 
    char *commands[256];
    int num_cmds = 0;
    char *line_copy = strdup(line);
    char *saveptr;
    char *part = strtok_r(line_copy, "&", &saveptr);
    while (part != NULL && num_cmds < 255) { commands[num_cmds++] = strdup(part); part = strtok_r(NULL, "&", &saveptr); }
    free(line_copy);
 
    if (num_cmds == 1) { execute_command(commands[0]); free(commands[0]); return; }
 
    pid_t pids[256];
    int spawned = 0;
 
    for (int i = 0; i < num_cmds; i++) {
        char *cmd_str = trim(commands[i]);
        if (strlen(cmd_str) == 0) { free(commands[i]); continue; }
 
        char *redir_file = NULL;
        char *redir_ptr = strchr(cmd_str, '>');
        char *cmd_only = cmd_str;
 
        if (redir_ptr != NULL) {
            *redir_ptr = '\0';
            char *after = trim(redir_ptr + 1);
            if (strlen(after) == 0 || strchr(after, '>') != NULL) { print_error(); free(commands[i]); continue; }
            char *tmp = strdup(after);
            char *tok = strtok(tmp, " \t");
            char *second = strtok(NULL, " \t");
            if (second != NULL) { free(tmp); print_error(); free(commands[i]); continue; }
            redir_file = strdup(tok);
            free(tmp);
            cmd_only = trim(cmd_str);
        }
 
        char *args[256];
        int argc = 0;
        char *tmp2 = strdup(cmd_only);
        char *tok2 = strtok(tmp2, " \t");
        while (tok2 != NULL && argc < 255) { args[argc++] = tok2; tok2 = strtok(NULL, " \t"); }
        args[argc] = NULL;
 
        if (argc == 0) { free(tmp2); if (redir_file) free(redir_file); free(commands[i]); continue; }
 
        if (strcmp(args[0], "exit") == 0) { if (argc != 1) print_error(); else exit(0); free(tmp2); if (redir_file) free(redir_file); free(commands[i]); continue; }
        if (strcmp(args[0], "cd") == 0) { if (argc != 2) print_error(); else if (chdir(args[1]) != 0) print_error(); free(tmp2); if (redir_file) free(redir_file); free(commands[i]); continue; }
        if (strcmp(args[0], "path") == 0) {
            for (int j = 0; j < path_count; j++) free(path[j]);
            path_count = 0;
            for (int j = 1; j < argc; j++) path[path_count++] = strdup(args[j]);
            free(tmp2); if (redir_file) free(redir_file); free(commands[i]); continue;
        }
 
        char *exec_path = find_executable(args[0]);
        if (exec_path == NULL) { print_error(); free(tmp2); if (redir_file) free(redir_file); free(commands[i]); continue; }
 
        pid_t pid = fork();
        if (pid < 0) {
            print_error();
        } else if (pid == 0) {
            if (redir_file != NULL) {
                int fd = open(redir_file, O_WRONLY | O_CREAT | O_TRUNC, 0644);
                if (fd < 0) { print_error(); exit(1); }
                dup2(fd, STDOUT_FILENO);
                dup2(fd, STDERR_FILENO);
                close(fd);
            }
            execv(exec_path, args);
            print_error();
            exit(1);
        } else {
            pids[spawned++] = pid;
        }
 
        free(tmp2);
        if (redir_file) free(redir_file);
        free(commands[i]);
    }
 
    for (int i = 0; i < spawned; i++) waitpid(pids[i], NULL, 0);
}
 
int main(int argc, char *argv[]) {
    path[0] = strdup("/bin");
    path_count = 1;
 
    FILE *input = stdin;
    int interactive = 1;
 
    if (argc == 1) {
        interactive = 1;
    } else if (argc == 2) {
        interactive = 0;
        input = fopen(argv[1], "r");
        if (input == NULL) { print_error(); exit(1); }
    } else {
        print_error();
        exit(1);
    }
 
    char *line = NULL;
    size_t len = 0;
    ssize_t nread;
 
    while (1) {
        if (interactive) { printf("wish> "); fflush(stdout); }
        nread = getline(&line, &len, input);
        if (nread == -1) exit(0);
        if (line[nread - 1] == '\n') line[nread - 1] = '\0';
        execute_line(line);
    }
 
    free(line);
    if (input != stdin) fclose(input);
    return 0;
}
