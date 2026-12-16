#!/usr/bin/env python3
"""
ENTREGA 4 - Habilita las opciones 9 a 12 del menu en los perfiles existentes.
Los perfiles son binarios (struct Perfil de 116 bytes, ver include/perfil.h).
El script hace una copia de respaldo (.bak) antes de modificar el archivo y no
cambia nada mas: solo agrega las opciones que falten a cada perfil.

Uso (desde la raiz del proyecto):
    python tools/habilitar_opciones_entrega4.py              # usa PERFIL_FILE del .env
    python tools/habilitar_opciones_entrega4.py RUTA_PERFILES
"""
import shutil
import struct
import sys
from pathlib import Path

from entorno import leer_env, variable

PERFIL_FMT = "<30s2xi20i"          # 116 bytes
TAM = struct.calcsize(PERFIL_FMT)
MAX_OPCIONES = 20
NUEVAS = [9, 10, 11, 12]


def main():
    ruta = sys.argv[1] if len(sys.argv) > 1 else variable("PERFIL_FILE", leer_env(), "PERFILES.TXT")
    p = Path(ruta)
    if not p.exists():
        raise SystemExit(f"Error: no existe el archivo de perfiles '{ruta}'.")
    datos = p.read_bytes()
    if len(datos) % TAM != 0:
        raise SystemExit(f"Error: '{ruta}' no tiene un formato de perfiles valido ({len(datos)} bytes).")

    perfiles = []
    for i in range(0, len(datos), TAM):
        nombre, cantidad, *ops = struct.unpack(PERFIL_FMT, datos[i:i + TAM])
        perfiles.append([nombre, list(ops[:cantidad])])

    cambios = []
    for perfil in perfiles:
        nombre = perfil[0].split(b"\0")[0].decode("utf-8", "replace")
        faltan = [n for n in NUEVAS if n not in perfil[1]]
        if not faltan:
            continue
        if len(perfil[1]) + len(faltan) > MAX_OPCIONES:
            raise SystemExit(f"Error: el perfil {nombre} no tiene espacio para {len(faltan)} opciones mas.")
        perfil[1] += faltan
        cambios.append((nombre, faltan))

    if not cambios:
        print("Todos los perfiles ya tienen habilitadas las opciones 9 a 12. No se modifico nada.")
        return

    shutil.copyfile(p, str(p) + ".bak")
    salida = bytearray()
    for nombre, ops in perfiles:
        relleno = ops + [0] * (MAX_OPCIONES - len(ops))
        salida += struct.pack(PERFIL_FMT, nombre, len(ops), *relleno)
    p.write_bytes(bytes(salida))

    for nombre, faltan in cambios:
        print(f"Perfil {nombre}: se agregaron las opciones {faltan}")
    print(f"Respaldo: {p}.bak")


if __name__ == "__main__":
    main()
