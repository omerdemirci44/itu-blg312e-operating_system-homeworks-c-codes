Process Scheduler Project (BLG312E)
Project Description
This project implements a preemptive priority-based process scheduler using fork(), exec(), and UNIX signals (SIGSTOP, SIGCONT). The scheduler manages multiple processes, providing fair CPU time based on priority, arrival times, and execution durations.

Files Included
scheduler.c: Main scheduling algorithm.

job_exec.c: Simulates job execution.

Makefile: For compiling the programs.

Dockerfile: Containerized environment configuration.

jobs.txt: Input file specifying jobs and scheduling parameters.

Compilation and Running Instructions
Step 1: Build Docker Image
Open a terminal and run:
```
docker build -t scheduler .
```

Step 2: Run Docker Container
Option A: Run normally (logs inside the container)

docker run --rm scheduler
Option B: Run with log files saved directly to host (recommended)
On Windows (PowerShell):
docker run --rm -v ${pwd}:/scheduler scheduler
On Linux/MacOS:
docker run --rm -v $(pwd):/scheduler scheduler
After execution, scheduler.log will be generated in your local project directory.

Option C: Using docker cp to copy logs (alternative method)
If you ran the container without bind mount, you could extract logs afterwards as follows:

Run the container in detached mode (no --rm):
docker run -d --name mySched scheduler
Wait for execution to complete:
docker wait mySched
Copy log from container to your host:
docker cp mySched:/scheduler/scheduler.log .
Remove container after copying logs:
docker rm mySched
Checking the Logs
View the log file using:
cat scheduler.log
or (on Windows PowerShell):
```Get-Content .\scheduler.log```
Additional Notes
Ensure Docker is running before starting.

Modify jobs.txt to test different scheduling scenarios and verify correctness.