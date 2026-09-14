# ChompChamps

TP1 de Sistemas Operativos (ITBA) sobre comunicación entre procesos (IPC). Se implementan tres
binarios en C que se coordinan vía memoria compartida, semáforos POSIX y pipes:

- **master** (`bin/master`): arma el tablero, crea a los jugadores y a la vista, y arbitra el juego.
- **view** (`bin/view`): proceso que imprime el estado del tablero cada vez que el master lo
  notifica.
- **player** (`bin/player`): proceso que decide y envía movimientos sobre el tablero.

Este README es el mismo en `main` y en la rama `bonus`. El [bonus](#bonus-jugadores-remotos)
(jugadores remotos por TCP) está implementado **solo en la rama `bonus`**.

## Compilación

```
make          # compila bin/master, bin/view y bin/player (en la rama bonus, también bin/remote_adapter y bin/remote_player)
make clean    # borra bin/ y obj/
```

El enunciado exige desarrollar, compilar y correr todo dentro de la imagen Docker de la cátedra.
La vista usa **ncurses**: la imagen trae la librería pero no sus headers, así que hay que instalar
`libncurses-dev` antes de `make`. Como `docker run --rm` descarta el contenedor al salir, conviene
hacerlo en el mismo comando:

```
docker pull agodio/itba-so-multiarch:3.1

# compilar
docker run --rm -v "$(pwd)":/work -w /work agodio/itba-so-multiarch:3.1 \
  bash -c "apt-get update && apt-get install -y libncurses-dev && make"

# shell interactiva, para correr y probar los binarios a mano
docker run --rm -it -v "$(pwd)":/work -w /work agodio/itba-so-multiarch:3.1 bash
```

## Ejecución

```
bin/master [-w width] [-h height] [-d delay] [-t timeout] [-s seed] [-v view] -p player1 [player2 ...]
```

| Opción | Significado                                                 | Default      |
| ------ | ----------------------------------------------------------- | ------------ |
| `-w`   | ancho del tablero (mínimo `10`)                             | `10`         |
| `-h`   | alto del tablero (mínimo `10`)                              | `10`         |
| `-d`   | ms de espera del master al imprimir el estado               | `200`        |
| `-t`   | segundos sin movimientos válidos antes de terminar el juego | `10`         |
| `-s`   | semilla para generar el tablero                             | `time(NULL)` |
| `-v`   | ruta del binario de la vista                                | sin vista    |
| `-p`   | rutas de los binarios de los jugadores (1 a 9, obligatoria) | —            |

Ejemplo, corriendo todo dentro del contenedor:

```
bin/master -w 15 -h 10 -d 100 -v bin/view -p bin/player bin/player
```

El master lanza a los hijos con `fork` + `execv` (sin shell), así que `-v` y `-p` deben ser rutas a
binarios, no comandos. Al terminar la partida, si la vista corre en una terminal, espera una tecla
antes de salir; el master imprime los resultados recién cuando la vista terminó.

### Rutas de vista y jugador para el torneo

Después de `make`, las rutas relativas de la vista y del jugador son:

```
bin/view
bin/player
```

Para probarlas contra el master de referencia de la cátedra:

```
spec/ChompChamps -w 10 -h 10 -v bin/view -p bin/player bin/player
```

## Arquitectura y decisiones de diseño

```
include/                structs compartidas (GameState, GameSync) y constantes globales
src/shared/             codigo comun a los 3 binarios (memoria compartida, sincronizacion, parseo de args)
src/master/             logica especifica del master
src/master/children/    spawn, pipes y espera final de los procesos hijos (jugadores y vista)
src/view/               logica especifica de la vista
src/player/             logica especifica del jugador
src/remote_common/      (solo rama bonus) codigo de red comun a remote_adapter y remote_player
src/remote_adapter/     (solo rama bonus) adapter que se hace pasar por player ante el master
src/remote_player/      (solo rama bonus) jugador que corre en otra maquina
```

Vista general de los procesos y los mecanismos de IPC:

```mermaid
flowchart LR
    M(["master"])

    subgraph shm ["memoria compartida"]
        direction TB
        ST[("/game_state<br/>tablero + jugadores")]
        SY[("/game_sync<br/>semaforos")]
    end

    V(["view"])
    P(["player 0 .. player N-1"])

    M ==>|"escribe"| ST
    M <-->|"lock de escritura<br/>view_notify / view_done<br/>player_turn[id]"| SY
    ST -.->|"solo lectura"| V
    ST -.->|"solo lectura"| P
    SY <-->|"view_notify / view_done"| V
    SY <-->|"lock de lectura<br/>player_turn[id]"| P
    P ==>|"pipe anonimo por jugador (stdout)"| M
```

**Memorias compartidas.** El master crea `/game_state` y `/game_sync` y es el único que escribe
`GameState`. La vista y los jugadores mapean `/game_state` en solo lectura (`O_RDONLY`,
`PROT_READ`) y `/game_sync` en lectura-escritura, porque `sem_wait`/`sem_post` y `readers_count`
lo requieren.

**Movimientos.** Un movimiento es un `unsigned char` en `[0, 7]`: dirección `0` es "arriba" y las
siguientes avanzan en sentido horario (`MOVE_DX`/`MOVE_DY` en `include/chompchamps.h`).

**Tablero (`GameState.board`).** Es un arreglo de `signed char` de tamaño `width * height`. Una
celda libre vale su recompensa, entre `CELL_REWARD_MIN` y `CELL_REWARD_MAX` (1 a 9). Una celda
capturada por el jugador `id` vale `-id`: como las recompensas nunca son `0`, el jugador `0` puede
representarse con `0` sin ambigüedad con una celda libre.

**Generación del tablero.** Las recompensas se generan con `rand_r` y la semilla de `-s`, en vez de
`rand()`/`srand()`, para no depender de un estado global y que el resultado dependa solo de la
semilla. La posición inicial de cada jugador depende solo de `width`/`height`/`player_count`: se
parte el tablero en una grilla de sectores lo más cuadrada posible y se ubica a cada jugador en el
centro de su sector. Es determinístico y da un margen de movimiento similar a todos, sin replicar el
algoritmo del master de referencia (el enunciado no lo exige).

**Atención de jugadores (round-robin).** El master hace `pselect` sobre los pipes de los jugadores
no bloqueados y recorre los que tienen una solicitud lista empezando por el jugador siguiente al
último atendido en la ronda anterior (no siempre desde el `0`). Lee una única solicitud por jugador
antes de pasar al siguiente, así ningún jugador queda sistemáticamente favorecido.

**Fin del juego.** Un jugador queda bloqueado cuando no tiene celdas libres adyacentes o cuando el
master detecta EOF en su pipe; nuestro jugador termina por su cuenta cuando ya no tiene movimientos
válidos. La partida termina cuando todos están bloqueados, cuando pasan `-t` segundos sin
movimientos válidos, con `SIGTERM`, o si la vista termina inesperadamente. En todos los casos se
marca `game_over`, se notifica a la vista, se libera el turno de los jugadores vivos para que lean
`game_over` y se los espera (sin matarlos), imprimiendo su valor de retorno o señal y su puntaje.

**Vista.** Dibuja con ncurses en cuatro paneles: título, tablero, marcador y barra de estado. Cada
jugador tiene un color propio; su recorrido se pinta en el tono apagado de ese color y la celda
donde está parado en el tono intenso, con su número encima. Necesita una terminal de al menos
`ancho * 2 + 51` columnas y `alto + 8` filas (un tablero 10x10 entra en 71x18; con muchos jugadores
el marcador pide alguna fila más); si es más chica, avisa cuánto le falta en vez de dibujar un
tablero cortado. Con `TERM=xterm-256color` cada jugador tiene un color distinto; con `xterm` a
secas cae a la paleta de 8 colores y se repiten a partir del séptimo jugador. Si `stdout` no es una
terminal, sigue respetando el protocolo con el master pero no dibuja nada.

**Sincronización (`GameSync`).**

- `view_notify` / `view_done`: señalización de a pares entre master y vista. El master, después de
  modificar el estado, hace `sem_post(view_notify)` y espera `view_done`; la vista espera en
  `view_notify`, imprime y responde con `sem_post(view_done)`. Mientras el master espera, nadie
  escribe el estado, así que la vista lo lee sin más sincronización. El master espera `view_done`
  con `sem_timedwait` de 250 ms y entre intentos chequea con `waitid(WNOHANG)` si la vista murió:
  con un `sem_wait` simple, una vista caída lo dejaría bloqueado para siempre.
- `writer_mutex` / `state_mutex` / `readers_count_mutex` / `readers_count`: lectores y escritores
  con prioridad al escritor. Los jugadores (lectores) leen `GameState` en paralelo entre sí, pero
  nunca mientras el master (escritor) lo modifica. `writer_mutex` frena a lectores nuevos una vez
  que el master está esperando, evitando su inanición.
- `player_turn[MAX_PLAYERS]`: un semáforo por jugador, en `1` al arrancar. Cada jugador hace
  `sem_wait(player_turn[id])` antes de enviar una solicitud, y el master hace
  `sem_post(player_turn[id])` una única vez por cada solicitud procesada (válida o inválida). Así
  ningún jugador tiene más de una solicitud pendiente a la vez.

Lectores y escritores sobre `GameState`. El master toma `writer_mutex` al empezar a escribir y no lo
suelta hasta terminar, así que los lectores nuevos se frenan en el primer paso y no pueden dejarlo
esperando indefinidamente:

```mermaid
flowchart TB
    subgraph lector ["player (lector)"]
        direction TB
        R1["sem_wait(writer_mutex)"] --> R2["sem_wait(readers_count_mutex)<br/>readers_count++<br/>si es el primero: sem_wait(state_mutex)<br/>sem_post(readers_count_mutex)"]
        R2 --> R3["sem_post(writer_mutex)"]
        R3 --> R4(["lee GameState<br/>(en paralelo con otros lectores)"])
        R4 --> R5["sem_wait(readers_count_mutex)<br/>readers_count--<br/>si es el ultimo: sem_post(state_mutex)<br/>sem_post(readers_count_mutex)"]
    end
    subgraph escritor ["master (escritor)"]
        direction TB
        W1["sem_wait(writer_mutex)"] --> W2["sem_wait(state_mutex)"]
        W2 --> W3(["modifica GameState<br/>(exclusivo)"])
        W3 --> W4["sem_post(state_mutex)<br/>sem_post(writer_mutex)"]
    end
```

Ciclo master-vista, que se repite tras cada cambio de estado (incluidos el frame inicial y el final):

```mermaid
sequenceDiagram
    participant M as master
    participant S as GameSync
    participant V as view

    V->>S: sem_wait(view_notify)
    Note over V: bloqueada hasta que haya algo nuevo
    M->>S: sem_post(view_notify)
    activate M
    Note over M: espera view_done con sem_timedwait:<br/>cada 250 ms chequea con waitid(WNOHANG)<br/>si la vista murio (si murio, termina el juego)
    S-->>V: despierta
    V->>V: screen_draw(state)
    V->>S: sem_post(view_done)
    S-->>M: sem_timedwait(view_done) retorna
    deactivate M
    M->>M: nanosleep(delay)
    Note over V: si game_over: espera una tecla y termina
```

Una solicitud de movimiento de punta a punta:

```mermaid
sequenceDiagram
    participant P as player id
    participant S as GameSync
    participant M as master
    participant V as view

    P->>S: sem_wait(player_turn[id])
    Note over P: bloqueado si su solicitud anterior<br/>todavia no fue procesada
    P->>S: state_reader_lock()
    P->>P: strategy_decide_move(state)
    P->>S: state_reader_unlock()
    P->>M: write(stdout, move) por su pipe
    Note over M: pselect() detecta los pipes listos<br/>y los atiende en round-robin
    M->>M: read(move)
    M->>S: state_writer_lock()
    M->>M: board_apply_move() (valido o invalido, se contabiliza)
    M->>M: si fue valido: board_update_blocked_players()
    M->>S: state_writer_unlock()
    M->>S: sem_post(player_turn[id])
    Note over P: ya puede enviar su proxima solicitud
    M->>V: ciclo master-vista (diagrama anterior)
```

**Comunicación jugador → master.** Cada jugador tiene un pipe anónimo propio; el extremo de
escritura se redirige a su `stdout` (`dup2`) antes del `exec`. El master conserva solo los extremos
de lectura y usa `pselect` sobre todos ellos para atender solicitudes sin espera activa.

**Señales (`SIGTERM` / `SIGUSR1`).** Se manejan con `sigaction` (sin `SA_RESTART`) y quedan
desbloqueadas todo el tiempo salvo en la sección crítica que rodea a cada `pselect` (bloquear →
chequear flags → `pselect` con la máscara vieja → desbloquear), la única ventana donde se podría
perder una señal que llega justo antes de dormirse. `SIGTERM` termina el juego con el mismo cierre
que un final natural. `SIGUSR1` alterna pausa/reanudación: en pausa no se procesan movimientos, no
se actualiza el estado ni avanza el timeout; al reanudar se suma la duración de la pausa al
deadline, así el timeout continúa donde se pausó. Las señales estándar no se encolan: dos `SIGUSR1`
casi simultáneas pueden llegar como una sola.

```mermaid
stateDiagram-v2
    [*] --> Jugando
    Jugando --> Pausado: SIGUSR1
    Pausado --> Jugando: SIGUSR1
    Jugando --> Terminado: SIGTERM / timeout / todos bloqueados / murio la vista
    Pausado --> Terminado: SIGTERM
    Terminado --> [*]

    note right of Pausado
        no procesa movimientos
        no avanza el timeout
        pselect sin pipes ni timeout:
        solo lo despierta una senal
    end note

    note right of Terminado
        game_over = true, notifica a la vista,
        libera player_turn de los vivos
        y espera a todos los hijos
    end note
```

## Bonus: jugadores remotos

**Implementado solo en la rama `bonus`.** Commit: `c342ecb` (último commit de la rama que toca
código; los posteriores solo cambian el README). Para replicarlo: `git checkout bonus`, compilar
como se indica en [Compilación](#compilación) y seguir [Ejecución del bonus](#ejecución-del-bonus).

El bonus permite correr un jugador en otra máquina, comunicándose por **TCP** en lugar de por la
memoria compartida. **No se modificó ninguno de los tres binarios obligatorios** ni el header
compartido: el master no sabe que uno de sus "jugadores" está en otra máquina. Se agregan dos
binarios:

- **`bin/remote_adapter`**: corre junto al master. Ante él se comporta como un `bin/player`: recibe
  `ancho alto id`, se adjunta a `GameState`/`GameSync`, espera en `player_turn[id]` y escribe el
  movimiento por `stdout`. La diferencia es que no decide el movimiento: se lo pide por TCP al
  `remote_player`.
- **`bin/remote_player`**: corre en la otra máquina y recibe `host puerto`. No usa la memoria
  compartida ni los semáforos (no linkea `shm`/`sync`): todo lo que sabe del tablero le llega por el
  socket, y reconstruye una `GameState` local para reusar `strategy_decide_move` sin cambios.

```mermaid
flowchart LR
    subgraph maquinaA ["maquina A -- contenedor con el master"]
        M(["master"])
        V(["view"])
        RA0(["remote_adapter<br/>player 0"])
        RA1(["remote_adapter<br/>player 1"])
        SHM["/game_state + /game_sync"]
        M --- SHM
        V --- SHM
        RA0 --- SHM
        RA1 --- SHM
        RA0 -->|"pipe: move"| M
        RA1 -->|"pipe: move"| M
        M -.->|"player_turn[0]"| RA0
        M -.->|"player_turn[1]"| RA1
    end
    subgraph maquinaB ["maquina B"]
        RP0(["remote_player"])
        RP1(["remote_player"])
    end
    RP0 <-->|"TCP :9000"| RA0
    RP1 <-->|"TCP :9001"| RA1
```

### Decisiones de diseño del bonus

**Adapter.** El `remote_adapter` implementa el contrato de un player hacia el master y lo traduce a
una conversación de red. El bucle (`adapter_run`) depende de una interfaz `MoveProvider`
(`decide_move(ctx, estado, id, *out)`), no del socket; la única implementación es la de TCP.

**El adapter es el servidor TCP.** El master le fija el argv (`ancho alto id`) y no hay forma de
pasarle a dónde conectarse; al `remote_player`, en cambio, sí se le puede pasar `host puerto`. El
puerto se deriva del id: `9000 + id`.

**Protocolo.** Una vez al conectar, el adapter manda un handshake (ancho, alto e id). Después, en
cada turno, manda un snapshot del estado y se bloquea esperando la respuesta de 1 byte. No se envía
`GameState` en crudo (depende del padding, del tamaño de los tipos y del endianness): se serializa
campo por campo con los enteros en network byte order. Como TCP no preserva los límites de los
mensajes, todos los campos tienen longitud conocida y `send_all`/`recv_all` iteran hasta completar
la cantidad exacta de bytes.

| Momento           | Sentido          | Contenido                                                                                                                               |
| ----------------- | ---------------- | --------------------------------------------------------------------------------------------------------------------------------------- |
| Handshake (1 vez) | adapter → player | `width` (u16), `height` (u16), `id` (u8)                                                                                                |
| Cada turno        | adapter → player | `player_count` (u8); por jugador `x` (u16), `y` (u16), `score` (u32), `blocked` (u8); luego el tablero (`width*height` bytes con signo) |
| Respuesta         | player → adapter | 1 byte: `0..7` movimiento, `0xFF` = sin movimiento válido                                                                               |

Una partida de punta a punta para un jugador remoto:

```mermaid
sequenceDiagram
    participant M as master
    participant A as remote_adapter (player id)
    participant P as remote_player

    Note over A,P: conexion (una vez)
    A->>A: listen(9000 + id), poll() con timeout de 30 s
    P->>A: connect() (reintenta cada 1 s, hasta 30 s)
    A->>P: handshake: width, height, id

    Note over M,P: cada turno
    A->>A: sem_wait(player_turn[id])
    A->>A: state_reader_lock(), copia el estado, state_reader_unlock()
    A->>P: estado serializado (jugadores + tablero)
    P->>P: strategy_decide_move(copia local)
    P->>A: 1 byte: movimiento 0..7, o 0xFF
    A->>M: write(stdout, move)
    M->>A: procesa la solicitud y sem_post(player_turn[id])

    Note over M,P: fin (game_over, 0xFF o falla de red)
    A->>P: close(socket)
    P->>P: termina (tras mandar 0xFF, o al ver la conexion cerrada)
    A->>A: termina: el master ve EOF en su pipe
```

**No retener locks durante E/S de red.** Si el adapter retuviera el lock de lectura durante el
round-trip TCP, frenaría al master (y, por la prioridad al escritor, a todos los jugadores) por lo
que tarde la red. Por eso `adapter_run` copia el estado a un buffer propio bajo el lock, lo suelta,
y recién entonces habla por red.

**Espera acotada de la conexión.** El master espera a sus hijos al terminar, así que un adapter
colgado lo cuelga a él. El `accept` usa `poll()` con timeout y el `remote_player` reintenta el par
`connect` + handshake cada 1 segundo, con una cota total; ambos 30 s por defecto. Si se agota, el
adapter termina y el master lo ve como un jugador que se fue (EOF en el pipe). Cualquier fallo de red
durante la partida también hace que el adapter termine ordenadamente. El listener usa
`SO_REUSEADDR` para poder volver a levantar el adapter en el mismo puerto apenas termina una
partida.

**Configuración por entorno.** `CHOMPCHAMPS_PORT_BASE` (default `9000`),
`CHOMPCHAMPS_ACCEPT_TIMEOUT` y `CHOMPCHAMPS_CONNECT_TIMEOUT` (default `30` segundos). Nuestro master
usa `execv`, que propaga el entorno, así que las variables exportadas antes de correrlo llegan al
adapter. `spec/ChompChamps` usa `execve` con `envp` vacío (va con su `setuid`: al lanzar binarios
bajo otro UID, limpiar el entorno evita inyecciones tipo `LD_PRELOAD`), así que bajo el master de la
cátedra quedan los defaults.

### Ejecución del bonus

Conviene usar un `-t` mayor al tiempo que se tarde en levantar los `remote_player`: el timeout del
master corre desde que empieza la partida, y si vence antes de que se conecten, el juego termina sin
movimientos.

Una sola máquina (todo en el mismo contenedor, abriendo otra terminal con `docker exec`):

```
# master con dos jugadores remotos + vista
bin/master -w 10 -h 10 -t 60 -v bin/view -p bin/remote_adapter bin/remote_adapter

# en otra terminal del mismo contenedor: un remote_player por adapter (puerto 9000 + id)
bin/remote_player 127.0.0.1 9000 &
bin/remote_player 127.0.0.1 9001 &
```

Dos máquinas, con túnel SSH (master y adapters en la máquina A, players en la B). El contenedor de
A tiene que publicar los puertos de los adapters para que el túnel llegue a ellos:

```
# en A: contenedor con los puertos publicados, y adentro el master con dos adapters
docker run --rm -it -p 9000-9001:9000-9001 -v "$(pwd)":/work -w /work agodio/itba-so-multiarch:3.1 bash
bin/master -w 10 -h 10 -t 60 -p bin/remote_adapter bin/remote_adapter

# en B: tunel que reenvia los puertos de los adapters de A
ssh -N -L 9000:localhost:9000 -L 9001:localhost:9001 usuario@maquinaA &

# en B: los players, conectando al tunel local
bin/remote_player 127.0.0.1 9000 &
bin/remote_player 127.0.0.1 9001 &
```

## Limitaciones

- El jugador (`strategy_decide_move` en `src/player/strategy.c`) usa una heurística greedy: se
  mueve a la celda libre adyacente de mayor recompensa y, ante empate, a la primera en sentido
  horario. No es óptima (el enunciado no lo exige), pero decide de forma automática y
  determinística y solo elige celdas que ve libres (otro jugador puede ganarle esa celda antes de
  que el master procese la solicitud, y entonces cuenta como inválida).
- **Valgrind reporta bloques "possibly lost" en la vista cuando corre en una terminal** (unos
  700 bytes, sin ningún "definitely lost"). No son pérdidas de nuestro código: esa memoria la
  reserva ncurses (`libncurses`/`libtinfo`) para su caché interna de secuencias de la terminal
  durante `initscr()` y `doupdate()`, y la librería no la libera al terminar el proceso. Lo verificamos observando que en todas las trazas de Valgrind la memoria se reserva dentro de ncurses; nuestro código solo aparece como quien llama a initscr() y doupdate().
- **(bonus)** La configuración por variable de entorno solo funciona con nuestro master. Bajo
  `spec/ChompChamps` quedan los defaults (`9000 + id`, 30 s).
- **(bonus)** Un solo `remote_player` por `remote_adapter`, sin reconexión: si se cae a mitad de
  partida, ese jugador termina.
- **(bonus)** Mezclar jugadores locales y remotos es posible pero injusto: el remoto paga un
  round-trip TCP por turno. En pruebas locales, el local hizo entre 2 y 3 veces más movimientos válidos que el remoto.
- **(bonus)** El canal TCP no tiene autenticación ni cifrado, y el adapter escucha en todas las
  interfaces: el primero que se conecta a su puerto es aceptado como su `remote_player`.

## Problemas encontrados y soluciones

- **Un extremo de escritura de pipe abierto de más impide detectar EOF.** Si el master conservara
  el extremo de escritura del pipe de un jugador, nunca vería EOF aunque ese jugador terminara. Por
  eso el padre cierra `write_fd` apenas hace el `fork` de cada jugador, y cada hijo (jugadores y
  vista) cierra los pipes de los demás antes del `exec`. La vista al principio no lo hacía, y
  `valgrind --track-fds=yes` lo reportaba.
- **Inicialización parcial de recursos.** `shm_create_state`/`shm_create_sync`, `sync_init`,
  `pipes_create` y `players_spawn` pueden fallar a mitad de camino (por ejemplo, en el tercero de
  los catorce semáforos). En todos los casos se hace rollback de lo ya creado, para no dejar memoria
  compartida, semáforos, pipes o procesos huérfanos.


- **(bonus) Un `connect()` a través de un túnel SSH siempre tiene éxito.** El cliente SSH acepta
  la conexión local aunque del otro lado no haya nadie escuchando todavía; el fallo recién aparece
  cuando no llega el handshake. Por eso se reintenta el par `connect()` + handshake, no solo el
  `connect()`.
- **(bonus) Variables de entorno ignoradas bajo el master de referencia.** Las variables
  `CHOMPCHAMPS_*` andaban con nuestro master pero no con `spec/ChompChamps`. Con un binario espía
  se verificó que este lanza a los hijos con `envp` vacío; se documentó como limitación.

## Uso de IA y citas

Durante el desarrollo se usó Claude Code (Anthropic) como asistente: para consultar dudas sobre
las APIs POSIX usadas (memoria compartida, semáforos, `pselect`, sockets), revisar código y
redactar documentación. Para que siguiera las convenciones del proyecto se le dio un archivo de
instrucciones con, entre otras, estas pautas:

- **Responsabilidad única (SRP)**: cada función hace una sola cosa, y cada archivo también (por
  ejemplo, `shm.c` solo maneja memoria compartida y `sync.c` solo semáforos).
- **DRY**: la lógica repetida va a un helper (como `shm_map` o la inicialización de semáforos en
  `sync_init`) en vez de copiarse.
- **Sin magic numbers**: todo número con significado va como `#define` o `const` con nombre.
- **Manejo de errores**: las funciones devuelven `0`/`-1` seteando `errno`, se chequea todo retorno
  de syscall y, si una inicialización de varios pasos falla a mitad, se hace rollback.
- **Pruebas**: compilar sin warnings, correr Valgrind en el contenedor de la cátedra y probar la
  vista y el jugador contra `spec/ChompChamps`.

Todo el código sugerido fue revisado, adaptado y probado por el grupo dentro del
contenedor de la cátedra.

No se incorporaron fragmentos de código de terceros más allá de los patrones clásicos vistos en la
materia.
