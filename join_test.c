#include <stdio.h>
#include <stdlib.h>
#include "mythreads.h"

void *quick_thread(void *arg) {
    int id = *((int*)arg);
    printf("Thread %d: running briefly\n", id);
    threadYield();
    printf("Thread %d: done\n", id);
    return NULL;
}

int main(void) {
    threadInit();
    
    int id1 = 1;
    int tid = threadCreate(quick_thread, &id1);
    
    printf("Main: created thread %d\n", tid);
    
    // Let it finish
    for (int i = 0; i < 5; i++) {
        threadYield();
    }
    
    printf("Main: thread should be done, joining now\n");
    threadJoin(tid, NULL);
    printf("Main: first join complete\n");
    
    threadJoin(tid, NULL);
    printf("Main: second join complete (should return immediately)\n");
    
    threadJoin(999, NULL);
    printf("Main: join on non-existent thread (should return immediately)\n");
    
    printf("Test complete\n");
    
    return 0;
}