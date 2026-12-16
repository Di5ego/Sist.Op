# SistOpe – Entrega 4 (INFO198 · Sistemas Operativos · 2026)

Versión final del sistema: usuarios y perfiles, multiplicador de matrices, conteo de texto,
índice invertido concurrente, juego multiplayer por sockets, buscador con memoria caché,
análisis de rendimiento del índice y estadísticas del juego.

## 1. Descripción general

| Entrega | Funcionalidad | Dónde |
|---|---|---|
| 1 | Administración de usuarios y perfiles | `admin_usuarios.exe` (opción 1) |
| 2 | Menú principal, matrices, palíndromo, f(x), conteo | `sistope.exe` |
| 3 | Índice invertido concurrente (cola, threads, semáforos) | opción 8, `indice_invertido.exe` |
| 3 | Juego multiplayer por sockets | opción 3, `juego_server.exe`, `juego_cliente.exe` |
| 4 | Buscador con caché (BUSCADOR, CACHE, MOTOR) | opción 9, `buscador.exe`, `cache_server.exe`, `motor_servidor.exe` |
| 4 | Rendimiento del índice con 1, 2, 4, 8 y 16 threads | opción 10, `analisis_rendimiento.exe` + Python |
| 4 | Estadísticas del juego (5 gráficos) | opción 11, `tools/estadisticas_juego.py` |
| 4 | Gráfico de tiempos de la caché | opción 12, `tools/analisis_buscador.py` |

## 2. Arquitectura

```
sistope.exe (menú principal)
 ├─ 8  → indice_invertido.exe ──────────────────► indice_invertido.idx + libros_mapeo.txt
 ├─ 9  → buscador.exe (BUSCADOR, proceso 1)
 │          │ socket TCP  "CONSULTA <clave>"
 │          ▼
 │       cache_server.exe (CACHE, proceso 2) ── HIT → responde (motor = 0 ms)
 │          │ MISS: socket "CONSULTA <clave>"        │ guarda con CACHE_SIZE (LRU)
 │          ▼                                        │
 │       motor_servidor.exe (MOTOR, proceso 3) ◄─────┘
 │          índice en memoria · score = suma de apariciones · TOPK · nombre real
 │          → buscador: JSON completo en pantalla y línea JSONL en PATH_LOG_BUSCADOR
 ├─ 10 → analisis_rendimiento.exe (coordinador C++)
 │          for N_THREADS in {1,2,4,8,16}: ejecuta indice_invertido.exe y espera → log CSV
 │          → tools/analisis_rendimiento.py → PNG
 ├─ 11 → tools/estadisticas_juego.py ← GAME_LOG_FILE (log del juego) → 5 PNG
 └─ 12 → tools/analisis_buscador.py  ← PATH_LOG_BUSCADOR (JSONL) → 2 PNG

tools/bot_juego.py: genera partidas reales conectando clientes por socket a juego_server.exe.
```

Los procesos del buscador son independientes: `cache_server.exe` y `motor_servidor.exe` se
ejecutan en sus propias terminales y permanecen activos entre consultas.

## 3. Buscador con memoria caché (1.1 a 1.18)

- **Validación (1.2):** antes de ejecutar el buscador (opción 9) y al iniciar el motor, se verifica
  que `INVERTED_INDEX_FILE` y `BOOK_MAP_FILE` existan y se puedan leer. Si no, se informa el error.
- **Interfaz (1.4):** muestra el PID, acepta una o más consultas, muestra el JSON completo y termina
  con `0` o `salir` liberando sus recursos.
- **Caché (1.5 a 1.7):** `CACHE_SIZE` limita las consultas distintas guardadas. Política de reemplazo
  **LRU** (Least Recently Used). Se eligió frente a **FIFO** porque no considera si una consulta se
  repite, y frente a **LFU** porque una consulta antigua muy popular nunca sale aunque ya no se use.
  Implementación: lista de orden de uso + `unordered_map` (operaciones O(1)); exclusión mutua con mutex.
- **Motor (1.8 a 1.11):** carga el índice una vez. Score = suma de las frecuencias de las palabras
  consultadas en cada libro. Solo cuentan los libros que contienen **todas** las palabras. Se ordena de
  mayor a menor score y se devuelven los `TOPK` primeros con el nombre real del libro. Un thread por palabra
  construye su mapa en paralelo. Una consulta sin resultados devuelve `respuesta: []`.
