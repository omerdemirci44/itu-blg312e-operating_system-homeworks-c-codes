#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "fs.h"

#define DISK_NAME "disk.img"
#define MAX_PATH_LEN 256

static SuperBlock superblock;

//
// Open the disk image file with the specified mode.
// If fopen fails, print an error and exit.
//
static FILE* open_disk(const char* mode) {
    FILE* fp = fopen(DISK_NAME, mode);
    if (!fp) {
        fprintf(stderr, "Error: could not open disk file.\n");
        exit(1);
    }
    return fp;
}

//
// Load the superblock from disk into memory.
// Seeks to the beginning of the file, reads the SuperBlock struct,
// and verifies the magic number to ensure it’s a valid filesystem.
//
static void load_superblock(FILE* fp) {
    fseek(fp, 0, SEEK_SET);
    fread(&superblock, sizeof(SuperBlock), 1, fp);
    if (superblock.magic_number != 0x12345678) {
        fprintf(stderr, "Error: invalid filesystem.\n");
        exit(1);
    }
}

//
// Write the in-memory superblock back to disk.
// Seeks to the beginning of the file and writes the SuperBlock struct.
//
static void write_superblock(FILE* fp) {
    fseek(fp, 0, SEEK_SET);
    fwrite(&superblock, sizeof(SuperBlock), 1, fp);
}

//
// Zero out the entire disk image (1 MB = 1024 blocks × 1024 bytes).
// Writes zero-filled blocks for the number of blocks in superblock.num_blocks.
//
static void zero_out_disk(FILE* fp) {
    char block[BLOCK_SIZE] = {0};
    fseek(fp, 0, SEEK_SET);
    for (int i = 0; i < superblock.num_blocks; i++) {
        fwrite(block, 1, BLOCK_SIZE, fp);
    }
}

//
// Read an inode from disk by index.
// Calculates the byte offset based on inode_start and index, seeks there,
// and reads one Inode struct into the provided pointer.
//
static void read_inode(FILE* fp, int index, Inode* inode) {
    long offset = BLOCK_SIZE * superblock.inode_start + (long)index * sizeof(Inode);
    fseek(fp, offset, SEEK_SET);
    fread(inode, sizeof(Inode), 1, fp);
}

//
// Write an inode to disk by index.
// Calculates the byte offset based on inode_start and index, seeks there,
// and writes the provided Inode struct.
//
static void write_inode(FILE* fp, int index, const Inode* inode) {
    long offset = BLOCK_SIZE * superblock.inode_start + (long)index * sizeof(Inode);
    fseek(fp, offset, SEEK_SET);
    fwrite(inode, sizeof(Inode), 1, fp);
}

//
// Find and allocate a new, unused inode.
// Iterates through all inodes in the inode table; if an inode.is_valid == 0,
// that index is returned. Otherwise returns -1 if no free inodes.
//
static int allocate_inode(FILE* fp) {
    Inode inode;
    for (int i = 0; i < superblock.num_inodes; i++) {
        read_inode(fp, i, &inode);
        if (!inode.is_valid) return i;
    }
    return -1;
}

//
// Find and allocate a new free data block by scanning the bitmap.
// Reads one BLOCK_SIZE of bitmap into memory, finds the first bit==0,
// sets it to 1 (marking the block used), writes the bitmap back, and returns
// the actual block number (data_start + bit index). Returns -1 if none free.
//
static int allocate_data_block(FILE* fp) {
    unsigned char bitmap[BLOCK_SIZE];
    fseek(fp, (long)BLOCK_SIZE * superblock.bitmap_start, SEEK_SET);
    fread(bitmap, 1, BLOCK_SIZE, fp);

    int total_data_blocks = superblock.num_blocks - superblock.data_start;
    for (int i = 0; i < total_data_blocks; i++) {
        int byte = i / 8, bit = i % 8;
        if (!(bitmap[byte] & (1 << bit))) {
            bitmap[byte] |= (1 << bit);
            fseek(fp, (long)BLOCK_SIZE * superblock.bitmap_start, SEEK_SET);
            fwrite(bitmap, 1, BLOCK_SIZE, fp);
            return superblock.data_start + i;
        }
    }
    return -1;
}

