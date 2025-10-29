#include <stdio.h>
#include <assert.h>
#include <stdbool.h>
#include "memory_allocator.h"  // Include your memory allocator header file

bool test_buddy_malloc_and_free() {
    printf("Starting buddy_malloc and buddy_free tests...\n");
    
    printf("Initializing allocator...\n");
    init_allocator();
    printf("Allocator initialized.\n");

    // Test 1: Allocate and free a small block
    printf("Test 1: Allocating 100 bytes...\n");
    void* ptr1 = buddy_malloc(100);
    if (ptr1 == NULL) {
        printf("Error: buddy_malloc(100) returned NULL\n");
        return false;
    }
    printf("Allocation successful. Address: %p\n", ptr1);
    
    printf("Freeing allocated memory...\n");
    buddy_free(ptr1);
    printf("Memory freed.\n");

    printf("Test 1 passed\n");

    // Test 2: Allocate multiple blocks
    printf("Test 2: Allocating multiple blocks...\n");
    void* ptr2 = buddy_malloc(200);
    void* ptr3 = buddy_malloc(300);
    void* ptr4 = buddy_malloc(400);
    if (ptr2 == NULL || ptr3 == NULL || ptr4 == NULL) {
        printf("Error: Failed to allocate one or more blocks in Test 2\n");
        printf("ptr2: %p, ptr3: %p, ptr4: %p\n", ptr2, ptr3, ptr4);
        return false;
    }
    if (ptr2 == ptr3 || ptr3 == ptr4 || ptr2 == ptr4) {
        printf("Error: Allocated blocks overlap in Test 2\n");
        printf("ptr2: %p, ptr3: %p, ptr4: %p\n", ptr2, ptr3, ptr4);
        return false;
    }
    printf("Test 2 passed\n");

    // Free in reverse order
    buddy_free(ptr4);
    buddy_free(ptr3);
    buddy_free(ptr2);
    printf("Test 2 cleanup passed\n");

    // Test 3: Allocate a large block
    void* ptr5 = buddy_malloc(1000000);  // 1 MB
    assert(ptr5 != NULL);
    buddy_free(ptr5);
    printf("Test 3 passed\n");

    // Test 4: Try to allocate more than available memory
    printf("Test 4: Attempting to allocate more than available memory...\n");
    size_t actual_pool_size = get_actual_memory_pool_size();
    void* ptr6 = buddy_malloc(actual_pool_size + 1);
    if (ptr6 == NULL) {
        printf("Test 4 passed: Allocation correctly failed\n");
    } else {
        printf("Test 4 failed: Allocation succeeded when it should have failed\n");
        buddy_free(ptr6);
        return false;
    }

    printf("buddy_malloc and buddy_free tests passed!\n");
    return true;
}

bool test_stack_alloc() {
    init_allocator();
    printf("Starting stack_alloc tests...\n");

    // Test 1: Allocate multiple stack blocks
    void* stack_ptr1 = stack_alloc(100);
    void* stack_ptr2 = stack_alloc(200);
    void* stack_ptr3 = stack_alloc(300);
    assert(stack_ptr1 != NULL && stack_ptr2 != NULL && stack_ptr3 != NULL);
    assert(stack_ptr1 > stack_ptr2 && stack_ptr2 > stack_ptr3);
    printf("Test 1 passed\n");

    // Test 2: Free all stack allocations
    stack_free_all();
    printf("Test 2 passed\n");

    // Test 3: Allocate again after freeing
    void* stack_ptr4 = stack_alloc(400);
    assert(stack_ptr4 != NULL);
    printf("stack_ptr1: %p, stack_ptr4: %p\n", stack_ptr1, stack_ptr4);
    assert(stack_ptr4 < stack_ptr1);  // Should be at the top of the stack (lower address)
    printf("Test 3 passed\n");

    // Test 4: Try to allocate more than available stack memory
    printf("Test 4: Attempting to allocate more than available stack memory...\n");
    size_t actual_stack_size = get_actual_stack_size();
    void* stack_ptr5 = stack_alloc(actual_stack_size + 1);
    if (stack_ptr5 == NULL) {
        printf("Test 4 passed: Stack allocation correctly failed\n");
    } else {
        printf("Test 4 failed: Stack allocation succeeded when it should have failed\n");
        return false;
    }

    printf("stack_alloc tests passed!\n");
    return true;
}

void test_large_allocation() {
    printf("Testing large allocation...\n");
    size_t large_size = 1024 * 1024 * 1024;  // 1 GB
    void* ptr = buddy_malloc(large_size);
    if (ptr != NULL) {
        printf("Successfully allocated %zu bytes\n", large_size);
        buddy_free(ptr);
        printf("Successfully freed large allocation\n");
    } else {
        printf("Failed to allocate %zu bytes\n", large_size);
    }
}

bool test_fragmentation() {
    printf("Starting fragmentation test...\n");
    init_allocator();

    // Allocate several small blocks
    void* ptrs[10];
    for (int i = 0; i < 10; i++) {
        ptrs[i] = buddy_malloc(100);
        if (ptrs[i] == NULL) {
            printf("Error: Failed to allocate small block %d\n", i);
            return false;
        }
    }

    // Free every other block to create potential fragmentation
    for (int i = 0; i < 10; i += 2) {
        buddy_free(ptrs[i]);
    }

    // Try to allocate a large block (1/4 of the pool size)
    size_t large_size = get_actual_memory_pool_size() / 4;
    void* large_ptr = buddy_malloc(large_size);

    if (large_ptr == NULL) {
        printf("Fragmentation test failed: Unable to allocate large block of size %zu after freeing small blocks\n", large_size);
        // Clean up remaining allocations
        for (int i = 1; i < 10; i += 2) {
            buddy_free(ptrs[i]);
        }
        return false;
    }

    printf("Successfully allocated large block of size %zu after potential fragmentation\n", large_size);

    // Clean up
    buddy_free(large_ptr);
    for (int i = 1; i < 10; i += 2) {
        buddy_free(ptrs[i]);
    }

    printf("Fragmentation test passed\n");
    return true;
}

int main() {
    // Force stdout to be line-buffered
    setvbuf(stdout, NULL, _IOLBF, 0);
    
    printf("Memory allocator test starting...\n");
    fflush(stdout);  // Force flush the output
    
    printf("Running buddy malloc and free tests...\n");
    fflush(stdout);
    bool buddy_test_passed = test_buddy_malloc_and_free();
    printf("Buddy test complete. Result: %s\n", buddy_test_passed ? "PASSED" : "FAILED");
    
    printf("Running stack allocation tests...\n");
    fflush(stdout);
    bool stack_test_passed = test_stack_alloc();
    printf("Stack test complete. Result: %s\n", stack_test_passed ? "PASSED" : "FAILED");
    
    printf("Running fragmentation tests...\n");
    fflush(stdout);
    bool fragmentation_test_passed = test_fragmentation();
    printf("Fragmentation test complete. Result: %s\n", fragmentation_test_passed ? "PASSED" : "FAILED");
    
    printf("Running large allocation test...\n");
    fflush(stdout);
    test_large_allocation();
    
    game_allocator_shutdown();
    
    if (buddy_test_passed && stack_test_passed && fragmentation_test_passed) {
        printf("All tests passed successfully.\n");
        return 0;
    } else {
        printf("Some tests failed.\n");
        return 1;
    }
}
