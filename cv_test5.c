#include <stdio.h>
#include <stdlib.h>
#include "mythreads.h"

mutexlock_t *lock;
condvar_t *cv;
int data = 0;
int produced_count = 0;
int consumed_count = 0;
int producer_done = 0;

void *producer(void *arg) {
    int id = *((int*)arg);
    
    for (int i = 0; i < 20; i++) {
        threadLock(lock);
        
        while (data != 0) {
            // Wait for consumer to take data
            threadWait(lock, cv);
        }
        
        data = (id * 100) + i + 1;
        produced_count++;
        
        threadSignal(lock, cv);
        threadUnlock(lock);
        
        threadYield();
    }
    
    return NULL;
}

void *consumer(void *arg) {
    int id = *((int*)arg);
    int items_consumed = 0;
    
    while (items_consumed < 40) {  // 2 producers * 20 items each
        threadLock(lock);
        
        while (data == 0 && produced_count < 40) {
            // Wait for producer to create data
            threadWait(lock, cv);
        }
        
        if (data != 0) {
            int item = data;
            data = 0;
            consumed_count++;
            items_consumed++;
            
            threadSignal(lock, cv);
        }
        
        threadUnlock(lock);
        
        threadYield();
    }
    
    return NULL;
}

int main(void) {
    threadInit();
    
    lock = lockCreate();
    cv = condvarCreate();
    
    int prod_ids[2] = {1, 2};
    int cons_id = 1;
    
    printf("Starting 2 producers and 1 consumer\n");
    
    int prod1 = threadCreate(producer, &prod_ids[0]);
    int prod2 = threadCreate(producer, &prod_ids[1]);
    int cons = threadCreate(consumer, &cons_id);
    
    threadJoin(prod1, NULL);
    threadJoin(prod2, NULL);
    threadJoin(cons, NULL);
    
    printf("Produced: %d, Consumed: %d\n", produced_count, consumed_count);
    
    if (produced_count == 40 && consumed_count == 40 && data == 0) {
        printf("SUCCESS: All items produced and consumed correctly!\n");
        condvarDestroy(cv);
        lockDestroy(lock);
        return 0;
    } else {
        printf("FAILURE: Mismatch in counts or leftover data\n");
        printf("  Produced: %d (expected 40)\n", produced_count);
        printf("  Consumed: %d (expected 40)\n", consumed_count);
        printf("  Data left: %d (expected 0)\n", data);
        condvarDestroy(cv);
        lockDestroy(lock);
        return 1;
    }
}