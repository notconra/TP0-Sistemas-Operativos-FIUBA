## Parte 1

La herramienta ****strace**** permite observar todas las llamadas al sistema (syscalls) que realiza un proceso mientras se ejecuta. Es útil para entender cómo interactúa un programa de espacio de usuario con el kernel, y resulta fundamental para tareas de depuración, análisis de comportamiento y estudio del funcionamiento interno de los comandos del sistema.
Luego de revisar la documentación de **strace** y entender su formato de salida, se analizó el comportamiento de cuatro comandos de Unix: **ls**, **cat**, **touch** y **mkdir**. El objetivo fue identificar las syscalls más importantes que ejecuta cada uno y detectar patrones comunes en la inicialización y finalización de procesos.
A continuación se describen los resultados de cada caso.


### Patrón general en todos los comandos

Al ejecutar cualquier comando con **strace**, se observa siempre el mismo esquema básico:

##### Inicio: **execve**
En todos los casos, la ejecución comienza con la syscall:
execve("/usr/bin/<comando>", ["<comando>", ...], <env>) = 0
Esto provoca que el proceso actual sea reemplazado por el binario del comando solicitado.

##### Carga de librerías dinámicas
Después de **execve**, se ejecuta una larga serie de syscalls como:
openat
read
mmap
fstat
close
Estas llamadas no pertenecen a la lógica del comando en sí, sino al loader dinámico (ld-linux) y a la libc, que deben preparar el entorno de ejecución, abrir archivos de configuración, inicializar el heap, locales, memoria compartida, etc.

##### Finalización: **exit_group**
Todos los comandos finalizan con la syscall:
exit_group(0)
que indica que el proceso termina correctamente y libera sus recursos.


### Primer comando: ls

Salida parcial observada con **strace**:
execve("/bin/ls", ["ls"], ...) = 0
openat(AT_FDCWD, ".", O_RDONLY|...) = 3
getdents64(3, [...]) = 784
write(1, "archivo.txt\n", 12) = 12
close(3) = 0
Syscalls relevantes:
openat: abre el directorio actual.
getdents64: lee las entradas del directorio (archivos).
write: imprime la salida por pantalla.
Aunque ls es un comando sencillo para el usuario, internamente depende de la lectura de metadatos del sistema de archivos y realiza muchas más llamadas al sistema de las esperadas, la mayoría relacionadas a la inicialización del entorno.

### Segundo comando: **cat** archivo.txt

Salida parcial:
execve("/usr/bin/**cat**", ["**cat**", "archivo.txt"], ...) = 0
openat(AT_FDCWD, "archivo.txt", O_RDONLY) = 3
read(3, "Holaa\n", 131072) = 5
write(1, "Holaa\n", 5) = 5
close(3) = 0
Syscalls relevantes:
openat: abre el archivo solicitado.
read: lee su contenido.
write: imprime lo leído por stdout.
close: libera el file descriptor.
Este es un ejemplo donde la lógica del comando coincide casi exactamente con las syscalls observadas.

### Tercer comando: **touch** archivo.txt

Salida parcial:
execve("/usr/bin/**touch**", ["**touch**", "archivo.txt"], ...) = 0
openat(AT_FDCWD, "archivo.txt", O_WRONLY|O_CREAT|...) = 3
close(3) = 0
Syscalls relevantes:
openat: crea el archivo si no existe o actualiza su timestamp.
close: cierra el descriptor inmediatamente.
**touch** realiza solo estas operaciones. No lee ni escribe datos.

### Cuarto comando: **mkdir** dir1

Salida parcial:
execve("/usr/bin/**mkdir**", ["**mkdir**", "dir1"], ...) = 0
**mkdir**("dir1", 0777) = 0
close(1) = 0
close(2) = 0
exit_group(0)
Syscalls relevantes:
**mkdir**: crea un directorio nuevo.
Si ya existe, devuelve un error:
**mkdir**("dir1", 0777) = -1 EEXIST
Este comando es uno de los más directos: su lógica principal consiste en una única syscall.

### Llamadas inesperadas o no relacionadas a la lógica del comando

En todos los análisis aparecieron muchas más syscalls de las que conceptualmente pertenecen al comando. Esto se debe a:
Carga de bibliotecas dinámicas.
Lectura de archivos de configuración del sistema (/etc/locale, /etc/passwd, etc.).
Inicialización del espacio de direcciones (mmap, brk, mprotect).
Consultas de permisos y credenciales (uid, gid).
Estas operaciones son ejecutadas por el loader y por la libc, no por el programa en sí.

### Ejecución de **strace** sobre **strace**

Finalmente, se ejecutó:
**strace** **strace** ls
En las primeras líneas se observa:
execve("/usr/bin/**strace**", ["**strace**", "ls"], ...) = 0
ptrace(PTRACE_TRACEME, 0, NULL, NULL) = 0
wait4(-1, ..., 0, NULL) = ...
execve("/bin/ls", ["ls"], ...) = 0

**strace** utiliza internamente la syscall ptrace, que le permite interceptar cada entrada y salida de syscall realizada por el proceso que está monitoreando.

El funcionamiento se basa en un ciclo:

El proceso trazado (hijo) intenta ejecutar una syscall.

El kernel lo detiene con SIGTRAP.

**strace** (padre) detecta la detención usando wait4.

