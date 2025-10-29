#include "memory_allocator.h"
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <pthread.h>
#include <assert.h>
#include <stdio.h>
#include <errno.h>

// Add this line near the top of the file, after the includes
size_t get_available_memory(void);

#define MEMORY_POOL_SIZE (1024 * 1024 * 64)  // 64 MB pool size
#define MIN_BLOCK_SIZE 16
#define MAX_BLOCK_SIZE (1024 * 1024 * 8)  // 8 MB
#define ALIGNMENT 8
#define STACK_SIZE (1024 * 1024)  // 1 MB stack

typedef struct FreeBlock {
    size_t size;
    struct FreeBlock* next;
} FreeBlock;

typedef struct {
    void* memory;
    size_t pool_size;
    FreeBlock* free_lists[64];  // Array to store free blocks   
    void* stack_top;
    void* stack_end;
    pthread_mutex_t mutex;
} MemoryAllocator;

static MemoryAllocator allocator;

// memory blocks are aligned to 8 bytes (important for performance)
// function is used to round up a size to the nearest multiple of AL
static inline size_t align_size(size_t size) {
    return (size + ALIGNMENT - 1) & ~(ALIGNMENT - 1);
}

// function is used to get the index of the free block in the free list 
// based on the size of the block       
static inline int get_buddy_index(size_t size) {
    int index = 0;
    size_t aligned_size = align_size(size);
    while ((1ULL << index) < aligned_size) {
        index++;
    }
    return index;
}

void init_allocator() {

    size_t available_mem = get_available_memory();

    // Use basis points (1/100th of a percent) for precise integer arithmetic
    int basis_points;
    if (available_mem < 4ULL * 1024 * 1024 * 1024) {        // < 4GB
        basis_points = 2500;  // 25%
    } else if (available_mem < 8ULL * 1024 * 1024 * 1024) { // < 8GB
        basis_points = 4000;  // 40%
    } else if (available_mem < 16ULL * 1024 * 1024 * 1024) { // < 16GB
        basis_points = 5000;  // 50%
    } else {
        basis_points = 6000;  // 60%
    }

    // Fix: Calculate pool size using basis points correctly
    size_t pool_size = (available_mem * (size_t)basis_points) / 10000;

    //size_t pool_size = (available_mem/4);
    //size_t pool_size = MEMORY_POOL_SIZE;  // Use fixed pool size for testing

    // ... rest of initialization ...
    printf("System memory: %zu MB\n", available_mem / (1024 * 1024));
    printf("Using %d.%02d%%\n", basis_points / 100, basis_points % 100);
    printf("Pool size: %zu MB\n", pool_size / (1024 * 1024));
    
    allocator.memory = malloc(pool_size);
    if (allocator.memory == NULL) {
        fprintf(stderr, "Failed to allocate memory pool\n");
        exit(1);
    }
    printf("Memory pool allocated at address: %p\n", allocator.memory);

    allocator.pool_size = pool_size;
    memset(allocator.free_lists, 0, sizeof(allocator.free_lists));
    
    // Initialize the largest free block
    FreeBlock* initial_block = (FreeBlock*)allocator.memory;
    initial_block->size = pool_size;
    initial_block->next = NULL;
    
    int index = get_buddy_index(pool_size);
    allocator.free_lists[index] = initial_block;  // Changed from index-1 to index
    
    printf("Initial free block: size = %zu, index = %d, address = %p\n", initial_block->size, index, (void*)initial_block);
    
    // Initialize stack allocator
    allocator.stack_top = (char*)allocator.memory + pool_size;
    
    pthread_mutex_init(&allocator.mutex, NULL);
    printf("Allocator initialization complete. Stack top set to %p\n", allocator.stack_top);
}

void* buddy_malloc(size_t size) {
    printf("buddy_malloc called with size: %zu\n", size);
    
    // First check: Validate the requested size
    if (size == 0 || size > allocator.pool_size) {
        printf("Invalid size request: %zu (pool size: %zu)\n", size, allocator.pool_size);
        return NULL;
    }
    
    size_t aligned_size = align_size(size + sizeof(size_t));
    
    // Second check: Validate the aligned size
    if (aligned_size > allocator.pool_size) {
        printf("Aligned size %zu exceeds pool size %zu\n", aligned_size, allocator.pool_size);
        return NULL;
    }
    
    int index = get_buddy_index(aligned_size);
    
    // Third check: Validate the buddy index
    if (index >= 64) {
        printf("Required buddy index %d exceeds maximum (63)\n", index);
        return NULL;
    }
    
    printf("Aligned size: %zu\n", aligned_size);
    printf("Buddy index: %d\n", index);
    
    pthread_mutex_lock(&allocator.mutex);
    
    // Find the smallest free block that fits the requested size
    int i;
    for (i = index; i < 64; i++) {
        if (allocator.free_lists[i] != NULL) {
            break;
        }
    }
    
    if (i == 64) {
        printf("No free blocks available\n");
        pthread_mutex_unlock(&allocator.mutex);
        return NULL;
    }
    
    // Split the block if necessary
    FreeBlock* block = allocator.free_lists[i];
    allocator.free_lists[i] = block->next;
    
    // Split blocks until we get the size we need
    while (i > index) {
        i--;
        size_t split_size = 1ULL << i;
        FreeBlock* buddy = (FreeBlock*)((char*)block + split_size);
        buddy->size = split_size;
        buddy->next = allocator.free_lists[i];
        allocator.free_lists[i] = buddy;
        block->size = split_size;  // Update the size of the current block
        printf("Split block. New size: %zu, Index: %d\n", split_size, i);
    }
    
    // Store the actual size in the block header
    *(size_t*)block = aligned_size;
    
    pthread_mutex_unlock(&allocator.mutex);
    
    void* result = (char*)block + sizeof(size_t);
    printf("Allocation successful. Returning address: %p\n", result);
    return result;
}

