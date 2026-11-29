# Team 06 - Protocol page

This is the list of messages our three programs (client, server, worker) send to each other.

## General rules

- One message = one line. Every line ends with `\n`.
- A line is not longer than 4095 characters.
- Fields are separated by one space.
- The command is always the LAST field, so it can have spaces inside (like `echo hello world`).
- A command is at most 4000 bytes and has no newline inside. The journal line adds the id, timeout and priority in front of it, and `journal.h` refuses lines longer than 4095 bytes.
- Job ids look like `T06-7`.

## Client to server

The client sends one request, gets one answer and closes the connection.

The server's answer is exactly the line the client prints. The client prints it as it is and only chooses the exit code from it.

| Client sends | Server answers | Client prints | Exit code |
|---|---|---|---|
| `SUBMIT <timeout> <priority> <command>` | `OK <id>` | `<id>` | 0 |
| | `ERR <reason>` | `ERR <reason>` on stderr | 1 |
| `STATUS <id>` | `<id> QUEUED`, `<id> RUNNING`, `<id> DONE <code>`, `<id> KILLED TIMEOUT`, `<id> KILLED SIGNAL <n>` or `<id> CANCELLED` | the same line | 0 |
| | `<id> UNKNOWN` | the same line | 2 |
| `CANCEL <id>` | `<id> CANCELLED` | the same line | 0 |
| | `<id> ALREADY FINISHED` | the same line | 1 |
| | `<id> UNKNOWN` | the same line | 2 |
| `FETCH <id>` | `DATA <n>` and then n bytes | the n bytes, nothing added | 0 |
| | `<id> NOT FINISHED` | the same line on stderr, nothing on stdout | 1 |
| | `<id> UNKNOWN` | the same line | 2 |

Notes:
- For SUBMIT the timeout must be at least 1 and the priority from 0 to 9, if not the server sends `ERR`.
- If the user gives no priority, the client sends `0`.
- A command longer than 4000 bytes, or with a newline inside, gets `ERR`.
- The server sends `OK <id>` only AFTER the job is saved in the table and in jobs.log.
- `UNKNOWN` repeats the id exactly as the client sent it (for example `T06-99999 UNKNOWN`).
- If we get any other request the server answers `ERR <reason>`.
- A client that cannot connect prints `client: cannot connect to <host>:<port>` on stderr and exits with 3.

## How the answer of fetch ends

The output of a job can have many lines, or no newline at the end, so we can not use `\n` as the end. We use a length instead:

```
DATA 523
<exactly 523 bytes>
```

The client reads the number, then reads exactly that many bytes and stops. If the job printed nothing (for example it was cancelled before it ran) the answer is `DATA 0`.

We keep at most the first 64 KiB (65536 bytes) of a job's output. Anything after that is cut, and the report says so.

## Worker and server

The worker connects to the server and stays connected.

| Message | Who sends it | What happens next |
|---|---|---|
| `HELLO <K>` | worker, always the first line | server saves that this worker has K free slots |
| `JOB <id> <timeout> <command>` | server | worker runs it and later sends RESULT |
| `CANCEL <id>` | server | worker kills the job and sends RESULT with CANCELLED |
| `RESULT <id> <status> <len>` + `\n` + `<len>` bytes of output | worker | server saves the output, then gives the slot back |

The status can be `DONE <code>`, `KILLED SIGNAL <n>`, `KILLED TIMEOUT` or `CANCELLED`. It has spaces inside, so to read a RESULT line: the first word is RESULT, the second word is the id, the LAST word is the length, and everything in the middle is the status.

`<len>` is at most 65536 (the 64 KiB limit above).

Example:
```
RESULT T06-7 DONE 0 6
hello
```
(the output `hello\n` is 6 bytes)

If a worker's connection closes (it crashed or was killed), there is no message: the server sees the closed connection, and every job that was RUNNING on that worker goes back to QUEUED and runs again on a free worker.
