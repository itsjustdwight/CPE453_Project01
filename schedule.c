#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <sys/time.h>
#include <errno.h>
#include "schedule.h"

/*glob vars for sig handling*/
static volatile sig_atomic_t expired_timer = 0;
static volatile sig_atomic_t changed_child = 0;
static Process *processes = NULL;
static int num_processes = 0;
static int curr_process = 0;
static int active_process = 0;
static int quantum = 0; /*in milliseconds*/

/*sig handle for SIGALRM*/
void alarm_handler(int sig) {
    expired_timer = 1;
}

/*sig handler for SIGCHLD*/
void sigchld_handler(int sig) {
    changed_child = 1;
}

/*interval timer*/
void timer_setup(int ms) {
    struct itimerval timer;
    timer.it_value.tv_sec = ms / 1000;
    timer.it_value.tv_usec = (ms % 1000) * 1000;
    timer.it_interval.tv_sec = 0;
    timer.it_interval.tv_usec = 0;
    
    if (setitimer(ITIMER_REAL, &timer, NULL) == -1) {
        perror("setitimer");
        exit(1);
    }
}

/* Stop the timer */
void timer_stop() {
    struct itimerval timer;
    memset(&timer, 0, sizeof(timer));
    setitimer(ITIMER_REAL, &timer, NULL);
}

/* Parse command line arguments */
int parse_args(int argc, char *argv[]) {
    int i, j;
    /*int prog_start = 2;  First program starts at argv[2] */
    int arg_count = 0;
    Process *current_proc = NULL;
    
    /* Count processes (separated by colons with spaces) */
    num_processes = 1;  /* At least one process */
    for (i = 2; i < argc; i++) {
        if (strcmp(argv[i], ":") == 0) {
            num_processes++;
        }
    }
    
    /* Allocate memory for processes */
    processes = (Process *)calloc(num_processes, sizeof(Process));
    if (processes == NULL) {
        perror("malloc");
        return -1;
    }
    
    /* Parse each process and its arguments */
    int proc_idx = 0;
    i = 2;
    while (i < argc && proc_idx < num_processes) {
        current_proc = &processes[proc_idx];
        current_proc->active = 1;
        current_proc->pid = 0;
        
        /* First element is the program name */
        current_proc->prog_name = argv[i];
        
        /* Count arguments for this process */
        arg_count = 0;
        j = i + 1;
        while (j < argc && strcmp(argv[j], ":") != 0) {
            arg_count++;
            j++;
        }
        
        /* Allocate args array (program name + arguments + NULL) */
        current_proc->args = (char **)malloc((arg_count + 2) * sizeof(char *));
        if (current_proc->args == NULL) {
            perror("malloc");
            return -1;
        }
        
        /* Set up arguments */
        current_proc->args[0] = argv[i];
        for (int k = 0; k < arg_count; k++) {
            current_proc->args[k + 1] = argv[i + 1 + k];
        }
        current_proc->args[arg_count + 1] = NULL;
        
        proc_idx++;
        i = j + 1;  /* Skip the colon */
    }
    
    active_process = num_processes;
    return 0;
}

/* Fork and execute a process */
void begin_process(int idx) {
    pid_t pid = fork();
    
    if (pid < 0) {
        perror("fork");
        exit(1);
    } else if (pid == 0) {
        /* Child process */
        /* Wait for SIGCONT before executing */
        raise(SIGSTOP);
        
        /* Execute the program */
        execvp(processes[idx].prog_name, processes[idx].args);
        
        /* If we get here, exec failed */
        perror(processes[idx].prog_name);
        exit(1);
    } else {
        /* Parent process */
        processes[idx].pid = pid;
        
        /* Wait for child to stop itself */
        int status;
        waitpid(pid, &status, WUNTRACED);
    }
}

