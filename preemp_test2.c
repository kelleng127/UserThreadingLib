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
    
    if (0 != setitimer(ITIMER_REAL, &timer, NULL)) {
        perror("setitimer error");
    }
}

mutexlock_t *lock;
int shared_counter = 0;
int expected_total = 0;

void *incrementer(void *arg) {
    int increments = *((int*)arg);
    
    for (int i = 0; i < increments; i++) {
        threadLock(lock);
        shared_counter++;
        threadUnlock(lock);
        
        // Let timer interrupt frequently
        if (i % 10 == 0) {
            for (volatile int j = 0; j < 100; j++);
        }
    }
    
    return NULL;
}

int main(void) {
    threadInit();
    set_timer();
    
    lock = lockCreate();
    
    int num_threads = 10;
    int increments_per_thread = 1000;
    expected_total = num_threads * increments_per_thread;
    
    int tids[10];
    int args[10];
    
    printf("Starting %d threads, each doing %d increments\n", 
           num_threads, increments_per_thread);
    printf("Expected total: %d\n", expected_total);
    
    for (int i = 0; i < num_threads; i++) {
        args[i] = increments_per_thread;
        tids[i] = threadCreate(incrementer, &args[i]);
    }
    
    for (int i = 0; i < num_threads; i++) {
        threadJoin(tids[i], NULL);
    }
    
    printf("Final counter: %d\n", shared_counter);
    
    if (shared_counter == expected_total) {
        printf("SUCCESS: Counter matches expected value!\n");
        lockDestroy(lock);
        return 0;
    } else {
        printf("FAILURE: Counter %d != expected %d\n", 
               shared_counter, expected_total);
        lockDestroy(lock);
        return 1;
    }
}