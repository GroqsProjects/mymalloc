#include "mymalloc.h"
#include <unistd.h>     // For sbrk
#include <string.h>     // For memset, memcpy
#include <stdio.h>      // For printf (debugging)
#include <pthread.h>    // For mutex (thread safety)

// Define the smallest allocation unit we care about (for alignment and minimum block size)
#define ALIGNMENT 8
#define ALIGN(size) (((size) + (ALIGNMENT-1)) & ~(ALIGNMENT-1))

// Minimum block size for a free block to be useful (header size)
#define MIN_BLOCK_SIZE (sizeof(t_block))

// Global pointer to the head of our free list
static t_block *head = NULL;

// Mutex for thread safety
static pthread_mutex_t malloc_mutex = PTHREAD_MUTEX_INITIALIZER;

// Helper function to find a suitable block in the free list
static t_block *find_block(size_t size) {
    t_block *current = head;
    t_block *best_fit = NULL; // For best-fit strategy

    // For simplicity, let's stick to first-fit for now.
    // To implement best-fit, we'd iterate through all free blocks
    // and find the smallest one that fits, then return it.
    while (current) {
        if (current->free && current->size >= size) {
            // Found a first-fit block
            return current;
        }
        current = current->next;
    }
    return NULL; // No suitable block found
}

// Helper function to extend the heap
static t_block *extend_heap(size_t size) {
    t_block *block;
    void *request = sbrk(0); // Get current break point

    if (sbrk(size + sizeof(t_block)) == (void*) -1) { // Request more memory
        return NULL; // sbrk failed
    }

    block = (t_block*) request;
    block->size = size + sizeof(t_block); // Total block size including header
    block->free = 0; // Mark as allocated
    block->next = NULL;

    // Add new block to the end of the free list if head exists,
    // otherwise, it's the new head.
    if (head == NULL) {
        head = block;
    } else {
        t_block *current = head;
        while (current->next != NULL) {
            current = current->next;
        }
        current->next = block;
    }
    return block;
}

// Helper function to split a block
static void split_block(t_block *block, size_t size) {
    // If the remaining size is large enough for another block (header + ALIGNMENT)
    if ((block->size - size) >= (MIN_BLOCK_SIZE + ALIGNMENT)) {
        t_block *new_block = (t_block*)((char*)block + size);
        new_block->size = block->size - size;
        new_block->free = 1; // The split part is free
        new_block->next = block->next; // Link it to the next block in the original list

        block->size = size; // Original block's new size
        block->next = new_block; // Original block now points to the new split block
    }
}

void *my_malloc(size_t size) {
    if (size == 0) {
        return NULL;
    }

    pthread_mutex_lock(&malloc_mutex);

    // Align the requested size
    size_t aligned_size = ALIGN(size);

    t_block *block;

    if (head == NULL) {
        // First allocation, extend the heap
        block = extend_heap(aligned_size);
        if (block == NULL) {
            pthread_mutex_unlock(&malloc_mutex);
            return NULL;
        }
    } else {
        block = find_block(aligned_size + sizeof(t_block)); // Search for total required size
        if (block) {
            // Found a block, mark it as used and potentially split it
            split_block(block, aligned_size + sizeof(t_block));
            block->free = 0; // Mark as allocated
        } else {
            // No suitable block found, extend the heap
            block = extend_heap(aligned_size);
            if (block == NULL) {
                pthread_mutex_unlock(&malloc_mutex);
                return NULL;
            }
        }
    }

    pthread_mutex_unlock(&malloc_mutex);
    return (void*)(block + 1); // Return pointer to the data area
}

void my_free(void *ptr) {
    if (ptr == NULL) {
        return;
    }

    pthread_mutex_lock(&malloc_mutex);

    t_block *block = (t_block*)ptr - 1; // Get block header from data pointer

    // Basic validation: check if the block is within our managed heap
    // This is a crude check; a more robust one would involve iterating
    // through all known blocks or having a red-zone/magic number.
    if (block->free == 1) {
        fprintf(stderr, "Double free detected for %p\n", ptr);
        pthread_mutex_unlock(&malloc_mutex);
        return;
    }

    block->free = 1; // Mark block as free

    // Coalesce (merge) free blocks
    t_block *current = head;
    while (current) {
        if (current->free && current->next && current->next->free) {
            // Merge current and next block
            current->size += current->next->size;
            current->next = current->next->next;
            // Restart search from head after merge, as new merges might be possible
            current = head; 
            continue; 
        }
        current = current->next;
    }

    pthread_mutex_unlock(&malloc_mutex);
}

void *my_realloc(void *ptr, size_t size) {
    if (ptr == NULL) {
        return my_malloc(size); // If ptr is NULL, realloc behaves like malloc
    }
    if (size == 0) {
        my_free(ptr); // If size is 0, realloc behaves like free
        return NULL;
    }

    pthread_mutex_lock(&malloc_mutex);

    t_block *block = (t_block*)ptr - 1; // Get block header
    size_t old_size = block->size - sizeof(t_block);
    size_t aligned_new_size = ALIGN(size);

    if (aligned_new_size <= old_size) {
        // New size is smaller or equal to current block's data size.
        // We can potentially shrink the block or just return the same pointer.
        // For simplicity, just return the same pointer for now.
        // A more advanced implementation might split the block.
        pthread_mutex_unlock(&malloc_mutex);
        return ptr;
    } else {
        // New size is larger. Need to find a new block and copy data.
        void *new_ptr = my_malloc(size); // Allocate a new block
        if (new_ptr == NULL) {
            pthread_mutex_unlock(&malloc_mutex);
            return NULL;
        }
        // Copy the old data to the new block
        memcpy(new_ptr, ptr, old_size);
        my_free(ptr); // Free the old block
        pthread_mutex_unlock(&malloc_mutex);
        return new_ptr;
    }
}

void *my_calloc(size_t nmemb, size_t size) {
    if (nmemb == 0 || size == 0) {
        return NULL;
    }

    // Check for overflow before multiplying
    if (nmemb > SIZE_MAX / size) {
        return NULL; // size_t overflow
    }

    size_t total_size = nmemb * size;
    void *ptr = my_malloc(total_size);
    if (ptr) {
        memset(ptr, 0, total_size); // Initialize to zero
    }
    return ptr;
}


// Debugging function to print memory map
void print_memory_map() {
    pthread_mutex_lock(&malloc_mutex);
    t_block *current = head;
    fprintf(stderr, "\n--- MyMalloc Memory Map ---\n");
    if (!current) {
        fprintf(stderr, "Heap is empty.\n");
    }
    while (current) {
        fprintf(stderr, "Block Address: %p, Data Address: %p, Size: %zu (data %zu), Free: %d, Next: %p\n",
                (void*)current, (void*)(current + 1), current->size, current->size - sizeof(t_block), current->free, (void*)current->next);
        current = current->next;
    }
    fprintf(stderr, "--- End Memory Map ---\n");
    pthread_mutex_unlock(&malloc_mutex);
}