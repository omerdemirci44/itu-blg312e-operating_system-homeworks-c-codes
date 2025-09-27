This repository includes three homework projects for the Operating Systems (BLG312E) course:



HW1 – Preemptive Priority Scheduler:

A process scheduler implemented in C using fork/exec and UNIX signals. It selects processes based on priority, arrival time, and remaining execution time, logging all events to scheduler.log.



HW2 – Multithreaded Stock \& Payment Simulation:

A pthreads-based simulation that manages product stock and concurrent payments. It uses mutexes and condition variables to ensure safe concurrency, supports timeouts, and generates logs.



HW3 – MiniFS (User-Space File System):

A simplified file system built on disk.img with commands such as mkfs, mkdir, create, read, write, ls, delete, and rmdir. Includes a Makefile and test scripts.



Build \& Run



Each folder has its own Makefile:



cd hw1\_scheduler \&\& make \&\& ./scheduler jobs.txt

cd hw2\_stock\_payment \&\& make \&\& ./stock\_payment\_sim input.txt

cd hw3\_minifs \&\& make \&\& ./mini\_fs mkfs



Structure

hw1\_scheduler/     # Scheduler implementation

hw2\_stock\_payment/ # Multithreaded stock/payment system

hw3\_minifs/        # MiniFS file system

README.md



Notes



Tested on Linux/WSL2.



Temporary files (\*.log, disk.img, etc.) are excluded via .gitignore.



For reproducibility, HW3 can also be built inside Docker with Ubuntu 22.04.

