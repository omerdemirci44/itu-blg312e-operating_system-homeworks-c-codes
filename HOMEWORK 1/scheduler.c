#include <stdio.h>      // Standard I/O library
#include <stdlib.h>     // For exit, atoi, etc.
#include <unistd.h>     // For fork, sleep, exec, etc.
#include <signal.h>     // For signal handling (SIGSTOP, SIGCONT)
#include <string.h>     // For strcpy, strcmp, etc.
#include <sys/types.h>  // For pid_t, etc.
#include <sys/wait.h>   // For waitpid
#include <time.h>       // For timestamp in logs

// Structure to hold job/task information
typedef struct {
    char name[64];      // Job name
    int arrival;        // Arrival time of the job
    int priority;       // Priority value (lower = higher priority)
    int exec_time;      // Total execution time required
    int remaining;      // Remaining execution time
    pid_t pid;          // Process ID after fork
    int started;        // Flag to indicate if the job has started
    int finished;       // Flag to indicate if the job is finished
    int index;          // Original index in the input
} Job;

// Global array of jobs
Job jobs[100];
int n = 0;              // Number of jobs
int timeSlice;          // Time quantum for scheduling
int currentTime = 0;    // Simulated current time
int allDone = 0;        // Flag to check if all jobs are done
FILE *logf;             // File pointer for the log file

// Logs an event with a timestamp
void logEvent(const char *msg) {
    time_t now = time(NULL);
    struct tm *t = localtime(&now);
    char buf[64];
    strftime(buf, sizeof(buf), "[%Y-%m-%d %H:%M:%S]", t);
    fprintf(logf, "%s [INFO] %s\n", buf, msg);
    fflush(logf);
}

// Checks if all jobs have finished execution
int allFinished() {
    int i;
    for(i=0; i<n; i++) {
        if(!jobs[i].finished) return 0;
    }
    return 1;
}

// Checks if a job can run at the current time (arrival time must be <= currentTime, and not finished)
int canRun(int idx) {
    if(jobs[idx].finished) return 0;
    if(jobs[idx].arrival > currentTime) return 0;
    return 1;
}

// Picks the next job according to priority, arrival, remaining time, and index
// 'exclude' is used to skip the previously running job if there is another available
int pickNextJob(int exclude) {
    int i;
    int best = -1;
    for(i=0;i<n;i++){
        if(!canRun(i)) continue;
        if(i == exclude && !allFinished()) continue;
        if(best < 0) best = i;
        else {
            // Compare priority first (lower is better)
            if(jobs[i].priority < jobs[best].priority) best = i;
            // If equal priority, compare arrival
            else if(jobs[i].priority == jobs[best].priority) {
                if(jobs[i].arrival < jobs[best].arrival) best = i;
                // If same arrival, compare remaining time
                else if(jobs[i].arrival == jobs[best].arrival) {
                    if(jobs[i].remaining < jobs[best].remaining) best = i;
                    // If same remaining time, compare index (earlier in input goes first)
                    else if(jobs[i].remaining == jobs[best].remaining) {
                        if(jobs[i].index < jobs[best].index) best = i;
                    }
                }
            }
        }
    }
    return best;
}

// Main function: implements the scheduler loop
int main() {
    // Open the log file in write mode
    logf = fopen("scheduler.log","w");
    if(!logf) return 1;

    // Open and read jobs.txt
    FILE *fp = fopen("jobs.txt","r");
    if(!fp) {
        logEvent("Cannot open jobs.txt");
        fclose(logf);
        return 1;
    }

    // Read the "TimeSlice" line first
    char dummy[32];
    fscanf(fp, "%s %d", dummy, &timeSlice);

    // Read each job's information
    while(fscanf(fp, "%s", jobs[n].name)==1) {
        fscanf(fp, "%d %d %d", &jobs[n].arrival, &jobs[n].priority, &jobs[n].exec_time);
        jobs[n].remaining = jobs[n].exec_time;
        jobs[n].pid = -1;
        jobs[n].started = 0;
        jobs[n].finished = 0;
        jobs[n].index = n;
        n++;
    }
    fclose(fp);

    int running = -1;   // Index of the currently running job
    int runTime = 0;    // How many seconds the current job has run in this time slice

    // Scheduler loop
    while(!allDone) {
        // If no job is running, or the current job finished, or we exceeded timeSlice
        if(running<0 || jobs[running].finished || runTime>=timeSlice) {
            // If the old job still not finished, preempt it
            if(running>=0 && !jobs[running].finished) {
                char msg[128];
                sprintf(msg, "%s ran for %d seconds. Time slice expired - Sending SIGSTOP", jobs[running].name, runTime);
                logEvent(msg);
                kill(jobs[running].pid, SIGSTOP);
            }

            int old = running;
            running = pickNextJob(running);

            // If no next job found, check if all are done
            if(running<0) {
                if(allFinished()) break;
            } else {
                // If the chosen job has never started, fork and exec it
                if(!jobs[running].started) {
                    pid_t cpid = fork();
                    if(cpid==0) {
                        char etime[16];
                        sprintf(etime, "%d", jobs[running].exec_time);
                        execl("./job_exec", "./job_exec", etime, NULL);
                        exit(0);
                    } else {
                        jobs[running].pid = cpid;
                        jobs[running].started = 1;
                        char msg[128];
                        sprintf(msg, "Forking new process for %s", jobs[running].name);
                        logEvent(msg);
                        sprintf(msg, "Executing %s (PID: %d) using exec", jobs[running].name, cpid);
                        logEvent(msg);
                    }
                } 
                // Else if it was already started, resume with SIGCONT
                else {
                    char msg[128];
                    sprintf(msg, "Resuming %s (PID: %d) - SIGCONT", jobs[running].name, jobs[running].pid);
                    logEvent(msg);
                    kill(jobs[running].pid, SIGCONT);
                }
            }
            runTime = 0;
        }

        // Simulate 1 second passing
        sleep(1);

        // If there is a running job, decrement remaining time
        if(running>=0 && !jobs[running].finished && jobs[running].pid>0) {
            jobs[running].remaining--;
            runTime++;
            // If remaining time is 0, job finished
            if(jobs[running].remaining<=0) {
                jobs[running].finished = 1;
                char msg[128];
                sprintf(msg, "%s completed execution. Terminating (PID: %d)", jobs[running].name, jobs[running].pid);
                logEvent(msg);
                waitpid(jobs[running].pid, NULL, 0);
                running = -1;
                runTime = 0;
            }
        }

        // Increase global time
        currentTime++;
        // Check if all jobs are done
        allDone = allFinished();
    }

    // Close the log file
    fclose(logf);
    return 0;
}