- **JSON (1.12 a 1.14):** campos `query`, `origen_respuesta` (`CACHE` o `MOTOR_BUSQUEDA`), `tiempo_cache_ms`,
  `tiempo_motor_ms`, `tiempo_total_ms`, `topk` y `respuesta` (`libro`, `score`). En HIT, `tiempo_motor_ms` es 0.
  Los tiempos se miden en cada consulta.
- **Log (1.16):** `PATH_LOG_BUSCADOR` recibe una línea JSON por consulta con `fecha_hora`, `pid`, `query`,
  `origen_respuesta`, tres tiempos, `topk` y `cantidad_resultados`.
- **Rendimiento (1.17):** `analisis_buscador.py` genera `01_tiempo_por_consulta.png` (cada consulta,
  coloreada por origen, escala logarítmica) y `02_promedio_por_origen.png`.

Protocolo entre procesos: texto, una línea por mensaje, separador TAB para `score<TAB>libro`.

## 4. Rendimiento del índice invertido (Parte A)

- `analisis_rendimiento.exe` recorre `CANT_THREADS = {1, 2, 4, 8, 16}` (definido en `src/analisis_rendimiento.cpp`).
- En cada ejecución fija `N_THREADS` en el entorno del proceso, ejecuta el generador del índice y **espera** su
  término. Las demás condiciones (carpeta `BOOKS_DIR`, usuario, algoritmo) son iguales.
- Mide `T = término − inicio` con reloj monotónico (`std::chrono::steady_clock`) y registra en `PATH_LOG_RENDIMIENTO`
  (`id;inicio;termino;threads;libros;tiempo_s`).
- Al terminar llama a `tools/analisis_rendimiento.py`, que genera:
  - `01_tiempo_vs_threads.png` (obligatorio): tiempo total contra threads, con título, ejes, unidades y valores.
  - `02_productividad.png` (opcional): libros / tiempo.
  - `03_speedup.png` (opcional): T1 / Tp contra la curva ideal.

## 5. Estadísticas del juego (Parte B)

`tools/estadisticas_juego.py` procesa el log del juego y genera, en una sola ejecución:

| Archivo | Estadística | Datos | Gráfico |
|---|---|---|---|
| `01_jugadores_por_equipo.png` | Jugadores únicos por equipo y partida | id_partida, jugador, equipo | Barras agrupadas |
| `02_partidas_ganadas.png` | Partidas ganadas por equipo | GANA por partida | Torta con % |
| `03_duracion_partidas.png` | Duración de cada partida (min) | INICIA_PARTIDA y FIN_PARTIDA | Líneas + promedio |
| `04_resultados_dado.png` | Frecuencia de cada cara del dado | LANZA_DADO (valor) | Barras |
| `05_tiempo_respuesta.png` | Segundos entre el turno y el lanzamiento | TURNO y LANZA_DADO por jugador | Cajas y bigotes |

**id_partida:** el log de la entrega 3 no lo incluye. Cada proceso del servidor registra `SERVIDOR_INICIA`
al arrancar y se cierra al terminar la partida; esa marca define el id. Si el log no tiene `SERVIDOR_INICIA`,
se usa el `FIN_PARTIDA` anterior como límite.

**Datos reales:** `tools/bot_juego.py --partidas 10 --jugadores 4` conecta clientes reales al servidor
con el mismo protocolo del cliente y juega partidas completas. Los gráficos se generan solo con ese log.

## 6. Variables de entorno

Obligatorias (3.2): `N_THREADS`, `CACHE_SIZE`, `TOPK`.