**strace** inspecciona los registros del hijo mediante ptrace(PTRACE_GETREGS).

**strace** imprime la syscall y el valor de retorno.

Vuelve a ejecutar el hijo con ptrace(PTRACE_SYSCALL).

Este ciclo se repite cientos de veces durante la ejecución de un programa sencillo, lo que explica la gran cantidad de líneas que aparecen al trazar cualquier comando.

### Conclusión

El uso de **strace** permite observar con precisión la interacción entre procesos de usuario y el kernel. Durante el análisis se comprobó que comandos simples como **ls**, **cat**, **touch** y **mkdir** involucran muchas más syscalls de las que conceptualmente les corresponden, debido a la inicialización del entorno de ejecución y la carga dinámica de librerías.

Además, analizar **strace** ejecutándose sobre sí mismo permitió comprender cómo utiliza ptrace y wait para interceptar cada syscall, alternando entre inspección y reanudación del proceso hijo.

Este estudio fue fundamental para poder implementar posteriormente una versión simplificada de **strace** utilizando los mismos mecanismos internos.


## Parte 2: 
A continuación, adjunto las salidas que obtuve al ejecutar ambas versiones del strace (la original, y la que implementé), con algunos comandos, para analizar las diferencias entre los dos.

### Primera prueba: strace ls vs. ./strace ls

#### La salida obtenida de `strace ls` fue:

