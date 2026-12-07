# SOC 3010 Term Project - Section 4, Team 06

Job runner in C: client, server, worker.
Team leader: Munisa

| Component               | Owner   |
|-------------------------|---------|
| Protocol and client     | Munisa  |
| Scheduler and policy    | Behruz  |
| Worker and limits       | Aziza   |
| Durability and recovery | Nurullo |
| Operations and report   | Javohir |
| Testing and load        | Ozodbek |

## Build
     make

## Run
    ./server 5000
    ./worker <server-ip> 5000 1
    ./client <server-ip> 5000 status T06-1
