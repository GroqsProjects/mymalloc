#include "mymalloc.h"
#include <stdio.h>
#include <stdlib.h> // For original malloc/free for comparison
#include <string.h>
#include <time.h>
#include <pthread.h>

#define NUM_ALLOCS 10
#define TEST_SIZE 100
#define LARGE_ALLOC_SIZE 1024 * 1024 // 1MB

// Test function for basic malloc/free
void test_basic_alloc_free() {
    printf("--- Test: Basic Malloc/Free ---\n");
    char *p1 = (char*)my_malloc(10);
    if (p1) {
        strcpy(p1, "hello");
        printf("Allocated p1: %s\n", p1);
    }
    print_memory_map();

    char *p2 = (char*)my_malloc(20);
    if (p2) {
        strcpy(p2, "world wide web");
        printf("Allocated p2: %s\n", p2);
    }
    print_memory_map();

    my_free(p1);
    printf("Freed p1.\n");
    print_memory_map();

    char *p3 = (char*)my_malloc(15); // Should potentially reuse space from p1
    if (p3) {
        strcpy(p3, "reused block");
        printf("Allocated p3: %s\n", p3);
    }
    print_memory_map();

    my_free(p2);
    my_free(p3);
    printf("Freed p2 and p3.\n");
    print_memory_map();
    printf("--- End Basic Test ---\n\n");
}

// Test function for realloc
void test_realloc() {
    printf("--- Test: Realloc ---\n");
    char *r1 = (char*)my_malloc(5);
    if (r1) {
        strcpy(r1, "abc");
        printf("Initial r1: '%s'\n", r1);
    }
    print_memory_map();

    char *r2 = (char*)my_realloc(r1, 10);
    if (r2) {
        strcpy(r2, "abcdefgh");
        printf("Realloc r1 to 10 bytes: '%s'\n", r2);
    }
    print_memory_map();

    char *r3 = (char*)my_realloc(r2, 2); // Shrink
    if (r3) {
        printf("Realloc r2 to 2 bytes (shrink): '%s'\n", r3);
    }
    print_memory_map();

    char *r4 = (char*)my_realloc(NULL, 7); // realloc(NULL, size) -> malloc(size)
    if (r4) {
        strcpy(r4, "realloc");
        printf("Realloc (NULL, 7): '%s'\n", r4);
    }
    print_memory_map();

    my_free(r3);
    my_free(r4);
    printf("Freed r3, r4.\n");
    print_memory_map();
    printf("--- End Realloc Test ---\n\n");
}

// Test function for calloc
void test_calloc() {
    printf("--- Test: Calloc ---\n");
    int *c1 = (int*)my_calloc(5, sizeof(int)); // Allocate 5 ints, zero-initialized
    if (c1) {
        printf("Calloc 5 ints: c1[0]=%d, c1[4]=%d\n", c1[0], c1[4]);
        c1[2] = 123;
        printf("Set c1[2]=%d\n", c1[2]);
    }
    print_memory_map();
    my_free(c1);
    printf("Freed c1.\n");
    print_memory_map();
    printf("--- End Calloc Test ---\n\n");
}

// Test large allocations to check sbrk behavior
void test_large_allocations() {
    printf("--- Test: Large Allocations ---\n");
    void *large_block1 = my_malloc(LARGE_ALLOC_SIZE);
    if (large_block1) {
        printf("Allocated 1MB block 1 at %p\n", large_block1);
        memset(large_block1, 'A', LARGE_ALLOC_SIZE);
    } else {
        printf("Failed to allocate 1MB block 1.\n");
    }
    print_memory_map();

    void *large_block2 = my_malloc(LARGE_ALLOC_SIZE / 2); // 512KB
    if (large_block2) {
        printf("Allocated 0.5MB block 2 at %p\n", large_block2);
        memset(large_block2, 'B', LARGE_ALLOC_SIZE / 2);
    } else {
        printf("Failed to allocate 0.5MB block 2.\n");
    }
    print_memory_map();

    my_free(large_block1);
    printf("Freed 1MB block 1.\n");
    print_memory_map();

    my_free(large_block2);
    printf("Freed 0.5MB block 2.\n");
    print_memory_map();
    printf("--- End Large Allocations Test ---\n\n");
}

