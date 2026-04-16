# PES-VCS Implementation Guide

## Setup (Before Starting)

```bash
# Set your author information
export PES_AUTHOR="Your Name <PES2UG24CS007>"

# Navigate to your repo
cd /home/vboxuser/PES2UG24CS007-pes-vcs

# Initialize git if not already done
git init
git config user.email "your.email@pes.edu"
git config user.name "Your Name"

# Build the project
make clean
make all
```

---

## PHASE 1: Object Storage Foundation

### Understanding Phase 1
- Store any data (blobs, trees, commits) indexed by SHA-256 hash
- Objects stored at `.pes/objects/XX/YYYYYYYY...` (sharded by first 2 hex chars)
- Implement two functions: `object_write()` and `object_read()`

### Step 1.1: Implement `object_write()`

Open [object.c](object.c) and find the `object_write()` function (around line 73).

**What it does:**
1. Build header: `"blob 16\0"` (for a 16-byte blob)
2. Compute SHA-256 of header + data
3. Check if already exists (deduplication)
4. Create `.pes/objects/XX/` directory
5. Write to temp file, fsync, then rename (atomic)

**Implementation:**

```c
int object_write(ObjectType type, const void *data, size_t len, ObjectID *id_out) {
    const char *type_str;
    switch (type) {
        case OBJ_BLOB: type_str = "blob"; break;
        case OBJ_TREE: type_str = "tree"; break;
        case OBJ_COMMIT: type_str = "commit"; break;
        default: return -1;
    }
    
    // 1. Build header
    char header[128];
    int header_len = snprintf(header, sizeof(header), "%s %zu", type_str, len);
    
    // 2. Compute hash of header + null byte + data
    size_t full_len = header_len + 1 + len;
    void *full_obj = malloc(full_len);
    memcpy(full_obj, header, header_len);
    ((char *)full_obj)[header_len] = '\0';
    memcpy((char *)full_obj + header_len + 1, data, len);
    
    compute_hash(full_obj, full_len, id_out);
    
    // 3. Check if already exists
    if (object_exists(id_out)) {
        free(full_obj);
        return 0; // Already stored
    }
    
    // 4. Create shard directory
    char shard_dir[512];
    char hex[HASH_HEX_SIZE + 1];
    hash_to_hex(id_out, hex);
    snprintf(shard_dir, sizeof(shard_dir), "%s/%.2s", OBJECTS_DIR, hex);
    mkdir(shard_dir, 0755); // Safe to call even if exists
    
    // 5. Write to temp file
    char temp_path[512];
    snprintf(temp_path, sizeof(temp_path), "%s/tmp_XXXXXX", shard_dir);
    int temp_fd = mkstemp(temp_path);
    if (temp_fd < 0) {
        free(full_obj);
        return -1;
    }
    
    if (write(temp_fd, full_obj, full_len) != (ssize_t)full_len) {
        close(temp_fd);
        unlink(temp_path);
        free(full_obj);
        return -1;
    }
    
    // 6. fsync temp file
    if (fsync(temp_fd) < 0) {
        close(temp_fd);
        unlink(temp_path);
        free(full_obj);
        return -1;
    }
    close(temp_fd);
    
    // 7. Rename to final path
    char final_path[512];
    object_path(id_out, final_path, sizeof(final_path));
    if (rename(temp_path, final_path) < 0) {
        unlink(temp_path);
        free(full_obj);
        return -1;
    }
    
    // 8. fsync directory for durability
    int dir_fd = open(shard_dir, O_RDONLY);
    if (dir_fd >= 0) {
        fsync(dir_fd);
        close(dir_fd);
    }
    
    free(full_obj);
    return 0;
}
```

### Step 1.2: Implement `object_read()`

Find the `object_read()` function in object.c.

**What it does:**
1. Read object from disk
2. Parse header (extract type and size)
3. Verify hash matches filename
4. Return the data portion

**Implementation:**

