all: scheduler job_exec

scheduler: scheduler.c
	gcc -o scheduler scheduler.c

job_exec: job_exec.c
	gcc -o job_exec job_exec.c

clean:
	rm -f scheduler job_exec scheduler.log