void buddy_free(void* ptr) {
    if (!ptr) return;
    
    printf("buddy_free called with address: %p\n", ptr);
    
    FreeBlock* block = (FreeBlock*)((char*)ptr - sizeof(size_t));
    size_t size = block->size;
    int index = get_buddy_index(size);
    
    printf("Freeing block of size %zu at index %d\n", size, index);
    
    pthread_mutex_lock(&allocator.mutex);
    
    // Try to merge with buddies
    uintptr_t block_addr = (uintptr_t)block;
    while (index < 26) {  // 26 is the index for the full 64MB pool
        uintptr_t buddy_addr = block_addr ^ (1ULL << index);
        
        // Check if buddy is within the allocator's memory range
        if (buddy_addr < (uintptr_t)allocator.memory || 
            buddy_addr >= (uintptr_t)allocator.memory + allocator.pool_size) {
            break;
        }
        
        FreeBlock* buddy = (FreeBlock*)buddy_addr;
        
        // Check if buddy is free and of the same size
        FreeBlock** prev = &allocator.free_lists[index];
        FreeBlock* curr = *prev;
        bool found_buddy = false;
        while (curr != NULL) {
            if (curr == buddy) {
                // Remove buddy from free list
                *prev = curr->next;
                found_buddy = true;
                break;
            }
            prev = &curr->next;
            curr = curr->next;
        }
        
        if (!found_buddy) {
            break;  // Buddy not free, can't merge further
        }
        
        // Merge blocks
        if (buddy_addr < block_addr) {
            block = buddy;
        }
        block_addr = (uintptr_t)block;
        size *= 2;
        index++;
        
        printf("Merged blocks. New size: %zu, New index: %d\n", size, index);
    }
    
    // Add merged block to free list
    block->size = size;
    block->next = allocator.free_lists[index];
    allocator.free_lists[index] = block;
    
    printf("Block freed and added to free list at index %d\n", index);
    
    pthread_mutex_unlock(&allocator.mutex);
}

void* stack_alloc(size_t size) {
    if (size > STACK_SIZE) {
        return NULL;
    }
    size_t aligned_size = align_size(size);
    
    pthread_mutex_lock(&allocator.mutex);
    
    if ((char*)allocator.stack_top - aligned_size < (char*)allocator.memory) {
        printf("Stack allocation failed: requested size %zu exceeds available space\n", size);
        pthread_mutex_unlock(&allocator.mutex);
        return NULL;  // Stack overflow
    }
    
    allocator.stack_top = (char*)allocator.stack_top - aligned_size;
    void* result = allocator.stack_top;
    
    pthread_mutex_unlock(&allocator.mutex);
    
    printf("Stack allocated %zu bytes at address %p. New stack top: %p\n", size, result, allocator.stack_top);
    return result;
}

void stack_free_all() {
    pthread_mutex_lock(&allocator.mutex);
    allocator.stack_top = (char*)allocator.memory + allocator.pool_size;
    pthread_mutex_unlock(&allocator.mutex);
    printf("Stack freed, reset to address %p\n", allocator.stack_top);
}

void* game_malloc(size_t size) {
    if (size > MAX_BLOCK_SIZE) {
        void* ptr = malloc(size);
        printf("Warning: Using system malloc for large allocation of size %zu at %p\n", size, ptr);
        return ptr;  // Fall back to system malloc for very large allocations (over 8 MB)
    }
    return buddy_malloc(size);
}

//frees memory...if pointer is outside custom range use system free, 
//if it's within custom free use buddy_free
void game_free(void* ptr) {
    if ((uintptr_t)ptr < (uintptr_t)allocator.memory || 
        (uintptr_t)ptr >= (uintptr_t)allocator.memory + allocator.pool_size) {
        free(ptr);  // Not from our pool, use system free
    } else {
        buddy_free(ptr);
    }
}

void game_allocator_shutdown() {
    pthread_mutex_destroy(&allocator.mutex);
    free(allocator.memory);
    memset(&allocator, 0, sizeof(allocator));
}

#include <stdint.h>

#ifdef _WIN32
#include <windows.h>
#else
#include <unistd.h>
#endif

size_t get_available_memory() {
    #ifdef _WIN32
        MEMORYSTATUSEX status;
        status.dwLength = sizeof(status);
        GlobalMemoryStatusEx(&status);
        return (size_t)status.ullAvailPhys;
    #else
        long pages = sysconf(_SC_PHYS_PAGES);
        long page_size = sysconf(_SC_PAGE_SIZE);
        return (size_t)pages * (size_t)page_size;
    #endif
}

size_t get_actual_memory_pool_size(void) {
    return allocator.pool_size;
}

size_t get_actual_stack_size(void) {
    return STACK_SIZE;  // Assuming STACK_SIZE is defined or calculated somewhere
}



