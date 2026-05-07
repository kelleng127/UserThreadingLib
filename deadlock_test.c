#include <stdio.h>
#include <stdlib.h>
#include "mythreads.h"

mutexlock_t *lock;

void *deadlocker(void *arg) {
    printf("Thread: acquiring lock first time\n");
    threadLock(lock);
    printf("Thread: got lock\n");
    
    printf("Thread: trying to acquire lock again (will deadlock)\n");
    threadLock(lock); // DEADLOCK!
    
    printf("Thread: this should never print\n");
    threadUnlock(lock);
    threadUnlock(lock);
    
    return NULL;
}

int main(void) {
    threadInit();
    
    lock = lockCreate();
    
    int tid = threadCreate(deadlocker, NULL);
    
    printf("Main: created thread\n");
    
    threadYield();
    threadYield();
    
    printf("Main: if you see this quickly, thread is deadlocked (correct)\n");
    printf("Main: program will hang here forever (expected per spec)\n");
    
    threadJoin(tid, NULL); // Will wait forever
    
    printf("This should never print\n");
    
    lockDestroy(lock);
    
    return 0;
}