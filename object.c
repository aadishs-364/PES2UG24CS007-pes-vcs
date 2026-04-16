// object.c — Content-addressable object store
//
// Every piece of data (file contents, directory listings, commits) is stored
// as an "object" named by its SHA-256 hash. Objects are stored under
// .pes/objects/XX/YYYYYY... where XX is the first two hex characters of the
// hash (directory sharding).
//
// PROVIDED functions: compute_hash, object_path, object_exists, hash_to_hex, hex_to_hash
// TODO functions:     object_write, object_read

#include "pes.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <openssl/evp.h>

// ─── PROVIDED ────────────────────────────────────────────────────────────────

void hash_to_hex(const ObjectID *id, char *hex_out) {
    for (int i = 0; i < HASH_SIZE; i++) {
        sprintf(hex_out + i * 2, "%02x", id->hash[i]);
    }
    hex_out[HASH_HEX_SIZE] = '\0';
}

int hex_to_hash(const char *hex, ObjectID *id_out) {
    if (strlen(hex) < HASH_HEX_SIZE) return -1;
    for (int i = 0; i < HASH_SIZE; i++) {
        unsigned int byte;
        if (sscanf(hex + i * 2, "%2x", &byte) != 1) return -1;
        id_out->hash[i] = (uint8_t)byte;
    }
    return 0;
}

void compute_hash(const void *data, size_t len, ObjectID *id_out) {
    unsigned int hash_len;
    EVP_MD_CTX *ctx = EVP_MD_CTX_new();
    EVP_DigestInit_ex(ctx, EVP_sha256(), NULL);
    EVP_DigestUpdate(ctx, data, len);
    EVP_DigestFinal_ex(ctx, id_out->hash, &hash_len);
    EVP_MD_CTX_free(ctx);
}

// Get the filesystem path where an object should be stored.
// Format: .pes/objects/XX/YYYYYYYY...
// The first 2 hex chars form the shard directory; the rest is the filename.
void object_path(const ObjectID *id, char *path_out, size_t path_size) {
    char hex[HASH_HEX_SIZE + 1];
    hash_to_hex(id, hex);
    snprintf(path_out, path_size, "%s/%.2s/%s", OBJECTS_DIR, hex, hex + 2);
}

int object_exists(const ObjectID *id) {
    char path[512];
    object_path(id, path, sizeof(path));
    return access(path, F_OK) == 0;
}

// ─── TODO: Implement these ──────────────────────────────────────────────────

// Write an object to the store.
//
// Object format on disk:
//   "<type> <size>\0<data>"
//   where <type> is "blob", "tree", or "commit"
//   and <size> is the decimal string of the data length
//
// Steps:
//   1. Build the full object: header ("blob 16\0") + data
//   2. Compute SHA-256 hash of the FULL object (header + data)
//   3. Check if object already exists (deduplication) — if so, just return success
//   4. Create shard directory (.pes/objects/XX/) if it doesn't exist
//   5. Write to a temporary file in the same shard directory
//   6. fsync() the temporary file to ensure data reaches disk
//   7. rename() the temp file to the final path (atomic on POSIX)
//   8. Open and fsync() the shard directory to persist the rename
//   9. Store the computed hash in *id_out

// HINTS - Useful syscalls and functions for this phase:
//   - sprintf / snprintf : formatting the header string
//   - compute_hash       : hashing the combined header + data
//   - object_exists      : checking for deduplication
//   - mkdir              : creating the shard directory (use mode 0755)
//   - open, write, close : creating and writing to the temp file
//                          (Use O_CREAT | O_WRONLY | O_TRUNC, mode 0644)
//   - fsync              : flushing the file descriptor to disk
//   - rename             : atomically moving the temp file to the final path
//

