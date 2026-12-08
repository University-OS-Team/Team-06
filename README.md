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

## How to contribute

Repository: https://github.com/University-OS-Team/Team-06

Branch names: `munisa-protocol`, `behruz-scheduler`, `aziza-worker`, `nurullo-journal`, `javohir-ops`, `ozodbek-tests`.

Every work session:

    git checkout main && git pull        # get everyone's merged work
    git checkout <your-branch>           # first time: git checkout -b <your-branch>
    git merge main                       # bring your branch up to date
    make                                 # must build
    git add src/<your-file>.c            # add files by name
    git commit -m "part: what changed, see #N"
    git push -u origin <your-branch>     # later pushes: git push

Then open a pull request with `Closes #N` in the description. Merge only when `make` builds.

Rules:
- `main` must always build.
- Never commit `server`, `worker`, `client`, `jobs.log` or `out/`.
- Never change `src/journal.h`.
- Every commit message names a card (`see #N` or `closes #N`).
