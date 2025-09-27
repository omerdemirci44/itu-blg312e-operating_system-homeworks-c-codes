#include <stdio.h>   // Standard I/O functions
#include <stdlib.h>  // For atoi, etc.
#include <unistd.h>  // For getpid and sleep

int main(int argc, char *argv[])
{
    // Check if execution time argument is provided
    if (argc < 2) {
        fprintf(stderr, "Usage: %s <execution_time>\n", argv[0]);
        return 1;
    }

    // Convert the argument to an integer for execution time
    int exec_time = atoi(argv[1]);

    // Simulate the job running for 'exec_time' seconds
    for (int i = 0; i < exec_time; i++) {
        printf("Job (PID=%d): running second %d/%d\n", getpid(), i+1, exec_time);
        sleep(1);  // Wait 1 second
    }

    // Once the loop finishes, the job is considered completed
    printf("Job (PID=%d): completed.\n", getpid());
    return 0;
}
