# Team 06: two machines and the fair demo

## 1. Two machines (do this once before the fair)

We use **Option 2** from Details 2 §6: one laptop, two Ubuntu VMs. Machine A runs the server, machine B runs a worker.

On **both** machines:

    sudo apt update && sudo apt install -y build-essential git netcat-openbsd
    git clone https://github.com/University-OS-Team/Team-06.git
    cd Team-06
    git log -1          # must show the commit we uploaded
    make

On **A** (server), find its address:

    ip a                # ignore lo; under the other interface: inet 192.168.x.y/24

Check that B can reach A:

    ping -c 2 <A's address>          # on B

Start:

    ./server 5000                                   # on A
    ./worker <A's address> 5000 1                   # on B, never 127.0.0.1

The server should print `server: worker registered ...`.

If B cannot reach A: both VMs must be on the same network (VirtualBox/UTM: "Bridged" or the same "NAT network"; OrbStack/Multipass machines see each other by default), and no firewall may block port 5000 (`sudo ufw allow 5000/tcp` on A if ufw is on).

## 2. The demo (1–2 minutes, screens of A and B shared)

    # A and B: show the addresses
    ip a

    # A: server       B: worker
    ./server 5000     ./worker <A's address> 5000 1

    # A (second terminal): a job across the two machines
    C="./client 127.0.0.1 5000"
    id=$($C submit "echo hello from the worker" 10); echo $id
    $C status $id          # <id> DONE 0
    $C fetch $id           # hello from the worker

    # the crash: kill -9 the server in the middle of a job
    id=$($C submit "sleep 5; echo survived" 30); sleep 1
    $C status $id          # <id> RUNNING
    pkill -9 -x server     # (or kill -9 <server pid>)
    ./server 5000          # start it again on A, in the first terminal
    # on B: the worker exited when the server died; start it again:
    ./worker <A's address> 5000 1
    # back on A, about 8 s later:
    $C status $id          # <id> DONE 0   (it was RUNNING, went back to QUEUED, ran again)
    $C fetch $id           # survived
    D=$($C submit "echo d" 10); echo $D    # new id, continues after the old ones

## 3. Things the examiner may ask us to do live

- Kill the worker mid-job (`kill -9` on B): the job goes back to QUEUED; start the worker again and it finishes.
- Eight clients at once:
  `for i in $(seq 8); do $C submit "sleep 2" 10 & done; wait`
- Restart the worker with another K: `./worker <A's address> 5000 2`, two jobs run at once.
- Switch the policy: `kill -USR1 $(pgrep -x server)` (FIFO), `kill -USR2 ...` (priority with aging).

## 4. Before our slot

- A and B running, both in the call, screens shared.
- On both: `git log -1` shows the uploaded commit, `make` done.
- Everyone joins under their own name, **camera on** (absent = zero).