//
// Free a previously allocated data block by clearing its bit in the bitmap.
// Computes the bitmap index (block_num - data_start), reads the bitmap,
// clears the respective bit, and writes it back.
//
static void free_data_block(FILE* fp, int block_num) {
    int i = block_num - superblock.data_start;
    if (i < 0) return;
    unsigned char bitmap[BLOCK_SIZE];
    fseek(fp, (long)BLOCK_SIZE * superblock.bitmap_start, SEEK_SET);
    fread(bitmap, 1, BLOCK_SIZE, fp);
    int byte = i / 8, bit = i % 8;
    bitmap[byte] &= ~(1 << bit);
    fseek(fp, (long)BLOCK_SIZE * superblock.bitmap_start, SEEK_SET);
    fwrite(bitmap, 1, BLOCK_SIZE, fp);
}

//
// Tokenize a path string like "/a/b/c.txt" into its components.
// Returns the number of segments (e.g., 3 for "/a/b/c.txt") or -1 if invalid.
// The segments are placed into the provided components array.
//
static int tokenize_path(const char* path, char components[][MAX_NAME_LEN]) {
    if (path[0] != '/') return -1;
    char temp[MAX_PATH_LEN];
    strncpy(temp, path + 1, MAX_PATH_LEN - 1);
    temp[MAX_PATH_LEN - 1] = '\0';

    int count = 0;
    char* token = strtok(temp, "/");
    while (token && count < MAX_PATH_COMPONENTS) {
        strncpy(components[count], token, MAX_NAME_LEN - 1);
        components[count][MAX_NAME_LEN - 1] = '\0';
        count++;
        token = strtok(NULL, "/");
    }
    return count;
}

//
// Resolve a full path to either an existing inode or to its parent and name
// if the final component does not exist. Returns:
//   >= 0: inode number of the full path if it exists (and sets *parent_out = -1),
//   -2 : parent inode number in *parent_out and name in name_out if last component missing,
//   -1 : any error (invalid path, parent not a directory, etc.).
//
static int resolve_path(FILE* fp, const char* path, int* parent_out, char* name_out) {
    char comps[MAX_PATH_COMPONENTS][MAX_NAME_LEN];
    int n = tokenize_path(path, comps);
    if (n < 0) return -1;

    int curr = 0; // root inode is 0
    Inode inode;
    for (int i = 0; i < n; i++) {
        read_inode(fp, curr, &inode);
        if (!inode.is_valid || !inode.is_directory) return -1;
        int found = -1;
        // Search through each direct block of this directory
        for (int b = 0; b < 4; b++) {
            if (inode.direct_blocks[b] < 0) continue;
            long off = (long)inode.direct_blocks[b] * BLOCK_SIZE;
            fseek(fp, off, SEEK_SET);
            for (size_t j = 0; j < BLOCK_SIZE / sizeof(DirectoryEntry); j++) {
                DirectoryEntry e;
                fread(&e, sizeof(DirectoryEntry), 1, fp);
                if (e.inode_number > 0 && strcmp(e.name, comps[i]) == 0) {
                    found = e.inode_number;
                    break;
                }
            }
            if (found >= 0) break;
        }
        if (found < 0) {
            if (i == n - 1) {
                *parent_out = curr;                      // parent inode found
                strncpy(name_out, comps[i], MAX_NAME_LEN - 1); // last segment name
                name_out[MAX_NAME_LEN - 1] = '\0';
                return -2;                                 // indicates new entry
            }
            return -1;                                     // intermediate component not found
        }
        curr = found; // descend into next inode
    }
    *parent_out = -1;
    name_out[0] = '\0';
    return curr; // full path exists
}

//
//==============================================================================
// Main Filesystem Operations
//==============================================================================