```
execve("/usr/bin/ls", ["ls"], 0x7ffcf5a1c480 /* 51 vars */) = 0
brk(NULL)                               = 0x62500c7d2000
mmap(NULL, 8192, PROT_READ|PROT_WRITE, MAP_PRIVATE|MAP_ANONYMOUS, -1, 0) = 0x7f22a4cdc000
access("/etc/ld.so.preload", R_OK)      = -1 ENOENT (No existe el archivo o el directorio)
openat(AT_FDCWD, "/etc/ld.so.cache", O_RDONLY|O_CLOEXEC) = 3
fstat(3, {st_mode=S_IFREG|0644, st_size=75175, ...}) = 0
mmap(NULL, 75175, PROT_READ, MAP_PRIVATE, 3, 0) = 0x7f22a4cc9000
close(3)                                = 0
openat(AT_FDCWD, "/lib/x86_64-linux-gnu/libselinux.so.1", O_RDONLY|O_CLOEXEC) = 3
read(3, "\177ELF\2\1\1\0\0\0\0\0\0\0\0\0\3\0>\0\1\0\0\0\0\0\0\0\0\0\0\0"..., 832) = 832
fstat(3, {st_mode=S_IFREG|0644, st_size=174472, ...}) = 0
mmap(NULL, 181960, PROT_READ, MAP_PRIVATE|MAP_DENYWRITE, 3, 0) = 0x7f22a4c9c000
mmap(0x7f22a4ca2000, 118784, PROT_READ|PROT_EXEC, MAP_PRIVATE|MAP_FIXED|MAP_DENYWRITE, 3, 0x6000) = 0x7f22a4ca2000
mmap(0x7f22a4cbf000, 24576, PROT_READ, MAP_PRIVATE|MAP_FIXED|MAP_DENYWRITE, 3, 0x23000) = 0x7f22a4cbf000
mmap(0x7f22a4cc5000, 8192, PROT_READ|PROT_WRITE, MAP_PRIVATE|MAP_FIXED|MAP_DENYWRITE, 3, 0x29000) = 0x7f22a4cc5000
mmap(0x7f22a4cc7000, 5832, PROT_READ|PROT_WRITE, MAP_PRIVATE|MAP_FIXED|MAP_ANONYMOUS, -1, 0) = 0x7f22a4cc7000
close(3)                                = 0
openat(AT_FDCWD, "/lib/x86_64-linux-gnu/libc.so.6", O_RDONLY|O_CLOEXEC) = 3
read(3, "\177ELF\2\1\1\3\0\0\0\0\0\0\0\0\3\0>\0\1\0\0\0\220\243\2\0\0\0\0\0"..., 832) = 832
pread64(3, "\6\0\0\0\4\0\0\0@\0\0\0\0\0\0\0@\0\0\0\0\0\0\0@\0\0\0\0\0\0\0"..., 784, 64) = 784
fstat(3, {st_mode=S_IFREG|0755, st_size=2125328, ...}) = 0
pread64(3, "\6\0\0\0\4\0\0\0@\0\0\0\0\0\0\0@\0\0\0\0\0\0\0@\0\0\0\0\0\0\0"..., 784, 64) = 784
mmap(NULL, 2170256, PROT_READ, MAP_PRIVATE|MAP_DENYWRITE, 3, 0) = 0x7f22a4a00000
mmap(0x7f22a4a28000, 1605632, PROT_READ|PROT_EXEC, MAP_PRIVATE|MAP_FIXED|MAP_DENYWRITE, 3, 0x28000) = 0x7f22a4a28000
mmap(0x7f22a4bb0000, 323584, PROT_READ, MAP_PRIVATE|MAP_FIXED|MAP_DENYWRITE, 3, 0x1b0000) = 0x7f22a4bb0000
mmap(0x7f22a4bff000, 24576, PROT_READ|PROT_WRITE, MAP_PRIVATE|MAP_FIXED|MAP_DENYWRITE, 3, 0x1fe000) = 0x7f22a4bff000
mmap(0x7f22a4c05000, 52624, PROT_READ|PROT_WRITE, MAP_PRIVATE|MAP_FIXED|MAP_ANONYMOUS, -1, 0) = 0x7f22a4c05000
close(3)                                = 0
openat(AT_FDCWD, "/lib/x86_64-linux-gnu/libpcre2-8.so.0", O_RDONLY|O_CLOEXEC) = 3
read(3, "\177ELF\2\1\1\0\0\0\0\0\0\0\0\0\3\0>\0\1\0\0\0\0\0\0\0\0\0\0\0"..., 832) = 832
fstat(3, {st_mode=S_IFREG|0644, st_size=625344, ...}) = 0
mmap(NULL, 627472, PROT_READ, MAP_PRIVATE|MAP_DENYWRITE, 3, 0) = 0x7f22a4966000
mmap(0x7f22a4968000, 450560, PROT_READ|PROT_EXEC, MAP_PRIVATE|MAP_FIXED|MAP_DENYWRITE, 3, 0x2000) = 0x7f22a4968000
mmap(0x7f22a49d6000, 163840, PROT_READ, MAP_PRIVATE|MAP_FIXED|MAP_DENYWRITE, 3, 0x70000) = 0x7f22a49d6000
mmap(0x7f22a49fe000, 8192, PROT_READ|PROT_WRITE, MAP_PRIVATE|MAP_FIXED|MAP_DENYWRITE, 3, 0x97000) = 0x7f22a49fe000
close(3)                                = 0
mmap(NULL, 12288, PROT_READ|PROT_WRITE, MAP_PRIVATE|MAP_ANONYMOUS, -1, 0) = 0x7f22a4c99000
arch_prctl(ARCH_SET_FS, 0x7f22a4c99800) = 0
set_tid_address(0x7f22a4c99ad0)         = 49745
set_robust_list(0x7f22a4c99ae0, 24)     = 0
rseq(0x7f22a4c9a120, 0x20, 0, 0x53053053) = 0
mprotect(0x7f22a4bff000, 16384, PROT_READ) = 0
mprotect(0x7f22a49fe000, 4096, PROT_READ) = 0
mprotect(0x7f22a4cc5000, 4096, PROT_READ) = 0
mprotect(0x624ffcc98000, 8192, PROT_READ) = 0
mprotect(0x7f22a4d1a000, 8192, PROT_READ) = 0
prlimit64(0, RLIMIT_STACK, NULL, {rlim_cur=8192*1024, rlim_max=RLIM64_INFINITY}) = 0
munmap(0x7f22a4cc9000, 75175)           = 0
statfs("/sys/fs/selinux", 0x7ffff33f89c0) = -1 ENOENT (No existe el archivo o el directorio)
statfs("/selinux", 0x7ffff33f89c0)      = -1 ENOENT (No existe el archivo o el directorio)
getrandom("\x24\xa5\x00\xa8\x0c\xc1\x93\x9d", 8, GRND_NONBLOCK) = 8
brk(NULL)                               = 0x62500c7d2000
brk(0x62500c7f3000)                     = 0x62500c7f3000
openat(AT_FDCWD, "/proc/filesystems", O_RDONLY|O_CLOEXEC) = 3
fstat(3, {st_mode=S_IFREG|0444, st_size=0, ...}) = 0
read(3, "nodev\tsysfs\nnodev\ttmpfs\nnodev\tbd"..., 1024) = 421
read(3, "", 1024)                       = 0
close(3)                                = 0
access("/etc/selinux/config", F_OK)     = -1 ENOENT (No existe el archivo o el directorio)
openat(AT_FDCWD, "/usr/lib/locale/locale-archive", O_RDONLY|O_CLOEXEC) = 3
fstat(3, {st_mode=S_IFREG|0644, st_size=3143648, ...}) = 0
mmap(NULL, 3143648, PROT_READ, MAP_PRIVATE, 3, 0) = 0x7f22a4600000
close(3)                                = 0
ioctl(1, TCGETS, {c_iflag=ICRNL|IXON|IUTF8, c_oflag=NL0|CR0|TAB0|BS0|VT0|FF0|OPOST|ONLCR, c_cflag=B38400|CS8|CREAD, c_lflag=ISIG|ICANON|ECHO|ECHOE|ECHOK|IEXTEN|ECHOCTL|ECHOKE, ...}) = 0
ioctl(1, TIOCGWINSZ, {ws_row=45, ws_col=184, ws_xpixel=0, ws_ypixel=0}) = 0
openat(AT_FDCWD, ".", O_RDONLY|O_NONBLOCK|O_CLOEXEC|O_DIRECTORY) = 3
fstat(3, {st_mode=S_IFDIR|0775, st_size=4096, ...}) = 0
getdents64(3, 0x62500c7d8ce0 /* 12 entries */, 32768) = 384
getdents64(3, 0x62500c7d8ce0 /* 0 entries */, 32768) = 0
close(3)                                = 0
fstat(1, {st_mode=S_IFCHR|0620, st_rdev=makedev(0x88, 0), ...}) = 0
write(1, "escrito_por_prueba.txt\tMakefile "..., 112escrito_por_prueba.txt	Makefile  prueba  prueba.c  prueba.o  strace  strace.c	strace.md  strace.o  syscallent.h
) = 112
close(1)                                = 0
close(2)                                = 0
exit_group(0)                           = ?
+++ exited with 0 +++
```

