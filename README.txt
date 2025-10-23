Dwight Taylor

Project Description: This is the implementation of the round-robin scheduler. 
This program manages multiple child processes, each running at an alloted quatum 
before switching to the next process.

How to Run:

Run 'make' to compile

$ make

This creates the 'schedule' executable and two test programs.

Then

./schdule quantum prog1 [args] [: prog2 [args]]

Example:
./schdule 1000 ./two 3 : ./two 5

This runs two instances on the 'two' program with different args, each gets 
1000 ms to run.

Implementation Details:

Signal Handling -> Used SIGALRM to track quatum expiration
                -> Used SIGCHLD to see when child processes change state

Process Management -> All forked processes at start immediately were stopped
                   -> Processes are scheduled
                   Each process gets full quantum