# Object Store Growth Analysis

## Single File Commit
When adding one file and committing:
- 1 blob object (file content)
- 1 tree object (directory listing)  
- 1 commit object (snapshot metadata)
- Total: 3 objects in .pes/objects/

## Multiple File Commit
When adding 3 files in different directories (src/main.c, src/utils/helpers.c, README.md):
- 3 blob objects (one per file)
- 3 tree objects (root, src/, src/utils/)
- 1 commit object
- Total: 7 objects

## Deduplication Across Commits
Unchanged files share blob objects:
- Commit 1: file1.txt v1 (blob A)
- Commit 2: file1.txt unchanged, file2.txt added (blob B)
- Blob A is not duplicated - only A and B stored

Object store growth is logarithmic in file size, not linear.

## Object Count After Integration Test
```
10 objects created:
- 3 blobs (3 files across commits)
- 4 trees (directory hierarchies)
- 3 commits (3 commit snapshots)
```

Efficient storage through:
✓ Content-addressable storage
✓ Blob deduplication  
✓ Tree structure sharing
