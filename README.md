# ChompChamps

TP1 de Sistemas Operativos (ITBA) sobre comunicación entre procesos (IPC). Se implementan tres
binarios en C que se coordinan vía memoria compartida, semáforos POSIX y pipes:

- **master** (`bin/master`): arma el tablero, crea a los jugadores y a la vista, y arbitra el juego.
- **view** (`bin/view`): proceso de solo lectura que imprime el estado del tablero cada vez que el
  master lo notifica.
- **player** (`bin/player`): proceso que decide y envía movimientos sobre el tablero.

Además, el [bonus](#bonus-jugadores-remotos) agrega dos binarios (`bin/remote_adapter` y
`bin/remote_player`) para correr jugadores en otra máquina, comunicándose por TCP en vez de por la
memoria compartida.

## Compilación

```
make          # compila los 3 binarios obligatorios y los 2 del bonus (bin/remote_adapter, bin/remote_player)
make clean    # borra bin/ y obj/
```

El enunciado exige desarrollar, compilar y correr todo dentro de la imagen Docker de la cátedra
(trae Valgrind y es donde se evalúan los binarios):

```
docker pull agodio/itba-so-multiarch:3.1

# compilar
docker run --rm -v "$(pwd)":/work -w /work agodio/itba-so-multiarch:3.1 make

# shell interactiva, para correr y probar los binarios a mano
docker run --rm -it -v "$(pwd)":/work -w /work agodio/itba-so-multiarch:3.1 bash
```

La vista usa **ncurses** . La imagen de la cátedra trae la librería pero no sus headers, así que hay que instalarlos una vez dentro del contenedor, antes de `make`:

```
apt-get update && apt-get install -y libncurses-dev
```

En Mac (particularmente Apple Silicon) el `make` fuera del contenedor ni siquiera linkea: falta
`-lrt` y `sem_init`/`sem_destroy` están deprecados fuera de Linux. No usar el host para compilar
ni para correr los binarios, y no asumir que Valgrind está disponible ahí.

Si hacen falta dos `docker run` en paralelo (por ejemplo dos terminales) que vean la misma memoria
compartida, hay que agregar `--ipc=host` a ambos, o usar `docker exec` sobre un contenedor ya
corriendo: cada `docker run` sin eso arranca con su propio `/dev/shm` aislado. En el sistema real
esto no aplica — master, view y player corren como procesos (fork/exec) dentro de un mismo
contenedor.

## Ejecución

```
bin/master [-w width] [-h height] [-d delay] [-t timeout] [-s seed] [-v view] -p player1 [player2 ...]
```

| Opción | Significado                                                 | Default      |
| ------ | ----------------------------------------------------------- | ------------ |
| `-w`   | ancho del tablero                                           | `10`         |
| `-h`   | alto del tablero                                            | `10`         |
| `-d`   | ms de espera del master al imprimir el estado               | `200`        |
| `-t`   | segundos sin movimientos válidos antes de terminar el juego | `10`         |
| `-s`   | semilla para generar el tablero                             | `time(NULL)` |
| `-v`   | ruta del binario de la vista                                | sin vista    |
| `-p`   | rutas de los binarios de los jugadores (1 a 9, obligatoria) | —            |

Ejemplo, corriendo todo dentro del contenedor:

```
bin/master -w 15 -h 10 -d 100 -v bin/view -p bin/player bin/player
```

El master nunca invoca a `view`/`player` con un shell (usa `fork` + `execv`), así que `-v` y `-p`
deben ser rutas a los binarios (relativas o absolutas), no comandos.

### Rutas de vista y jugador para el torneo

Para el torneo, la cátedra corre su propio master de referencia (`spec/ChompChamps`) contra
nuestros binarios de vista y jugador. Después de `make`, esas rutas son:

```
bin/view
bin/player
```

Por ejemplo, para probar nuestra vista y jugador contra el master de referencia:

```
spec/ChompChamps -w 10 -h 10 -v bin/view -p bin/player bin/player
```

`view` espera `<ancho> <alto>` como argv y `player` espera `<ancho> <alto> <id>` (`id` en
`[0, MAX_PLAYERS)`); ambos son los que les pasa cualquier master, propio o de referencia, así que
no hace falta invocarlos a mano salvo para debuggear.

## Arquitectura y decisiones de diseño

```
include/                structs compartidas (GameState, GameSync) y constantes globales
src/shared/             codigo comun a los 3 binarios (memoria compartida, sincronizacion, parseo de args)
src/master/             logica especifica del master
src/master/children/    spawn, pipes y espera final de los procesos hijos (jugadores y vista)
src/view/               logica especifica de la vista
src/player/             logica especifica del jugador
src/remote_common/      (bonus) codigo de red comun a remote_adapter y remote_player (sockets + formato de cable)
src/remote_adapter/     (bonus) adapter que se hace pasar por player ante el master y delega por TCP
src/remote_player/      (bonus) jugador que corre en otra maquina, sin acceso a la memoria compartida
```

Acá se documentan las decisiones de diseño puntuales de este TP.

**Comunicación entre procesos.** El master es el único que crea y escribe los recursos
compartidos (las dos memorias y los semáforos); la vista es de solo lectura y cada jugador lee el
estado bajo el protocolo lector-escritor descrito más abajo.

**Movimientos.** Un movimiento es un `unsigned char` en `[0, 7]`: dirección `0` es "arriba" y las
siguientes avanzan en sentido horario (`MOVE_DX`/`MOVE_DY` en `include/chompchamps.h`).

**Tablero (`GameState.board`).** Es un arreglo de `signed char` de tamaño `width * height`. Una
celda libre vale su recompensa, entre `CELL_REWARD_MIN` y `CELL_REWARD_MAX` (1 a 9). Una celda
capturada por el jugador `id` vale `-id`: como las recompensas nunca son `0`, el jugador `0` puede
representarse con `0` sin ambigüedad con una celda libre.

**Generación del tablero.** Las recompensas se generan con `rand_r` y una semilla propia (`-s`),
en vez de `rand()`/`srand()`, para no depender de un estado global compartido con el resto del
programa y para que el resultado dependa únicamente de la seed recibida. La posición inicial de
cada jugador, en cambio, depende solo de `width`/`height`/`player_count` (nunca de la seed): se
parte el tablero en una grilla de sectores lo más cuadrada posible dado el aspect ratio, y se ubica
a cada jugador en el centro de su sector. No se buscó replicar el algoritmo de distribución inicial
del master de referencia (el enunciado no lo exige), solo garantizar determinismo y equidad
razonable entre jugadores.

**Vista.** Dibuja con ncurses en cuatro paneles: título, tablero, marcador y barra de estado. Cada
jugador tiene un color propio; su recorrido se pinta en el tono apagado de ese color y la celda
donde está parado en el tono intenso, con su número encima. Necesita una terminal de al menos
`ancho * 2 + 51` columnas y `alto + 8` filas (un tablero 10x10 entra en 71x18; con muchos jugadores
el marcador pide alguna fila más); si es más chica, avisa cuánto le falta en vez de dibujar un
tablero cortado. Con `TERM=xterm-256color` cada jugador tiene un color distinto; con `xterm` a
secas cae a la paleta de 8 colores y se repiten a partir del séptimo jugador.

**Sincronización (`GameSync`).**

- `view_notify` / `view_done`: protocolo de a pares entre master y vista. El master, después de
  modificar el estado, hace `sem_post(view_notify)` y espera en `sem_wait(view_done)`; la vista
  espera en `view_notify`, imprime, y devuelve el control con `sem_post(view_done)`. Mientras el
  master está bloqueado en `view_done` nadie vuelve a tocar el estado, así que la vista no necesita
  ninguna otra sincronización para leerlo de forma segura.