//
// Format the disk image and initialize the superblock, inode table, and root directory.
// Writes zeros over the entire disk, sets up superblock fields, writes an empty inode table,
// then initializes inode 0 as the root directory.
//
void mkfs(const char *diskfile) {
    FILE* fp = fopen(diskfile, "wb+");
    if (!fp) { fprintf(stderr, "Error: could not create disk image.\n"); exit(1); }

    superblock.magic_number = 0x12345678;
    superblock.num_blocks   = 1024;
    superblock.num_inodes   = MAX_INODES;
    superblock.bitmap_start = 1;
    superblock.inode_start  = 2;
    superblock.data_start   = 11;

    zero_out_disk(fp);            // Clear entire disk
    write_superblock(fp);         // Write superblock

    // Initialize all inodes to empty/invalid
    Inode empty = {0};
    fseek(fp, (long)BLOCK_SIZE * superblock.inode_start, SEEK_SET);
    for (int i = 0; i < superblock.num_inodes; i++) {
        fwrite(&empty, sizeof(Inode), 1, fp);
    }

    // Create root directory inode (inode 0)
    Inode root = {1, 0, {-1, -1, -1, -1}, 1, 150210711};
    write_inode(fp, 0, &root);

    fclose(fp);
    printf("Disk formatted successfully.\n");
}

//
// Create a new directory at the given path.
// 1. Ensure path is not root and parent directory exists.
// 2. Allocate a free inode and a free data block.
// 3. Initialize the new inode as a directory and write it.
// 4. Add a DirectoryEntry in the parent’s directory blocks.
// Returns 0 on success, -1 on failure with an error printed.
//
int mkdir_fs(const char* path) {
    if (strcmp(path, "/") == 0) {
        fprintf(stderr, "Error: cannot create root.\n");
        return -1;
    }
    FILE* fp = open_disk("rb+"); load_superblock(fp);

    int parent;
    char name[MAX_NAME_LEN];
    int res = resolve_path(fp, path, &parent, name);

    if (res >= 0) {
        fprintf(stderr, "Error: directory already exists.\n");
        fclose(fp);
        return -1;
    }
    if (res != -2) {
        fprintf(stderr, "Error: parent directory does not exist.\n");
        fclose(fp);
        return -1;
    }

    int inode_idx = allocate_inode(fp);
    if (inode_idx < 0) {
        fprintf(stderr, "Error: no available inodes.\n");
        fclose(fp);
        return -1;
    }

    int block_idx = allocate_data_block(fp);
    if (block_idx < 0) {
        fprintf(stderr, "Error: no available data blocks.\n");
        fclose(fp);
        return -1;
    }

    // Initialize new directory inode
    Inode new_dir = {1, 0, {-1, -1, -1, -1}, 1, 150210711};
    new_dir.direct_blocks[0] = block_idx;
    write_inode(fp, inode_idx, &new_dir);

    // Read parent inode to add the new directory entry
    Inode pinode;
    read_inode(fp, parent, &pinode);
    for (int b = 0; b < 4; b++) {
        if (pinode.direct_blocks[b] < 0) {
            int newblk = allocate_data_block(fp);
            if (newblk < 0) {
                fprintf(stderr, "Error: parent directory is full.\n");
                fclose(fp);
                return -1;
            }
            pinode.direct_blocks[b] = newblk;
            pinode.size = 0;
        }
        long off = (long)pinode.direct_blocks[b] * BLOCK_SIZE;
        fseek(fp, off, SEEK_SET);
        for (size_t i = 0; i < BLOCK_SIZE / sizeof(DirectoryEntry); i++) {
            DirectoryEntry e;
            fread(&e, sizeof(DirectoryEntry), 1, fp);
            if (e.inode_number == 0 && e.name[0] == '\0') {
                DirectoryEntry ne = {inode_idx, ""};
                strncpy(ne.name, name, MAX_NAME_LEN - 1);
                ne.name[MAX_NAME_LEN - 1] = '\0';
                fseek(fp, -sizeof(DirectoryEntry), SEEK_CUR);
                fwrite(&ne, sizeof(DirectoryEntry), 1, fp);
                pinode.size++;
                write_inode(fp, parent, &pinode);
                fclose(fp);
                printf("Directory created: %s\n", path);
                return 0;
            }
        }
    }

    fprintf(stderr, "Error: parent directory is full.\n");
    fclose(fp);
    return -1;
}

