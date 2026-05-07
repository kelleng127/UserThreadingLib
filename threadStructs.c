/* 
FILE: threadStructs.c
DESCRIPTION: Source file for data structures and helper functions used for thread, lock, and condition variable management
Kellen Grossenbacher
CPSC 3220
2026 February 25
Project 2
*/

#include "threadStructs.h"
#include "mythreads.h"
#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
#include <string.h>

// Initialize TCB pointer to track thread currently executing
TCB *current_thread = NULL;

// Initialize ready queue data structure to store, schedule, and manage threads
ReadyQueue ready_queue;

// Counter for thread id assignment
int next_thread_id = 0;

// Maximum amount of thread that can be created
const int MAX_THREADS = 1024;

// Data structure to track all threads that have been created
TCB *all_threads[1024];

// Counter of total threads
int thread_count = 0;

/*
DESCRIPTION: Helper function to turn off interrupts
PARAMETERS: void
RETURNS: void
*/
void interruptDisable(void) {
    assert(!interruptsAreDisabled);
    interruptsAreDisabled = 1;
}

/*
DESCRIPTION: Helper function to turn on interrupts
PARAMETERS: void
RETURNS: void
*/
void interruptEnable(void) {
    assert(interruptsAreDisabled);
    interruptsAreDisabled = 0;
}

/*
DESCRIPTION: Ready queue helper function to initialize ready queue (linked list structure)
PARAMETERS: void
RETURNS: void
*/
void ready_queue_init(void) {
    ready_queue.head = NULL;
    ready_queue.tail = NULL;
    ready_queue.count = 0;
}

/*
DESCRIPTION: Ready queue helper function to add a new TCB to the ready queue
PARAMETERS: thread - Pointer to a TCB struct containing thread info to be added
RETURNS: void
*/
void ready_queue_enq(TCB *thread) {
    if (thread == NULL) return;

    thread->next = NULL;

    if (ready_queue.tail == NULL) {
        ready_queue.head = thread;
        ready_queue.tail = thread;
    } else {
        ready_queue.tail->next = thread;
        ready_queue.tail = thread;
    }

    //Increment ready queue thread count and mark thread state as READY
    ready_queue.count++;
    thread->state = READY;
}

/*
DESCRIPTION: Ready queue helper function to add a thread to the front of the ready queue, only used when a new thread is created
PARAMETERS: thread - Pointer to a TCB struct (one that was just created) containing thread info to be added
RETURNS: void
*/
void ready_queue_enq_front(TCB *thread) {
    if (thread == NULL) return;

    // Store the newly created thread at front of queue, so the following threadYield() call removes it and executes right after creation
    thread->next = ready_queue.head;
    ready_queue.head = thread;

    if (ready_queue.tail == NULL) {
        ready_queue.tail = thread;
    }

    ready_queue.count++;
    thread->state = READY;
}

/*
DESCRIPTION: Ready queue helper function to remove the thread at the head of the ready queue
PARAMETERS: void
RETURNS: thread - Pointer to the TCB of the thread removed from ready queue
*/
TCB *ready_queue_deq(void) {
    if (ready_queue.head == NULL) return NULL;

    // Store thread to be removed
    TCB *thread = ready_queue.head;

    // Change head to next thread in ready queue
    ready_queue.head = thread->next;

    if (ready_queue.head == NULL) {
        ready_queue.tail = NULL;
    }

    ready_queue.count--;
    thread->next = NULL;
    return thread;
}

/*
DESCRIPTION: Lock helper function to add a thread to the waiting queue of threads that need the lock
PARAMETERS: lock - Pointer to lock struct for the needed lock
            thread - Pointer to TCB struct that contains the information of the thread that is waiting for lock
RETURNS: void
*/
void lock_queue_enq(struct mutexlock *lock, TCB *thread) {
    if (lock == NULL || thread == NULL) return;

    thread->next = NULL;

    if (lock->waiting_tail == NULL) {
        lock->waiting_head = thread;
        lock->waiting_tail = thread;
    } else {
        lock->waiting_tail->next = thread;
        lock->waiting_tail = thread;
    }

    // Update state of the thread waiting to acquire lock as BLOCKED
    lock->waiting_count++;
    thread->state = BLOCKED;
}

