#!/usr/bin/env python3
"""
ENTREGA 4 - PARTE B (2.B.2 a 2.B.11): estadisticas del juego multiplayer.
Lee GAME_LOG_FILE / PATH_LOG_JUEGO (formato de la entrega 3:
  fecha hora;jugador;equipo;ACCION;detalle) y en UNA sola ejecucion genera:
  01_jugadores_por_equipo.png  jugadores unicos por equipo y partida (barras agrupadas)
  02_partidas_ganadas.png      partidas ganadas por equipo y porcentaje (torta)
  03_duracion_partidas.png     duracion de cada partida en minutos (lineas)
  04_resultados_dado.png       frecuencia de cada valor del dado (barras)
  05_tiempo_respuesta.png      segundos entre el turno y el lanzamiento, por jugador (cajas)
id_partida: cada INICIA_PARTIDA abre una partida nueva (el log de la entrega 3 lo permite).
"""
import re
import sys
from pathlib import Path

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt  # noqa: E402
import pandas as pd              # noqa: E402

from entorno import guardar_figura, leer_env, variable  # noqa: E402

COLUMNAS = ["fecha_hora", "jugador", "equipo", "accion", "detalle"]


def detalle_valor(detalle, clave):
    m = re.search(rf"(?:^|,){clave}=([^,]+)", detalle or "")
    return m.group(1) if m else None


def cargar(ruta):
    df = pd.read_csv(ruta, sep=";", header=None, names=COLUMNAS, dtype=str,
                     encoding="utf-8", encoding_errors="replace",
                     on_bad_lines="skip", engine="python").fillna("-")
    df["tiempo"] = pd.to_datetime(df["fecha_hora"], format="%Y-%m-%d %H:%M:%S", errors="coerce")
    # La sala de espera (CONECTA, UNE_EQUIPO, LISTO) ocurre ANTES de INICIA_PARTIDA:
    # cada partida empieza despues del FIN_PARTIDA anterior, asi la sala y la partida
    # quedan en el mismo id_partida.
    # Cada proceso del servidor escribe SERVIDOR_INICIA al arrancar y se cierra al terminar
    # la partida: esa marca separa las partidas sin mezclar los DESCONECTA finales.
    # Si el log no la tiene, se usa el FIN_PARTIDA anterior como limite.
    if (df["accion"] == "SERVIDOR_INICIA").any():
        df["partida"] = (df["accion"] == "SERVIDOR_INICIA").cumsum()
    else:
        tras_fin = (df["accion"] == "FIN_PARTIDA").shift(1, fill_value=False)
        df["partida"] = tras_fin.cumsum() + 1
    iniciadas = set(df.loc[df["accion"] == "INICIA_PARTIDA", "partida"])
    return df[df["partida"].isin(iniciadas)].reset_index(drop=True)


def resumen(df):
    inicios = df[df["accion"] == "INICIA_PARTIDA"]
    fines = df[df["accion"] == "FIN_PARTIDA"]
    partidas = inicios["partida"].nunique()
    jugadores = df.loc[df["jugador"] != "-", "jugador"].nunique()
    equipos = df.loc[df["equipo"] != "-", "equipo"].nunique()
    return {
        "eventos": len(df),
        "partidas": partidas,
        "finalizadas": fines["partida"].nunique(),
        "jugadores": jugadores,
        "equipos": equipos,
    }


def estadistica_1(df, salida, generados):
    base = df[(df["jugador"] != "-") & (df["equipo"] != "-")]
    if base.empty:
        print("Falta dato: no hay jugadores asignados a equipos. Se omite la estadistica 1.")
        return
    conteo = base.groupby(["partida", "equipo"])["jugador"].nunique().unstack(fill_value=0)
    fig, ax = plt.subplots(figsize=(9, 4.8))
    conteo.plot(kind="bar", ax=ax, width=0.8)
    ax.set_xlabel("Partida (id_partida)")
    ax.set_ylabel("Jugadores unicos")
    ax.set_title("Jugadores por equipo y partida")
    ax.legend(title="Equipo")
    ax.set_xticklabels(conteo.index.astype(str), rotation=0)
    generados.append(guardar_figura(fig, salida, "01_jugadores_por_equipo.png", plt))


def estadistica_2(df, salida, generados):
    ganadores = df[df["accion"] == "GANA"].drop_duplicates("partida")
    if ganadores.empty:
        print("Falta dato: no hay partidas con ganador registrado. Se omite la estadistica 2.")
        return
    cuenta = ganadores["equipo"].value_counts().sort_index()
    fig, ax = plt.subplots(figsize=(6.5, 5.5))
    ax.pie(cuenta.values, labels=cuenta.index, autopct="%1.0f%%", startangle=90,
           wedgeprops={"edgecolor": "white"})
    ax.set_title(f"Partidas ganadas por equipo (n={int(cuenta.sum())})")
    ax.axis("equal")
    generados.append(guardar_figura(fig, salida, "02_partidas_ganadas.png", plt))


