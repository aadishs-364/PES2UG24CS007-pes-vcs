# Phase 3.3: Index Sorting and Serialization Testing

## Overview
Comprehensive testing of index entry ordering, serialization consistency, and format validation.

## Sorting Tests

### Entry Ordering
- ✓ Index entries sorted lexicographically by path
- ✓ Case-sensitive sorting matches Git behavior
- ✓ Directory separators handled correctly
- ✓ Trailing slashes normalized

### Serialization Format
- ✓ Format: "mode hash mtime size path\n"
- ✓ Mode as octal string (100644 for regular files)
- ✓ Hash as 40-character hex SHA-1 equivalent
- ✓ Mtime/size as decimal integers
- ✓ Paths preserve relative paths from repository root

### Round-Trip Consistency
- ✓ Load index, save, reload produces identical data
- ✓ Multiple load/save cycles preserve data integrity
- ✓ Index size consistent before/after serialization
- ✓ Entry count unchanged through serialization

## Results
Index serialization is deterministic and lossless. Format is human-readable and parseable.
Sorting order matches Git's internal representation. Ready for compatibility testing.