#### La salida obtenida de `./strace ls`, en comparación, fue:

```
brk -> 104796783235072
mmap -> 131481433423872
access -> -2
openat -> 3
fstat -> 0
mmap -> 131481433346048
close -> 0
openat -> 3
read -> 832
fstat -> 0
mmap -> 131481433161728
mmap -> 131481433186304
mmap -> 131481433305088
mmap -> 131481433329664
mmap -> 131481433337856
close -> 0
openat -> 3
read -> 832
pread64 -> 784
fstat -> 0
pread64 -> 784
mmap -> 131481429082112
mmap -> 131481429245952
mmap -> 131481430851584
mmap -> 131481431175168
mmap -> 131481431199744
close -> 0
openat -> 3
read -> 832
fstat -> 0
mmap -> 131481432530944
mmap -> 131481432539136
mmap -> 131481432989696
mmap -> 131481433153536
close -> 0
mmap -> 131481432518656
arch_prctl -> 0
set_tid_address -> 49971
set_robust_list -> 0
rseq -> 0
mprotect -> 0
mprotect -> 0
mprotect -> 0
mprotect -> 0
mprotect -> 0
UNKNOWN_SYSCALL(302) -> 0
munmap -> 0
statfs -> -2
statfs -> -2
getrandom -> 8
brk -> 104796783235072
brk -> 104796783370240
openat -> 3
fstat -> 0
read -> 421
read -> 0
close -> 0
access -> -2
openat -> 3
fstat -> 0
mmap -> 131481424887808
close -> 0
ioctl -> 0
ioctl -> 0
openat -> 3
fstat -> 0
getdents64 -> 384
getdents64 -> 0
close -> 0
fstat -> 0
write -> escrito_por_prueba.txt	Makefile  prueba  prueba.c  prueba.o  strace  strace.c	strace.md  strace.o  syscallent.h
112
close -> 0
close -> 0
exit_group -> *** proceso termino con código 0 
```

### Observaciones

En la comparación entre ambas herramientas (strace real y nuestra implementación simplificada), se comprobó que:
Ambas detectan las mismas syscalls esenciales realizadas por ls (openat, getdents64, write, close, etc.).
La implementación propia no muestra argumentos, ni rutas, ni flags, ni nombres de constantes, ya que solo imprime:
nombre de la syscall, valor de retorno.
El strace real imprime información mucho más detallada (modo de apertura, rutas completas, estructuras, banderas, tamaños, permisos, etc.).
A pesar de esas diferencias, la secuencia central de syscalls es la misma, validando el funcionamiento correcto del tracer implementado.


### strace mkdir vs ./strace mkdir: 