def estadistica_3(df, salida, generados):
    filas = []
    for pid, grupo in df.groupby("partida"):
        ini = grupo.loc[grupo["accion"] == "INICIA_PARTIDA", "tiempo"]
        fin = grupo.loc[grupo["accion"] == "FIN_PARTIDA", "tiempo"]
        if not ini.empty and not fin.empty and pd.notna(ini.iloc[0]) and pd.notna(fin.iloc[0]):
            filas.append((pid, (fin.iloc[0] - ini.iloc[0]).total_seconds() / 60))
    if not filas:
        print("Falta dato: no hay partidas con inicio y termino. Se omite la estadistica 3.")
        return
    duraciones = pd.DataFrame(filas, columns=["partida", "minutos"])
    media = duraciones["minutos"].mean()
    fig, ax = plt.subplots(figsize=(8, 4.5))
    ax.plot(duraciones["partida"], duraciones["minutos"], marker="o", color="#1f77b4", label="Partida")
    ax.axhline(media, linestyle="--", color="gray", label=f"Promedio ({media:.1f} min)")
    ax.set_xlabel("Partida (id_partida)")
    ax.set_ylabel("Duracion (minutos)")
    ax.set_title("Duracion de las partidas")
    ax.set_xticks(duraciones["partida"])
    ax.legend()
    ax.grid(alpha=0.3)
    generados.append(guardar_figura(fig, salida, "03_duracion_partidas.png", plt))


def estadistica_4(df, salida, generados):
    valores = df.loc[df["accion"] == "LANZA_DADO", "detalle"].map(lambda d: detalle_valor(d, "valor"))
    valores = pd.to_numeric(valores, errors="coerce").dropna().astype(int)
    if valores.empty:
        print("Falta dato: no hay lanzamientos de dado. Se omite la estadistica 4.")
        return
    caras = None
    for det in df.loc[df["accion"] == "SERVIDOR_INICIA", "detalle"]:
        d = detalle_valor(det, "dado")
        if d and d.isdigit():
            caras = int(d)
    caras = caras or int(valores.max())
    conteo = valores.value_counts().reindex(range(1, caras + 1), fill_value=0)
    fig, ax = plt.subplots(figsize=(7, 4.5))
    barras = ax.bar(conteo.index.astype(str), conteo.values, color="#64B5CD")
    for b, v in zip(barras, conteo.values):
        ax.annotate(str(v), (b.get_x() + b.get_width() / 2, v), ha="center", va="bottom",
                    xytext=(0, 2), textcoords="offset points")
    ax.set_xlabel("Valor obtenido en el dado")
    ax.set_ylabel("Cantidad de lanzamientos")
    ax.set_title(f"Resultados del dado de {caras} caras (n={int(conteo.sum())})")
    generados.append(guardar_figura(fig, salida, "04_resultados_dado.png", plt))


def estadistica_5(df, salida, generados):
    tiempos = {}
    for pid, grupo in df.groupby("partida"):
        ultimo_turno = {}
        for _, fila in grupo.iterrows():
            if fila["accion"] == "TURNO" and fila["jugador"] != "-":
                ultimo_turno[fila["jugador"]] = fila["tiempo"]
            elif fila["accion"] == "LANZA_DADO" and "automatico=si" not in fila["detalle"]:
                inicio = ultimo_turno.get(fila["jugador"])
                if inicio is not None and pd.notna(inicio) and pd.notna(fila["tiempo"]):
                    seg = (fila["tiempo"] - inicio).total_seconds()
                    if seg >= 0:
                        tiempos.setdefault(fila["jugador"], []).append(seg)
    if not tiempos:
        print("Falta dato: no hay pares turno-lanzamiento. Se omite la estadistica 5.")
        return
    jugadores = sorted(tiempos)
    fig, ax = plt.subplots(figsize=(8, 4.8))
    ax.boxplot([tiempos[j] for j in jugadores], showmeans=True)
    ax.set_xticks(range(1, len(jugadores) + 1))
    ax.set_xticklabels(jugadores)
    ax.set_xlabel("Jugador")
    ax.set_ylabel("Tiempo de respuesta (segundos)")
    ax.set_title("Tiempo de respuesta de los jugadores (turno -> lanzamiento)")
    ax.grid(alpha=0.3, axis="y")
    generados.append(guardar_figura(fig, salida, "05_tiempo_respuesta.png", plt))


def main():
    env = leer_env()
    ruta = variable("PATH_LOG_JUEGO", env) or variable("GAME_LOG_FILE", env)
    salida = variable("PATH_GRAFICOS_JUEGO", env)
    if not ruta or not salida:
        raise SystemExit("Error: defina PATH_LOG_JUEGO (o GAME_LOG_FILE) y PATH_GRAFICOS_JUEGO en .env.")
    if not Path(ruta).exists():
        raise SystemExit(f"Error: no existe el log del juego '{ruta}'. Juegue partidas primero.")

    df = cargar(ruta)
    if df.empty:
        raise SystemExit("Error: el log del juego no contiene partidas (INICIA_PARTIDA).")
    r = resumen(df)
    if r["finalizadas"] < 10:
        print(f"Aviso: hay {r['finalizadas']} partidas finalizadas; se recomiendan al menos 10.")

    generados = []
    estadistica_1(df, salida, generados)
    estadistica_2(df, salida, generados)
    estadistica_3(df, salida, generados)
    estadistica_4(df, salida, generados)
    estadistica_5(df, salida, generados)

    print("Archivo procesado:", ruta)
    print(f"Partidas: {r['partidas']} (finalizadas: {r['finalizadas']})  |  Jugadores: {r['jugadores']}"
          f"  |  Equipos: {r['equipos']}  |  Eventos: {r['eventos']}")
    print(f"Estadisticas generadas: {len(generados)} de 5")
    for g in generados:
        print("  -", g)
    print("Ubicacion de resultados:", salida)


if __name__ == "__main__":
    main()