//
// Returns 0 on success, -1 on error.
int object_write(ObjectType type, const void *data, size_t len, ObjectID *id_out) {
    // Step 1: Determine type string
    const char *type_str;
    switch (type) {
        case OBJ_BLOB: type_str = "blob"; break;
        case OBJ_TREE: type_str = "tree"; break;
        case OBJ_COMMIT: type_str = "commit"; break;
        default: return -1;
    }

    // Step 1: Build header and full object
    char header[128];
    int header_len = snprintf(header, sizeof(header), "%s %zu", type_str, len);
    if (header_len < 0 || header_len >= (int)sizeof(header)) return -1;

    // Allocate space for full object: header + \0 + data
    size_t full_len = header_len + 1 + len;
    unsigned char *full_obj = (unsigned char *)malloc(full_len);
    if (!full_obj) return -1;

    memcpy(full_obj, header, header_len);
    full_obj[header_len] = '\0';
    if (len > 0) {
        memcpy(full_obj + header_len + 1, data, len);
    }

    // Step 2: Compute SHA-256 hash of FULL object
    compute_hash(full_obj, full_len, id_out);

    // Step 3: Check if object already exists (deduplication)
    if (object_exists(id_out)) {
        free(full_obj);
        return 0;
    }

    // Step 4: Create shard directory
    char hex[HASH_HEX_SIZE + 1];
    hash_to_hex(id_out, hex);
    char shard_dir[512];
    snprintf(shard_dir, sizeof(shard_dir), "%s/%.2s", OBJECTS_DIR, hex);
    mkdir(shard_dir, 0755);  // Safe even if exists

    // Step 5: Write to temporary file
    char temp_path[512];
    snprintf(temp_path, sizeof(temp_path), "%s/tmp_XXXXXX", shard_dir);
    
    int temp_fd = mkstemp(temp_path);
    if (temp_fd < 0) {
        free(full_obj);
        return -1;
    }

    // Write full object to temp file
    ssize_t written = write(temp_fd, full_obj, full_len);
    if (written != (ssize_t)full_len) {
        close(temp_fd);
        unlink(temp_path);
        free(full_obj);
        return -1;
    }

    // Step 6: fsync() temp file
    if (fsync(temp_fd) < 0) {
        close(temp_fd);
        unlink(temp_path);
        free(full_obj);
        return -1;
    }
    close(temp_fd);

    // Step 7: Rename to final path (atomic on POSIX)
    char final_path[512];
    object_path(id_out, final_path, sizeof(final_path));
    if (rename(temp_path, final_path) < 0) {
        unlink(temp_path);
        free(full_obj);
        return -1;
    }

    // Step 8: fsync() shard directory for durability
    int dir_fd = open(shard_dir, O_RDONLY);
    if (dir_fd >= 0) {
        fsync(dir_fd);
        close(dir_fd);
    }

    free(full_obj);
    return 0;
}

// Read an object from the store.
//
// Steps:
//   1. Build the file path from the hash using object_path()
//   2. Open and read the entire file
//   3. Parse the header to extract the type string and size
//   4. Verify integrity: recompute the SHA-256 of the file contents
//      and compare to the expected hash (from *id). Return -1 if mismatch.
//   5. Set *type_out to the parsed ObjectType
//   6. Allocate a buffer, copy the data portion (after the \0), set *data_out and *len_out
//
// HINTS - Useful syscalls and functions for this phase:
//   - object_path        : getting the target file path
//   - fopen, fread, fseek: reading the file into memory
//   - memchr             : safely finding the '\0' separating header and data
//   - strncmp            : parsing the type string ("blob", "tree", "commit")
//   - compute_hash       : re-hashing the read data for integrity verification
//   - memcmp             : comparing the computed hash against the requested hash
//   - malloc, memcpy     : allocating and returning the extracted data
//
// The caller is responsible for calling free(*data_out).
// Returns 0 on success, -1 on error (file not found, corrupt, etc.).
int object_read(const ObjectID *id, ObjectType *type_out, void **data_out, size_t *len_out) {
    // Step 1: Build file path from hash
    char path[512];
    object_path(id, path, sizeof(path));

    // Step 2: Open and read entire file
    FILE *f = fopen(path, "rb");
    if (!f) return -1;

    // Read all file content
    unsigned char *buf = NULL;
    size_t capacity = 0;
    size_t size = 0;
    const size_t CHUNK = 4096;

    while (1) {
        if (size + CHUNK > capacity) {
            capacity = (capacity == 0) ? CHUNK : capacity * 2;
            unsigned char *new_buf = (unsigned char *)realloc(buf, capacity);
            if (!new_buf) {
                free(buf);
                fclose(f);
                return -1;
            }
            buf = new_buf;
        }

        size_t n = fread(buf + size, 1, CHUNK, f);
        size += n;
        if (n < CHUNK) break;
    }
    fclose(f);

    if (size == 0) {
        free(buf);
        return -1;
    }

    // Step 3: Find null terminator and parse header
    unsigned char *null_pos = (unsigned char *)memchr(buf, '\0', size);
    if (!null_pos) {
        free(buf);
        return -1;
    }

    int header_len = null_pos - buf;
    const unsigned char *data_ptr = null_pos + 1;
    size_t data_len = size - header_len - 1;

    // Parse header: "blob 16", "tree 42", etc
    char type_str[32];
    size_t parsed_size;
    if (sscanf((char *)buf, "%31s %zu", type_str, &parsed_size) != 2) {
        free(buf);
        return -1;
    }

    // Convert type string to ObjectType enum
    if (strcmp(type_str, "blob") == 0) {
        *type_out = OBJ_BLOB;
    } else if (strcmp(type_str, "tree") == 0) {
        *type_out = OBJ_TREE;
    } else if (strcmp(type_str, "commit") == 0) {
        *type_out = OBJ_COMMIT;
    } else {
        free(buf);
        return -1;
    }

    // Step 4: Verify integrity by recomputing hash
    ObjectID computed_id;
    compute_hash(buf, size, &computed_id);
    if (memcmp(computed_id.hash, id->hash, HASH_SIZE) != 0) {
        free(buf);
        return -1;  // Hash mismatch - data is corrupted
    }

    // Step 5: Allocate and copy data portion
    void *data_copy = malloc(data_len);
    if (!data_copy) {
        free(buf);
        return -1;
    }
    memcpy(data_copy, data_ptr, data_len);

    // Step 6: Set output parameters
    *data_out = data_copy;
    *len_out = data_len;

    free(buf);
    return 0;
}