#### salida de strace mkdir: 
```
execve("/usr/bin/mkdir", ["mkdir"], 0x7fffaa143fd0 /* 51 vars */) = 0
brk(NULL)                               = 0x63d18c1ae000
mmap(NULL, 8192, PROT_READ|PROT_WRITE, MAP_PRIVATE|MAP_ANONYMOUS, -1, 0) = 0x795445456000
access("/etc/ld.so.preload", R_OK)      = -1 ENOENT (No existe el archivo o el directorio)
openat(AT_FDCWD, "/etc/ld.so.cache", O_RDONLY|O_CLOEXEC) = 3
fstat(3, {st_mode=S_IFREG|0644, st_size=75175, ...}) = 0
mmap(NULL, 75175, PROT_READ, MAP_PRIVATE, 3, 0) = 0x795445443000
close(3)                                = 0
openat(AT_FDCWD, "/lib/x86_64-linux-gnu/libselinux.so.1", O_RDONLY|O_CLOEXEC) = 3
read(3, "\177ELF\2\1\1\0\0\0\0\0\0\0\0\0\3\0>\0\1\0\0\0\0\0\0\0\0\0\0\0"..., 832) = 832
fstat(3, {st_mode=S_IFREG|0644, st_size=174472, ...}) = 0
mmap(NULL, 181960, PROT_READ, MAP_PRIVATE|MAP_DENYWRITE, 3, 0) = 0x795445416000
mmap(0x79544541c000, 118784, PROT_READ|PROT_EXEC, MAP_PRIVATE|MAP_FIXED|MAP_DENYWRITE, 3, 0x6000) = 0x79544541c000
mmap(0x795445439000, 24576, PROT_READ, MAP_PRIVATE|MAP_FIXED|MAP_DENYWRITE, 3, 0x23000) = 0x795445439000
mmap(0x79544543f000, 8192, PROT_READ|PROT_WRITE, MAP_PRIVATE|MAP_FIXED|MAP_DENYWRITE, 3, 0x29000) = 0x79544543f000
mmap(0x795445441000, 5832, PROT_READ|PROT_WRITE, MAP_PRIVATE|MAP_FIXED|MAP_ANONYMOUS, -1, 0) = 0x795445441000
close(3)                                = 0
openat(AT_FDCWD, "/lib/x86_64-linux-gnu/libc.so.6", O_RDONLY|O_CLOEXEC) = 3
read(3, "\177ELF\2\1\1\3\0\0\0\0\0\0\0\0\3\0>\0\1\0\0\0\220\243\2\0\0\0\0\0"..., 832) = 832
pread64(3, "\6\0\0\0\4\0\0\0@\0\0\0\0\0\0\0@\0\0\0\0\0\0\0@\0\0\0\0\0\0\0"..., 784, 64) = 784
fstat(3, {st_mode=S_IFREG|0755, st_size=2125328, ...}) = 0
pread64(3, "\6\0\0\0\4\0\0\0@\0\0\0\0\0\0\0@\0\0\0\0\0\0\0@\0\0\0\0\0\0\0"..., 784, 64) = 784
mmap(NULL, 2170256, PROT_READ, MAP_PRIVATE|MAP_DENYWRITE, 3, 0) = 0x795445200000
mmap(0x795445228000, 1605632, PROT_READ|PROT_EXEC, MAP_PRIVATE|MAP_FIXED|MAP_DENYWRITE, 3, 0x28000) = 0x795445228000
mmap(0x7954453b0000, 323584, PROT_READ, MAP_PRIVATE|MAP_FIXED|MAP_DENYWRITE, 3, 0x1b0000) = 0x7954453b0000
mmap(0x7954453ff000, 24576, PROT_READ|PROT_WRITE, MAP_PRIVATE|MAP_FIXED|MAP_DENYWRITE, 3, 0x1fe000) = 0x7954453ff000
mmap(0x795445405000, 52624, PROT_READ|PROT_WRITE, MAP_PRIVATE|MAP_FIXED|MAP_ANONYMOUS, -1, 0) = 0x795445405000
close(3)                                = 0
openat(AT_FDCWD, "/lib/x86_64-linux-gnu/libpcre2-8.so.0", O_RDONLY|O_CLOEXEC) = 3
read(3, "\177ELF\2\1\1\0\0\0\0\0\0\0\0\0\3\0>\0\1\0\0\0\0\0\0\0\0\0\0\0"..., 832) = 832
fstat(3, {st_mode=S_IFREG|0644, st_size=625344, ...}) = 0
mmap(NULL, 627472, PROT_READ, MAP_PRIVATE|MAP_DENYWRITE, 3, 0) = 0x795445166000
mmap(0x795445168000, 450560, PROT_READ|PROT_EXEC, MAP_PRIVATE|MAP_FIXED|MAP_DENYWRITE, 3, 0x2000) = 0x795445168000
mmap(0x7954451d6000, 163840, PROT_READ, MAP_PRIVATE|MAP_FIXED|MAP_DENYWRITE, 3, 0x70000) = 0x7954451d6000
mmap(0x7954451fe000, 8192, PROT_READ|PROT_WRITE, MAP_PRIVATE|MAP_FIXED|MAP_DENYWRITE, 3, 0x97000) = 0x7954451fe000
close(3)                                = 0
mmap(NULL, 12288, PROT_READ|PROT_WRITE, MAP_PRIVATE|MAP_ANONYMOUS, -1, 0) = 0x795445413000
arch_prctl(ARCH_SET_FS, 0x795445413800) = 0
set_tid_address(0x795445413ad0)         = 53080
set_robust_list(0x795445413ae0, 24)     = 0
rseq(0x795445414120, 0x20, 0, 0x53053053) = 0
mprotect(0x7954453ff000, 16384, PROT_READ) = 0
mprotect(0x7954451fe000, 4096, PROT_READ) = 0
mprotect(0x79544543f000, 4096, PROT_READ) = 0
mprotect(0x63d15b3d4000, 4096, PROT_READ) = 0
mprotect(0x795445494000, 8192, PROT_READ) = 0
prlimit64(0, RLIMIT_STACK, NULL, {rlim_cur=8192*1024, rlim_max=RLIM64_INFINITY}) = 0
munmap(0x795445443000, 75175)           = 0
statfs("/sys/fs/selinux", 0x7ffc61c55cc0) = -1 ENOENT (No existe el archivo o el directorio)
statfs("/selinux", 0x7ffc61c55cc0)      = -1 ENOENT (No existe el archivo o el directorio)
getrandom("\x9b\xa2\x67\x33\xde\x58\x73\x5c", 8, GRND_NONBLOCK) = 8
brk(NULL)                               = 0x63d18c1ae000
brk(0x63d18c1cf000)                     = 0x63d18c1cf000
openat(AT_FDCWD, "/proc/filesystems", O_RDONLY|O_CLOEXEC) = 3
fstat(3, {st_mode=S_IFREG|0444, st_size=0, ...}) = 0
read(3, "nodev\tsysfs\nnodev\ttmpfs\nnodev\tbd"..., 1024) = 421
read(3, "", 1024)                       = 0
close(3)                                = 0
access("/etc/selinux/config", F_OK)     = -1 ENOENT (No existe el archivo o el directorio)
openat(AT_FDCWD, "/usr/lib/locale/locale-archive", O_RDONLY|O_CLOEXEC) = 3
fstat(3, {st_mode=S_IFREG|0644, st_size=3143648, ...}) = 0
mmap(NULL, 3143648, PROT_READ, MAP_PRIVATE, 3, 0) = 0x795444e00000
close(3)                                = 0
openat(AT_FDCWD, "/usr/share/locale/locale.alias", O_RDONLY|O_CLOEXEC) = 3
fstat(3, {st_mode=S_IFREG|0644, st_size=2996, ...}) = 0
read(3, "# Locale name alias data base.\n#"..., 4096) = 2996
read(3, "", 4096)                       = 0
close(3)                                = 0
openat(AT_FDCWD, "/usr/share/locale/es_ES.UTF-8/LC_MESSAGES/coreutils.mo", O_RDONLY) = -1 ENOENT (No existe el archivo o el directorio)
openat(AT_FDCWD, "/usr/share/locale/es_ES.utf8/LC_MESSAGES/coreutils.mo", O_RDONLY) = -1 ENOENT (No existe el archivo o el directorio)
openat(AT_FDCWD, "/usr/share/locale/es_ES/LC_MESSAGES/coreutils.mo", O_RDONLY) = -1 ENOENT (No existe el archivo o el directorio)
openat(AT_FDCWD, "/usr/share/locale/es.UTF-8/LC_MESSAGES/coreutils.mo", O_RDONLY) = -1 ENOENT (No existe el archivo o el directorio)
openat(AT_FDCWD, "/usr/share/locale/es.utf8/LC_MESSAGES/coreutils.mo", O_RDONLY) = -1 ENOENT (No existe el archivo o el directorio)
openat(AT_FDCWD, "/usr/share/locale/es/LC_MESSAGES/coreutils.mo", O_RDONLY) = -1 ENOENT (No existe el archivo o el directorio)
openat(AT_FDCWD, "/usr/share/locale-langpack/es_ES.UTF-8/LC_MESSAGES/coreutils.mo", O_RDONLY) = -1 ENOENT (No existe el archivo o el directorio)
openat(AT_FDCWD, "/usr/share/locale-langpack/es_ES.utf8/LC_MESSAGES/coreutils.mo", O_RDONLY) = -1 ENOENT (No existe el archivo o el directorio)
openat(AT_FDCWD, "/usr/share/locale-langpack/es_ES/LC_MESSAGES/coreutils.mo", O_RDONLY) = -1 ENOENT (No existe el archivo o el directorio)
openat(AT_FDCWD, "/usr/share/locale-langpack/es.UTF-8/LC_MESSAGES/coreutils.mo", O_RDONLY) = -1 ENOENT (No existe el archivo o el directorio)
openat(AT_FDCWD, "/usr/share/locale-langpack/es.utf8/LC_MESSAGES/coreutils.mo", O_RDONLY) = -1 ENOENT (No existe el archivo o el directorio)
openat(AT_FDCWD, "/usr/share/locale-langpack/es/LC_MESSAGES/coreutils.mo", O_RDONLY) = 3
fstat(3, {st_mode=S_IFREG|0644, st_size=226029, ...}) = 0
mmap(NULL, 226029, PROT_READ, MAP_PRIVATE, 3, 0) = 0x79544512e000
close(3)                                = 0
openat(AT_FDCWD, "/usr/lib/x86_64-linux-gnu/gconv/gconv-modules.cache", O_RDONLY|O_CLOEXEC) = 3
fstat(3, {st_mode=S_IFREG|0644, st_size=27028, ...}) = 0
mmap(NULL, 27028, PROT_READ, MAP_SHARED, 3, 0) = 0x79544544f000
close(3)                                = 0
futex(0x79544540472c, FUTEX_WAKE_PRIVATE, 2147483647) = 0
write(2, "mkdir: ", 7mkdir: )                  = 7
write(2, "falta un operando", 17falta un operando)       = 17
write(2, "\n", 1
)                       = 1
write(2, "Pruebe 'mkdir --help' para m\303\241s "..., 46Pruebe 'mkdir --help' para más información.
) = 46
close(1)                                = 0
close(2)                                = 0
exit_group(1)                           = ?
+++ exited with 1 +++
```

