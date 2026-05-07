Author: Kellen Grossenbacher
Course: CPSC 3220
Date: Mar 8, 2026
Project: Project 2


Description:

This is my user thread library project similar to the pthreads API (kernel level) that allows you to create and manage
threads at the user level. Also supports the use of locks and condition variables as synchronization primitives.

DESIGN:

- makefile: automated building of source files and cleaning
- mythreads.h/c: Thread lifecycle and synchronization primitive implementations
- threadStructs.h/c: Internal data structures (TCB, ready queue, lock/CV queues)

REFERENCES:
https://users.ece.utexas.edu/~adnan/gdb-refcard.pdf
https://man7.org/linux/man-pages/man3/getcontext.3.html 
https://man7.org/linux/man-pages/man3/makecontext.3.html
https://man7.org/linux/man-pages/man2/setcontext.2.html
https://man7.org/linux/man-pages/man3/memset.3.html
https://pubs.opengroup.org/onlinepubs/7908799/xsh/ucontext.h.html
https://www.geeksforgeeks.org/c/thread-functions-in-c-c/


KNOWN PROBLEMS:

There were many problems that I encountered throughout the process of implementing my user thread library.
The biggest problem I had to fix was the scheduling of my threads when using a queue to manage the threads.
I had to switch the way I was enqueueing newly created threads so that they would have priority due to 
project doc specification and expected test output.

The main problem I am still encountering is with my preemptive functionality. I am currently failing the second
preemptive test on the autograder. The out put from the autograder states that my test is not passing, thus it doesn't 
complete in the alotted time (7 seconds). Because it passes the longer preemption test (100 us) but not the shorter one (10 us),
I think I still have some windows in my code that either shouldn't be getting interrupted
or not reenabling interrupts in time. Not completely sure, but it does bother my perfectionism side.