//
// Create an empty file at the given path.
// 1. Ensure parent directory exists and file does not already exist.
// 2. Allocate a free inode, initialize it as a file with zero size.
// 3. Add a DirectoryEntry in the parent’s directory blocks.
// Returns 0 on success, -1 on failure.
//
int create_fs(const char* path) {
    FILE* fp = open_disk("rb+"); load_superblock(fp);

    int parent;
    char name[MAX_NAME_LEN];
    int res = resolve_path(fp, path, &parent, name);

    if (res >= 0) {
        fprintf(stderr, "Error: file already exists.\n");
        fclose(fp);
        return -1;
    }
    if (res != -2) {
        fprintf(stderr, "Error: parent directory does not exist.\n");
        fclose(fp);
        return -1;
    }

    int inode_idx = allocate_inode(fp);
    if (inode_idx < 0) {
        fprintf(stderr, "Error: no available inodes.\n");
        fclose(fp);
        return -1;
    }

    // Initialize new file inode
    Inode file = {1, 0, {-1, -1, -1, -1}, 0, 150210711};
    write_inode(fp, inode_idx, &file);

    // Read parent inode to add the new file entry
    Inode pinode;
    read_inode(fp, parent, &pinode);
    for (int b = 0; b < 4; b++) {
        if (pinode.direct_blocks[b] < 0) {
            int newblk = allocate_data_block(fp);
            if (newblk < 0) {
                fprintf(stderr, "Error: parent directory is full.\n");
                fclose(fp);
                return -1;
            }
            pinode.direct_blocks[b] = newblk;
            pinode.size = 0;
        }
        long off = (long)pinode.direct_blocks[b] * BLOCK_SIZE;
        fseek(fp, off, SEEK_SET);
        for (size_t i = 0; i < BLOCK_SIZE / sizeof(DirectoryEntry); i++) {
            DirectoryEntry e;
            fread(&e, sizeof(DirectoryEntry), 1, fp);
            if (e.inode_number == 0 && e.name[0] == '\0') {
                DirectoryEntry ne = {inode_idx, ""};
                strncpy(ne.name, name, MAX_NAME_LEN - 1);
                ne.name[MAX_NAME_LEN - 1] = '\0';
                fseek(fp, -sizeof(DirectoryEntry), SEEK_CUR);
                fwrite(&ne, sizeof(DirectoryEntry), 1, fp);
                pinode.size++;
                write_inode(fp, parent, &pinode);
                fclose(fp);
                printf("File created: %s\n", path);
                return 0;
            }
        }
    }

    fprintf(stderr, "Error: parent directory is full.\n");
    fclose(fp);
    return -1;
}

//
// Write data into an existing file.
// 1. Resolve the path to find the inode; ensure it’s a file, not a directory.
// 2. Calculate how many blocks are needed; ensure ≤ 4 direct blocks.
// 3. Free any previously allocated blocks for this file.
// 4. Allocate new data blocks, write the data in BLOCK_SIZE chunks.
// 5. Update inode.size and write the inode back to disk.
// Returns number of bytes written on success, -1 on failure.
//
int write_fs(const char* path, const char* data) {
    FILE* fp = open_disk("rb+"); load_superblock(fp);

    int parent;
    char name[MAX_NAME_LEN];
    int res = resolve_path(fp, path, &parent, name);
    if (res < 0) {
        fprintf(stderr, "Error: file does not exist.\n");
        fclose(fp);
        return -1;
    }
    int inode_idx = res;
    Inode inode;
    read_inode(fp, inode_idx, &inode);

    if (inode.is_directory) {
        fprintf(stderr, "Error: cannot write to directory.\n");
        fclose(fp);
        return -1;
    }

    int needed = (strlen(data) + BLOCK_SIZE - 1) / BLOCK_SIZE;
    if (needed > 4) {
        fprintf(stderr, "Error: file too large.\n");
        fclose(fp);
        return -1;
    }

    // Free previously allocated data blocks
    for (int i = 0; i < 4; i++) {
        if (inode.direct_blocks[i] >= 0) {
            free_data_block(fp, inode.direct_blocks[i]);
            inode.direct_blocks[i] = -1;
        }
    }

    // Write new data into newly allocated blocks
    int rem = strlen(data);
    int offset = 0;
    for (int i = 0; i < needed; i++) {
        int block = allocate_data_block(fp);
        if (block < 0) {
            fprintf(stderr, "Error: no available data blocks.\n");
            fclose(fp);
            return -1;
        }
        inode.direct_blocks[i] = block;
        fseek(fp, (long)block * BLOCK_SIZE, SEEK_SET);
        int write_len = rem < BLOCK_SIZE ? rem : BLOCK_SIZE;
        fwrite(data + offset, 1, write_len, fp);
        offset += write_len;
        rem -= write_len;
    }
    inode.size = strlen(data);
    write_inode(fp, inode_idx, &inode);
    fclose(fp);

    printf("%zu\n", strlen(data));
    return (int)strlen(data);
}

