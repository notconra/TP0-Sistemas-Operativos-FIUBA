#ifndef NARGS
#define NARGS 4
#endif
#include <stdio.h>
#include <unistd.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>

#define EXIT_ERROR 1
#define EXIT 0

void
ejecutar_comando(char *comando, char *args[], int nargs)
{
	args[nargs + 1] = NULL;
	int pid = fork();
	if (pid == 0) {
		execvp(comando, args);
		fprintf(stderr, "error al hacer un execvp\n");
		exit(EXIT_ERROR);
	} else if (pid > 0) {
		wait(NULL);
	} else {
		fprintf(stderr, "error existente en el proceso de fork\n");
		exit(EXIT_ERROR);
	}
}

int
main(int argc, char *argv[])
{
	if (argc != 2) {
		fprintf(stderr, "la cantidad de argumentos pasados es erronea, se esperaba 1 argumento y se recibieron %i\n", argc);
		exit(EXIT_ERROR);
	}
	char *comando = argv[1];
	char *linea = NULL;
	size_t largo_linea = 0;
	int caracteres_leidos;
	char *args[NARGS + 2] = { 0 };
	args[0] = comando;
	int cant_args = 1;

	while ((caracteres_leidos = getline(&linea, &largo_linea, stdin)) != -1) {
		if (linea[caracteres_leidos - 1] == '\n') {
			linea[caracteres_leidos - 1] = '\0';
		}
		args[cant_args] = strdup(linea);
		if (!args[cant_args]) {
			perror("strdup");
			exit(EXIT_ERROR);
		}

		cant_args++;
		if (cant_args == NARGS + 1) {
			ejecutar_comando(comando, args, cant_args - 1);
			for (int i = 1; i < cant_args; i++) {
				free(args[i]);
				args[i] = NULL;
			}
			cant_args = 1;
		}
	}
	if (cant_args > 1) {
		args[cant_args] = NULL;
		ejecutar_comando(comando, args, cant_args - 1);
		for (int i = 1; i < cant_args; i++) {
			free(args[i]);
			args[i] = NULL;
		}
	}

	free(linea);
	return 0;
}