- `writer_mutex` / `state_mutex` / `readers_count_mutex` / `readers_count`: patrón lector-escritor
  clásico para que los jugadores (lectores, uno por proceso) puedan leer `GameState` en paralelo
  entre sí sin bloquearse mutuamente, pero nunca al mismo tiempo que el master (escritor) lo
  modifica. `writer_mutex` le da prioridad al escritor frente a lectores nuevos una vez que está
  esperando, evitando inanición del master.
- `player_turn[MAX_PLAYERS]`: un semáforo por jugador, en `1` al arrancar. Cada jugador hace
  `sem_wait(player_turn[id])` antes de enviar una solicitud de movimiento por su pipe, garantizando
  que nunca tenga más de una solicitud sin procesar a la vez. El master lo libera
  (`sem_post`) una única vez por cada solicitud recibida —válida o inválida— al terminar de
  procesarla. Esto **no** implementa la política de atención round-robin en sí (decidir a qué
  jugador atender primero entre los que tienen solicitud pendiente es responsabilidad de quien
  orquesta esa atención, vía `pselect` sobre los pipes), solo evita que un jugador inunde su propio
  pipe con más de un pedido pendiente.

A continuación, estos dos protocolos como diagramas de secuencia. Primero, el ciclo master-vista
(se repite en cada cambio de estado, incluyendo el frame inicial y el final):

```mermaid
sequenceDiagram
    participant M as "master"
    participant V as "view"

    Note over M,V: se repite en cada cambio de estado
    M->>M: state_writer_lock() / modifica GameState / state_writer_unlock()
    M->>V: sem_post(view_notify)
    activate M
    Note over M: sem_wait(view_done) -- bloqueado
    V->>V: sem_wait(view_notify) retorna
    V->>V: screen_draw(state)
    V->>M: sem_post(view_done)
    deactivate M
    M->>M: nanosleep(delay_ms)
```

Y una solicitud de movimiento de un jugador, de punta a punta:

```mermaid
sequenceDiagram
    participant P as "player id"
    participant Sy as "GameSync"
    participant M as "master"

    P->>Sy: sem_wait(player_turn[id])
    Note right of P: bloqueado hasta que el master<br/>libere su turno anterior
    P->>Sy: state_read_lock()
    Note over Sy: lector: writer_mutex -> readers_count++<br/>(el 1er lector toma state_mutex) -> libera writer_mutex
    P->>P: strategy_decide_move(state)
    P->>Sy: state_read_unlock()
    P->>M: write(stdout, move) -- pipe anonimo
    M->>M: pselect() detecta el pipe listo / read(move)
    M->>Sy: state_writer_lock()
    Note over Sy: escritor: writer_mutex + state_mutex<br/>(prioridad sobre lectores nuevos, evita su inanicion)
    M->>M: board_apply_move() + board_update_blocked_players()
    M->>Sy: state_writer_unlock()
    M->>Sy: sem_post(player_turn[id])
    Note left of M: recien aca el jugador puede<br/>mandar su proxima solicitud
```

**Comunicación jugador → master.** Cada jugador tiene un pipe anónimo propio; el extremo de
escritura se redirige a su `stdout` (`dup2`) antes del `exec`, así que un jugador manda sus
movimientos escribiéndolos por `stdout` sin necesidad de conocer el descriptor del pipe. El master
conserva solo el extremo de lectura de cada pipe y usa `pselect` sobre todos ellos para atender
solicitudes sin espera activa.

