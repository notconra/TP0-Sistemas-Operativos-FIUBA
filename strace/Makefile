CC = gcc
CFLAGS = -Wall -Wextra -g

STRACE_BIN = strace
PRUEBA_BIN = prueba
STRACE_SRC = strace.c
PRUEBA_SRC = prueba.c
STRACE_OBJ = strace.o
PRUEBA_OBJ = prueba.o

all: $(STRACE_BIN) $(PRUEBA_BIN)

$(STRACE_BIN): $(STRACE_OBJ) syscallent.h
	$(CC) $(CFLAGS) -o $(STRACE_BIN) $(STRACE_OBJ)

$(PRUEBA_BIN): $(PRUEBA_OBJ)
	$(CC) $(CFLAGS) -o $(PRUEBA_BIN) $(PRUEBA_OBJ)

%.o: %.c
	$(CC) $(CFLAGS) -c $<

test: $(STRACE_BIN) $(PRUEBA_BIN)
	@echo ">>> Ejecutando prueba con strace propio:"
	./$(STRACE_BIN) ./$(PRUEBA_BIN)

clean:
	rm -f *.o $(STRACE_BIN) $(PRUEBA_BIN)