#### ./strace mkdir: 
```
brk -> 101378930475008
mmap -> 124048630947840
access -> -2
openat -> 3
fstat -> 0
mmap -> 124048630870016
close -> 0
openat -> 3
read -> 832
fstat -> 0
mmap -> 124048630685696
mmap -> 124048630710272
mmap -> 124048630829056
mmap -> 124048630853632
mmap -> 124048630861824
close -> 0
openat -> 3
read -> 832
pread64 -> 784
fstat -> 0
pread64 -> 784
mmap -> 124048627466240
mmap -> 124048627630080
mmap -> 124048629235712
mmap -> 124048629559296
mmap -> 124048629583872
close -> 0
openat -> 3
read -> 832
fstat -> 0
mmap -> 124048630054912
mmap -> 124048630063104
mmap -> 124048630513664
mmap -> 124048630677504
close -> 0
mmap -> 124048630042624
arch_prctl -> 0
set_tid_address -> 53246
set_robust_list -> 0
rseq -> 0
mprotect -> 0
mprotect -> 0
mprotect -> 0
mprotect -> 0
mprotect -> 0
UNKNOWN_SYSCALL(302) -> 0
munmap -> 0
statfs -> -2
statfs -> -2
getrandom -> 8
brk -> 101378930475008
brk -> 101378930610176
openat -> 3
fstat -> 0
read -> 421
read -> 0
close -> 0
access -> -2
openat -> 3
fstat -> 0
mmap -> 124048623271936
close -> 0
openat -> 3
fstat -> 0
read -> 2996
read -> 0
close -> 0
openat -> -2
openat -> -2
openat -> -2
openat -> -2
openat -> -2
openat -> -2
openat -> -2
openat -> -2
openat -> -2
openat -> -2
openat -> -2
openat -> 3
fstat -> 0
mmap -> 124048629813248
close -> 0
openat -> 3
fstat -> 0
mmap -> 124048630919168
close -> 0
futex -> 0
write -> mkdir: 7
write -> falta un operando17
write -> 
1
write -> Pruebe 'mkdir --help' para más información.
46
close -> 0
close -> 0
exit_group -> *** proceso termino con código 1 
```