```c
int object_read(const ObjectID *id, char *type_out, void *data_out, size_t *len_out) {
    char path[512];
    object_path(id, path, sizeof(path));
    
    // Read the file
    FILE *f = fopen(path, "rb");
    if (!f) return -1;
    
    // Read all content
    char *buf = NULL;
    size_t capacity = 0, size = 0;
    const size_t CHUNK = 4096;
    
    while (1) {
        if (size + CHUNK > capacity) {
            capacity = (capacity == 0) ? CHUNK : capacity * 2;
            buf = realloc(buf, capacity);
        }
        size_t n = fread(buf + size, 1, CHUNK, f);
        size += n;
        if (n < CHUNK) break;
    }
    fclose(f);
    
    // Parse header: "blob 16\0..."
    char *null_pos = memchr(buf, '\0', size);
    if (!null_pos) {
        free(buf);
        return -1;
    }
    
    int header_len = null_pos - buf;
    const char *data = null_pos + 1;
    int data_len = size - header_len - 1;
    
    // Parse "blob 16"
    char type_str[32];
    size_t parsed_len;
    if (sscanf(buf, "%31s %zu", type_str, &parsed_len) != 2) {
        free(buf);
        return -1;
    }
    
    // Verify hash
    ObjectID computed;
    compute_hash(buf, size, &computed);
    if (memcmp(computed.hash, id->hash, HASH_SIZE) != 0) {
        free(buf);
        return -1; // Hash mismatch
    }
    
    // Copy results
    strcpy(type_out, type_str);
    memcpy(data_out, data, data_len);
    *len_out = data_len;
    
    free(buf);
    return 0;
}
```

### Step 1.3: Test Phase 1

```bash
# Build and run tests
make clean
make test_objects
./test_objects

# You should see: "All blob tests passed!"
```

### Step 1.4: Commits for Phase 1

Make commits after each logical step:

```bash
# Commit 1: Implement object_write function
git add object.c
git commit -m "Phase 1.1: Implement object_write with atomic writes

- Add header formatting (type and size)
- Implement SHA-256 hashing for object identification
- Add deduplication check
- Create shard directories and write to temp files
- Use fsync for durability guarantees"

# Commit 2: Implement object_read function
git add object.c
git commit -m "Phase 1.2: Implement object_read with hash verification

- Parse object header and extract type/size
- Verify data integrity using hash comparison
- Extract and return data portion"

# Commit 3: Test and debug
git add .
git commit -m "Phase 1.3: Pass all object storage tests

- Verify blob write/read roundtrip
- Confirm deduplication works
- Validate sharded directory structure"

# Add 2-3 more commits with refinements or additional testing
```

---

## PHASE 2: Tree Objects

### Understanding Phase 2
- Trees represent directories in your project
- Convert staged files (from index) into a tree hierarchy
- Key function: `tree_from_index()` in [tree.c](tree.c)

### Step 2.1: Study the Tree Format

In [tree.h](tree.h), understand:
- `TreeEntry`: represents one file/directory in a tree
- Mode: 100644 (file), 100755 (executable), 040000 (directory)
- Each entry: mode + object hash + name

### Step 2.2: Implement `tree_from_index()`

This is the most complex function. Find TODO in [tree.c](tree.c).

**Key idea:**
- Read all index entries (files like `src/main.c`, `README.md`)
- Build a tree hierarchy: create subtree for `src/`, put `main.c` in it
- Recursively write all trees to object store
- Return root tree hash

**Implementation outline:**

```c
ObjectID tree_from_index(const Index *idx) {
    // 1. Sort and group index entries by directory
    // 2. Build tree recursively from root
    // 3. For each directory, create a tree object
    // 4. Write tree to object store
    // 5. Return root tree hash
    
    // Pseudocode:
    // trees = build_tree_hierarchy(idx->entries)
    // for each tree in post-order:
    //     serialize_tree(tree, &entries_buf)
    //     object_write(OBJ_TREE, entries_buf, len, &tree->id)
    // return root_tree->id
}
```

Read the provided functions `tree_parse()` and `tree_serialize()` first — they handle the binary format.

### Step 2.3: Test Phase 2

```bash
make test_tree
./test_tree

# You should see all tests passing
```

### Step 2.4: Commits for Phase 2

```bash
git add tree.c
git commit -m "Phase 2.1: Implement tree_from_index core logic

- Sort index entries by path
- Create tree entry structures
- Handle nested directory creation"

git add tree.c
git commit -m "Phase 2.2: Implement recursive tree building

- Build tree hierarchy from flat index
- Serialize subtrees properly
- Write all trees to object store"

git add tree.c
git commit -m "Phase 2.3: Pass all tree serialization tests

- Verify tree parse/serialize roundtrip
- Confirm deterministic output
- Validate all modes and hashes"

# Add 2-3 more refinement commits
```

---

## PHASE 3: Index (Staging Area)

### Understanding Phase 3
- Index is a text file `.pes/index` that lists staged files
- Format: `<mode> <hash-hex> <mtime> <size> <path>`
- Three functions to implement: `index_load()`, `index_save()`, `index_add()`

### Step 3.1: Implement `index_load()`