**Señales (`SIGTERM` / `SIGUSR1`).** Se manejan con el mecanismo tradicional (`sigaction`, sin
`SA_RESTART`) y quedan desbloqueadas todo el tiempo salvo en la breve sección crítica que rodea a
cada `pselect` (bloquear → chequear flags → `pselect` con la máscara vieja → desbloquear), la única
ventana donde se podría perder una señal que llega justo antes de dormirse. `SIGTERM` termina el
juego (mismo cierre que un timeout o que "todos bloqueados"). `SIGUSR1` alterna pausa/reanudación:
en pausa no se procesan movimientos, no se actualiza el estado ni avanza el timeout —al reanudar,
el timeout continúa exactamente donde se pausó, sumando la duración de la pausa al deadline en vez
de reiniciarlo—. Las señales estándar no se encolan: dos `SIGUSR1` enviadas casi en simultáneo
pueden coalescer en una sola entrega (limitación inherente del mecanismo, no de esta
implementación).

```mermaid
stateDiagram-v2
    [*] --> Jugando
    Jugando --> Pausado: SIGUSR1
    Pausado --> Jugando: SIGUSR1
    Jugando --> Terminado: SIGTERM / timeout / todos bloqueados
    Pausado --> Terminado: SIGTERM
    Terminado --> [*]

    note right of Pausado
        no se procesan movimientos
        no avanza el timeout
        pselect se bloquea sin timeout,
        solo lo despierta una senal
    end note
```

**Parseo de argumentos.** `parse_ushort`/`parse_uint` (en `src/shared/args.c`) son la base común
para toda opción numérica de `master`, `view` y `player`; validan explícitamente que no haya signo,
basura al final del string ni overflow (algo que `strtoul` sola no garantiza).

## Bonus: jugadores remotos

Se implementó el bonus de **jugadores remotos**: correr un jugador en otra máquina, que se comunica
con el master por **TCP** en lugar de por la memoria compartida. La pieza central es el
`remote_adapter`, que ante el master se comporta exactamente como un `bin/player` y traduce cada
turno a un intercambio con un `remote_player` del otro lado de la red. **No se modificó ninguno de
los tres binarios obligatorios** ni el header compartido: el master no sabe que uno de sus
"jugadores" está en otra máquina.

**Implementado en la rama `bonus`** (no está mergeada a `main`: `git diff main...bonus` son solo
los archivos nuevos de acá abajo más comentarios removidos en `src/master/game_loop.c`,
`src/view/main.c` y `src/view/colors.c`, sin ningún cambio de lógica). El commit `ddcc379`
(`refactor: quitar el retry de EINTR en net.c`) es el último que toca código del bonus; los commits
del bonus en sí van de `b674ad0` a `ddcc379` (`git log b674ad0..ddcc379` para verlos todos). Para
replicarlo: `git checkout bonus`, `make`, y las instrucciones de la sección "Ejecución" de este
mismo bloque de Bonus, más abajo.

Dos binarios nuevos:

- **`bin/remote_adapter`**: corre junto al master (misma máquina, mismo contenedor). Recibe
  `ancho alto id` por argv, se adjunta a `GameState`/`GameSync`, espera su turno en
  `player_turn[id]` y escribe el movimiento por `stdout` — indistinguible de `bin/player`. La
  diferencia es que no decide el movimiento: se lo pide por TCP al `remote_player`.
- **`bin/remote_player`**: corre en la otra máquina. Recibe `host puerto` por argv. **No toca la
  memoria compartida ni los semáforos** (no incluye ni linkea `shm`/`sync`): todo lo que sabe del
  tablero le llega por el socket. Reconstruye una `GameState` local en cada turno para reusar
  `strategy_decide_move` sin cambios.

### Conceptos teóricos

**Patrón Adapter (GoF, estructural).** Un adapter envuelve un objeto con la interfaz que el cliente
espera, para que dos interfaces incompatibles colaboren. Acá el cliente es el master, que sabe
hablar con "un player" (proceso hijo con un contrato fijo: argv, adjuntarse a la SHM, esperar en
`player_turn[id]`, escribir por `stdout`). El objeto adaptado es un jugador que solo habla TCP. El
`remote_adapter` implementa el contrato del player hacia el master y lo traduce a la conversación de
red hacia el `remote_player`. `adapter_run` depende de una interfaz `MoveProvider`
(`decide_move(ctx, estado, id, *out)`), no de una implementación concreta: se le puede inyectar una
estrategia local o el provider TCP sin tocar el bucle (inversión de dependencias).