/*
DESCRIPTION: Lock helper function to remove the thread at head of waiting queue of threads that need the lock
PARAMETERS: lock - Pointer to lock struct for the needed lock
RETURNS: thread - Pointer to TCB containing info for thread that is acquiring the lock (getting removed from waiting queue)
*/
TCB *lock_queue_deq(struct mutexlock *lock) {
    if (lock == NULL || lock->waiting_head == NULL) return NULL;

    TCB *thread = lock->waiting_head;
    lock->waiting_head = thread->next;

    if (lock->waiting_head == NULL) {
        lock->waiting_tail = NULL;
    }

    lock->waiting_count--;
    thread->next = NULL;
    return thread;
}
/*
DESCRIPTION: Condition variable helper function to add a thread to the waiting queue of threads that are waiting to be signaled
PARAMETERS: cv - Pointer to condition variable struct that threads are waiting for
            thread - Pointer to TCB struct that contains the information of the thread that is waiting for signal
RETURNS: void
*/
void cv_queue_enq(struct condvar *cv, TCB *thread) {
    if (cv == NULL || thread == NULL) return;

    thread->next = NULL;

    if (cv->waiting_tail == NULL) {
        cv->waiting_head = thread;
        cv->waiting_tail = thread;
    } else {
        cv->waiting_tail->next = thread;
        cv->waiting_tail = thread;
    }

    // Update the state of thread waiting to be signaled as BLOCKED
    cv->waiting_count++;
    thread->state = BLOCKED;
}

/*
DESCRIPTION: Condition variable helper function to remove a thread from the waiting queue that just got signaled
PARAMETERS: cv - Pointer to condition variable struct that threads are waiting for
RETURNS: thread - Pointer to the TCB of thread that just got signaled and removed
*/
TCB *cv_queue_deq(struct condvar *cv) {
    if (cv == NULL || cv->waiting_head == NULL) return NULL;

    TCB *thread = cv->waiting_head;
    cv->waiting_head = thread->next;

    if (cv->waiting_head == NULL) {
        cv->waiting_tail = NULL;
    }
    
    cv->waiting_count--;
    thread->next = NULL;
    return thread;
}

/*
DESCRIPTION: Helper function to iterate through data structure containing all the thread TCB's and find a specific thread by id
PARAMETERS: thread_id - Integer value of the id of the thread to be found
RETURNS: Pointer to the TCB of the located thread
*/
TCB *find_thread(int thread_id) {
    if (thread_id < 0 || thread_id >= MAX_THREADS) {
        return NULL;
    }
    return all_threads[thread_id];
}

/*
DESCRIPTION: Thread helper function to initialize TCB for a newly created thread
PARAMETERS: thread_id - Integer value of the id to be assigned to the new thread
            is_main - Integer value (only ever 0 or 1) indicating if the TCB being created is for the main thread of execution
RETURNS: Pointer to a new TCB struct for the newly created thread
*/
TCB *create_tcb(int thread_id, int is_main) {
    TCB *tcb = (TCB *)malloc(sizeof(TCB));
    if (tcb == NULL) {
        fprintf(stderr, "Error: Failed to allocate TCB\n");
        exit(1);
    }

    tcb->thread_id = thread_id;
    // Allocate memory for stack right before swapping
    tcb->stack = NULL;
    tcb->return_value = NULL;
    tcb->been_joined = 0;
    tcb->is_main = is_main;
    tcb->next = NULL;

    // Mark the thread state as RUNNING if TCB is for main thread
    if (is_main) {
        tcb->state = RUNNING;
    // Otherwise mark it as READY to run (will be getting added to ready queue)
    } else {
        tcb->state = READY;
    }

    memset(&tcb->context, 0, sizeof(ucontext_t));

    return tcb;
}




