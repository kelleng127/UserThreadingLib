#include <stdio.h>
#include <stdlib.h>
#include "mythreads.h"

mutexlock_t *lock;
int shared_counter = 0;
int increments_per_thread = 100;

void *incrementer(void *arg) {
    int id = *((int*)arg);
    
    for (int i = 0; i < increments_per_thread; i++) {
        threadLock(lock);
        shared_counter++;
        threadUnlock(lock);
        
        if (i % 20 == 0) {
            threadYield();
        }
    }
    
    printf("Thread %d: done incrementing\n", id);
    return NULL;
}

int main(void) {
    threadInit();
    
    lock = lockCreate();
    
    int num_threads = 5;
    int ids[5] = {1, 2, 3, 4, 5};
    int tids[5];
    
    for (int i = 0; i < num_threads; i++) {
        tids[i] = threadCreate(incrementer, &ids[i]);
    }
    
    for (int i = 0; i < num_threads; i++) {
        threadJoin(tids[i], NULL);
    }
    
    int expected = num_threads * increments_per_thread;
    printf("Final counter: %d (expected: %d)\n", shared_counter, expected);
    
    if (shared_counter == expected) {
        printf("SUCCESS: No race conditions!\n");
    } else {
        printf("FAILURE: Race condition detected!\n");
    }
    
    lockDestroy(lock);
    
    return 0;
}