**Modelo cliente-servidor y sockets TCP.** La API de sockets de Berkeley: el servidor hace
`socket()` + `bind()` (fijar puerto) + `listen()` (apertura pasiva) + `accept()`; el cliente hace
`socket()` + `connect()` (apertura activa). Quién es servidor es una decisión de diseño: acá el
**adapter es el servidor** porque el master le fija el argv y no hay forma de pasarle a dónde
conectarse, mientras que al `remote_player` sí se le puede pasar `host puerto`.

**TCP es un stream de bytes, no de mensajes.** TCP entrega los bytes en orden y sin errores, pero
**no preserva los límites de los `send()`**: un envío de 100 bytes puede llegar en dos lecturas de
50, y una lectura puede juntar dos mensajes. La aplicación impone su propio _framing_. Acá se hace
con campos de longitud conocida (el handshake son 5 bytes fijos; el header de estado se deriva de
`player_count`; el tablero mide `width*height`), y `send_all`/`recv_all` iteran hasta completar la
cantidad exacta de bytes, tolerando envíos y lecturas parciales.

**Serialización y byte order de red.** No se manda la struct `GameState` en crudo. El layout de una
struct en memoria depende del **padding** que mete el compilador, del **tamaño de los tipos** y del
**endianness** (orden de los bytes de un entero multibyte) — dos máquinas pueden no coincidir en
nada de eso. La solución es un **formato de cable** explícito, serializado campo por campo, con los
enteros multibyte en **network byte order** (big-endian, el estándar de Internet: `htons`/`htonl`
al enviar, `ntohs`/`ntohl` al recibir). El tablero son bytes con signo, no tiene endianness, y va
tal cual.

**Protocolo de aplicación: handshake + request/response.** Sobre el stream se define una pequeña
máquina de estados:

1. **Handshake**, una vez al conectar (`adapter → player`): ancho, alto e id, que no cambian en
   toda la partida. Con eso el player reserva el tablero y sabe qué jugador es.
2. **Ciclo de turno**, síncrono: el adapter manda el snapshot del estado y **se bloquea esperando**
   la respuesta de 1 byte (el movimiento `0..7`, o `0xFF` = "sin movimiento válido"). Un
   _round-trip_ por turno.

**Transparencia de ubicación (RPC).** La idea de fondo es la **llamada a procedimiento remoto**:
"decidir un movimiento" era una llamada local (`strategy_decide_move`) y pasa a viajar por la red.
Toda RPC tiene las mismas partes: _marshalling_ de los argumentos (serializar el estado),
transporte, ejecución remota, _marshalling_ del resultado, _unmarshalling_ y retorno. El
`MoveProvider` hace ese salto transparente para `adapter_run`, que no distingue local de remoto.

**Concurrencia: no retener locks durante E/S de red.** Una sección crítica debe ser corta y
**nunca bloquearse en E/S de latencia no acotada**. Si el adapter retuviera `writer_mutex`/
`state_mutex` durante el round-trip TCP, congelaría al master y a todos los jugadores por lo que
tarde la red (segundos, o para siempre si el player murió). Por eso `adapter_run` **copia el estado
a un buffer propio bajo el lock, lo suelta, y recién entonces habla por red** — el mismo "copiar y
salir" de cualquier handler que después hace trabajo lento.

**Esperas acotadas.** Ningún `accept`/`connect`/`recv` espera para siempre: el master hace `wait()`
de sus hijos, así que un adapter colgado lo cuelga a él y rompe la terminación del juego. El
`accept` usa `poll()` con timeout; el `connect`+`handshake` se reintenta con una cota total (30s
por defecto). Al agotarse, el adapter termina ordenadamente y el master lo ve como un jugador que
se fue (EOF en el pipe). Es una garantía de _liveness_: el sistema siempre progresa hacia la
terminación.