//
// Read data from an existing file into a buffer.
// 1. Resolve path to inode; ensure it’s a file.
// 2. Determine how many bytes to read (min(file size, bufsize-1)).
// 3. Read BLOCK_SIZE chunks from each direct block until done.
// 4. Null-terminate buffer, print buffer, and return 0 on success.
//
int read_fs(const char* path, char* buf, int bufsize) {
    FILE* fp = open_disk("rb"); load_superblock(fp);

    int parent;
    char name[MAX_NAME_LEN];
    int res = resolve_path(fp, path, &parent, name);
    if (res < 0) {
        fprintf(stderr, "Error: file does not exist.\n");
        fclose(fp);
        return -1;
    }
    int inode_idx = res;
    Inode inode;
    read_inode(fp, inode_idx, &inode);

    if (inode.is_directory) {
        fprintf(stderr, "Error: cannot read directory.\n");
        fclose(fp);
        return -1;
    }

    int to_read = inode.size < bufsize ? inode.size : bufsize - 1;
    int rem = to_read;
    int offset = 0;
    for (int i = 0; i < 4 && rem > 0; i++) {
        if (inode.direct_blocks[i] < 0) break;
        fseek(fp, (long)inode.direct_blocks[i] * BLOCK_SIZE, SEEK_SET);
        int read_len = rem < BLOCK_SIZE ? rem : BLOCK_SIZE;
        fread(buf + offset, 1, read_len, fp);
        offset += read_len;
        rem -= read_len;
    }
    buf[offset] = '\0';
    fclose(fp);

    printf("%s\n", buf);
    return 0;
}

