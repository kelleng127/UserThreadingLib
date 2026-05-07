#include <stdio.h>
#include <stdlib.h>
#include "mythreads.h"

mutexlock_t *lock;
condvar_t *cv;
int resource_available = 0;
int waiters_woken = 0;

void *waiter(void *arg) {
    int id = *((int*)arg);
    
    threadLock(lock);
    printf("Waiter %d: waiting for resource\n", id);
    
    while (resource_available == 0) {
        threadWait(lock, cv);
    }
    
    printf("Waiter %d: got resource!\n", id);
    resource_available = 0;
    waiters_woken++;
    
    threadUnlock(lock);
    return NULL;
}

void *signaler(void *arg) {
    threadYield(); // Let waiters start waiting
    
    for (int i = 0; i < 3; i++) {
        threadLock(lock);
        resource_available = 1;
        printf("Signaler: signaling (signal #%d)\n", i+1);
        threadSignal(lock, cv);
        threadUnlock(lock);
        threadYield(); // Give waiter a chance to run
        threadYield();
    }
    return NULL;
}

int main(void) {
    threadInit();
    
    lock = lockCreate();
    cv = condvarCreate();
    
    int ids[3] = {1, 2, 3};
    int tids[4];
    
    // Create 3 waiters
    for (int i = 0; i < 3; i++) {
        tids[i] = threadCreate(waiter, &ids[i]);
    }
    
    // Create signaler
    tids[3] = threadCreate(signaler, NULL);
    
    // Join all
    for (int i = 0; i < 4; i++) {
        threadJoin(tids[i], NULL);
    }
    
    printf("Total waiters woken: %d (should be 3)\n", waiters_woken);
    
    condvarDestroy(cv);
    lockDestroy(lock);
    
    return 0;
}