/* 
FILE: threadStructs.h
DESCRIPTION: Header file for data structures and helper functions used for thread, lock, and condition variable management 
Kellen Grossenbacher
CPSC 3220
2026 February 25
Project 2
*/

#ifndef THREAD_STRUCTS_H
#define THREAD_STRUCTS_H
#include "mythreads.h"
#include <ucontext.h>

typedef enum States {
    // Thread is ready to run (in ready queue)
    READY,
    // Thread is currently executing
    RUNNING,
    // Thread is waiting (on lock or condition variable)
    BLOCKED,
    // Thread has completed execution
    FINISHED
} thread_state_t;

typedef struct TCB TCB;

struct TCB {
    // Unique identifier for thread
    int thread_id;
    // Current state
    thread_state_t state;
    // Saved execution context (registers, program counter, stack pointer)
    ucontext_t context;
    // Pointer to malloc'd stack (NULL for main thread)
    char *stack;
    // Thread's return value
    void *return_value;
    //Flag: 1 if threadJoin was called, 0 otherwise
    int been_joined;
    //Flag: 1 if this is the main thread, 0 otherwise
    int is_main;
    // Pointer to next TCB (for linked list queues)
    TCB *next;
};

typedef struct ReadyQueue {
    // First thread in queue (next to run)
    TCB *head;
    // Last thread in queue (most recently added)
    TCB *tail;
    // Number of threads in queue
    int count;
} ReadyQueue;


struct mutexlock {
    // 0 = unlocked, 1 = locked
    int locked;
    // Thread currently holding the lock
    TCB *owner;
    // Head of queue of threads waiting for this lock
    TCB *waiting_head;
    // Tail of queue of waiting threads
    TCB *waiting_tail;
    // Number of threads waiting
    int waiting_count;
};


struct condvar {
    // Head of queue of threads waiting on this CV
    TCB *waiting_head;
    // Tail of queue of waiting threads
    TCB *waiting_tail;
    // Number of threads waiting
    int waiting_count;
};

extern TCB *current_thread;
extern ReadyQueue ready_queue;
extern int next_thread_id;
extern TCB *all_threads[];
extern int thread_count;
extern const int MAX_THREADS;

void interruptDisable(void);
void interruptEnable(void);

void ready_queue_init(void);
void ready_queue_enq(TCB *thread);
void ready_queue_enq_front(TCB *thread);
TCB *ready_queue_deq(void);

void lock_queue_enq(struct mutexlock *lock, TCB *thread);
TCB *lock_queue_deq(struct mutexlock *lock);

void cv_queue_enq(struct condvar *cv, TCB *thread);
TCB *cv_queue_deq(struct condvar *cv);

TCB *find_thread(int thread_id);

TCB *create_tcb(int thread_id, int is_main);

#endif


