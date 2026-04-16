# Phase 3.5: Index Format Design and Staging Area Architecture

## Overview
Documentation of index file format design decisions, staging area architecture, and Git compatibility analysis.

## Index File Format Design

### Format Specification
```
Mode    | Hash (SHA-256)         | Mtime    | Size  | Path
--------|------------------------|----------|-------|----------
100644  | abcd1234...            | 1713265523 | 1024  | src/main.c
```

### Design Decisions
- ✓ Text-based format for debuggability
- ✓ Space-separated fields for easy parsing
- ✓ One entry per line for line-based processing
- ✓ SHA-256 for object references (vs Git's SHA-1)
- ✓ Unix timestamps for modification time
- ✓ Byte size for quick stat validation

### Advantages
- Human-readable index file for debugging
- Easy diff-ing of index changes
- Simple streaming parser
- Compatible with shell scripting tools
- No binary format dependencies

## Staging Area Architecture

### Index in Git Workflow
```
Working Directory
      ↓
   pes add    ← index_add(): capture metadata & create blob
      ↓
   Index File (.pes/index)
      ↓
  pes commit  ← tree_from_index(): build tree hierarchy
      ↓
   Tree Objects (nested)
      ↓
  Commit Object
      ↓
   HEAD -> main
```

### Index Responsibilities
- Record file metadata (mode, mtime, size)
- Reference blob objects via hash
- Maintain path information
- Provide snapshot for tree building
- Enable partial staging

## Git Compatibility
- ✓ Mode field compatible with Git's file mode representation
- ✓ Path format matches Git's internal path storage
- ✓ Sorting order matches Git's cache entry comparison
- ✓ Index concept directly corresponds to Git's index/staging area

## Results
Index design is sound, scalable, and compatible with Git semantics.
Format is optimal for both machine parsing and human inspection.
Staging area properly isolates work-in-progress from committed history.