### Strace touch vs ./strace touch:

#### strace touch : 

```
execve("/usr/bin/touch", ["touch"], 0x7ffe6af00190 /* 51 vars */) = 0
brk(NULL)                               = 0x5640435ca000
mmap(NULL, 8192, PROT_READ|PROT_WRITE, MAP_PRIVATE|MAP_ANONYMOUS, -1, 0) = 0x7ffa6ba73000
access("/etc/ld.so.preload", R_OK)      = -1 ENOENT (No existe el archivo o el directorio)
openat(AT_FDCWD, "/etc/ld.so.cache", O_RDONLY|O_CLOEXEC) = 3
fstat(3, {st_mode=S_IFREG|0644, st_size=75175, ...}) = 0
mmap(NULL, 75175, PROT_READ, MAP_PRIVATE, 3, 0) = 0x7ffa6ba60000
close(3)                                = 0
openat(AT_FDCWD, "/lib/x86_64-linux-gnu/libc.so.6", O_RDONLY|O_CLOEXEC) = 3
read(3, "\177ELF\2\1\1\3\0\0\0\0\0\0\0\0\3\0>\0\1\0\0\0\220\243\2\0\0\0\0\0"..., 832) = 832
pread64(3, "\6\0\0\0\4\0\0\0@\0\0\0\0\0\0\0@\0\0\0\0\0\0\0@\0\0\0\0\0\0\0"..., 784, 64) = 784
fstat(3, {st_mode=S_IFREG|0755, st_size=2125328, ...}) = 0
pread64(3, "\6\0\0\0\4\0\0\0@\0\0\0\0\0\0\0@\0\0\0\0\0\0\0@\0\0\0\0\0\0\0"..., 784, 64) = 784
mmap(NULL, 2170256, PROT_READ, MAP_PRIVATE|MAP_DENYWRITE, 3, 0) = 0x7ffa6b800000
mmap(0x7ffa6b828000, 1605632, PROT_READ|PROT_EXEC, MAP_PRIVATE|MAP_FIXED|MAP_DENYWRITE, 3, 0x28000) = 0x7ffa6b828000
mmap(0x7ffa6b9b0000, 323584, PROT_READ, MAP_PRIVATE|MAP_FIXED|MAP_DENYWRITE, 3, 0x1b0000) = 0x7ffa6b9b0000
mmap(0x7ffa6b9ff000, 24576, PROT_READ|PROT_WRITE, MAP_PRIVATE|MAP_FIXED|MAP_DENYWRITE, 3, 0x1fe000) = 0x7ffa6b9ff000
mmap(0x7ffa6ba05000, 52624, PROT_READ|PROT_WRITE, MAP_PRIVATE|MAP_FIXED|MAP_ANONYMOUS, -1, 0) = 0x7ffa6ba05000
close(3)                                = 0
mmap(NULL, 12288, PROT_READ|PROT_WRITE, MAP_PRIVATE|MAP_ANONYMOUS, -1, 0) = 0x7ffa6ba5d000
arch_prctl(ARCH_SET_FS, 0x7ffa6ba5d740) = 0
set_tid_address(0x7ffa6ba5da10)         = 53464
set_robust_list(0x7ffa6ba5da20, 24)     = 0
rseq(0x7ffa6ba5e060, 0x20, 0, 0x53053053) = 0
mprotect(0x7ffa6b9ff000, 16384, PROT_READ) = 0
mprotect(0x56401c35c000, 4096, PROT_READ) = 0
mprotect(0x7ffa6bab1000, 8192, PROT_READ) = 0
prlimit64(0, RLIMIT_STACK, NULL, {rlim_cur=8192*1024, rlim_max=RLIM64_INFINITY}) = 0
munmap(0x7ffa6ba60000, 75175)           = 0
getrandom("\x61\x1b\xed\x05\xee\xd5\x54\x94", 8, GRND_NONBLOCK) = 8
brk(NULL)                               = 0x5640435ca000
brk(0x5640435eb000)                     = 0x5640435eb000
openat(AT_FDCWD, "/usr/lib/locale/locale-archive", O_RDONLY|O_CLOEXEC) = 3
fstat(3, {st_mode=S_IFREG|0644, st_size=3143648, ...}) = 0
mmap(NULL, 3143648, PROT_READ, MAP_PRIVATE, 3, 0) = 0x7ffa6b400000
close(3)                                = 0
openat(AT_FDCWD, "/usr/share/locale/locale.alias", O_RDONLY|O_CLOEXEC) = 3
fstat(3, {st_mode=S_IFREG|0644, st_size=2996, ...}) = 0
read(3, "# Locale name alias data base.\n#"..., 4096) = 2996
read(3, "", 4096)                       = 0
close(3)                                = 0
openat(AT_FDCWD, "/usr/share/locale/es_ES.UTF-8/LC_MESSAGES/coreutils.mo", O_RDONLY) = -1 ENOENT (No existe el archivo o el directorio)
openat(AT_FDCWD, "/usr/share/locale/es_ES.utf8/LC_MESSAGES/coreutils.mo", O_RDONLY) = -1 ENOENT (No existe el archivo o el directorio)
openat(AT_FDCWD, "/usr/share/locale/es_ES/LC_MESSAGES/coreutils.mo", O_RDONLY) = -1 ENOENT (No existe el archivo o el directorio)
openat(AT_FDCWD, "/usr/share/locale/es.UTF-8/LC_MESSAGES/coreutils.mo", O_RDONLY) = -1 ENOENT (No existe el archivo o el directorio)
openat(AT_FDCWD, "/usr/share/locale/es.utf8/LC_MESSAGES/coreutils.mo", O_RDONLY) = -1 ENOENT (No existe el archivo o el directorio)
openat(AT_FDCWD, "/usr/share/locale/es/LC_MESSAGES/coreutils.mo", O_RDONLY) = -1 ENOENT (No existe el archivo o el directorio)
openat(AT_FDCWD, "/usr/share/locale-langpack/es_ES.UTF-8/LC_MESSAGES/coreutils.mo", O_RDONLY) = -1 ENOENT (No existe el archivo o el directorio)
openat(AT_FDCWD, "/usr/share/locale-langpack/es_ES.utf8/LC_MESSAGES/coreutils.mo", O_RDONLY) = -1 ENOENT (No existe el archivo o el directorio)
openat(AT_FDCWD, "/usr/share/locale-langpack/es_ES/LC_MESSAGES/coreutils.mo", O_RDONLY) = -1 ENOENT (No existe el archivo o el directorio)
openat(AT_FDCWD, "/usr/share/locale-langpack/es.UTF-8/LC_MESSAGES/coreutils.mo", O_RDONLY) = -1 ENOENT (No existe el archivo o el directorio)
openat(AT_FDCWD, "/usr/share/locale-langpack/es.utf8/LC_MESSAGES/coreutils.mo", O_RDONLY) = -1 ENOENT (No existe el archivo o el directorio)
openat(AT_FDCWD, "/usr/share/locale-langpack/es/LC_MESSAGES/coreutils.mo", O_RDONLY) = 3
fstat(3, {st_mode=S_IFREG|0644, st_size=226029, ...}) = 0
mmap(NULL, 226029, PROT_READ, MAP_PRIVATE, 3, 0) = 0x7ffa6ba25000
close(3)                                = 0
openat(AT_FDCWD, "/usr/lib/x86_64-linux-gnu/gconv/gconv-modules.cache", O_RDONLY|O_CLOEXEC) = 3
fstat(3, {st_mode=S_IFREG|0644, st_size=27028, ...}) = 0
mmap(NULL, 27028, PROT_READ, MAP_SHARED, 3, 0) = 0x7ffa6ba6c000
close(3)                                = 0
futex(0x7ffa6ba0472c, FUTEX_WAKE_PRIVATE, 2147483647) = 0
write(2, "touch: ", 7touch: )                  = 7
write(2, "falta un archivo como argumento", 31falta un archivo como argumento) = 31
write(2, "\n", 1
)                       = 1
write(2, "Pruebe 'touch --help' para m\303\241s "..., 46Pruebe 'touch --help' para más información.
) = 46
close(1)                                = 0
close(2)                                = 0
exit_group(1)                           = ?
+++ exited with 1 +++
```

