#ifndef MEMORY_ALLOCATOR_H
#define MEMORY_ALLOCATOR_H

#include <stddef.h>
#include <stdlib.h> 
#include <stdbool.h>


extern size_t ACTUAL_MEMORY_POOL_SIZE;
extern size_t ACTUAL_STACK_SIZE;

#define MAX_ORDER 26  // For 64MB pool size (2^26 = 67108864)

void init_allocator(void);
void* buddy_malloc(size_t size);  // Keep buddy_malloc
void buddy_free(void* ptr);       // Keep buddy_free
void* stack_alloc(size_t size);   // Add stack_alloc back
void stack_free_all();
void game_allocator_shutdown();

// Add these if you want to expose them as part of the public interface
void* game_malloc(size_t size);
void game_free(void* ptr);

size_t get_actual_memory_pool_size(void);
size_t get_actual_stack_size(void);

#endif // MEMORY_ALLOCATOR_H