- Cualquier fallo de red hace que `decide_move` devuelva `false`: el adapter corta ordenadamente y
  el resto de la partida sigue.

**`TIME_WAIT` y `SO_REUSEADDR`.** Al cerrar una conexión TCP, el extremo que cierra activo deja el
par (IP, puerto) en `TIME_WAIT` unos segundos para absorber segmentos rezagados. Sin
`SO_REUSEADDR`, volver a hacer `bind()` en ese puerto durante esa ventana falla con `EADDRINUSE` —
molesto al reencender el adapter entre partidas. La opción habilita el rebind.

**Puerto derivado del id.** El master le fija el argv al adapter (`ancho alto id`), así que no
puede recibir un puerto por línea de comandos: lo calcula como `9000 + id`. La base se puede
cambiar con la variable de entorno `CHOMPCHAMPS_PORT_BASE`.

**Herencia en `fork`/`exec`.** Un hijo hereda los descriptores abiertos y, según la variante de
`exec`, el entorno: `execv` propaga `environ`, `execve` recibe un `envp` explícito. Nuestro master
usa `execv`, así que las variables `CHOMPCHAMPS_*` exportadas antes de correrlo llegan al adapter.
`spec/ChompChamps` usa `execve` con `envp` vacío — deliberado, va con su `setuid`: al lanzar
binarios ajenos bajo otro UID, limpiar el entorno evita inyecciones tipo `LD_PRELOAD`.
Consecuencia: bajo el master de la cátedra los puertos y timeouts quedan en sus defaults
(`9000 + id`, 30s), no son configurables.

**SSH port forwarding (dos máquinas).** Para conectar máquinas sin exponer puertos se usa un túnel
SSH (`ssh -L puertoLocal:localhost:puertoRemoto host`): reenvía un puerto local a la otra punta por
la conexión cifrada. Detalle que motivó reintentar el _handshake_ y no solo el `connect`: a través
del túnel el `connect` local **siempre** tiene éxito (lo completa el cliente SSH) aunque del otro
lado todavía no escuche nadie; el fallo real recién aparece cuando no llega el handshake.

### Arquitectura

`src/remote_common/` no vive en `src/shared/` a propósito: ese directorio entra entero en master,
view y player, que no usan sockets. El `remote_player` referencia `src/player/strategy.c` tal cual
(vía Makefile, con un `-Isrc/player` _target-specific_), sin moverla ni duplicarla, para no tocar
nada de lo obligatorio.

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

El `remote_adapter` habla con el master igual que cualquier player (SHM + semáforos + pipe) y es a
la vez servidor TCP para su `remote_player`. Un turno de punta a punta:

```mermaid
sequenceDiagram
    participant M as "master"
    participant A as "remote_adapter (player id)"
    participant P as "remote_player"

    Note over A,P: una sola vez, al conectar
    P->>A: connect() (reintenta hasta 30s)
    A->>P: handshake: ancho, alto, id

    Note over M,P: se repite en cada turno
    M->>A: sem_post(player_turn[id])
    A->>A: state_read_lock / memcpy(snapshot) / state_read_unlock
    A->>P: estado serializado (jugadores + tablero, network order)
    P->>P: strategy_decide_move(snapshot, id)
    P->>A: 1 byte: movimiento 0..7, o 0xFF = sin movimiento
    A->>M: write(stdout, move)
    M->>M: aplica el movimiento
    M->>A: sem_post(player_turn[id])

    Note over A,P: al terminar la partida
    A->>P: close(socket)
    P->>P: recv() devuelve EOF, termina 0
```

### Formato de cable

