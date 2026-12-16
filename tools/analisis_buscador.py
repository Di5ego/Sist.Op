#!/usr/bin/env python3
"""
ENTREGA 4 - Rendimiento del buscador (1.17), formato de la figura 1 del PDF.
Lee PATH_LOG_BUSCADOR (JSONL) y, para cada consulta, dibuja dos barras:
Motor (MOTOR_BUSQUEDA) y Cache (CACHE), con el tiempo total promedio en ms.
"""
from pathlib import Path

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt  # noqa: E402
import numpy as np               # noqa: E402
import pandas as pd              # noqa: E402

from entorno import guardar_figura, leer_env, requerir  # noqa: E402


def main():
    env = leer_env()
    log = requerir("PATH_LOG_BUSCADOR", env)
    salida = requerir("PATH_GRAFICOS_BUSCADOR", env)
    if not Path(log).exists():
        raise SystemExit(f"Error: no existe el log del buscador '{log}'. Realice consultas primero.")

    df = pd.read_json(log, lines=True)
    df = df[df["origen_respuesta"].isin(["MOTOR_BUSQUEDA", "CACHE"])]
    if df.empty:
        raise SystemExit("Error: el log no tiene consultas validas.")

    # Una fila por consulta, en el orden en que aparecio por primera vez.
    consultas = list(dict.fromkeys(df["query"]))
    # 1.30) La primera vez que una consulta se hace es siempre MISS. Si nunca hubo HIT, su celda CACHE queda vacia
    # y no se dibuja barra.
    # 1.31) La primera vez que una consulta se hace es siempre MISS. Si nunca hubo HIT, su celda CACHE queda vacia
    # y no se dibuja barra.
    tabla = (df.groupby(["query", "origen_respuesta"])["tiempo_total_ms"]
               .mean().unstack()
               .reindex(index=consultas, columns=["MOTOR_BUSQUEDA", "CACHE"]))

    x = np.arange(len(consultas))
    ancho = 0.38
    fig, ax = plt.subplots(figsize=(9, 5))
    # 1.32) Dos barras por consulta, desplazadas +/- ancho/2 desde su posicion x para que no se tapen.
    ax.bar(x - ancho / 2, tabla["MOTOR_BUSQUEDA"], ancho, label="Motor", color="#1f77b4")
    ax.bar(x + ancho / 2, tabla["CACHE"], ancho, label="Cache", color="#ff7f0e")
    ax.set_xticks(x)
    ax.set_xticklabels([f"Consulta {i + 1}" for i in range(len(consultas))])
    ax.set_xlabel("Consulta")
    ax.set_ylabel("Tiempo total (ms)")
    ax.set_title("Rendimiento del buscador")
    ax.legend()

    ruta = guardar_figura(fig, salida, "01_rendimiento_buscador.png", plt)
    print("Grafico generado:", ruta)
    for i, q in enumerate(consultas, start=1):
        print(f"  Consulta {i}: '{q}'")
    print(f"Consultas analizadas: {len(consultas)}  |  Log: {log}")


if __name__ == "__main__":
    main()
