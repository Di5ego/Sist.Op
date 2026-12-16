# SistOpe – Proyecto INFO198 Sistemas Operativos (Entrega 4)

Este README documenta la versión final de nuestro proyecto del semestre. La idea fue ir armando el sistema por entregas, así que acá está todo junto: lo de las entregas 1, 2 y 3 sigue funcionando, y encima agregamos lo de la entrega 4 (buscador con caché, análisis de rendimiento del índice invertido y estadísticas del juego).

Todo el sistema está hecho en C++17, y la parte de gráficos y estadísticas en Python. El menú principal (`sistope.exe`) es el que llama a todos los demás programas.

---

## Índice

1. [Qué hace el sistema](#1-qué-hace-el-sistema)
2. [Arquitectura](#2-arquitectura)
3. [Buscador con memoria caché](#3-buscador-con-memoria-caché)
4. [Análisis de rendimiento del índice invertido](#4-análisis-de-rendimiento-del-índice-invertido)
5. [Estadísticas del juego multiplayer](#5-estadísticas-del-juego-multiplayer)
6. [Variables de entorno](#6-variables-de-entorno)
7. [Instalación](#7-instalación)
8. [Compilación y ejecución](#8-compilación-y-ejecución)
9. [Evidencias](#9-evidencias)
10. [Problemas conocidos y comentarios](#10-problemas-conocidos-y-comentarios)

---

## 1. Qué hace el sistema

Al ejecutar `sistope.exe` hay que entrar con usuario y contraseña por línea de comandos (`-u` y `-p`, y opcionalmente `-f` con un archivo de texto). Después aparece el menú principal:

```
============================================================
                       MENU PRINCIPAL
User: lve (ADMIN)
============================================================
0) Salir
1) Admin de usuarios y perfiles
2) Multiplica matrices NxM
3) Juego
4) Es palindromo?
5) Calcular f(x)=x*x + 2x + 8
6) CONTEO SOBRE TEXTO
7) CONTEO SOBRE ARCHIVO
8) Crear indice invertido
9) Buscador SistOpe
10) Analisis de rendimiento del indice invertido
11) Estadisticas del juego multiplayer
12) Analisis de rendimiento de la cache
============================================================
```

Cada perfil tiene sus opciones habilitadas, así que si un usuario intenta entrar a una opción que su perfil no tiene, sale "ACCESO DENEGADO" y se vuelve al menú.

Resumen de lo que hicimos en cada entrega:

| Entrega | Qué hace | Opción | Programa |
|---|---|---|---|
| 1 | Administración de usuarios y perfiles (ingresar, listar, eliminar). Solo el perfil ADMIN entra acá | 1 | `admin_usuarios.exe` |
| 2 | Menú principal con login por CLI y control de acceso por perfil | – | `sistope.exe` |
| 2 | Multiplicación de matrices NxM leídas desde archivos (con separador a elección) | 2 | `multi.exe` |
| 2 | Palíndromo, f(x) = x² + 2x + 8, conteo de vocales/consonantes/especiales/palabras sobre texto y sobre archivo | 4, 5, 6, 7 | dentro de `sistope.exe` |
| 3 | Índice invertido concurrente (cola de trabajo, N_THREADS threads, semáforos) | 8 | `indice_invertido.exe` |
| 3 | Juego multiplayer "Carrera de Equipos" por sockets TCP | 3 | `juego_server.exe`, `juego_cliente.exe` |
| 4 | Buscador SistOpe: BUSCADOR + CACHE + MOTOR DE BÚSQUEDA como procesos separados | 9 | `buscador.exe`, `cache_server.exe`, `motor_servidor.exe` |
| 4 | Análisis de rendimiento del índice con 1, 2, 4, 8 y 16 threads | 10 | `analisis_rendimiento.exe` + `tools/analisis_rendimiento.py` |
| 4 | Estadísticas del juego (5 gráficos) | 11 | `tools/estadisticas_juego.py` |
| 4 | Gráfico de tiempos motor vs caché | 12 | `tools/analisis_buscador.py` |

Un detalle importante del diseño: desde la entrega 2 decidimos que el menú no tuviera la lógica de cada cosa metida adentro, sino que llamara a los programas de cada entrega como **programas externos** (llamada a sistema con `system()`, ver `src/externo.cpp`). El nombre de cada ejecutable sale del `.env`, y antes de ejecutarlo se revisa que exista. Si no existe, se avisa y el menú sigue funcionando.

### Un poco más de las entregas anteriores

**Índice invertido (entrega 3).** El thread principal lee la carpeta `LIBROS/`, le asigna un ID a cada libro, guarda el mapeo `ID;nombre` en `libros_mapeo.txt` y mete los libros en una cola. Los N_THREADS trabajadores sacan libros de la cola, cuentan las palabras localmente y después juntan su resultado en el índice global. Para sincronizar usamos semáforos del sistema operativo (POSIX `sem_t` en Linux, `CreateSemaphore` en Windows), encapsulados en `include/semaforo.h`:

- `semMutexCola` (binario): protege la cola.
- `semLibrosDisponibles` (contador): cuántos libros quedan. Si no hay, el thread se bloquea sin gastar CPU.
- `semIndice` (binario): protege el índice global y los contadores.
- `semConsola` (binario): para que los mensajes de distintos threads no se mezclen.

Para terminar los threads se encolan N "píldoras de fin" (un libro con id 0). Cuando todos terminan (`join`), el thread principal escribe el índice. El formato es `palabra;(id_libro,frecuencia);(id_libro,frecuencia);...`. Dentro de `indice_invertido.exe` también hay una opción para buscar una palabra en el índice generado.

**Juego (entrega 3).** Es una carrera por equipos en un tablero de `GAME_BOARD_SIZE` casillas con un dado de `GAME_DICE_FACES` caras. El servidor atiende a cada cliente en su propio thread y todo el estado de la partida está protegido con un mutex (`mtxEstado`). Hay además un thread temporizador: si un jugador no lanza dentro de `GAME_TURN_TIMEOUT` segundos, el servidor lanza por él. Cuando la partida termina, el servidor cierra los sockets, hace `join` de los threads y se cierra. El servidor es el que tira el dado y valida los turnos. Le agregamos una regla propia: si un equipo cae exactamente en la casilla de un rival, el rival retrocede tantas casillas como salió en el dado (evento `CHOQUE`). Gana el primer equipo que llega a la meta. Cada evento queda en `juego.log` con el formato `fecha hora;jugador;equipo;ACCION;detalle`.

---

## 2. Arquitectura

Diagrama general de programas C++, programas Python y archivos:

```
                          ┌──────────────────────────────┐
                          │  sistope.exe (menú principal)│   lee .env
                          └──────────────┬───────────────┘
        ┌──────────────┬─────────────┬───┴────────┬──────────────┬───────────────┐
        │1             │2            │3           │8             │9              │10, 11, 12
        ▼              ▼             ▼            ▼              ▼               ▼
 admin_usuarios.exe  multi.exe   juego_cliente  indice_         buscador.exe    (ver abajo)
 USUARIOS.TXT                    juego_server   invertido.exe   (proceso 1)
 PERFILES.TXT                        │            │                 │ socket TCP
                                     ▼            ▼                 ▼
                                 juego.log   indice_invertido.idx  cache_server.exe (proceso 2)
                                             libros_mapeo.txt       │ CACHE_SIZE, LRU
                                                   ▲                │ MISS → socket TCP
                                                   │                ▼
                                                   └────────── motor_servidor.exe (proceso 3)
                                                     (lo carga    índice en memoria, score, TOPK
                                                      al inicio)
                                                                    buscador.exe escribe
                                                                    buscador_log.jsonl

 Opción 10:  analisis_rendimiento.exe (coordinador C++)
               for t in {1,2,4,8,16}: N_THREADS=t → indice_invertido.exe (espera que termine)
               → rendimiento_log.csv → python tools/analisis_rendimiento.py → resultados/rendimiento/*.png

 Opción 11:  python tools/estadisticas_juego.py  ← juego.log  → resultados/estadisticas_juego/*.png

 Opción 12:  python tools/analisis_buscador.py   ← buscador_log.jsonl → resultados/buscador/*.png
```

Estructura de carpetas:

```
SistOpe_entrega4/
├── .env                      configuración (variables de entorno)
├── Makefile
├── requirements.txt          dependencias de Python
├── include/                  headers (.h)
├── src/                      código fuente C++
├── tools/                    programas Python
│   ├── entorno.py            lectura del .env compartida por los scripts
│   ├── analisis_rendimiento.py
│   ├── analisis_buscador.py
│   ├── estadisticas_juego.py
│   ├── bot_juego.py          genera partidas reales conectándose al servidor
│   └── habilitar_opciones_entrega4.py
├── LIBROS/                   97 libros .txt
├── resultados/
│   ├── buscador/
│   ├── rendimiento/
│   └── estadisticas_juego/
├── indice_invertido.idx, libros_mapeo.txt    (se generan con la opción 8)
├── buscador_log.jsonl, rendimiento_log.csv, juego.log   (logs)
└── USUARIOS.TXT, PERFILES.TXT
```

---

## 3. Buscador con memoria caché

### 3.1 Los tres procesos

Lo separamos en tres programas independientes, tal como pedía el enunciado:

| Proceso | Programa | Qué hace |
|---|---|---|
| BUSCADOR | `buscador.exe` | La interfaz. Muestra su PID, pide consultas, muestra el JSON y escribe el log |
| CACHE | `cache_server.exe` | Guarda las últimas respuestas. Si la consulta está, responde altiro; si no, le pregunta al motor |
| MOTOR DE BÚSQUEDA | `motor_servidor.exe` | Carga el índice una sola vez al partir y calcula los resultados |

La caché y el motor son servidores que quedan corriendo (cada uno en su terminal) y atienden consultas mientras estén arriba. Así el motor no tiene que volver a cargar el índice (que pesa ~11 MB y tiene 296.058 palabras) en cada consulta, y la caché mantiene su contenido entre una búsqueda y otra, incluso si cerramos el buscador y lo volvemos a abrir.

### 3.2 Comunicación entre procesos (IPC)

Usamos **sockets TCP**, que ya los habíamos usado en el juego de la entrega 3, así que reutilizamos la misma capa de red (`src/red.cpp`, que funciona tanto con sockets de Berkeley en Linux como con Winsock en Windows). Elegimos sockets porque permiten que los tres procesos sean totalmente independientes (no tienen que ser padre e hijo, como pasaría con pipes) y además se podrían correr en máquinas distintas cambiando `CACHE_HOST` y `MOTOR_HOST`.

El protocolo es de texto, un mensaje por línea:

```
buscador → cache:   CONSULTA <palabras normalizadas>
cache → motor:      CONSULTA <palabras normalizadas>      (solo si es MISS)
motor → cache:      RESULTADO <ms>
                    <score>\t<libro>      (una línea por libro)
                    FIN
cache → buscador:   ORIGEN <CACHE|MOTOR_BUSQUEDA>
                    TIEMPO_CACHE <ms>
                    TIEMPO_MOTOR <ms>
                    <score>\t<libro>
                    FIN
si algo falla:      ERROR\t<mensaje>
```

Usamos TAB para separar el score del nombre del libro porque los nombres pueden traer espacios. Cada consulta abre una conexión y se cierra al terminar. La caché y el motor atienden cada conexión en un thread aparte, por eso la caché tiene un mutex.

Antes de mandar la consulta, se normaliza: se pasa a minúsculas (incluyendo letras con tilde y ñ), y se dejan solo las letras, separadas por un espacio. Así "Quijote  Sancho" y "quijote sancho" son la misma entrada en la caché.

### 3.3 Interfaz del buscador

```
============================================================
BUSCADOR SistOpe
PID: 787   usuario: lve
Escriba una o mas palabras. Escriba 0 para salir.
============================================================

Ingrese consulta: quijote sancho
{ ...JSON... }

Ingrese consulta: 0
BUSCADOR SistOpe (PID 787) finalizado. Recursos liberados.
```

Se pueden hacer todas las consultas que uno quiera, y para salir se escribe `0` o `salir`. Si la caché o el motor no están corriendo, el buscador avisa el error y deja seguir intentando en vez de caerse.

Antes de abrir el buscador (opción 9), el menú revisa que existan y se puedan leer `indice_invertido.idx` y `libros_mapeo.txt`. Si no están, avisa que hay que crearlos primero con la opción 8. El motor hace la misma validación al partir.

### 3.4 La caché y la política de reemplazo (LRU)

- **CACHE HIT:** la consulta ya está guardada. Se responde con lo guardado, sin contactar al motor. `tiempo_motor_ms` queda en 0.
- **CACHE MISS:** se le pregunta al motor, se guarda la respuesta y se le devuelve al buscador.

`CACHE_SIZE` es la cantidad máxima de consultas distintas guardadas al mismo tiempo. Se valida que sea un entero positivo (entre 1 y 100000), y si no lo es, la caché no parte.

Como política de reemplazo elegimos **LRU (Least Recently Used)**: cuando la caché está llena y llega una consulta nueva, se saca la que lleva más tiempo sin usarse. Lo pensamos así:

- **FIFO** saca la consulta más antigua aunque la estén pidiendo todo el rato, o sea, no toma en cuenta si se repite.
- **LFU** se queda con las más pedidas, pero una consulta que fue muy popular al principio nunca sale aunque ya nadie la use.
- **LRU** queda al medio: lo que se ha usado hace poco se mantiene, y lo que dejó de usarse termina saliendo.

La implementación está en `include/cache_lru.h`. Usamos una `std::list` con el orden de uso (adelante la más reciente) y un `unordered_map` que apunta a cada nodo de la lista. Con eso tanto buscar como guardar son O(1): en un HIT se mueve el nodo al principio con `splice`, y cuando hay que sacar algo se saca el último de la lista.

Probamos el mismo ejemplo del enunciado con `CACHE_SIZE=3`, pero con LRU (esto es lo que imprimió `cache_server.exe` de verdad):

| Consulta | Resultado | Caché después (más reciente primero) |
|---|---|---|
| computador | MISS | computador |
| sistema operativo | MISS | sistema operativo, computador |
| memoria | MISS | memoria, sistema operativo, computador |
| computador | HIT | computador, memoria, sistema operativo |
| procesos | MISS (sale *sistema operativo*) | procesos, computador, memoria |
| sistema operativo | MISS (sale *memoria*) | sistema operativo, procesos, computador |
| computador | **HIT** | computador, sistema operativo, procesos |

```
[cache] MISS 'computador' -> motor
[cache] guardada 'computador' (1/3)
[cache] MISS 'sistema operativo' -> motor
[cache] guardada 'sistema operativo' (2/3)
[cache] MISS 'memoria' -> motor
[cache] guardada 'memoria' (3/3)
[cache] HIT  'computador'
[cache] MISS 'procesos' -> motor
[cache] LRU expulsa 'sistema operativo'
[cache] guardada 'procesos' (3/3)
[cache] MISS 'sistema operativo' -> motor
[cache] LRU expulsa 'memoria'
[cache] guardada 'sistema operativo' (3/3)
[cache] HIT  'computador'
```

La diferencia con FIFO se ve en la cuarta fila: como "computador" se volvió a pedir, LRU lo pasa adelante y no lo saca cuando llega "procesos". Con FIFO (como en la tabla del enunciado) "computador" habría salido, y la última consulta habría sido MISS.

### 3.5 Motor de búsqueda y cálculo del score

Al partir, el motor carga en memoria el índice (`unordered_map<palabra, lista de (id_libro, frecuencia)>`) y el mapa de libros (`id → nombre`). Después, por cada consulta:

1. Separa la consulta en palabras y elimina las repetidas.
2. Lanza **un thread por palabra**, y cada uno arma su mapa `libro → frecuencia` en paralelo. Como el índice solo se lee después de cargarlo, no hace falta sincronizar con semáforos.
3. Se queda con los libros que contienen **todas** las palabras de la consulta (intersección).
4. **score = suma de las apariciones** de las palabras de la consulta en ese libro (el algoritmo base del enunciado).
5. Ordena de mayor a menor score. Si hay empate, ordena por nombre para que el resultado siempre salga igual.
6. Se queda con los primeros `TOPK` (algoritmo TOPK). Si hay menos resultados que TOPK, devuelve solo los que hay.
7. Cambia cada ID por el nombre del libro según `libros_mapeo.txt`.

**Ojo con una decisión que tomamos:** en el ejemplo del enunciado ("anillo rojo"), el libro 4 aparece con score 9 aunque solo tenga "rojo", o sea, se suman los libros que tienen cualquiera de las palabras. Nosotros decidimos exigir que el libro tenga **todas** las palabras. La razón es que si alguien busca "quijote sancho", lo lógico es que le salgan libros que hablen de los dos, y no un libro que nombra "sancho" muchas veces pero nunca a Quijote. La forma de calcular el score es la misma (suma de apariciones), lo único que cambia es qué libros entran al ranking. Con una sola palabra el resultado es exactamente igual al del enunciado.

Si la consulta no tiene resultados (una palabra que no está en ningún libro), el motor devuelve una lista vacía y nada se cae.

### 3.6 Mensaje JSON

El JSON lo armamos a mano (`include/json_writer.h`), escapando comillas y caracteres especiales. Campos:

| Campo | Tipo | Qué es |
|---|---|---|
| `query` | string | la consulta (ya normalizada) |
| `origen_respuesta` | string | `CACHE` o `MOTOR_BUSQUEDA` |
| `tiempo_cache_ms` | número | lo que se demoró la caché en buscar (y guardar, si fue MISS) sin contar la espera del motor |
| `tiempo_motor_ms` | número | lo que se demoró el motor en procesar. 0 si fue HIT |
| `tiempo_total_ms` | número | tiempo total desde que el buscador manda la consulta hasta que tiene la respuesta completa |
| `topk` | entero | valor de TOPK |
| `respuesta` | arreglo | lista de `{ "libro": ..., "score": ... }` ordenada |

Todos los tiempos se miden con `std::chrono::steady_clock` (reloj monotónico) en milisegundos con decimales. En un HIT los tiempos se vuelven a medir; no se reutilizan los de la respuesta guardada, lo único que se guarda en la caché es la lista de libros.

Los ejemplos reales están en la sección de [Evidencias](#9-evidencias).

### 3.7 Log de consultas

Cada consulta deja una línea en `PATH_LOG_BUSCADOR` (formato JSONL, un JSON por línea):

```json
{"fecha_hora":"2026-12-11 21:09:35.362","pid":2277,"query":"diego","origen_respuesta":"CACHE","tiempo_cache_ms":0.003,"tiempo_motor_ms":0.000,"tiempo_total_ms":2.878,"topk":10,"cantidad_resultados":10}
```

Tiene la fecha y hora con milisegundos, el PID del buscador, la consulta, el origen, los tres tiempos, el TOPK y la cantidad de resultados.

### 3.8 Análisis de rendimiento de la caché

La opción 12 ejecuta `tools/analisis_buscador.py`, que lee el log y genera `resultados/buscador/01_rendimiento_buscador.png`. Para cada consulta distinta dibuja dos barras: el tiempo total promedio cuando respondió el motor y cuando respondió la caché.

![Rendimiento del buscador](resultados/buscador/01_rendimiento_buscador.png)

Las consultas del gráfico son las del log real: "hola", "diego", "serpiente" y "choclo". En las tres que repetimos, la respuesta desde caché fue bastante más rápida (por ejemplo "serpiente": 11,1 ms desde el motor vs 1,1 ms desde caché). "choclo" no tiene barra de caché porque la hicimos una sola vez. Igual hay que decir que los tiempos son muy chicos (pocos ms) porque todo corre en el mismo computador, así que la mayor parte del tiempo total se va en abrir las conexiones y no en buscar. El primer "hola" salió bastante más lento (12,9 ms) que el segundo "hola" que también pasó por el motor (4,3 ms); creemos que es porque fue de las primeras consultas después de levantar los servidores.

### 3.9 Cierre de procesos y recursos

- El buscador cierra cada socket después de cada consulta, cierra el archivo de log después de escribir (se abre en modo append y se cierra solo al salir de la función) y al terminar llama a `redFinalizar()` (que en Windows hace el `WSACleanup`).
- La caché y el motor cierran el socket de cada cliente apenas le responden.
- La caché y el motor se detienen con `Ctrl+C` en su terminal. Al terminar el proceso el sistema operativo libera el puerto y la memoria.

---

## 4. Análisis de rendimiento del índice invertido

### 4.1 Cómo funciona

La opción 10 llama a `analisis_rendimiento.exe` (el coordinador, ruta en `PATH_ANALISIS_RENDIMIENTO`). Este programa:

1. Valida las variables que necesita (`INDEX_EXEC`, `PATH_LOG_RENDIMIENTO`, `PATH_PYTHON_RENDIMIENTO`, `PATH_GRAFICOS_RENDIMIENTO`, `BOOKS_DIR`), que exista el generador y que la carpeta de libros tenga archivos `.txt`.
2. Recorre el arreglo:
   ```cpp
   static const int CANT_THREADS[] = {1, 2, 4, 8, 16};
   ```
3. Para cada valor, pone `N_THREADS` en el entorno del propio proceso (`setenv` en Linux, `_putenv_s` en Windows). Como el generador se lanza con `system()`, hereda esa variable. Y como las variables del sistema tienen prioridad sobre el `.env`, el generador usa ese valor y no el del archivo.
4. Ejecuta `indice_invertido.exe` y **espera a que termine** antes de pasar a la siguiente configuración (`system()` es bloqueante). Al generador se le pasa la entrada `1` (crear índice) y `0` (salir) desde `entrada_generador.txt`, para que no haya que tocar nada a mano.
5. Mide `T = término − inicio` con `std::chrono::steady_clock`, en segundos.
6. Agrega una línea al log `PATH_LOG_RENDIMIENTO`.
7. Al terminar las 5 ejecuciones, llama solo a `tools/analisis_rendimiento.py` y muestra un resumen.

Todas las ejecuciones usan los mismos 97 libros, el mismo computador, el mismo programa y la misma configuración. Lo único que cambia es N_THREADS. Si el generador falla en alguna ejecución, el análisis se detiene y avisa.

Resumen que muestra al final:

```
============================================================
Ejecuciones realizadas: 5
Libros procesados por ejecucion: 97
Configuraciones de threads: 1, 2, 4, 8, 16
Log de ejecuciones: rendimiento_log.csv
Graficos (PNG): resultados/rendimiento
============================================================
```

### 4.2 Log de ejecuciones

Formato `id;inicio;termino;threads;libros;tiempo_s`. Si el log ya existe, el ID sigue desde la última fila, así no se pisan los datos anteriores. Nosotros corrimos la opción 10 tres veces (15 ejecuciones en total). Las primeras 5:

```
id;inicio;termino;threads;libros;tiempo_s
1;2026-12-10 21:41:10;2026-12-10 21:41:16;1;97;6.510
2;2026-12-10 21:41:16;2026-12-10 21:41:19;2;97;2.980
3;2026-12-10 21:41:19;2026-12-10 21:41:22;4;97;2.302
4;2026-12-10 21:41:22;2026-12-10 21:41:24;8;97;2.119
5;2026-12-10 21:41:24;2026-12-10 21:41:26;16;97;2.268
```

### 4.3 Gráficos

El script de Python agrupa por cantidad de threads y saca el promedio y la desviación estándar de las corridas. Los gráficos se guardan como PNG en `PATH_GRAFICOS_RENDIMIENTO` y no se abren en pantalla (usamos el backend `Agg` de matplotlib).

| Threads | Tiempo promedio (s) | Desv. estándar (s) | Productividad (libros/s) | Speedup (T1/Tp) |
|---|---|---|---|---|
| 1 | 6,624 | 0,846 | 14,6 | 1,00 |
| 2 | 3,362 | 0,618 | 28,8 | 1,97 |
| 4 | 2,589 | 0,279 | 37,5 | 2,56 |
| 8 | **2,423** | 0,494 | **40,0** | **2,73** |
| 16 | 3,157 | 1,141 | 30,7 | 2,10 |

**Gráfico obligatorio: tiempo total vs threads**

![Tiempo vs threads](resultados/rendimiento/01_tiempo_vs_threads.png)

**Indicadores opcionales: productividad y speedup**

![Productividad](resultados/rendimiento/02_productividad.png)

![Speedup](resultados/rendimiento/03_speedup.png)

### 4.4 Qué sacamos de esto

- De 1 a 2 threads el tiempo baja casi a la mitad (speedup 1,97), que es casi lo ideal. Tiene sentido porque leer y contar las palabras de cada libro es independiente entre libros.
- De ahí en adelante sigue mejorando, pero cada vez menos. El mejor caso fue con **8 threads** (2,42 s, speedup 2,73).
- Con 16 threads el tiempo **sube** de nuevo. Creemos que es por varias cosas juntas: cuando hay más threads que núcleos en el computador, los threads se tienen que turnar la CPU y se pierde tiempo en cambios de contexto; además todos compiten por el semáforo `semIndice` para juntar su resultado en el índice global, y esa parte es secuencial; y la lectura de los archivos desde disco tampoco escala con más threads.
- El speedup queda lejos de la línea ideal. Eso se explica con la ley de Amdahl: hay partes que no se paralelizan (listar la carpeta, juntar los resultados en el índice y escribir el archivo `.idx` de ~11 MB al final), y esas partes ponen un límite.
- La desviación con 16 threads es la más alta (1,14 s), o sea, con muchos threads los resultados varían harto según lo que esté haciendo el computador en ese momento.

---

## 5. Estadísticas del juego multiplayer

### 5.1 Cómo funciona

La opción 11 ejecuta `tools/estadisticas_juego.py` (ruta en `PATH_PYTHON_ESTADISTICAS`), que en una sola ejecución:

1. Lee el log del juego (`PATH_LOG_JUEGO`, y si no está definida usa `GAME_LOG_FILE`, que es la de la entrega 3).
2. Valida que el archivo exista y que tenga partidas. Las líneas mal formadas se saltan.
3. Identifica partidas, jugadores, equipos, acciones, resultados y fechas.
4. Calcula las 5 estadísticas y guarda los 5 gráficos en `PATH_GRAFICOS_JUEGO`.
5. Si a alguna estadística le faltan datos, lo avisa y sigue con las demás. Si hay menos de 10 partidas terminadas, también avisa.

Al final muestra un resumen:

```
Aviso: hay 4 partidas finalizadas; se recomiendan al menos 10.
Archivo procesado: juego.log
Partidas: 4 (finalizadas: 4)  |  Jugadores: 3  |  Equipos: 4  |  Eventos: 200
Estadisticas generadas: 5 de 5
  - resultados/estadisticas_juego/01_jugadores_por_equipo.png
  - resultados/estadisticas_juego/02_partidas_ganadas.png
  - resultados/estadisticas_juego/03_duracion_partidas.png
  - resultados/estadisticas_juego/04_resultados_dado.png
  - resultados/estadisticas_juego/05_tiempo_respuesta.png
Ubicacion de resultados: resultados/estadisticas_juego
```

### 5.2 Cómo se identifica cada partida (id_partida)

El log de la entrega 3 no tenía un id de partida. Lo que sí tiene es que el servidor escribe `SERVIDOR_INICIA` cada vez que arranca, y como el servidor se cierra cuando termina la partida, cada `SERVIDOR_INICIA` marca el comienzo de una partida nueva. Entonces el script cuenta los `SERVIDOR_INICIA` (con `cumsum`) para darle un `id_partida` a cada línea. Así la sala de espera (CONECTA, UNE_EQUIPO, LISTO) y las desconexiones del final quedan en la partida correcta. Si un log no trae `SERVIDOR_INICIA`, se usa el `FIN_PARTIDA` anterior como corte. Las partidas que nunca llegaron a `INICIA_PARTIDA` se descartan.

Ejemplo del log real:

```
2026-12-11 20:28:09;-;-;SERVIDOR_INICIA;puerto=8080,tablero=10,dado=6,jugadores=2-8,equipos=2-4,por_equipo=1-2
2026-12-11 20:28:39;lve;EquipoA;UNE_EQUIPO;integrantes=1
2026-12-11 20:28:48;Alphive;EquipoB;UNE_EQUIPO;integrantes=1
2026-12-11 20:28:50;-;-;INICIA_PARTIDA;jugadores=2,equipos=2,tablero=10,dado=6
...
2026-12-11 20:29:31;Alphive;EquipoB;GANA;motivo=meta_alcanzada,posicion=10
2026-12-11 20:29:31;-;-;FIN_PARTIDA;motivo=meta_alcanzada,turnos=4
```

### 5.3 Datos reales

Los gráficos salen solamente del `juego.log` generado jugando de verdad (nosotros con `juego_cliente.exe`). No hay datos escritos a mano. Además dejamos `tools/bot_juego.py`, que levanta `juego_server.exe` y conecta varios clientes por socket usando el mismo protocolo del cliente (`HOLA`, `EQUIPO`, `LISTO`, `LANZAR`), así que las partidas que genera también son partidas reales que pasan por el servidor:

```bash
python3 tools/bot_juego.py --partidas 10 --jugadores 4
```

### 5.4 Las cinco estadísticas

#### Estadística 1 – Jugadores por equipo y partida

- **Objetivo:** ver cómo se repartieron los jugadores entre los equipos en cada partida.
- **Datos:** `id_partida`, `jugador`, `equipo` (líneas donde ambos campos no sean `-`).
- **Cálculo:** cantidad de jugadores únicos (`nunique`) agrupando por partida y equipo.
- **Gráfico:** barras agrupadas.

![Jugadores por equipo](resultados/estadisticas_juego/01_jugadores_por_equipo.png)

- **Interpretación:** en las 4 partidas jugaron 2 equipos con 1 jugador cada uno. En las partidas 1 a 3 se usaron EquipoA y EquipoB, y en la 4 se usaron EquipoC y EquipoD. Las partidas estuvieron siempre parejas en cantidad de jugadores.

#### Estadística 2 – Partidas ganadas por equipo

- **Objetivo:** saber qué equipo ganó más.
- **Datos:** evento `GANA` de cada partida (equipo ganador).
- **Cálculo:** cantidad de victorias por equipo y su porcentaje sobre el total de partidas con ganador.
- **Gráfico:** torta con porcentajes.

![Partidas ganadas](resultados/estadisticas_juego/02_partidas_ganadas.png)

- **Interpretación:** EquipoB ganó 2 de las 4 partidas (50 %), y EquipoA y EquipoC ganaron una cada uno (25 %). Como el juego depende del dado, no hay un equipo "mejor"; con tan pocas partidas el resultado es más que nada azar.

#### Estadística 3 – Duración de las partidas

- **Objetivo:** ver cuánto dura una partida y si hay diferencias entre ellas.
- **Datos:** `id_partida` y la hora de `INICIA_PARTIDA` y de `FIN_PARTIDA`.
- **Cálculo:** `FIN_PARTIDA − INICIA_PARTIDA` en minutos, y el promedio.
- **Gráfico:** líneas, con una línea punteada para el promedio.

![Duración de partidas](resultados/estadisticas_juego/03_duracion_partidas.png)

- **Interpretación:** la primera partida duró 3,9 minutos y las otras entre 0,5 y 0,7 minutos (promedio 1,4 min). La diferencia es porque la primera se jugó con un tablero de 30 casillas (29 turnos) y para las otras cambiamos `GAME_BOARD_SIZE` a 10 (4 o 5 turnos). Se nota que la duración depende casi directamente del tamaño del tablero.

#### Estadística 4 – Resultados del dado

- **Objetivo:** ver si el dado del servidor se comporta de forma pareja.
- **Datos:** acción `LANZA_DADO` y su `valor`. La cantidad de caras se saca de `SERVIDOR_INICIA` (`dado=6`).
- **Cálculo:** frecuencia de cada cara (incluso las que salieron 0 veces).
- **Gráfico:** barras con el valor encima.

![Resultados del dado](resultados/estadisticas_juego/04_resultados_dado.png)

- **Interpretación:** de 42 lanzamientos salieron 8, 7, 8, 10, 5 y 4 veces las caras 1 a 6. Lo esperado sería 7 por cara. Las diferencias son normales para tan pocos lanzamientos; para poder decir algo más firme sobre si el dado es justo harían falta muchos más.

#### Estadística 5 – Tiempo de respuesta de los jugadores

- **Objetivo:** medir cuánto se demora cada jugador en tirar el dado cuando le toca.
- **Datos:** `id_partida`, `jugador` y la hora de `TURNO` y de `LANZA_DADO`.
- **Cálculo:** para cada lanzamiento, hora del lanzamiento menos hora en que empezó su turno, en segundos. Los lanzamientos automáticos (cuando se acaba el tiempo del turno, `automatico=si`) no se cuentan porque no son una respuesta del jugador.
- **Gráfico:** cajas y bigotes por jugador (el triángulo es el promedio).

![Tiempo de respuesta](resultados/estadisticas_juego/05_tiempo_respuesta.png)

- **Interpretación:** los tres jugadores tienen una mediana parecida, entre 6 y 7 segundos. "cristobal" es el más constante (su caja es la más chica), mientras que "Alphive" y "lve" tienen algunos valores atípicos de 18 a 28 segundos, que son turnos en que el jugador se demoró bastante más de lo normal en lanzar. Como la escala de tiempo del log es en segundos, los tiempos tienen precisión de 1 segundo.

---

## 6. Variables de entorno

Todo se configura en el archivo `.env`, para no tener rutas ni valores escritos en el código. Si una variable está definida en el sistema operativo, esa tiene prioridad sobre el `.env` (esto es lo que usa el coordinador para cambiar N_THREADS). Cada programa valida las variables que necesita al partir y, si falta alguna o tiene un valor inválido, muestra el error y no se ejecuta.

**Obligatorias (con los nombres pedidos):**

| Variable | Qué es | Validación | Valor nuestro |
|---|---|---|---|
| `N_THREADS` | threads del generador del índice | entero entre 1 y 1024 | 4 |
| `CACHE_SIZE` | máximo de consultas distintas en caché | entero entre 1 y 100000 | 100 |
| `TOPK` | máximo de resultados por consulta | entero entre 1 y 10000 | 10 |

**Entrega 4 – Buscador:**

| Variable | Qué es | Valor |
|---|---|---|
| `PATH_BUSCADOR` | programa BUSCADOR (lo ejecuta la opción 9) | `buscador.exe` |
| `PATH_CACHE` | programa CACHE (referencia, ver nota) | `cache_server.exe` |
| `PATH_MOTOR_BUSQUEDA` | programa MOTOR (referencia, ver nota) | `motor_servidor.exe` |
| `CACHE_HOST` / `CACHE_PORT` | dirección y puerto de la caché | `127.0.0.1` / `7001` |
| `MOTOR_HOST` / `MOTOR_PORT` | dirección y puerto del motor | `127.0.0.1` / `7002` |
| `PATH_LOG_BUSCADOR` | log JSONL de consultas | `buscador_log.jsonl` |
| `PATH_ANALISIS_BUSCADOR` | script Python del gráfico de caché | `tools/analisis_buscador.py` |
| `PATH_GRAFICOS_BUSCADOR` | carpeta de gráficos del buscador | `resultados/buscador` |

Nota: la caché y el motor no los lanza el menú, porque son servidores que tienen que quedar corriendo en su propia terminal (ver sección 8.3). Por eso `PATH_CACHE` y `PATH_MOTOR_BUSQUEDA` quedan en el `.env` solo como referencia de qué ejecutable corresponde a cada proceso; el código no las lee.

En vez de `PATH_INDICE_INVERTIDO` y `PATH_MAPA_LIBROS` (los nombres sugeridos) seguimos usando `INVERTED_INDEX_FILE` y `BOOK_MAP_FILE`, que son las variables que ya teníamos de la entrega 3 y cumplen la misma función, como permite el enunciado.

**Entrega 4 – Rendimiento:**

| Variable | Qué es | Valor |
|---|---|---|
| `PATH_ANALISIS_RENDIMIENTO` | coordinador | `analisis_rendimiento.exe` |
| `PATH_LOG_RENDIMIENTO` | log de ejecuciones | `rendimiento_log.csv` |
| `PATH_PYTHON_RENDIMIENTO` | script Python | `tools/analisis_rendimiento.py` |
| `PATH_GRAFICOS_RENDIMIENTO` | carpeta de gráficos | `resultados/rendimiento` |

**Entrega 4 – Estadísticas del juego:**

| Variable | Qué es | Valor |
|---|---|---|
| `PATH_PYTHON_ESTADISTICAS` | script Python | `tools/estadisticas_juego.py` |
| `PATH_LOG_JUEGO` | log del juego (si no está, se usa `GAME_LOG_FILE`) | `juego.log` |
| `PATH_GRAFICOS_JUEGO` | carpeta de gráficos | `resultados/estadisticas_juego` |
| `PYTHON_EXEC` | intérprete que usan los menús | `python3` (en Windows `python` o `py`) |

**Entrega 3 – Índice invertido:**

| Variable | Qué es | Valor |
|---|---|---|
| `INDEX_EXEC` | generador del índice | `indice_invertido.exe` |
| `INVERTED_INDEX_FILE` | archivo del índice | `indice_invertido.idx` |
| `BOOK_MAP_FILE` | mapa `ID;libro` | `libros_mapeo.txt` |
| `BOOKS_DIR` | carpeta de libros | `LIBROS` |

**Entrega 3 – Juego:**

| Variable | Qué es | Valor |
|---|---|---|
| `GAME_SERVER_IP` / `GAME_PORT` | dirección del servidor | `127.0.0.1` / `8080` |
| `GAME_LOG_FILE` | log del servidor | `juego.log` |
| `GAME_SERVER_EXEC` / `GAME_CLIENT_EXEC` | ejecutables | `juego_server.exe` / `juego_cliente.exe` |
| `GAME_BOARD_SIZE` | casillas del tablero | 10 |
| `GAME_DICE_FACES` | caras del dado | 6 |
| `GAME_MIN_PLAYERS` / `GAME_MAX_PLAYERS` | jugadores por partida | 2 / 8 |
| `GAME_MIN_TEAMS` / `GAME_MAX_TEAMS` | equipos | 2 / 4 |
| `GAME_MIN_PLAYERS_PER_TEAM` / `GAME_MAX_PLAYERS_PER_TEAM` | jugadores por equipo | 1 / 2 |
| `GAME_TURN_TIMEOUT` | segundos para lanzar (0 = sin límite) | 60 |

**Entregas 1 y 2:**

| Variable | Qué es | Valor |
|---|---|---|
| `USER_FILE` | archivo de usuarios | `USUARIOS.TXT` |
| `PERFIL_FILE` | archivo de perfiles | `PERFILES.TXT` |
| `DEFAULT_TEXT_FILE` | texto por defecto para el conteo (si no se usa `-f`) | `LIBROS/drama_don_quijote_de_la_mancha_cervantes.txt` |
| `ADMIN_EXEC` | programa de la entrega 1 | `admin_usuarios.exe` |
| `MATRIX_EXEC` | multiplicador de matrices | `multi.exe` |

---

## 7. Instalación

Lo probamos en Linux. También compila en Windows con MSYS2/MinGW, porque las partes que dependen del sistema (sockets, semáforos, PID, variables de entorno) tienen su versión para cada plataforma.

**C++:**
- `g++` con soporte de C++17 (GCC 9 o más nuevo).
- `make`.
- Bibliotecas: solo la estándar y `pthread`. En Windows además `ws2_32` (el Makefile la agrega solo).

**Python:**
- Python 3.10 (con 3.9 o más nuevo debería funcionar).
- Dependencias en `requirements.txt`:
  ```
  pandas>=2.0
  matplotlib>=3.7
  numpy>=1.24
  ```

En Ubuntu/WSL:

```bash
sudo apt update
sudo apt install g++ make python3 python3-pip
pip install -r requirements.txt
```

En Windows (MSYS2 / MinGW-w64) se instala `mingw-w64-x86_64-gcc` y `make`, Python desde python.org, y se cambia `PYTHON_EXEC=python` en el `.env`.

---

## 8. Compilación y ejecución

### 8.1 Compilar

Desde la carpeta del proyecto:

```bash
make            # compila los 10 ejecutables
make clean      # borra los ejecutables
```

Se generan: `sistope.exe`, `admin_usuarios.exe`, `multi.exe`, `indice_invertido.exe`, `juego_server.exe`, `juego_cliente.exe`, `buscador.exe`, `cache_server.exe`, `motor_servidor.exe` y `analisis_rendimiento.exe`. (Les dejamos la extensión `.exe` también en Linux para que los nombres del `.env` sirvan en los dos sistemas.)

### 8.2 Habilitar las opciones nuevas en los perfiles

Si los perfiles vienen de entregas anteriores, no tienen las opciones 9 a 12. Para agregarlas hay que correr una vez:

```bash
python3 tools/habilitar_opciones_entrega4.py
```

Antes de modificar hace una copia `PERFILES.TXT.bak`, y solo agrega las opciones que falten. También se pueden habilitar a mano desde la opción 1 (admin).

### 8.3 Ejecutar

```bash
./sistope.exe -u lve -p 123456
# opcional: -f "LIBROS/drama_maria_isaacs.txt" para el conteo de la opción 6
```

**Índice invertido:** opción 8. Hay que hacerlo antes de usar el buscador, porque genera `indice_invertido.idx` y `libros_mapeo.txt`.

**Buscador:** se necesitan 3 terminales, en este orden:

```bash
# Terminal 1
./motor_servidor.exe
# Terminal 2
./cache_server.exe
# Terminal 3
./sistope.exe -u lve -p 123456     # y elegir la opción 9
```

Para terminar el buscador se escribe `0`, y los servidores se detienen con `Ctrl+C`. Para probar la política de reemplazo conviene bajar `CACHE_SIZE` a 3 en el `.env` y reiniciar la caché.

**Rendimiento del índice:** opción 10. No hay que hacer nada más; corre las 5 ejecuciones y llama a Python solo. Se demora unos 20 segundos con nuestros 97 libros.

**Juego y estadísticas:**

```bash
# Jugar a mano: opción 3 → 2 (servidor) en una terminal y opción 3 → 1 (cliente) en otras
# o generar partidas con el bot:
python3 tools/bot_juego.py --partidas 10 --jugadores 4
# Después, en el menú, opción 11
```

**Gráfico de la caché:** opción 12 (después de haber hecho consultas repetidas en el buscador).

---

## 9. Evidencias

Todo esto sale de ejecuciones reales del sistema.

### 9.1 Respuesta desde el motor (MISS)

Con `TOPK=3` y `CACHE_SIZE=3`:

```json
{
  "query": "quijote sancho",
  "origen_respuesta": "MOTOR_BUSQUEDA",
  "tiempo_cache_ms": 0.006,
  "tiempo_motor_ms": 0.251,
  "tiempo_total_ms": 2.851,
  "topk": 3,
  "respuesta": [
    {
      "libro": "drama_don_quijote_de_la_mancha_cervantes.txt",
      "score": 4419
    },
    {
      "libro": "libro_espanol_2000.txt",
      "score": 4419
    },
    {
      "libro": "libro_espanol_16625.txt",
      "score": 32
    }
  ]
}
```

(Los dos primeros tienen el mismo score porque `libro_espanol_2000.txt` resultó ser otra edición del Quijote, así que el desempate es por nombre.)

### 9.2 La misma consulta desde la caché (HIT)

```json
{
  "query": "quijote sancho",
  "origen_respuesta": "CACHE",
  "tiempo_cache_ms": 0.001,
  "tiempo_motor_ms": 0.000,
  "tiempo_total_ms": 0.308,
  "topk": 3,
  "respuesta": [
    {
      "libro": "drama_don_quijote_de_la_mancha_cervantes.txt",
      "score": 4419
    },
    {
      "libro": "libro_espanol_2000.txt",
      "score": 4419
    },
    {
      "libro": "libro_espanol_16625.txt",
      "score": 32
    }
  ]
}
```

Mismos resultados, el motor no se consultó (0 ms) y el tiempo total bajó de 2,85 ms a 0,31 ms.

### 9.3 Consulta sin resultados

```json
{
  "query": "xyz",
  "origen_respuesta": "MOTOR_BUSQUEDA",
  "tiempo_cache_ms": 0.002,
  "tiempo_motor_ms": 0.108,
  "tiempo_total_ms": 0.866,
  "topk": 3,
  "respuesta": []
}
```

Aquí escribimos "xyz123", pero como la normalización deja solo letras, la consulta queda como "xyz". Ningún programa se cae y el buscador sigue pidiendo consultas.

### 9.4 Lo que muestran la caché y el motor en sus terminales

```
MOTOR DE BUSQUEDA - PID 781
Cargando indice invertido... 296058 palabras, 97 libros.
Motor escuchando en el puerto 7002 (TOPK=3). Ctrl+C para detener.
[motor] 'quijote sancho' -> 3 resultados en 0.251 ms
[motor] 'xyz' -> 0 resultados en 0.108 ms
```

```
CACHE - PID 784
CACHE escuchando en el puerto 7001 (CACHE_SIZE=3, politica LRU). Motor: 127.0.0.1:7002. Ctrl+C para detener.
[cache] MISS 'quijote sancho' -> motor
[cache] guardada 'quijote sancho' (1/3)
[cache] HIT  'quijote sancho'
[cache] MISS 'xyz' -> motor
[cache] guardada 'xyz' (2/3)
```

### 9.5 Log del buscador (`buscador_log.jsonl`)

```json
{"fecha_hora":"2026-12-11 21:08:42.514","pid":2277,"query":"diego","origen_respuesta":"MOTOR_BUSQUEDA","tiempo_cache_ms":0.003,"tiempo_motor_ms":0.295,"tiempo_total_ms":4.847,"topk":10,"cantidad_resultados":10}
{"fecha_hora":"2026-12-11 21:09:18.721","pid":2277,"query":"hola","origen_respuesta":"MOTOR_BUSQUEDA","tiempo_cache_ms":0.004,"tiempo_motor_ms":0.303,"tiempo_total_ms":4.316,"topk":10,"cantidad_resultados":10}
{"fecha_hora":"2026-12-11 21:09:35.362","pid":2277,"query":"diego","origen_respuesta":"CACHE","tiempo_cache_ms":0.003,"tiempo_motor_ms":0.000,"tiempo_total_ms":2.878,"topk":10,"cantidad_resultados":10}
{"fecha_hora":"2026-12-11 21:16:54.889","pid":2386,"query":"choclo","origen_respuesta":"MOTOR_BUSQUEDA","tiempo_cache_ms":0.003,"tiempo_motor_ms":0.394,"tiempo_total_ms":4.917,"topk":10,"cantidad_resultados":3}
```

### 9.6 Log de rendimiento y gráficos

El log está en la [sección 4.2](#42-log-de-ejecuciones) y los gráficos en la [4.3](#43-gráficos). Los archivos completos son `rendimiento_log.csv` y `resultados/rendimiento/`.

### 9.7 Log del juego y gráficos

Fragmento de `juego.log` (partida 1, con un `CHOQUE`):

```
2026-12-11 20:07:57;-;-;INICIA_PARTIDA;jugadores=2,equipos=2,tablero=30,dado=6
2026-12-11 20:07:57;lve;EquipoA;TURNO;numero=1,posicion_equipo=0
2026-12-11 20:08:03;lve;EquipoA;LANZA_DADO;valor=1
2026-12-11 20:08:03;lve;EquipoA;AVANZA;desde=0,hasta=1
...
2026-12-11 20:08:16;Alphive;EquipoB;LANZA_DADO;valor=3
2026-12-11 20:08:16;Alphive;EquipoB;AVANZA;desde=2,hasta=5
2026-12-11 20:08:16;Alphive;EquipoB;CHOQUE;rival=EquipoA,rival_desde=5,rival_hasta=2
...
2026-12-11 20:11:52;lve;EquipoA;GANA;motivo=meta_alcanzada,posicion=30
2026-12-11 20:11:52;-;-;FIN_PARTIDA;motivo=meta_alcanzada,turnos=29
```

Los 5 gráficos están en la [sección 5.4](#54-las-cinco-estadísticas) y en `resultados/estadisticas_juego/`.

---

## 10. Problemas conocidos y comentarios

- Los tiempos del análisis de rendimiento dependen de lo que esté haciendo el computador. Por eso corrimos la opción 10 tres veces y graficamos el promedio con su desviación. Recomendamos cerrar otros programas antes de correrla.
- La caché y el motor se cierran con `Ctrl+C`. No implementamos un comando de apagado por socket, así que al cortarlos así el sistema operativo es el que libera el puerto.
- El nombre de libro que devuelve el buscador es el que guarda `libros_mapeo.txt` desde la entrega 3, o sea, el nombre del archivo (por ejemplo `drama_maria_isaacs.txt`) y no el título del libro.
- La normalización de las consultas deja solo letras (incluidas las con tilde y la ñ). Los números se ignoran, por eso "xyz123" se busca como "xyz".
- En el juego, si alguien se conecta cuando la partida ya empezó, el servidor lo rechaza (`RECHAZADO`, `motivo=partida_en_curso`) y la partida sigue normal con los demás.
- El tiempo de respuesta de los jugadores tiene precisión de 1 segundo, porque el log del juego guarda la hora sin milisegundos (mantuvimos el formato de la entrega 3).