| Momento           | Sentido          | Contenido                                                                                                                               |
| ----------------- | ---------------- | --------------------------------------------------------------------------------------------------------------------------------------- |
| Handshake (1 vez) | adapter → player | `width` (u16), `height` (u16), `id` (u8)                                                                                                |
| Cada turno        | adapter → player | `player_count` (u8); por jugador `x` (u16), `y` (u16), `score` (u32), `blocked` (u8); luego el tablero (`width*height` bytes con signo) |
| Respuesta         | player → adapter | 1 byte: `0..7` movimiento, `0xFF` = sin movimiento válido                                                                               |

Los `u16`/`u32` viajan en network byte order. No se envía `GameState` en crudo: se serializa campo
por campo para no depender del padding ni del tamaño de los tipos de cada arquitectura.

### Ejecución

Los timeouts y la base de puertos son configurables por variable de entorno (solo bajo nuestro
master; ver _Herencia en fork/exec_): `CHOMPCHAMPS_PORT_BASE` (default `9000`),
`CHOMPCHAMPS_ACCEPT_TIMEOUT` y `CHOMPCHAMPS_CONNECT_TIMEOUT` (default `30` segundos).

Una sola máquina (todo en el mismo contenedor, vía `docker exec`):

```
# master con dos jugadores remotos + vista
bin/master -w 10 -h 10 -v bin/view -p bin/remote_adapter bin/remote_adapter

# en otra terminal del mismo contenedor: un remote_player por adapter (puerto 9000 + id)
bin/remote_player 127.0.0.1 9000 &
bin/remote_player 127.0.0.1 9001 &
```

Se puede arrancar cualquiera de los dos lados primero: el adapter espera al player hasta 30s y el
player reintenta conectarse hasta 30s.

Dos máquinas, con túnel SSH (master y adapters en la máquina A, players en la B):

```
# en A: master con dos adapters
bin/master -w 10 -h 10 -p bin/remote_adapter bin/remote_adapter

# en B: tunel que reenvia los puertos de los adapters de A
ssh -N -L 9000:localhost:9000 -L 9001:localhost:9001 usuario@maquinaA &

# en B: los players, conectando al tunel local
bin/remote_player 127.0.0.1 9000 &
bin/remote_player 127.0.0.1 9001 &
```

## Limitaciones

- El jugador automático (`strategy_decide_move` en `src/player/strategy.c`) usa una heurística
  greedy simple: se mueve a la celda libre adyacente de mayor recompensa y, ante empate, a la
  primera en sentido horario. No es necesariamente óptima —el enunciado no lo exige, solo pide que
  el jugador decida de forma automática y determinística— pero evita mandar solicitudes inválidas
  cuando hay alguna opción válida disponible.
- La vista necesita una terminal real de al menos `ancho * 2 + 51` columnas por `alto + 8` filas
  (ver la sección de Vista más arriba); si no entra, avisa cuánto le falta en vez de dibujar un
  tablero cortado. Sin terminal (`stdout` redirigido) sigue respetando el protocolo con el master,
  simplemente no dibuja nada.
- Máximo 9 jugadores por partida (`MAX_PLAYERS`), tal como fija el enunciado.
- Los chequeos de consistencia de protocolo que hace el master de referencia (los mensajes tipo
  "View must sem_post(B)") no están replicados en nuestro master: el enunciado aclara
  explícitamente que no es necesario implementarlos.
- **(bonus)** La configuración por variable de entorno (`CHOMPCHAMPS_PORT_BASE` y los timeouts)
  solo funciona lanzando el `remote_adapter` con nuestro propio master. Bajo `spec/ChompChamps`
  quedan fijos en su default (`9000 + id`, 30s) — ver _Problemas encontrados_.
- **(bonus)** Un solo `remote_player` por `remote_adapter`, sin reconexión. Si se cae a mitad de
  partida, ese jugador termina y nadie puede tomar su lugar en la misma partida.
- **(bonus)** Mezclar jugadores locales y remotos en la misma partida es posible pero injusto: el
  local decide al instante, el remoto paga un _round-trip_ TCP por turno. Verificado en pruebas
  locales (sin latencia de red real de por medio): el local llega a hacer entre 2 y 3 veces más
  movimientos válidos que el remoto en la misma partida. Con dos máquinas de verdad la diferencia
  sería peor.
