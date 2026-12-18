CC     = gcc
CFLAGS = -Wall -pthread

SERVER_SRC = src/server.c src/protocol.c src/scheduler.c src/policy.c src/recovery.c src/client_handler.c src/job_manager.c src/worker_result.c
WORKER_SRC = src/worker.c src/protocol.c
CLIENT_SRC = src/client.c src/protocol.c
HEADERS    = $(wildcard src/*.h)

PROGRAMS = $(foreach p,server worker client,$(if $(wildcard src/$(p).c),$(p)))

all: $(PROGRAMS)

server: $(SERVER_SRC) $(HEADERS)
	$(CC) $(CFLAGS) -o server $(SERVER_SRC)

worker: $(WORKER_SRC) $(HEADERS)
	$(CC) $(CFLAGS) -o worker $(WORKER_SRC)

client: $(CLIENT_SRC) $(HEADERS)
	$(CC) $(CFLAGS) -o client $(CLIENT_SRC)

clean:
	rm -f server worker client

.PHONY: all clean
