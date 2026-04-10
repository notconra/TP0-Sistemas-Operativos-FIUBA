#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/wait.h>

#define LECTURA 0
#define ESCRITURA 1
#define PIPE_LENGHT 2
#define EXIT_ERROR 1
#define EXIT_CORRECTO 0
#define CANT_MINIMA_ARGUMENTOS 2
#define VALOR_MINIMO_PRIMO 2
#define NUMERO_CALCULAR 1

const int PRIMO_INICIAL = 2;

void
filtrar_primos(int fds_izquierda)
{
	int primo = 0;
	int primo_leido = read(fds_izquierda, &primo, sizeof primo);
	if (primo_leido == 0) {
		close(fds_izquierda);
		exit(EXIT_CORRECTO);
	}

	printf("primo %d\n", primo);

	int fds_derecha[PIPE_LENGHT];
	int pipe_prim = pipe(fds_derecha);

	if (pipe_prim < 0) {
		printf("error existente en el proceso de pipe");
		exit(EXIT_ERROR);
	}

	int pid = fork();

	if (pid == 0) {
		close(fds_derecha[ESCRITURA]);
		close(fds_izquierda);
		filtrar_primos(fds_derecha[LECTURA]);
	} else if (pid > 0) {
		close(fds_derecha[LECTURA]);

		int num;
		while ((primo_leido = read(fds_izquierda, &num, sizeof num)) > 0) {
			if (num % primo != 0) {
				if (write(fds_derecha[ESCRITURA], &num, sizeof num) < 0) {
    				perror("write");
    				close(fds_derecha[ESCRITURA]);
    				close(fds_izquierda);
    				exit(EXIT_ERROR);
				}

			}
		}

		close(fds_izquierda);
		close(fds_derecha[ESCRITURA]);
		wait(NULL);
		exit(EXIT_CORRECTO);
	}
}


int
main(int argc, char *argv[])
{
	if (argc < CANT_MINIMA_ARGUMENTOS) {
		fprintf(stderr, "uso: %s <n>\n", argv[0]);
		return EXIT_ERROR;
	}

	int n = atoi(argv[NUMERO_CALCULAR]);
	if (n < VALOR_MINIMO_PRIMO) {
		fprintf(stderr, "el numero debe ser >= %d\n", VALOR_MINIMO_PRIMO);
		return EXIT_ERROR;
	}

	int fds[PIPE_LENGHT];
	if (pipe(fds) < 0) {
		perror("pipe");
		return EXIT_ERROR;
	}

	int pid = fork();
	if (pid == 0) {
		close(fds[ESCRITURA]);
		filtrar_primos(fds[LECTURA]);
	} else {
		close(fds[LECTURA]);
		for (int i = VALOR_MINIMO_PRIMO; i <= n; i++) {
			if (write(fds[ESCRITURA], &i, sizeof i) < 0) {
    			perror("write");
    			close(fds[ESCRITURA]);
    			close(fds[LECTURA]);
    			exit(EXIT_ERROR);
			}
		}
		close(fds[ESCRITURA]);
		wait(NULL);
	}

	return EXIT_CORRECTO;
}