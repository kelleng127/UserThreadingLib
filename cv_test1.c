#include <stdio.h>
#include <stdlib.h>
#include "mythreads.h"

mutexlock_t *lock;
condvar_t *cv;
int buffer = 0;
int produced = 0;
int consumed = 0;

void *producer(void *arg) {
    for (int i = 1; i <= 5; i++) {
        threadLock(lock);
        buffer = i;
        produced++;
        printf("Producer: produced %d (total: %d)\n", i, produced);
        threadSignal(lock, cv);
        threadUnlock(lock);
        threadYield();
    }
    return NULL;
}

void *consumer(void *arg) {
    for (int i = 1; i <= 5; i++) {
        threadLock(lock);
        while (buffer == 0) {
            printf("Consumer: waiting for data\n");
            threadWait(lock, cv);
        }
        int item = buffer;
        buffer = 0;
        consumed++;
        printf("Consumer: consumed %d (total: %d)\n", item, consumed);
        threadUnlock(lock);
        threadYield();
    }
    return NULL;
}

int main(void) {
    threadInit();
    
    lock = lockCreate();
    cv = condvarCreate();
    
    int prod_id = threadCreate(producer, NULL);
    int cons_id = threadCreate(consumer, NULL);
    
    threadJoin(prod_id, NULL);
    threadJoin(cons_id, NULL);
    
    printf("Final: produced=%d, consumed=%d\n", produced, consumed);
    
    condvarDestroy(cv);
    lockDestroy(lock);
    
    return 0;
}