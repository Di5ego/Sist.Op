// ============================================================================
// Opciones 9 a 12 del menu. Cada una solo lanza un programa externo (no tiene logica propia):
// 9 buscador.exe, 10 analisis_rendimiento.exe, 11 estadisticas_juego.py, 12 analisis_buscador.py.
// ============================================================================

#include "../include/menu_entrega4.h"
#include "../include/buscador.h"
#include "../include/env.h"
#include "../include/externo.h"

#include <cstdlib>
#include <filesystem>
#include <iostream>

using namespace std;

static string pythonExec() {
    return obtenerVariableEntorno("PYTHON_EXEC", "python");
}

// Ejecuta un script Python y espera su termino.
static void ejecutarPython(const string& variable, const string& descripcion) {
    string script = obtenerVariableEntorno(variable);
    if (script.empty()) {
        cout << "\nError: la variable de entorno " << variable << " no esta definida en .env.\n";
        return;
    }
    if (!filesystem::exists(script)) {
        cout << "\nError: no existe el programa Python '" << script << "' (" << variable << ").\n";
        return;
    }
    cout << "\n>> " << descripcion << ": python " << script << "\n" << flush;
    int rc = system(("\"" + pythonExec() + "\" \"" + script + "\"").c_str());
    if (rc != 0) cout << "El programa Python termino con codigo " << rc
                      << ". Revise que pandas y matplotlib esten instalados (pip install -r requirements.txt).\n";
}

//1.8) Antes de lanzar buscador.exe se validan los archivos del indice. Si falla, solo se muestra el error
// y se vuelve al menu: no se crean procesos ni sockets.
void menuBuscadorSistOpe(const string& usuario, const string& perfil) {
    string error;
    if (!validarArchivosIndice(error)) {
        cout << "\nError: " << error << "\n";
        return;
    }
    llamarPrograma("PATH_BUSCADOR", "Buscador SistOpe", {usuario, perfil});
}

// 2.1) Opcion 10: solo llama al coordinador. Es el coordinador quien ejecuta el generador con cada valor de
// N_THREADS; el menu no conoce los detalles del analisis.
void menuRendimientoIndice(const string& usuario, const string& perfil) {
    llamarPrograma("PATH_ANALISIS_RENDIMIENTO", "Analisis de rendimiento del indice invertido",
                   {usuario, perfil});
}

// 2.B.1: estadisticas del juego (5 graficos en una sola ejecucion).
void menuEstadisticasJuego() {
    ejecutarPython("PATH_PYTHON_ESTADISTICAS", "Estadisticas del juego multiplayer");
}

// 1.33) Opcion 12: grafico de la cache a partir de buscador_log.jsonl. Si no hay consultas registradas, el script
// avisa y termina sin crear figura.
void menuAnalisisBuscador() {
    ejecutarPython("PATH_ANALISIS_BUSCADOR", "Analisis de rendimiento de la cache");
}
