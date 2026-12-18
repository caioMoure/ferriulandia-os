# FerrIULândia – Client–Server Trading Platform in C

Individual project for the **Operating Systems** course of the BSc in Computer Engineering at ISCTE – University Institute of Lisbon (2025/2026).

FerrIULândia simulates an automated scrap-metal recycling centre where clients buy and sell materials. Each material has a price per kg and a maximum stock, and orders that exceed the stock limits are rejected.

The project was built in 5 stages. This repository contains the final stage (2d).

| Stage | What it covers |
|---|---|
| 1 | Bash scripts for material and sales records, statistics reports and a daily maintenance job scheduled with cron |
| 2a | Client and server in C exchanging requests through binary files |
| 2b | A dedicated server process per client (`fork`), FIFOs and signals (`SIGUSR1`, `SIGUSR2`, `SIGALRM`, `SIGCHLD`, `SIGINT`) |
| 2c | System V message queues between client and server |
| 2d | System V shared memory for stocks and requests, semaphores protecting the critical sections, and reading an external shared-memory segment (key `0xCAFE`) |

## Files

- `servidor.c` – server: start-up, request handling, dedicated server processes, shared memory, semaphores and shutdown (~1,400 lines)
- `cliente.c` – client: builds a transaction order, sends it to the server and waits for the response (~570 lines)
- `common.h` – shared data structures (provided by the course)

## Technologies

C · Linux · POSIX signals · FIFOs · System V IPC (message queues, shared memory, semaphores)

## Note

The code was written on top of templates provided by the course teaching team (`common.h` and the `so_success`/`so_error` macros from `so_utils.h`). It was developed and tested on the university's Linux server, so it will not compile elsewhere without that `so_utils.h` header.
