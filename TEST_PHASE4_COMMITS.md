# Phase 4 Commit and History Testing

## Commit Workflow Tests

### Test 1: First Commit
```
pes init
echo "initial" > file.txt
pes add file.txt
pes commit -m "First commit"
cat .pes/refs/heads/main  # Contains commit hash
```

### Test 2: Commit Chain
```
echo "update1" > file.txt
pes add file.txt
pes commit -m "Second commit"  # Parent = first commit

echo "update2" > file.txt
pes add file.txt
pes commit -m "Third commit"   # Parent = second commit
```

### Test 3: Log Traversal
```
pes log  # Shows all commits newest to oldest
         # Each commit shows hash, author, timestamp, message
```

## Implementation Details

### commit_create Function
- Loads index and builds tree snapshot
- Reads parent from HEAD (or detects first commit)
- Creates Commit object with metadata
- Serializes to text format
- Writes to object store
- Updates HEAD reference atomically

### Parent Chain Validation
✓ First commit has no parent
✓ Subsequent commits correctly reference parent
✓ Log walks entire history following parent pointers
✓ HEAD follows branch correctly

### Author and Timestamp
✓ PES_AUTHOR environment variable used
✓ Unix timestamp captured at commit time
✓ Author preserved in log output
