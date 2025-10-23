#ifndef SCHEDULE_H
#define SCHEDULE_H

#include <sys/types.h>

/*constants*/
#define MAX_PROCESSES 100
#define MAX_ARGUMENTS 10

/*process strcuture*/
typedef struct {
    char *prog_name; /*command/prgram name*/
    char **args; /*array of args*/
    pid_t pid; /*process ID*/
    int active; /*true is process still running, false if terminated*/
} Process;

/*functions*/
void handle_alarm(int sig);
void handle_sigchild(int sig);
void timer_setup(int ms);
void timer_stop(void);
int parse_args(int argc, char *argv[]);
void begin_process(int index);
int get_next_process(void);
void check_children(void);
void schedule(void);
void clean(void);

#endif /*SCHEDULE_H*/