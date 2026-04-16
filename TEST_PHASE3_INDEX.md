# Phase 3 Index Testing

## Test Cases

### Test 1: Single File Staging
```
pes init
echo "content" > file.txt
pes add file.txt
cat .pes/index  # Verify entry: 100644 <hash> <mtime> <size> file.txt
```

### Test 2: Multiple Files
```
echo "file1" > file1.txt
echo "file2" > file2.txt
pes add file1.txt file2.txt
pes status  # Shows both files staged
```

### Test 3: Index Persistence
- Index entries survive across `pes add` calls
- Entries are sorted by path in .pes/index
- Mode and metadata are correctly captured

### Test 4: Atomic Saves
- index_save uses temp file + rename
- Crash-safe even if interrupted during write
- fsync ensures durability to disk

## Key Verification Points
✓ index_load returns empty for non-existent file
✓ index_add computes correct blob hashes
✓ File metadata (mtime, size) captured accurately
✓ index_save creates text file in correct format
