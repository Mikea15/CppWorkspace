#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>

typedef uint64_t u64;

typedef struct {
    char* buffer;
    u64 capacity;
    u64 used;
    u64 auto_align;
} Arena;

// Helper macro for checking alignment (must be power of 2)
#define IS_POWER_OF_TWO(x) (((x) != 0) && (((x) & ((x) - 1)) == 0))

Arena* ArenaAlloc(u64 cap) {
    Arena* arena = (Arena*)malloc(sizeof(Arena));
    if (!arena) return NULL;

    arena->buffer = (char*)malloc(cap);
    if (!arena->buffer) {
        free(arena);
        return NULL;
    }

    arena->capacity = cap;
    arena->used = 0;
    arena->auto_align = 1;
    return arena;
}

void ArenaRelease(Arena* arena) {
    if (!arena) return;
    free(arena->buffer);
    free(arena);
}

void ArenaSetAutoAlign(Arena* arena, u64 align) {
    if (!arena || !IS_POWER_OF_TWO(align)) return;
    arena->auto_align = align;
}

u64 ArenaPos(Arena* arena) {
    return arena ? arena->used : 0;
}

void* ArenaPushNoZero(Arena* arena, u64 size) {
    if (!arena || arena->used + size > arena->capacity) return NULL;

    char* ptr = arena->buffer + arena->used;
    arena->used += size;
    return ptr;
}

void* ArenaPushAligner(Arena* arena, u64 alignment) {
    if (!arena || !IS_POWER_OF_TWO(alignment)) return NULL;

    // Calculate aligned position
    u64 mask = alignment - 1;
    u64 aligned_pos = (arena->used + mask) & ~mask;

    // Check for overflow
    if (aligned_pos >= arena->capacity) return NULL;

    arena->used = aligned_pos;
    return &arena->buffer + arena->used;
}

void* ArenaPush(Arena* arena, u64 size) {
    void* ptr = ArenaPushNoZero(arena, size);
    if (ptr) memset(ptr, 0, size);
    return ptr;
}

void ArenaPopTo(Arena* arena, u64 pos) {
    if (!arena || pos > arena->used) return;
    arena->used = pos;
}

void ArenaPop(Arena* arena, u64 size) {
    if (!arena || size > arena->used) return;
    arena->used -= size;
}

void ArenaClear(Arena* arena) {
    if (arena) arena->used = 0;
}

// Example usage
#include <stdio.h>

int main() {
    // Create an arena with 1MB capacity
    Arena* arena = ArenaAlloc(1024 * 1024);
    if (!arena) {
        printf("Failed to allocate arena\n");
        return 1;
    }

    // Set default alignment to 8 bytes
    ArenaSetAutoAlign(arena, 8);

    // Allocate some memory
    int* numbers = (int*)ArenaPush(arena, 10 * sizeof(int));
    if (!numbers) {
        printf("Failed to allocate memory\n");
        ArenaRelease(arena);
        return 1;
    }

    // Use the memory
    for (int i = 0; i < 10; ++i) {
        numbers[i] = i * 2;
    }

    // Get current position
    u64 pos = ArenaPos(arena);
    printf("Current position: %llu\n", pos);

    // Cleanup
    ArenaRelease(arena);

    return 0;
}