// Test fragmentation and coalescing
void test_fragmentation_coalescing() {
    printf("--- Test: Fragmentation and Coalescing ---\n");
    void *ptrs[NUM_ALLOCS];

    // Allocate many small blocks
    for (int i = 0; i < NUM_ALLOCS; ++i) {
        ptrs[i] = my_malloc(i * 4 + 8); // Varying small sizes
        if (ptrs[i]) {
            memset(ptrs[i], 'a' + i, i * 4 + 8);
        }
    }
    printf("Allocated %d small blocks.\n", NUM_ALLOCS);
    print_memory_map();

    // Free alternating blocks to create fragmentation
    for (int i = 0; i < NUM_ALLOCS; i += 2) {
        my_free(ptrs[i]);
    }
    printf("Freed alternating blocks (fragmentation).\n");
    print_memory_map();

    // Free remaining blocks to allow coalescing
    for (int i = 1; i < NUM_ALLOCS; i += 2) {
        my_free(ptrs[i]);
    }
    printf("Freed remaining blocks (coalescing should occur).\n");
    print_memory_map();

    // Allocate a large block - should ideally fit due to coalescing
    void *big_block = my_malloc(NUM_ALLOCS * 20);
    if (big_block) {
        printf("Allocated a large block after coalescing: %p\n", big_block);
        memset(big_block, 'X', NUM_ALLOCS * 20);
    } else {
        printf("Failed to allocate large block after coalescing.\n");
    }
    print_memory_map();
    my_free(big_block);
    printf("Freed big block.\n");
    print_memory_map();
    printf("--- End Fragmentation/Coalescing Test ---\n\n");
}

// Simple test for double free detection (will print to stderr)
void test_double_free() {
    printf("--- Test: Double Free ---\n");
    void *df_ptr = my_malloc(10);
    if (df_ptr) {
        printf("Allocated %p for double free test.\n", df_ptr);
        my_free(df_ptr);
        printf("First free of %p done.\n", df_ptr);
        my_free(df_ptr); // This should trigger the warning
        printf("Second free of %p attempted (should show warning).\n", df_ptr);
    }
    print_memory_map();
    printf("--- End Double Free Test ---\n\n");
}

// Thread function for concurrent allocations
void *thread_alloc_free(void *arg) {
    int id = *(int*)arg;
    printf("Thread %d starting...\n", id);
    void *allocs[5];
    for (int i = 0; i < 5; ++i) {
        size_t s = (size_t)(rand() % 100 + 1);
        allocs[i] = my_malloc(s);
        if (allocs[i]) {
            memset(allocs[i], (char)('A' + id), s);
            printf("Thread %d allocated %zu bytes at %p\n", id, s, allocs[i]);
        }
        usleep(rand() % 1000); // Simulate some work
    }

    for (int i = 0; i < 5; ++i) {
        if (allocs[i]) {
            printf("Thread %d freeing %p\n", id, allocs[i]);
            my_free(allocs[i]);
        }
        usleep(rand() % 500); // Simulate some work
    }
    printf("Thread %d finished.\n", id);
    return NULL;
}

void test_multithreading() {
    printf("--- Test: Multithreading ---\n");
    pthread_t threads[3];
    int thread_ids[] = {0, 1, 2};

    for (int i = 0; i < 3; ++i) {
        pthread_create(&threads[i], NULL, thread_alloc_free, &thread_ids[i]);
    }

    for (int i = 0; i < 3; ++i) {
        pthread_join(threads[i], NULL);
    }
    printf("All threads finished.\n");
    print_memory_map();
    printf("--- End Multithreading Test ---\n\n");
}


int main() {
    srand(time(NULL)); // Seed for random sizes

    test_basic_alloc_free();
    test_realloc();
    test_calloc();
    test_large_allocations();
    test_fragmentation_coalescing();
    test_double_free();
    test_multithreading();

    printf("All tests completed.\n");

    return 0;
}