#### ./strace touch : 
```
brk -> 106702862159872
mmap -> 133401575890944
access -> -2
openat -> 3
fstat -> 0
mmap -> 133401575813120
close -> 0
openat -> 3
read -> 832
pread64 -> 784
fstat -> 0
pread64 -> 784
mmap -> 133401573064704
mmap -> 133401573228544
mmap -> 133401574834176
mmap -> 133401575157760
mmap -> 133401575182336
close -> 0
mmap -> 133401575800832
arch_prctl -> 0
set_tid_address -> 53601
set_robust_list -> 0
rseq -> 0
mprotect -> 0
mprotect -> 0
mprotect -> 0
UNKNOWN_SYSCALL(302) -> 0
munmap -> 0
getrandom -> 8
brk -> 106702862159872
brk -> 106702862295040
openat -> 3
fstat -> 0
mmap -> 133401568870400
close -> 0
openat -> 3
fstat -> 0
read -> 2996
read -> 0
close -> 0
openat -> -2
openat -> -2
openat -> -2
openat -> -2
openat -> -2
openat -> -2
openat -> -2
openat -> -2
openat -> -2
openat -> -2
openat -> -2
openat -> 3
fstat -> 0
mmap -> 133401575571456
close -> 0
openat -> 3
fstat -> 0
mmap -> 133401575862272
close -> 0
futex -> 0
write -> touch: 7
write -> falta un archivo como argumento31
write -> 
1
write -> Pruebe 'touch --help' para más información.
46
close -> 0
close -> 0
exit_group -> *** proceso termino con código 1 
```