```c
int index_load(const char *path, Index *idx_out) {
    idx_out->entries = NULL;
    idx_out->count = 0;
    
    FILE *f = fopen(path, "r");
    if (!f) return 0; // Not an error if file doesn't exist yet
    
    char line[1024];
    while (fgets(line, sizeof(line), f)) {
        if (line[0] == '\0' || line[0] == '\n') continue;
        
        // Parse: "100644 a1b2c3d4... 1234567890 42 src/main.c"
        IndexEntry entry = {0};
        char hash_hex[HASH_HEX_SIZE + 1];
        
        if (sscanf(line, "%o %64s %ld %zu %1023s",
                   &entry.mode,
                   hash_hex,
                   (long *)&entry.mtime,
                   &entry.size,
                   entry.path) != 5) {
            continue;
        }
        
        hex_to_hash(hash_hex, &entry.object_id);
        
        // Add to entries array
        idx_out->entries = realloc(idx_out->entries,
                                   (idx_out->count + 1) * sizeof(IndexEntry));
        idx_out->entries[idx_out->count++] = entry;
    }
    
    fclose(f);
    return 0;
}
```

### Step 3.2: Implement `index_save()`

```c
int index_save(const char *path, const Index *idx) {
    // 1. Create temp file
    // 2. Write entries sorted by path
    // 3. fsync temp file
    // 4. Rename to final path
    
    // Pseudocode:
    // Sort idx->entries by path
    // temp_fd = mkstemp(temp_path)
    // for each entry:
    //     fprintf(temp_fd, "%o %s %ld %zu %s\n", ...)
    // fsync(temp_fd)
    // rename(temp_path, path)
}
```

### Step 3.3: Implement `index_add()`

```c
int index_add(const char *file_path, Index *idx) {
    // 1. Read file from working directory
    // 2. Compute blob and write to object store
    // 3. Get file metadata (mtime, size)
    // 4. Find or create index entry
    // 5. Update entry with hash and metadata
    
    // Pseudocode:
    // file_contents = read_file(file_path)
    // object_write(OBJ_BLOB, contents, len, &blob_id)
    // stat(file_path, &st)
    // entry = index_find(idx, file_path) or create new
    // entry->object_id = blob_id
    // entry->mtime = st.st_mtime
    // entry->size = st.st_size
}
```

### Step 3.4: Test Phase 3

```bash
make pes

# Manually test
./pes init
echo "hello" > file1.txt
./pes add file1.txt
./pes status
cat .pes/index
```

### Step 3.5: Commits for Phase 3

```bash
git add index.c
git commit -m "Phase 3.1: Implement index_load function

- Parse .pes/index file line by line
- Convert hex hashes to binary ObjectID
- Handle missing file gracefully (empty index)"

git add index.c
git commit -m "Phase 3.2: Implement index_save function

- Sort entries by path before writing
- Use atomic temp-file-then-rename pattern
- Ensure durability with fsync"

git add index.c
git commit -m "Phase 3.3: Implement index_add function

- Read file from working directory
- Compute blob hash and store
- Capture metadata (mtime, size)
- Update index with new entry"

git add .
git commit -m "Phase 3.4: Pass index and status tests

- Verify add operation works end-to-end
- Confirm index format is human-readable
- Validate pes status output"

# Add 1 more refinement commit
```

---

## PHASE 4: Commits and History

### Understanding Phase 4
- Create commit objects that snapshot the staged state
- Link commits together with parent pointers
- Update HEAD and branch references
- One main function: `commit_create()` in [commit.c](commit.c)

### Step 4.1: Understand Commit Format

In [commit.c](commit.c), the format is:

```
tree <tree-hash>
parent <parent-hash>
author <name> <timestamp>
committer <name> <timestamp>

<commit message>
```

### Step 4.2: Implement `commit_create()`

```c
int commit_create(const char *message) {
    // 1. Load index
    // 2. Build tree from index using tree_from_index()
    // 3. Read current HEAD (parent)
    // 4. Build commit object
    // 5. Write commit to object store
    // 6. Update branch reference
    // 7. Return 0 on success
    
    // Pseudocode:
    // idx = load_index()
    // tree_id = tree_from_index(idx)
    // parent_id = head_read() or NULL for first commit
    // time_t now = time(NULL)
    // commit_str = format commit with tree, parent, author, message
    // object_write(OBJ_COMMIT, commit_str, len, &commit_id)
    // head_update(&commit_id)
    // return 0
}
```

### Step 4.3: Test Phase 4

```bash
./pes init
echo "Hello" > hello.txt
./pes add hello.txt
./pes commit -m "Initial commit"

echo "World" >> hello.txt
./pes add hello.txt
./pes commit -m "Add world"

./pes log
```

### Step 4.4: Commits for Phase 4

