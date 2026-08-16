# CLAUDE.md

Guía para que cualquier instancia de Claude que trabaje en este repo se comporte de forma consistente.

## Proyecto

ChompChamps: TP1 de Sistemas Operativos (IPC). Se implementan 3 binarios en C — **master**, **view**
(vista) y **player** (jugador) — que se comunican vía memoria compartida, semáforos POSIX y pipes.

- La consigna completa está en `spec/TP1_SO.pdf`. Ante cualquier duda de comportamiento (formato de
  protocolo, política de atención de jugadores, manejo de señales, etc.), es la fuente de verdad.
- El binario `spec/ChompChamps` es el master de referencia provisto por la cátedra: ante una
  discrepancia entre el enunciado y ese binario, **prevalece el binario**, salvo error reconocido por
  la cátedra. El master que implementemos debe interoperar con él, y la view/player que desarrollemos
  deben poder correr contra ese master de referencia.
- Encoding de movimientos (no es obvio leyendo el código): un movimiento es un `unsigned char` en
  `[0-7]`, dirección `0 = arriba` y avanzando en sentido horario. Ver `MOVE_DX`/`MOVE_DY` en
  `include/chompchamps.h`.

## Build

```
make          # compila bin/master, bin/view, bin/player
make clean    # borra bin/ y obj/
```

`CFLAGS` ya incluye `-Wall -Wextra -std=c11`. Un warning nuevo es un bug a arreglar, no a ignorar.

## Entorno

El enunciado exige desarrollar, compilar y ejecutar dentro de la imagen Docker de la cátedra:

```
docker pull agodio/itba-so-multiarch:3.1
```

Esa imagen es la referencia real: trae Valgrind y es donde se van a evaluar los binarios. No asumir
que herramientas como Valgrind están disponibles en el host (en Mac, y en particular Apple Silicon,
puede no estar instalado o no funcionar bien) — correrlas ahí adentro, no en el host.

**Compilar y correr todo dentro del contenedor**, no en el host (en Mac, `make` ni siquiera linkea:
falta `-lrt` y `sem_init`/`sem_destroy` están deprecados fuera de Linux). El enunciado no explica
cómo invocar el contenedor, así que dejamos acá cómo lo venimos usando nosotros (no es un requisito
de la cátedra, es nuestra convención):

```
# build
docker run --rm -v "$(pwd)":/work -w /work agodio/itba-so-multiarch:3.1 make

# shell interactiva, para correr master/view/player a mano y probar entre ellos
docker run --rm -it -v "$(pwd)":/work -w /work agodio/itba-so-multiarch:3.1 bash
```

Si se necesitan dos `docker run` en paralelo (por ejemplo, dos terminales) que vean la misma memoria
compartida, hace falta `--ipc=host` en ambos, o directamente usar `docker exec` sobre el mismo
contenedor ya corriendo — cada `docker run` sin eso arranca con su propio `/dev/shm` aislado. En el
sistema real esto no aplica: master, view y player corren como procesos (fork/exec) dentro de un
mismo contenedor, no en contenedores separados.

## Arquitectura

- `include/chompchamps.h`: structs compartidas entre los 3 binarios (`GameState`, `GameSync`) y
  constantes globales (tamaños, defaults, nombres de memoria compartida).
- `src/shared/`: código común a los 3 binarios (manejo de memoria compartida, sincronización).
- `src/master/`, `src/view/`, `src/player/`: lógica específica de cada binario.
- El enunciado deja los nombres de campos de las structs y de los semáforos sin definir a propósito
  ("asignarles nombres apropiados es parte de la evaluación"): elegir nombres que expliquen su rol
  (ya se hizo así en `GameSync`: `view_notify`, `writer_mutex`, `readers_count_mutex`, etc.), no
  copiar los placeholders del PDF (`A`, `B`, `XXX`...).

## Calidad de código

- **Nada de magic numbers.** Cualquier número con significado (tamaño de array, límite, default,
  cantidad de algo) va como `#define` o `const` con nombre en el header correspondiente, nunca
  hardcodeado en el `.c`. Ejemplo ya aplicado: `NUM_DIRECTIONS` en vez de `8` en `MOVE_DX`/`MOVE_DY`.
- **Principio de Responsabilidad Única.** Cada función hace una sola cosa. Si una función mezcla
  validación + I/O + actualización de estado, separarla en funciones más chicas y nombrarlas por lo
  que hacen. Lo mismo a nivel archivo: `src/shared/shm.c` se ocupa solo de memoria compartida,
  `sync.c` solo de semáforos — no mezclar responsabilidades de master/view/player ahí.
- **DRY.** Si un bloque de lógica se repite (por ejemplo, inicializar/destruir varios semáforos),
  extraerlo a un helper en vez de copiar y pegar. Ver `shm_map` en `shm.c` o el array de
  `sems`/`values` en `sync_init` como ejemplos ya aplicados en este repo.
- **Manejo de errores.** Las funciones que puedan fallar devuelven `0`/`-1` seteando `errno` (no
  `exit()` desde código de librería), y todo valor de retorno de syscall se chequea. Si algo falla a
  mitad de una inicialización de varios pasos, deshacer lo ya hecho (rollback) antes de devolver el
  error — igual que en `shm_map` y `sync_init`.
- **Concurrencia.** Sin espera activa (nada de `while(!flag) sleep(...)`), sin condiciones de
  carrera, deadlocks ni inanición — son requisitos explícitos del enunciado. Toda señalización entre
  procesos va vía los semáforos de `GameSync` o `pselect`, nunca polling.
- **Comentarios en español, sin tildes** (consistente con lo ya escrito), explicando el *por qué*
  cuando no es obvio (una decisión de diseño, un trade-off), no repitiendo lo que el código ya dice.
- Antes de dar por terminada una tarea que toque memoria compartida, semáforos o pipes, correr
  Valgrind sobre el binario afectado **dentro del contenedor de la cátedra** (ver sección Entorno)
  — el enunciado exige que quede libre de errores de memoria.

## Git

- **Cambios chicos y aislados** (un fix puntual, una constante, un typo, algo de una sola línea de
  intención): commit directo a `main`.
- **Cualquier otro cambio** (nueva funcionalidad, algo que toca varios archivos o lógica real):
  rama nueva + Pull Request. Nunca directo a `main`.
- **Mensajes de commit**, estilo conventional commits, en español, minúscula, modo imperativo, sin
  punto final:

  ```
  <tipo>: <descripción breve>
  ```

  Tipos: `feat`, `fix`, `refactor`, `chore`, `docs`, `test`, `style`, `perf`.
  Ejemplos reales del historial: `git log --oneline`.
- **No** agregar la línea `Co-Authored-By: Claude ...` en los commits de este repo.
- **Pull Requests**: título con el mismo formato que los commits. Cuerpo con, como mínimo: qué
  cambia, por qué, y cómo se probó (build limpio, valgrind, ejecución manual contra el master de
  referencia, etc.). No commitear binarios ni archivos de prueba (regla del enunciado, ya reflejada
  en `.gitignore`).
