# MiniFS - Homework 3

## Student Information

- **Name:** Ömer Talha Demirci
- **No:** 150210711
- **Course:** BLG312E - Operating Systems  
- **Project:** MiniFS – A Simplified File System Simulation  

---

## Overview

MiniFS is a simplified user-space file system implemented in C, simulating core file system operations such as creating directories, creating files, writing/reading data, and deleting files or directories. This homework demonstrates practical understanding of inodes, block allocation, directory structure, and command parsing in a minimal file system.

---

## Features

- Disk formatting (`mkfs`)
- Directory operations (`mkdir_fs`, `rmdir_fs`)
- File operations (`create_fs`, `delete_fs`, `write_fs`, `read_fs`)
- Listing directory contents (`ls_fs`)
- Command-line parsing
- Automated test validation (`make check`)

---

## How to Compile and Run

### 🐳 Docker Setup (Recommended)

```bash
# 1. Run Docker with volume mounted
docker run -it -v D:/MiniFS:/home/dev/MiniFS ubuntu:22.04

# 2. Install required tools
apt update && apt install build-essential -y

# 3. Navigate to the project directory
cd /home/dev/MiniFS

# 4. Clean previous build (optional)
make clean

# 5. Compile the project
make


Usage

# Format the virtual disk
./mini_fs mkfs

# Create directory
./mini_fs mkdir_fs /docs

# Create file inside the directory
./mini_fs create_fs /docs/notes.txt

# Write data to the file
./mini_fs write_fs /docs/notes.txt MerhabaMiniFS

# Read the file contents
./mini_fs read_fs /docs/notes.txt

# List contents of a directory
./mini_fs ls_fs /docs

# Delete the file
./mini_fs delete_fs /docs/notes.txt

# Delete the directory
./mini_fs rmdir_fs /docs

Automated Testing

- make check
