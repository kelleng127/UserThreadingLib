/* 
FILE: mythreads.c
DESCRIPTION: Source file for user thread library that will be used for thread, lock, and condition variable creation and managment
Kellen Grossenbacher
CPSC 3220
2026 February 25
Project 2
*/

#include "mythreads.h"
#include "threadStructs.h"
#include <stdio.h>
#include <stdlib.h>
#include <assert.h>

// Turn interrupts off initially
int interruptsAreDisabled = 0;

/*
DESCRIPTION: Wrapper function to manage return values and tear down of threads upon completion of thread function
PARAMETERS: theFuncPtr - Function pointer to thread function passed from test files
            argPtr - Arguments to be passed into thread function
RETURNS: void
*/
static void thread_wrapper(thFuncPtr funcPtr, void *argPtr) {
    interruptEnable();

    void *result = funcPtr(argPtr);

    // Call exit to tear down thread after thread func completes
    threadExit(result);
}

/*
DESCRIPTION: Library set up function, initializes ready queue and TCB array data structures and creates TCB for main thread. Only called once.
PARAMETERS: void
RETURNS: void
*/
void threadInit() {

    ready_queue_init();
    TCB *main_thread = create_tcb(next_thread_id, 1);
    next_thread_id++;

    // Store main threads context for swapping
    if (getcontext(&main_thread->context) == -1) {
		perror("getcontext!");
	}

    // Mark the main thread as the thread currently being executed
    current_thread = main_thread;

    // Store main thread TCB at head of thread array
    all_threads[0] = main_thread;
    thread_count = 1;
}

/*
DESCRIPTION: Function called when a new thread is to be created, creates a new TCB for thread, updates thread structures so its ready for execution
PARAMETERS: funcPtr - Function pointer to be passed into threads execution context
            argPtr - Void pointer storing arguments to be passed into thread function that gets stored in execution context
RETURNS: new_id - Interger value assigned to newly created thread (used for joins)
*/
int threadCreate(thFuncPtr funcPtr, void *argPtr) {
    
    interruptDisable();

    // Create a new TCB to store thread info (is_main = 0 always since main is already created)
    TCB * new_thread = create_tcb(next_thread_id, 0);
    int new_id = next_thread_id;
    next_thread_id++;

    // Store new thread TCB in array
    all_threads[new_id] = new_thread;
    thread_count++;

    // Store copy of current threads execution context in new thread's TCB
    if (getcontext(&new_thread->context) == -1) {
		fprintf(stderr, "getcontext\n!");
	}

    // Allocate stack for new thread
    new_thread->stack = malloc(STACK_SIZE);

    // Alter threads ucontext_t to use new stack
    new_thread->context.uc_stack.ss_sp = new_thread->stack;
    new_thread->context.uc_stack.ss_size = STACK_SIZE;
    new_thread->context.uc_stack.ss_flags = 0;

    // Modify new threads context to execute the thread wrapper (pass in real function pointer and arguments as parameters)
    makecontext(&new_thread->context, (void (*)(void))thread_wrapper, 2, funcPtr, argPtr);
    
    // Add new thread to the front of the ready queue so that it is the next thread to be executed (prioritize new threads specified by project doc)
    // Only time this is called
    ready_queue_enq_front(new_thread);

    interruptEnable();

    // Force current thread to give up CPU to the next ready thread (will be new thread since ready queue head = new_thread)
    threadYield();

    // Return thread id for join calls
    return new_id;
}

/*
DESCRIPTION: Function that stops and swaps to next thread that is ready to execute, updating the calling threads context and adding it back to ready queue
PARAMETERS: void
RETURNS: void
*/
void threadYield() {
    if (interruptsAreDisabled) return;

    interruptDisable();

    // Remove thread at head of ready queue and store it for execution
    TCB *next_thread = ready_queue_deq();

    // If no more threads are ready to run, return
    if (next_thread == NULL) {
        interruptEnable();
        return;
    }

    // Store calling threads TCB info
    TCB * old_thread = current_thread;

    // Update calling threads state and add it back to the ready queue
    if (old_thread->state == RUNNING) {
        old_thread->state = READY;
        ready_queue_enq(old_thread);
    }

    // Mark the thread getting swapped to as the current thread of execution and update its state
    current_thread = next_thread;
    next_thread->state = RUNNING;

    // Swap to the next threads execution context (giving it the CPU), updating the calling threads context on swap
    swapcontext(&old_thread->context, &next_thread->context);

    interruptEnable();
}

/*
DESCRIPTION: Function that will wait for target thread to finish execution, then collect its return value 
PARAMETERS: thread_id - Integer value of the target thread's id used to locate
            result - Double pointer used to store the return value of the thread (void *)
RETURNS: void
*/
void threadJoin(int thread_id, void **result) {

    // Find the TCB for the thread_id to be joined
    TCB *target = find_thread(thread_id);

    if (target == NULL) return;

    // No double joins allowed
    if (target->been_joined) return;

    // If the target thread has not exited and thus ran to completion the current/calling thread will give up CPU until then
    // Target thread's state will be marked FINISHED upon the call of threadExit in the wrapper function (after thread function has completed)
    while (target->state != FINISHED) {
        threadYield();
    }

    // Store return value of the thread in result pointer
    if (result != NULL) {
        *result = target->return_value;
    }

    interruptDisable();

    // Tear down thread (mark as joined, free stack, free TCB struct, mark as NULL in thread array)
    if (target->stack != NULL && !target->is_main) {
        free(target->stack);
    }

    target->been_joined = 1;

    all_threads[thread_id] = NULL;

    free(target);

    interruptEnable();
}