//
// Delete a file at the given path (not a directory).
// 1. Parse parent path and file name from the full path.
// 2. Resolve parent directory; search for the file’s DirectoryEntry.
// 3. Remove DirectoryEntry by zeroing it and decrement parent’s size.
// 4. Read inode, ensure it’s not a directory, free all its data blocks.
// 5. Write an empty Inode struct to mark it free.
// Returns 0 on success, -1 on failure.
//
int delete_fs(const char* path) {
    FILE* fp = open_disk("rb+"); load_superblock(fp);

    char parent_path[MAX_PATH_LEN];
    char file_name[MAX_NAME_LEN];
    const char* slash = strrchr(path, '/');
    if (!slash || slash == path) {
        fprintf(stderr, "Error: invalid path.\n");
        fclose(fp);
        return -1;
    }
    int len = (int)(slash - path);
    strncpy(parent_path, path, len);
    parent_path[len] = '\0';
    strncpy(file_name, slash + 1, MAX_NAME_LEN - 1);
    file_name[MAX_NAME_LEN - 1] = '\0';

    int parent_inode = -1;
    char dummy[MAX_NAME_LEN];
    parent_inode = resolve_path(fp, parent_path, &parent_inode, dummy);
    if (parent_inode < 0) {
        fprintf(stderr, "Error: parent directory does not exist.\n");
        fclose(fp);
        return -1;
    }

    Inode pinode;
    read_inode(fp, parent_inode, &pinode);

    int inode_idx = -1;
    for (int b = 0; b < 4; b++) {
        if (pinode.direct_blocks[b] < 0) continue;
        long off = (long)pinode.direct_blocks[b] * BLOCK_SIZE;
        fseek(fp, off, SEEK_SET);
        for (size_t i = 0; i < BLOCK_SIZE / sizeof(DirectoryEntry); i++) {
            DirectoryEntry e;
            fread(&e, sizeof(DirectoryEntry), 1, fp);
            if (e.inode_number > 0 && strcmp(e.name, file_name) == 0) {
                inode_idx = e.inode_number;
                DirectoryEntry blank = {0, ""};
                fseek(fp, -sizeof(DirectoryEntry), SEEK_CUR);
                fwrite(&blank, sizeof(DirectoryEntry), 1, fp);
                pinode.size--;
                write_inode(fp, parent_inode, &pinode);
                break;
            }
        }
        if (inode_idx >= 0) break;
    }

    if (inode_idx < 0) {
        fprintf(stderr, "Error: file does not exist.\n");
        fclose(fp);
        return -1;
    }

    Inode inode;
    read_inode(fp, inode_idx, &inode);
    if (inode.is_directory) {
        fprintf(stderr, "Error: cannot delete a directory with delete_fs.\n");
        fclose(fp);
        return -1;
    }
    // Free each direct block used by the file
    for (int i = 0; i < 4; i++) {
        if (inode.direct_blocks[i] >= 0) {
            free_data_block(fp, inode.direct_blocks[i]);
        }
    }
    // Write an empty inode to mark it free
    Inode empty = {0};
    write_inode(fp, inode_idx, &empty);

    fclose(fp);
    printf("File deleted: %s\n", path);
    return 0;
}

//
// Remove an empty directory at the given path.
// 1. Ensure path is not root; parse parent directory and dir name.
// 2. Resolve parent directory and find the target’s inode index.
// 3. Check the target directory is empty by scanning its entries.
// 4. Remove the DirectoryEntry in parent and decrement size.
// 5. Free all data blocks used by the directory and write empty inode.
// Returns 0 on success, -1 on failure.
//
int rmdir_fs(const char* path) {
    if (strcmp(path, "/") == 0) {
        fprintf(stderr, "Error: cannot remove root.\n");
        return -1;
    }
    FILE* fp = open_disk("rb+"); load_superblock(fp);

    const char* slash = strrchr(path, '/');
    if (!slash) {
        fprintf(stderr, "Error: invalid path.\n");
        fclose(fp);
        return -1;
    }

    char dir_name[MAX_NAME_LEN];
    int parent_inode;
    if (slash == path) {
        parent_inode = 0;
        strncpy(dir_name, slash + 1, MAX_NAME_LEN - 1);
        dir_name[MAX_NAME_LEN - 1] = '\0';
    } else {
        char parent_path[MAX_PATH_LEN];
        int len = (int)(slash - path);
        strncpy(parent_path, path, len);
        parent_path[len] = '\0';
        strncpy(dir_name, slash + 1, MAX_NAME_LEN - 1);
        dir_name[MAX_NAME_LEN - 1] = '\0';
        char dummy[MAX_NAME_LEN];
        parent_inode = resolve_path(fp, parent_path, &parent_inode, dummy);
        if (parent_inode < 0) {
            fprintf(stderr, "Error: parent directory does not exist.\n");
            fclose(fp);
            return -1;
        }
    }

    Inode pinode;
    read_inode(fp, parent_inode, &pinode);

    int inode_idx = -1;
    for (int b = 0; b < 4; b++) {
        if (pinode.direct_blocks[b] < 0) continue;
        long off = (long)pinode.direct_blocks[b] * BLOCK_SIZE;
        fseek(fp, off, SEEK_SET);
        for (size_t i = 0; i < BLOCK_SIZE / sizeof(DirectoryEntry); i++) {
            DirectoryEntry e;
            fread(&e, sizeof(DirectoryEntry), 1, fp);
            if (e.inode_number > 0 && strcmp(e.name, dir_name) == 0) {
                inode_idx = e.inode_number;
                break;
            }
        }
        if (inode_idx >= 0) break;
    }

    if (inode_idx < 0) {
        fprintf(stderr, "Error: directory does not exist.\n");
        fclose(fp);
        return -1;
    }

    Inode dir_inode;
    read_inode(fp, inode_idx, &dir_inode);
    if (!dir_inode.is_directory) {
        fprintf(stderr, "Error: not a directory.\n");
        fclose(fp);
        return -1;
    }

    // Verify the directory is empty by scanning all its directory entries
    for (int b = 0; b < 4; b++) {
        if (dir_inode.direct_blocks[b] < 0) continue;
        long off = (long)dir_inode.direct_blocks[b] * BLOCK_SIZE;
        fseek(fp, off, SEEK_SET);
        for (size_t i = 0; i < BLOCK_SIZE / sizeof(DirectoryEntry); i++) {
            DirectoryEntry e;
            fread(&e, sizeof(DirectoryEntry), 1, fp);
            if (e.inode_number > 0) {
                fprintf(stderr, "Error: directory not empty.\n");
                fclose(fp);
                return -1;
            }
        }
    }

    // Remove the entry from parent directory
    for (int b = 0; b < 4; b++) {
        if (pinode.direct_blocks[b] < 0) continue;
        long off = (long)pinode.direct_blocks[b] * BLOCK_SIZE;
        fseek(fp, off, SEEK_SET);
        for (size_t i = 0; i < BLOCK_SIZE / sizeof(DirectoryEntry); i++) {
            DirectoryEntry e;
            fread(&e, sizeof(DirectoryEntry), 1, fp);
            if (e.inode_number == inode_idx) {
                DirectoryEntry blank = {0, ""};
                fseek(fp, -sizeof(DirectoryEntry), SEEK_CUR);
                fwrite(&blank, sizeof(DirectoryEntry), 1, fp);
                pinode.size--;
                write_inode(fp, parent_inode, &pinode);
                break;
            }
        }
    }

    // Free all data blocks used by the directory
    for (int i = 0; i < 4; i++) {
        if (dir_inode.direct_blocks[i] >= 0) {
            free_data_block(fp, dir_inode.direct_blocks[i]);
        }
    }
    // Mark the directory inode as free
    Inode empty = {0};
    write_inode(fp, inode_idx, &empty);

    fclose(fp);
    printf("Directory deleted: %s\n", path);
    return 0;
}

