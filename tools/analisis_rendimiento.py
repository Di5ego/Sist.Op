#!/usr/bin/env python3
"""
ENTREGA 4 - PARTE A (2.A.7 a 2.A.9): analisis del rendimiento del indice invertido.
Lee PATH_LOG_RENDIMIENTO (id;inicio;termino;threads;libros;tiempo_s) y genera:
  01_tiempo_vs_threads.png  (obligatorio) tiempo total vs threads
  02_productividad.png      (opcional)    productividad = libros / tiempo
  03_speedup.png            (opcional)    speedup = T1 / Tp, con la curva ideal
Lo invoca automaticamente analisis_rendimiento.exe.
"""
import sys
from pathlib import Path

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt  # noqa: E402
import pandas as pd              # noqa: E402

from entorno import guardar_figura, leer_env, requerir  # noqa: E402


def main():
    env = leer_env()
    log = requerir("PATH_LOG_RENDIMIENTO", env)
    salida = requerir("PATH_GRAFICOS_RENDIMIENTO", env)
    if not Path(log).exists():
        raise SystemExit(f"Error: no existe el log de rendimiento '{log}'.")

    df = pd.read_csv(log, sep=";")
    if df.empty:
        raise SystemExit("Error: el log de rendimiento no tiene ejecuciones.")

    agg = df.groupby("threads").agg(
        tiempo_medio=("tiempo_s", "mean"),
        tiempo_std=("tiempo_s", "std"),
        ejecuciones=("id", "count"),
        libros=("libros", "max"),
    ).reset_index()
    agg["tiempo_std"] = agg["tiempo_std"].fillna(0)
    agg["productividad"] = agg["libros"] / agg["tiempo_medio"]
    t1 = agg.loc[agg["threads"] == 1, "tiempo_medio"]
    tiene_t1 = not t1.empty
    if tiene_t1:
        agg["speedup"] = t1.iloc[0] / agg["tiempo_medio"]

    libros = int(agg["libros"].max())
    hilos = agg["threads"].tolist()
    generados = []

    # 01 - tiempo total vs threads (obligatorio)
    fig, ax = plt.subplots(figsize=(7, 4.5))
    ax.errorbar(agg["threads"], agg["tiempo_medio"], yerr=agg["tiempo_std"],
                marker="o", capsize=4, color="#1f77b4")
    for x, y in zip(agg["threads"], agg["tiempo_medio"]):
        ax.annotate(f"{y:.3f} s", (x, y), textcoords="offset points", xytext=(0, 9), ha="center")
    ax.set_xticks(hilos)
    ax.set_xlabel("Threads (N_THREADS)")
    ax.set_ylabel("Tiempo total de procesamiento (s)")
    ax.set_title(f"Tiempo de procesamiento · {libros} libros")
    ax.grid(alpha=0.3)
    generados.append(guardar_figura(fig, salida, "01_tiempo_vs_threads.png", plt))

    # 02 - productividad (opcional)
    fig, ax = plt.subplots(figsize=(7, 4.5))
    barras = ax.bar([str(h) for h in hilos], agg["productividad"], color="#1f77b4")
    for b, v in zip(barras, agg["productividad"]):
        ax.annotate(f"{v:.2f}", (b.get_x() + b.get_width() / 2, v), ha="center", va="bottom",
                    xytext=(0, 3), textcoords="offset points")
    ax.set_xlabel("Threads (N_THREADS)")
    ax.set_ylabel("Productividad (libros/s)")
    ax.set_title(f"Productividad · {libros} libros")
    generados.append(guardar_figura(fig, salida, "02_productividad.png", plt))

    # 03 - speedup (opcional, requiere la ejecucion con 1 thread)
    if tiene_t1:
        fig, ax = plt.subplots(figsize=(7, 4.5))
        ax.plot(hilos, [h for h in hilos], "--", label="Ideal (speedup = threads)")
        ax.plot(hilos, agg["speedup"], marker="o", label="Obtenido")
        ax.set_xticks(hilos)
        ax.set_xlabel("Threads (N_THREADS)")
        ax.set_ylabel("Speedup (T1 / Tp)")
        ax.set_title("Factor de aceleracion")
        ax.legend()
        ax.grid(alpha=0.3)
        generados.append(guardar_figura(fig, salida, "03_speedup.png", plt))

    print("Graficos de rendimiento generados:")
    for g in generados:
        print("  -", g)
    if not tiene_t1:
        print("Aviso: no hay ejecucion con 1 thread; no se genero el speedup.")
    print(f"Ejecuciones leidas: {int(agg['ejecuciones'].sum())}  |  Libros: {libros}  |  Log: {log}")


if __name__ == "__main__":
    main()
