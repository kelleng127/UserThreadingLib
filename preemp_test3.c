#include <stdio.h>
#include <stdlib.h>
#include <sys/time.h>
#include <string.h>
#include <signal.h>
#include "mythreads.h"

#define TIMER_INTERVAL_US 100

void timer_handler(int signum) {
    if (!interruptsAreDisabled) {
        threadYield();
    }
}

void set_timer() {
    struct sigaction sa;
    struct itimerval timer;
    
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = &timer_handler;
    sigaction(SIGALRM, &sa, NULL);
    
    timer.it_value.tv_sec = 0;
    timer.it_value.tv_usec = TIMER_INTERVAL_US;
    timer.it_interval.tv_sec = 0;
    timer.it_interval.tv_usec = TIMER_INTERVAL_US;
    
    setitimer(ITIMER_REAL, &timer, NULL);
}

#define BUFFER_SIZE 5

mutexlock_t *lock;
condvar_t *not_full;
condvar_t *not_empty;

int buffer[BUFFER_SIZE];
int count = 0;
int in = 0;
int out = 0;
int total_produced = 0;
int total_consumed = 0;

void *producer(void *arg) {
    int id = *((int*)arg);
    
    for (int i = 0; i < 50; i++) {
        int item = id * 1000 + i;
        
        threadLock(lock);
        
        while (count == BUFFER_SIZE) {
            threadWait(lock, not_full);
        }
        
        buffer[in] = item;
        in = (in + 1) % BUFFER_SIZE;
        count++;
        total_produced++;
        
        threadSignal(lock, not_empty);
        threadUnlock(lock);
        
        // Do some work to let timer interrupt
        for (volatile int j = 0; j < 100; j++);
    }
    
    return NULL;
}

void *consumer(void *arg) {
    int id = *((int*)arg);
    
    for (int i = 0; i < 50; i++) {
        threadLock(lock);
        
        while (count == 0) {
            threadWait(lock, not_empty);
        }
        
        int item = buffer[out];
        out = (out + 1) % BUFFER_SIZE;
        count--;
        total_consumed++;
        
        threadSignal(lock, not_full);
        threadUnlock(lock);
        
        // Do some work to let timer interrupt
        for (volatile int j = 0; j < 100; j++);
    }
    
    return NULL;
}

int main(void) {
    threadInit();
    set_timer();
    
    lock = lockCreate();
    not_full = condvarCreate();
    not_empty = condvarCreate();
    
    printf("Starting bounded buffer test with preemption\n");
    printf("2 producers, 2 consumers, buffer size %d\n", BUFFER_SIZE);
    
    int prod_ids[2] = {1, 2};
    int cons_ids[2] = {1, 2};
    
    int prod1 = threadCreate(producer, &prod_ids[0]);
    int prod2 = threadCreate(producer, &prod_ids[1]);
    int cons1 = threadCreate(consumer, &cons_ids[0]);
    int cons2 = threadCreate(consumer, &cons_ids[1]);
    
    threadJoin(prod1, NULL);
    threadJoin(prod2, NULL);
    threadJoin(cons1, NULL);
    threadJoin(cons2, NULL);
    
    printf("Final: produced=%d, consumed=%d, remaining=%d\n",
           total_produced, total_consumed, count);
    
    if (total_produced == 100 && total_consumed == 100 && count == 0) {
        printf("SUCCESS: All items produced and consumed!\n");
        condvarDestroy(not_full);
        condvarDestroy(not_empty);
        lockDestroy(lock);
        return 0;
    } else {
        printf("FAILURE: Mismatch in production/consumption\n");
        condvarDestroy(not_full);
        condvarDestroy(not_empty);
        lockDestroy(lock);
        return 1;
    }
}