//
// List the contents of a directory.
// 1. Resolve the path to an inode (root if path is "/").
// 2. Ensure it’s a directory, then iterate through each direct block,
//    reading DirectoryEntry structs and printing names of valid entries.
// 3. Count entries up to max_entries, return count.
//
int ls_fs(const char* path, DirectoryEntry* entries, int max_entries) {
    (void)entries; // unused parameter — printing directly to stdout
    FILE* fp = open_disk("rb"); load_superblock(fp);

    int inode_idx = 0;
    if (strcmp(path, "/") != 0) {
        int parent;
        char name[MAX_NAME_LEN];
        int res = resolve_path(fp, path, &parent, name);
        if (res < 0) {
            fprintf(stderr, "Error: directory does not exist.\n");
            fclose(fp);
            return -1;
        }
        inode_idx = res;
    }
    Inode inode;
    read_inode(fp, inode_idx, &inode);
    if (!inode.is_directory) {
        fprintf(stderr, "Error: not a directory.\n");
        fclose(fp);
        return -1;
    }

    int count = 0;
    for (int b = 0; b < 4; b++) {
        if (inode.direct_blocks[b] < 0) continue;
        long off = (long)inode.direct_blocks[b] * BLOCK_SIZE;
        fseek(fp, off, SEEK_SET);
        for (size_t i = 0; i < BLOCK_SIZE / sizeof(DirectoryEntry); i++) {
            DirectoryEntry e;
            fread(&e, sizeof(DirectoryEntry), 1, fp);
            if (e.inode_number > 0) {
                printf("%s\n", e.name);
                count++;
                if (count >= max_entries) {
                    fclose(fp);
                    return count;
                }
            }
        }
    }

    fclose(fp);
    return count;
}