- **(bonus)** El canal TCP no tiene autenticación ni cifrado: el primero que se conecta al puerto
  del adapter es aceptado como su `remote_player` (backlog de 1), sin verificar identidad.

## Problemas encontrados y soluciones

- **`-std=c11` no expone declaraciones POSIX.2008** (`ftruncate`, `sem_init`/`sem_destroy`,
  `pselect`, ...) en glibc por sí solo. Se agregó `-D_POSIX_C_SOURCE=200809L` a `CFLAGS`.
- **Un extremo de escritura de pipe abierto de más impide detectar EOF.** Si el master conservara
  una copia del extremo de escritura del pipe de un jugador, nunca vería EOF en el extremo de
  lectura aunque ese jugador terminara, y no podría detectar que quedó bloqueado/murió. Por eso el
  padre cierra `write_fd` apenas hace el `fork` de cada jugador. Por la misma razón, el hijo cierra
  también los extremos (lectura y escritura) de los pipes del resto de los jugadores antes del
  `exec`: si no, el master tampoco podría detectar la salida de esos otros jugadores mientras este
  proceso siga vivo. Por el mismo motivo, el hijo de la vista (`view_spawn`) también cierra todos
  los pipes de los jugadores antes de su propio `exec`: al principio no lo hacía, y la vista se
  quedaba con descriptores heredados sin usar, algo que `valgrind --track-fds=yes` reporta como
  error.
- **Inicialización parcial de recursos multi-paso.** `shm_create_state`/`shm_create_sync`,
  `sync_init`, `pipes_create` y `players_spawn` pueden fallar a mitad de camino (por ejemplo, el
  tercer semáforo de nueve no se pudo inicializar). En todos los casos se hace rollback explícito
  de lo ya creado antes de devolver el error, para no dejar memoria compartida, semáforos, pipes o
  procesos húerfanos.
- **`basename(3)` puede mutar su argumento.** La versión POSIX declarada en `<libgen.h>` puede
  modificar el string de entrada, pero `player_paths` apunta directamente a `argv` del master, que
  no se debe mutar. Se resolvió con una implementación propia (`path_basename` en
  `src/master/players.c`) que solo lee el string.
- **(bonus) Un `accept()` sin cota cuelga al master.** Si nadie conecta al `remote_player` de un
  adapter, un `accept()` bloqueante espera para siempre — pero el master hace `waitpid` de sus
  hijos al terminar, así que un adapter colgado lo cuelga a él también. Se resolvió con `poll()` con timeout antes del `accept`, configurable por
  `CHOMPCHAMPS_ACCEPT_TIMEOUT`.
- **(bonus) Un `connect()` a través de un túnel SSH miente.** El cliente SSH acepta la conexión
  local aunque del otro lado todavía no haya nadie escuchando; el fallo real recién aparece cuando
  no llega el handshake. Reintentar solo el `connect()` no alcanzaba —el `remote_player` se
  "conectaba" bien y se quedaba esperando un handshake que nunca iba a llegar—, así que se reintenta
  el par `connect()` + handshake completo, no cada uno por separado.
- **(bonus) `execve()` con `envp` vacío bajo el master de referencia.** Las variables
  `CHOMPCHAMPS_*` andan con nuestro propio master (`execv`, hereda `environ`) pero no con
  `spec/ChompChamps` (`execve` con `envp` vacío, verificado con un binario espía que reportó 0
  variables recibidas), consistente con que además baja de privilegios con `setuid` antes de
  ejecutar binarios ajenos. Ver _Limitaciones_.

## Referencias

- Master de referencia de la cátedra: `spec/ChompChamps` (no versionado). Ante una discrepancia
  entre el enunciado y ese binario, prevalece el binario, salvo error reconocido por la cátedra.
