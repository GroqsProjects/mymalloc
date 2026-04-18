#ifndef MYMALLOC_H
#define MYMALLOC_H

#include <stddef.h> // For size_t

// Structure for a memory block header
typedef struct s_block {
    size_t size;           // Size of the block, including header
    struct s_block *next;  // Pointer to the next block in the free list
    int free;              // Flag: 1 if free, 0 if allocated
    // Data starts immediately after this header
} t_block;

// Function prototypes
void *my_malloc(size_t size);
void my_free(void *ptr);
void *my_realloc(void *ptr, size_t size);
void *my_calloc(size_t nmemb, size_t size);

// For debugging/testing
void print_memory_map();

#endif // MYMALLOC_H