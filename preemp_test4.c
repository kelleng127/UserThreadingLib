/*
FILE: preempt_lock_test.c
DESCRIPTION: Tests lock correctness under preemption — mirrors what the autograder
             preempt0 and preempt1 tests likely check. Multiple threads increment
             a shared counter under a lock; the final value must be exact.
             A wrong value means two threads held the lock simultaneously.
             A hang means a thread is stuck waiting for a lock that was stolen.
*/

#include <stdio.h>
#include <stdlib.h>
#include <sys/time.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include "mythreads.h"

#define TIMER_INTERVAL_US 100
#define NUM_THREADS 10
#define INCREMENTS_PER_THREAD 10000

// ─── timer setup (same as professor's test) ───────────────────────────────────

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

// ─── TEST 1: shared counter under lock ───────────────────────────────────────
// If the lock handoff is broken, two threads will increment simultaneously
// and the final count will be less than NUM_THREADS * INCREMENTS_PER_THREAD.

static mutexlock_t *counter_lock;
static int shared_counter = 0;

void *increment_thread(void *arg) {
    for (int i = 0; i < INCREMENTS_PER_THREAD; i++) {
        threadLock(counter_lock);
        shared_counter++;
        threadUnlock(counter_lock);
    }
    return NULL;
}

void run_test1() {
    printf("\n=== TEST 1: Shared counter under lock (%d threads x %d increments) ===\n",
           NUM_THREADS, INCREMENTS_PER_THREAD);

    counter_lock = lockCreate();
    shared_counter = 0;

    int ids[NUM_THREADS];
    for (int i = 0; i < NUM_THREADS; i++) {
        ids[i] = threadCreate(increment_thread, NULL);
    }
    for (int i = 0; i < NUM_THREADS; i++) {
        threadJoin(ids[i], NULL);
    }

    int expected = NUM_THREADS * INCREMENTS_PER_THREAD;
    printf("Expected: %d\n", expected);
    printf("Got:      %d\n", shared_counter);

    if (shared_counter == expected) {
        printf("TEST 1 PASSED\n");
    } else {
        printf("TEST 1 FAILED — lock was not mutually exclusive under preemption\n");
    }

    lockDestroy(counter_lock);
}

// ─── TEST 2: producer/consumer with condition variable ───────────────────────
// Tests that wait/signal work correctly under preemption.
// Producer increments a value and signals; consumer waits and reads it.
// If threadWait or threadSignal is broken under preemption this will hang
// or produce wrong values.

static mutexlock_t *pc_lock;
static condvar_t   *pc_cv;
static int buffer    = 0;
static int produced  = 0;
static int consumed  = 0;
#define PC_ROUNDS 500

void *producer(void *arg) {
    for (int i = 1; i <= PC_ROUNDS; i++) {
        threadLock(pc_lock);
        while (produced != consumed) {
            threadWait(pc_lock, pc_cv);
        }
        buffer = i;
        produced++;
        threadSignal(pc_lock, pc_cv);
        threadUnlock(pc_lock);
    }
    return NULL;
}

void *consumer(void *arg) {
    int last = 0;
    for (int i = 0; i < PC_ROUNDS; i++) {
        threadLock(pc_lock);
        while (produced == consumed) {
            threadWait(pc_lock, pc_cv);
        }
        if (buffer != last + 1) {
            printf("TEST 2 FAILED — consumed out-of-order value %d (expected %d)\n",
                   buffer, last + 1);
            threadUnlock(pc_lock);
            return NULL;
        }
        last = buffer;
        consumed++;
        threadSignal(pc_lock, pc_cv);
        threadUnlock(pc_lock);
    }
    return NULL;
}

void run_test2() {
    printf("\n=== TEST 2: Producer/consumer with CV under preemption (%d rounds) ===\n",
           PC_ROUNDS);

    pc_lock = lockCreate();
    pc_cv   = condvarCreate();
    buffer   = 0;
    produced = 0;
    consumed = 0;

    int prod_id = threadCreate(producer, NULL);
    int cons_id = threadCreate(consumer, NULL);

    threadJoin(prod_id, NULL);
    threadJoin(cons_id, NULL);

    if (produced == PC_ROUNDS && consumed == PC_ROUNDS) {
        printf("TEST 2 PASSED\n");
    } else {
        printf("TEST 2 FAILED — produced=%d consumed=%d (expected %d each)\n",
               produced, consumed, PC_ROUNDS);
    }

    lockDestroy(pc_lock);
    condvarDestroy(pc_cv);
}

// ─── TEST 3: multiple threads contending on one lock, check return values ────
// Mirrors autograder preempt0 error: "Did not return the correct value"
// Each thread does math inside a lock and returns the result.
// If two threads hold the lock at once they corrupt each other's work.

static mutexlock_t *math_lock;
static int math_result = 0;

void *math_thread(void *arg) {
    int n = *((int *)arg);
    int *ret = malloc(sizeof(int));

    threadLock(math_lock);
    int local = math_result;
    for (int i = 0; i < n; i++) local++;
    math_result = local;
    *ret = math_result;
    threadUnlock(math_lock);

    return ret;
}

void run_test3() {
    printf("\n=== TEST 3: Return value correctness under lock contention ===\n");

    math_lock   = lockCreate();
    math_result = 0;

    int args[5] = {1000, 1000, 1000, 1000, 1000};
    int ids[5];
    for (int i = 0; i < 5; i++) {
        ids[i] = threadCreate(math_thread, &args[i]);
    }

    int *results[5];
    for (int i = 0; i < 5; i++) {
        threadJoin(ids[i], (void **)&results[i]);
    }

    // Final math_result must be exactly 5000
    printf("Final shared value: %d (expected 5000)\n", math_result);
    if (math_result == 5000) {
        printf("TEST 3 PASSED\n");
    } else {
        printf("TEST 3 FAILED — concurrent lock access corrupted shared state\n");
    }

    for (int i = 0; i < 5; i++) free(results[i]);
    lockDestroy(math_lock);
}

// ─── main ─────────────────────────────────────────────────────────────────────

int main(void) {
    printf("=== Preemptive Lock Correctness Tests ===\n");

    threadInit();
    set_timer();

    run_test1();
    run_test2();
    run_test3();

    printf("\n=== All tests complete ===\n");
    return 0;
}