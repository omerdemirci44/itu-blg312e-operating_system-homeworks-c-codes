// main.c
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "fs.h"

#define MAX_LINE_LEN 512

/**
 * Remove trailing '\n' or '\r' characters from the end of a string.
 */
static void trim_newline(char *s) {
    size_t len = strlen(s);
    if (len == 0) return;
    if (s[len - 1] == '\n' || s[len - 1] == '\r') {
        s[len - 1] = '\0';
        if (len > 1 && (s[len - 2] == '\r' || s[len - 2] == '\n')) {
            s[len - 2] = '\0';
        }
    }
}

int main(int argc, char *argv[]) {
    char line[MAX_LINE_LEN];

    // If a command is passed directly on the command line (e.g., `./mini_fs mkfs`)
    if (argc > 1) {
        if (strcmp(argv[1], "mkfs") == 0) {
            // Format the disk image
            mkfs("disk.img");
        }
        else if (strcmp(argv[1], "mkdir_fs") == 0) {
            // Create a new directory: requires a path argument
            if (argc < 3) {
                fprintf(stderr, "Error: mkdir_fs requires a path argument.\n");
                return 1;
            }
            mkdir_fs(argv[2]);
        }
        else if (strcmp(argv[1], "create_fs") == 0) {
            // Create a new file: requires a path argument
            if (argc < 3) {
                fprintf(stderr, "Error: create_fs requires a path argument.\n");
                return 1;
            }
            create_fs(argv[2]);
        }
        else if (strcmp(argv[1], "write_fs") == 0) {
            // Write data to a file: requires both a path and data argument
            if (argc < 4) {
                fprintf(stderr, "Error: write_fs requires a path and data argument.\n");
                return 1;
            }
            write_fs(argv[2], argv[3]);
        }
        else if (strcmp(argv[1], "read_fs") == 0) {
            // Read data from a file: requires a path argument
            if (argc < 3) {
                fprintf(stderr, "Error: read_fs requires a path argument.\n");
                return 1;
            }
            char buf[BLOCK_SIZE * 4 + 1];
            read_fs(argv[2], buf, sizeof(buf));
        }
        else if (strcmp(argv[1], "delete_fs") == 0) {
            // Delete a file: requires a path argument
            if (argc < 3) {
                fprintf(stderr, "Error: delete_fs requires a path argument.\n");
                return 1;
            }
            delete_fs(argv[2]);
        }
        else if (strcmp(argv[1], "rmdir_fs") == 0) {
            // Remove a directory: requires a path argument
            if (argc < 3) {
                fprintf(stderr, "Error: rmdir_fs requires a path argument.\n");
                return 1;
            }
            rmdir_fs(argv[2]);
        }
        else if (strcmp(argv[1], "ls_fs") == 0) {
            // List directory contents: requires a path argument
            if (argc < 3) {
                fprintf(stderr, "Error: ls_fs requires a path argument.\n");
                return 1;
            }
            DirectoryEntry entries[MAX_DIR_ENTRIES];
            ls_fs(argv[2], entries, MAX_DIR_ENTRIES);
        }
        else {
            // Handle unknown commands
            fprintf(stderr, "Error: unknown command '%s'.\n", argv[1]);
            return 1;
        }
        return 0;
    }

    // If no command-line arguments are given, read commands from stdin line by line
    while (fgets(line, sizeof(line), stdin)) {
        trim_newline(line);
        if (line[0] == '\0') continue;  // Skip empty lines

        // Split the line into up to three parts separated by spaces (command, path, data)
        char *command = strtok(line, " ");
        if (!command) continue;

        if (strcmp(command, "mkfs") == 0) {
            // Format the disk image
            mkfs("disk.img");
        }
        else if (strcmp(command, "mkdir_fs") == 0) {
            // Create a new directory: read the path token
            char *path = strtok(NULL, " ");
            if (!path) {
                fprintf(stderr, "Error: mkdir_fs requires a path argument.\n");
                continue;
            }
            mkdir_fs(path);
        }
        else if (strcmp(command, "create_fs") == 0) {
            // Create a new file: read the path token
            char *path = strtok(NULL, " ");
            if (!path) {
                fprintf(stderr, "Error: create_fs requires a path argument.\n");
                continue;
            }
            create_fs(path);
        }
        else if (strcmp(command, "write_fs") == 0) {
            // Write data to a file: read path and data tokens
            char *path = strtok(NULL, " ");
            char *data = strtok(NULL, " ");
            if (!path || !data) {
                fprintf(stderr, "Error: write_fs requires a path and data argument.\n");
                continue;
            }
            write_fs(path, data);
        }
        else if (strcmp(command, "read_fs") == 0) {
            // Read data from a file: read the path token
            char *path = strtok(NULL, " ");
            if (!path) {
                fprintf(stderr, "Error: read_fs requires a path argument.\n");
                continue;
            }
            char buf[BLOCK_SIZE * 4 + 1];
            read_fs(path, buf, sizeof(buf));
        }
        else if (strcmp(command, "delete_fs") == 0) {
            // Delete a file: read the path token
            char *path = strtok(NULL, " ");
            if (!path) {
                fprintf(stderr, "Error: delete_fs requires a path argument.\n");
                continue;
            }
            delete_fs(path);
        }
        else if (strcmp(command, "rmdir_fs") == 0) {
            // Remove a directory: read the path token
            char *path = strtok(NULL, " ");
            if (!path) {
                fprintf(stderr, "Error: rmdir_fs requires a path argument.\n");
                continue;
            }
            rmdir_fs(path);
        }
        else if (strcmp(command, "ls_fs") == 0) {
            // List directory contents: read the path token
            char *path = strtok(NULL, " ");
            if (!path) {
                fprintf(stderr, "Error: ls_fs requires a path argument.\n");
                continue;
            }
            DirectoryEntry entries[MAX_DIR_ENTRIES];
            ls_fs(path, entries, MAX_DIR_ENTRIES);
        }
        else {
            // Handle unknown commands from stdin
            fprintf(stderr, "Error: unknown command '%s'.\n", command);
            continue;
        }
    }

    return 0;
}
