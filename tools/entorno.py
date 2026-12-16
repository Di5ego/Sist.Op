"""Lectura de variables de entorno: variables del sistema y luego el archivo .env."""
import os
from pathlib import Path


def leer_env(ruta=".env"):
    valores = {}
    p = Path(ruta)
    if p.exists():
        for linea in p.read_text(encoding="utf-8", errors="ignore").splitlines():
            linea = linea.strip()
            if not linea or linea.startswith("#") or "=" not in linea:
                continue
            clave, valor = linea.split("=", 1)
            valores[clave.strip()] = valor.strip().strip('"').strip("'")
    return valores


def variable(nombre, env, defecto=None):
    return os.environ.get(nombre) or env.get(nombre) or defecto


def requerir(nombre, env):
    valor = variable(nombre, env)
    if not valor:
        raise SystemExit(f"Error: la variable de entorno {nombre} no esta definida en .env.")
    return valor


def guardar_figura(fig, carpeta, nombre, plt):
    """Guarda PNG y cierra la figura. No se muestra por pantalla (2.A.10 / 2.B.9)."""
    Path(carpeta).mkdir(parents=True, exist_ok=True)
    ruta = Path(carpeta) / nombre
    fig.tight_layout()
    fig.savefig(ruta, dpi=120)
    plt.close(fig)
    return str(ruta)