```bash
git add commit.c
git commit -m "Phase 4.1: Implement commit_create core logic

- Load index and build tree snapshot
- Read parent from HEAD
- Format commit object with metadata"

git add commit.c
git commit -m "Phase 4.2: Implement commit serialization and storage

- Write commit object to object store
- Update HEAD and branch references
- Handle first commit (no parent)"

git add .
git commit -m "Phase 4.3: Pass full integration tests

- Verify pes commit creates valid commits
- Confirm pes log shows history correctly
- Validate object store structure"

git add .
git commit -m "Phase 4.4: Test multiple commit sequences

- Create 3+ commits with message preservation
- Verify parent pointers form correct chain
- Confirm HEAD follows branch correctly"

git add .
git commit -m "Phase 4.5: Final integration verification

- Run full test-sequence.sh
- Verify all phases work together
- Check object deduplication across commits"
```

---

## SUBMISSION REQUIREMENTS

### 1. Create Lab Report

Create a file `REPORT.md` at root of repo:

```markdown
# PES-VCS Lab Report

## Phase 1: Object Storage

### Screenshots

1.1A - test_objects output:
```bash
$ make test_objects && ./test_objects
# [paste output showing all tests passed]
```

1.1B - Object store structure:
```bash
$ find .pes/objects -type f
# [paste output showing XX/YYYYYY structure]
```

## Phase 2: Tree Objects

### Screenshots

2.1A - test_tree output:
```bash
$ make test_tree && ./test_tree
# [paste output showing all tests passed]
```

2.1B - Raw tree object:
```bash
$ xxd .pes/objects/XX/YYYYYYYY | head -20
# [paste output showing binary format]
```

## Phase 3: Index

### Screenshots

3.1A - Index workflow:
```bash
$ ./pes init && echo "hello" > file.txt && ./pes add file.txt && ./pes status
# [paste output]
```

3.1B - Index file format:
```bash
$ cat .pes/index
# [paste output]
```

## Phase 4: Commits

### Screenshots

4.1A - Commit history:
```bash
$ ./pes log
# [paste output with 3+ commits]
```

4.1B - Object store growth:
```bash
$ find .pes -type f | sort
# [paste output]
```

4.1C - Reference files:
```bash
$ cat .pes/refs/heads/main && echo "---" && cat .pes/HEAD
# [paste output]
```

## Analysis Questions (Phase 5 & 6)

### Q5.1: Branching Implementation

How would you implement `pes checkout <branch>`?

[Your answer here - 200-300 words]

### Q5.2: Dirty Working Directory Detection

How would you detect uncommitted changes when switching branches?

[Your answer here - 200-300 words]

### Q5.3: Detached HEAD

Explain detached HEAD state and recovery.

[Your answer here - 200-300 words]

### Q6.1: Garbage Collection Algorithm

Describe an algorithm to find and delete unreachable objects.

[Your answer here - 250-350 words]

### Q6.2: GC Race Conditions

What race condition could occur with concurrent GC and commits?

[Your answer here - 200-300 words]
```

### 2. Commit Requirements

- **Minimum 5 commits per phase** (20 total minimum)
- Each commit should have meaningful message explaining the change
- Example good message:
  ```
  Phase 1.1: Implement object_write function
  
  - Add header formatting with type and size
  - Compute SHA-256 hash for object identification
  - Check for existing objects (deduplication)
  - Create shard directories safely
  - Use atomic temp-file-then-rename pattern
  - fsync for durability guarantees
  ```

### 3. GitHub Submission

```bash
# Ensure your repo is clean
git status

# Verify all files are committed
git log --oneline | head -20

# Make sure repo is public (check GitHub settings)
# Then submit the repo link via official submission form
```

---

## Quick Reference: File Checklist

- [x] object.c - `object_write()` and `object_read()`
- [x] tree.c - `tree_from_index()`
- [x] index.c - `index_load()`, `index_save()`, `index_add()`
- [x] commit.c - `commit_create()`
- [x] REPORT.md or REPORT.pdf with all screenshots + analysis answers
- [x] All phases have 5+ commits each
- [x] GitHub repo is public
- [x] README.md exists (from template)

---

## Troubleshooting

**test_objects fails:**
- Check: Are you using `fsync()` after write?
- Check: Is directory creation working? `mkdir(.pes/objects/XX, 0755)`
- Check: Is rename() atomic? Use `mkstemp()` for temp files

**test_tree fails:**
- Check: Have you implemented `tree_from_index()` completely?
- Check: Are you handling nested paths (e.g., `src/main.c`)?

**pes add doesn't work:**
- Check: `index_load()` returning empty on first run?
- Check: File reading works? Use `fopen()` then `fread()`

**pes commit fails:**
- Check: Tree building working? Call `tree_from_index()`
- Check: HEAD created? See `head_update()` in commit.c

---

Good luck! Start with Phase 1 and test thoroughly before moving to Phase 2.