/*
DESCRIPTION: Function used to mark a thread as complete, is called in the thread wrapper after the user's thread function completes
PARAMETERS: result - Used to store the return value of the thread in its TCB
RETURNS: void
*/
void threadExit(void *result) {
    interruptDisable();

    // Store return value in TCB
    current_thread->return_value = result;

    // Update thread's state to FINISHED
    current_thread->state = FINISHED;

    // Exit the program if the thread that exited was main
    if (current_thread->is_main) {
        exit(0);
    }

    // Store the next thread that is ready to execute
    TCB *next_thread = ready_queue_deq();

    // If no more threads are ready to execute, exit the program
    if (next_thread == NULL) {
        exit(0);
    }

    // Mark the thread to be swapped to as current thread and update its state
    current_thread = next_thread;
    next_thread->state = RUNNING;

    // Change execution context without saving the calling threads context (calling thread is complete so no need)
    setcontext(&next_thread->context);

    // Should never reach this point
    fprintf(stderr, "threadExit: setcontext failed\n");
    exit(1);
}

/*
DESCRIPTION: Function that returns a pointer to a newly initialized lock struct
PARAMETERS: void
RETURNS: lock - Pointer to a mutexlock_t struct
*/
mutexlock_t * lockCreate() {

    mutexlock_t *lock = malloc(sizeof(mutexlock_t));
    lock->locked = 0;
    lock->owner = NULL;
    lock->waiting_head = NULL;
    lock->waiting_tail = NULL;
    lock->waiting_count = 0;

    return lock;
}

/*
DESCRIPTION: Function that frees the memory allocated for a lock
PARAMETERS: lock - Pointer to a mutexlock_t struct to be freed
RETURNS: void
*/
void lockDestroy(mutexlock_t * lock) {
    free(lock);
}

/*
DESCRIPTION: Function a thread calls in hopes to collect the lock before critical section
PARAMETERS: lock - Pointer to a mutexlock_t struct that stores lock data
RETURNS: void
*/
void threadLock(mutexlock_t *lock) {
    interruptDisable();

    // If lock is available
    if (lock->locked == 0) {
        // Calling thread grabs the lock
        lock->locked = 1;
        // Update lock's owner to calling thread
        lock->owner = current_thread;
        interruptEnable();
        // Let thread proceed
        return;
    }

    // Lock is not available, add thread to lock's waiting queue
    lock_queue_enq(lock, current_thread);

    interruptEnable();

    // Thread that is waiting for lock gives up CPU to next thread ready to execute
    threadYield();
}

/*
DESCRIPTION: Function called by thread after critical section that it is done with lock, making it available for another thread
PARAMETERS: lock - Pointer to mutexlock_t struct storing lock data
RETURNS: void
*/
void threadUnlock(mutexlock_t *lock) {
    interruptDisable();

    // Remove next thread that needs the lock from the queue
    TCB *waiting_thread = lock_queue_deq(lock);

    // If there is a thread who needs the lock
    if (waiting_thread != NULL) {

        // Give lock to waiting thread
        lock->owner = waiting_thread;
        // Mark the next thread to get the lock as READY to execute
        waiting_thread->state = READY;
        
        // Add thread back to ready queue, will eventually be executed and resume where it yielded and acquire lock
        ready_queue_enq(waiting_thread);
    } else {
        // Update lock attributes to indicate the lock is available
        lock->locked = 0;
        lock->owner = NULL;
    }

    interruptEnable();
}

/*
DESCRIPTION: Function that initializes a new condition variable struct
PARAMETERS: void
RETURNS: cv - Pointer to a newly created condvar_t struct
*/
condvar_t * condvarCreate() {

    condvar_t *cv = malloc(sizeof(condvar_t));
    cv->waiting_head = NULL;
    cv->waiting_tail = NULL;
    cv->waiting_count = 0;
    
    return cv;
}

/*
DESCRIPTION: Function that frees memory allocated for condition variable struct
PARAMETERS: cv - Pointer to a condvar_t struct to be freed
RETURNS: void
*/
void condvarDestroy(condvar_t * cv) {
    free(cv);
}

/*
DESCRIPTION: Function that thread calls to give up CPU (and lock) until condition is met
PARAMETERS: lock - Pointer to mutexlock_t struct containing lock data
            cv - Pointer to condvar_t struct containing condition variable data
RETURNS: void
*/
void threadWait(mutexlock_t* lock, condvar_t *cv) {
    
    interruptDisable();

    // If calling thread doesn't own the lock, can't call Wait
    if (!(lock->owner == current_thread)) {

        fprintf(stderr, "Thread doesn't own lock\n");
        interruptEnable();
        exit(1);
    }

    // Add calling thread to condition variable queue
    cv_queue_enq(cv, current_thread);

    // Update calling thread's state to BLOCKED
    current_thread->state = BLOCKED;

    // Calling thread gives up lock for another thread
    lock->locked = 0; 
    lock->owner = NULL;

    interruptEnable();

    // Calling thread gives up CPU until it is signaled it can proceed
    threadYield();

    // Will resume here once signaled, grab the lock, then proceed
    threadLock(lock);
}

/*
DESCRIPTION: Function that allows calling thread to signal/wake another thread that condition is met
PARAMETERS: lock - Pointer to mutexlock_t struct containing lock data
            cv - Pointer to condvar_t struct containing condition variable data
RETURNS: void
*/
void threadSignal(mutexlock_t* lock, condvar_t *cv) {
    
    interruptDisable();

    // If no other threads waiting, return
    if (cv->waiting_head == NULL) {
        interruptEnable();
        return;
    }

    // Wake a thread in waiting queue
    TCB *waiting_thread = cv_queue_deq(cv);

    // Update the waiting thread's state to READY and add it back to ready queue to be executed
    if (waiting_thread != NULL) {
        waiting_thread->state = READY;
        ready_queue_enq(waiting_thread);
    }

    interruptEnable();
}
