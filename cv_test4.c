#include <stdio.h>
#include <stdlib.h>
#include "mythreads.h"

#define BUFFER_SIZE 3

mutexlock_t *lock;
condvar_t *not_full;
condvar_t *not_empty;

int buffer[BUFFER_SIZE];
int count = 0;
int in = 0;
int out = 0;

void *producer(void *arg) {
    int id = *((int*)arg);
    
    for (int i = 0; i < 5; i++) {
        int item = id * 100 + i;
        
        threadLock(lock);
        
        while (count == BUFFER_SIZE) {
            printf("Producer %d: buffer full, waiting\n", id);
            threadWait(lock, not_full);
        }
        
        buffer[in] = item;
        in = (in + 1) % BUFFER_SIZE;
        count++;
        
        printf("Producer %d: produced %d (count=%d)\n", id, item, count);
        
        threadSignal(lock, not_empty);
        threadUnlock(lock);
        
        threadYield();
    }
    
    return NULL;
}

void *consumer(void *arg) {
    int id = *((int*)arg);
    
    for (int i = 0; i < 5; i++) {
        threadLock(lock);
        
        while (count == 0) {
            printf("Consumer %d: buffer empty, waiting\n", id);
            threadWait(lock, not_empty);
        }
        
        int item = buffer[out];
        out = (out + 1) % BUFFER_SIZE;
        count--;
        
        printf("Consumer %d: consumed %d (count=%d)\n", id, item, count);
        
        threadSignal(lock, not_full);
        threadUnlock(lock);
        
        threadYield();
    }
    
    return NULL;
}

int main(void) {
    threadInit();
    
    lock = lockCreate();
    not_full = condvarCreate();
    not_empty = condvarCreate();
    
    int prod_ids[2] = {1, 2};
    int cons_ids[2] = {1, 2};
    int tids[4];
    
    tids[0] = threadCreate(producer, &prod_ids[0]);
    tids[1] = threadCreate(producer, &prod_ids[1]);
    tids[2] = threadCreate(consumer, &cons_ids[0]);
    tids[3] = threadCreate(consumer, &cons_ids[1]);
    
    for (int i = 0; i < 4; i++) {
        threadJoin(tids[i], NULL);
    }
    
    printf("Test complete: final count=%d (should be 0)\n", count);
    
    condvarDestroy(not_full);
    condvarDestroy(not_empty);
    lockDestroy(lock);
    
    return 0;
}