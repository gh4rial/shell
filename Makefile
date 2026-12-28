CC = gcc
CFLAGS = -Wall -Wextra -pedantic -std=c11 -g3

shell: shell.c
	$(CC) -o exe/shell shell.c $(CFLAGS)