/* Find next active process in round-robin order */
int get_next_process() {
    int start = curr_process;
    
    do {
        curr_process = (curr_process + 1) % num_processes;
        if (processes[curr_process].active) {
            return curr_process;
        }
    } while (curr_process != start);
    
    return -1;  /* No active processes */
}

/* Check if a child has terminated or stopped */
void check_children() {
    int status;
    pid_t pid;
    
    while ((pid = waitpid(-1, &status, WNOHANG | WUNTRACED)) > 0) {
        /* Find which process this is */
        for (int i = 0; i < num_processes; i++) {
            if (processes[i].pid == pid) {
                if (WIFEXITED(status) || WIFSIGNALED(status)) {
                    /* Process terminated */
                    processes[i].active = 0;
                    active_process--;
                } else if (WIFSTOPPED(status)) {
                    /* Process stopped (should already be handled) */
                }
                break;
            }
        }
    }
}

/* Main scheduling loop */
void schedule() {
    int current = -1;
    
    while (active_process > 0) {
        /* Get next process to run */
        current = get_next_process();
        if (current == -1) {
            break;  /* No active processes */
        }
        
        /* Reset flags */
        expired_timer = 0;
        changed_child = 0;
        
        /* Start the process */
        kill(processes[current].pid, SIGCONT);
        
        /* Set timer for quantum */
        timer_setup(quantum);
        
        /* Wait for timer or child status change */
        while (!expired_timer && !changed_child) {
            pause();
        }
        
        /* Stop the timer */
        timer_stop();
        
        /* Stop the current process if it's still running */
        if (processes[current].active) {
            kill(processes[current].pid, SIGSTOP);
            
            /* Wait for process to stop */
            int status;
            pid_t result = waitpid(processes[current].pid, &status, WUNTRACED | WNOHANG);
            
            if (result > 0) {
                if (WIFEXITED(status) || WIFSIGNALED(status)) {
                    processes[current].active = 0;
                    active_process--;
                }
            }
        }
        
        /* Check for any terminated children */
        if (changed_child) {
            check_children();
        }
    }
}

/* Clean up resources */
void clean() {
    for (int i = 0; i < num_processes; i++) {
        if (processes[i].args) {
            free(processes[i].args);
        }
    }
    if (processes) {
        free(processes);
    }
}

int main(int argc, char *argv[]) {
    /* Check minimum arguments */
    if (argc < 3) {
        fprintf(stderr, "Usage: %s quantum prog1 [args] [: prog2 [args] [: ...]]\n", argv[0]);
        exit(1);
    }
    
    /* Parse quantum */
    quantum = atoi(argv[1]);
    if (quantum <= 0) {
        fprintf(stderr, "Invalid quantum: %s\n", argv[1]);
        exit(1);
    }
    
    /* Set up signal handlers */
    struct sigaction sa_alarm, sa_child;
    
    memset(&sa_alarm, 0, sizeof(sa_alarm));
    sa_alarm.sa_handler = alarm_handler;
    sigemptyset(&sa_alarm.sa_mask);
    sa_alarm.sa_flags = 0;
    
    memset(&sa_child, 0, sizeof(sa_child));
    sa_child.sa_handler = sigchld_handler;
    sigemptyset(&sa_child.sa_mask);
    sa_child.sa_flags = SA_RESTART;
    
    if (sigaction(SIGALRM, &sa_alarm, NULL) == -1) {
        perror("sigaction SIGALRM");
        exit(1);
    }
    
    if (sigaction(SIGCHLD, &sa_child, NULL) == -1) {
        perror("sigaction SIGCHLD");
        exit(1);
    }
    
    /* Parse command line arguments */
    if (parse_args(argc, argv) < 0) {
        exit(1);
    }
    
    /* Launch all processes (they will stop themselves) */
    for (int i = 0; i < num_processes; i++) {
        begin_process(i);
    }
    
    /* Start scheduling */
    schedule();
    
    /* Clean up */
    clean();
    
    return 0;
}