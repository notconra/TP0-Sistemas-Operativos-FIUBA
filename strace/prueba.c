#include <unistd.h>
#include <fcntl.h>

int main() {
    int fd = open("escrito_por_prueba.txt", O_CREAT | O_WRONLY, 0644);
    write(fd, "contenido del archivo creado por el binario de prueba 'prueba.c'\n", 5);
    close(fd);
    return 0;
}