| Variable | Uso | Ejemplo |
|---|---|---|
| `N_THREADS` | Threads del generador del índice | 4 |
| `CACHE_SIZE` | Máximo de consultas distintas en la caché | 100 |
| `TOPK` | Máximo de resultados por consulta | 10 |
| `INVERTED_INDEX_FILE` | Índice invertido (entrega 3) | indice_invertido.idx |
| `BOOK_MAP_FILE` | Mapa ID ↔ libro (entrega 3) | libros_mapeo.txt |
| `BOOKS_DIR` | Carpeta de libros | LIBROS |
| `INDEX_EXEC` | Generador del índice (entrega 3) | indice_invertido.exe |
| `PATH_BUSCADOR` | Programa del buscador | buscador.exe |
| `PATH_CACHE` | Programa de la caché | cache_server.exe |
| `PATH_MOTOR_BUSQUEDA` | Programa del motor | motor_servidor.exe |
| `CACHE_HOST`, `CACHE_PORT` | Dirección y puerto de la caché | 127.0.0.1 / 7001 |
| `MOTOR_HOST`, `MOTOR_PORT` | Dirección y puerto del motor | 127.0.0.1 / 7002 |
| `PATH_LOG_BUSCADOR` | Log JSONL de consultas | buscador_log.jsonl |
| `PATH_ANALISIS_BUSCADOR` | Script Python del gráfico de caché | tools/analisis_buscador.py |
| `PATH_GRAFICOS_BUSCADOR` | Carpeta de gráficos del buscador | resultados/buscador |
| `PATH_ANALISIS_RENDIMIENTO` | Coordinador de rendimiento | analisis_rendimiento.exe |
| `PATH_LOG_RENDIMIENTO` | Log de ejecuciones | rendimiento_log.csv |
| `PATH_PYTHON_RENDIMIENTO` | Script Python de rendimiento | tools/analisis_rendimiento.py |
| `PATH_GRAFICOS_RENDIMIENTO` | Carpeta de gráficos de rendimiento | resultados/rendimiento |
| `PATH_PYTHON_ESTADISTICAS` | Script Python del juego | tools/estadisticas_juego.py |
| `PATH_LOG_JUEGO` | Log del juego | juego.log |
| `PATH_GRAFICOS_JUEGO` | Carpeta de gráficos del juego | resultados/estadisticas_juego |
| `PYTHON_EXEC` | Intérprete de Python de los menús | python (o py en Windows) |
| `GAME_*` | Configuración del juego (entrega 3) | ver `.env` |

Todas se validan al iniciar cada programa; si falta una o no es válida, se informa el error y no se ejecuta.
Las variables del sistema operativo tienen prioridad sobre `.env`.

## 7. Instalación

- **Compilador:** g++ con C++17 (GCC 9 o superior). En Windows: MSYS2 / MinGW-w64 (`mingw32-make`).
- **Python:** 3.9 o superior, con `pip install -r requirements.txt` (pandas, matplotlib, numpy).
- **Perfiles:** la opción 9 a 12 deben estar habilitadas en los perfiles. Ejecutar una vez:
  `python tools/habilitar_opciones_entrega4.py` (crea `PERFILES.*.bak` antes de modificar).

## 8. Ejecución

```powershell
# 1. Compilar (desde la raíz del proyecto)
mingw32-make

# 2. Índice invertido: opción 8 del menú (o indice_invertido.exe lve ADMIN)

# 3. Buscador: dos terminales de servidores y una de cliente
.\motor_servidor.exe          # terminal 1
.\cache_server.exe            # terminal 2
.\sistope.exe -u lve -p 123456   # terminal 3 → opción 9 (o: .\buscador.exe lve ADMIN)

# 4. Rendimiento del índice: opción 10 (ejecuta 5 veces el generador y genera los gráficos)

# 5. Partidas reales y estadísticas del juego
python tools\bot_juego.py --partidas 10 --jugadores 4
# opción 11 del menú

# 6. Gráfico de la caché: opción 12 del menú
```

## 9. Evidencias

Las siguientes capturas y logs corresponden a ejecuciones reales. Reemplazar por las del equipo antes de entregar.

- **JSON de una consulta** (MOTOR_BUSQUEDA, luego CACHE): pegar la salida del buscador.
- **Fragmento de `buscador_log.jsonl`**: pegar 3 líneas.
- **Log de rendimiento** (`rendimiento_log.csv`) y `01_tiempo_vs_threads.png`.
- **Estadísticas del juego**: los 5 PNG de `resultados/estadisticas_juego/`.
- **Gráfico de la caché**: `resultados/buscador/01_tiempo_por_consulta.png`.

## 10. Limitaciones conocidas

- Los tiempos de rendimiento dependen de la carga del equipo; se recomienda cerrar otros programas durante la ejecución.
- Una partida puede registrar un jugador rechazado (`motivo=partida_en_curso`) si llega después de que la partida
  empezó; el juego sigue normal con los demás jugadores.
- Las palabras acentuadas se normalizan a minúscula para vocales y `ñ` (UTF-8, letras latinas).
- Los servidores de caché y motor se detienen con Ctrl+C.
