#include "../include/env.h"
// COORDINADOR: ejecuta el generador del indice una vez por cada valor de N_THREADS, mide cada ejecucion,
// registra una fila en el log y al final llama a Python para graficar.
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>

#if defined(_WIN32)
#include <stdlib.h>
#endif

using namespace std;
namespace fs = std::filesystem;
using Reloj = chrono::steady_clock;

// 2.3) Valores de N_THREADS a probar (2.A.2). Se recorren en orden. Agregar valores aqui amplia el analisis sin
// cambiar la logica; todas las pruebas usan los mismos libros y la misma configuracion.
static const int CANT_THREADS[] = {1, 2, 4, 8, 16};

// Fija una variable de entorno en este proceso. El generador (proceso hijo) la hereda
// con prioridad sobre el .env, por eso N_THREADS=4 del .env no se usa durante la opcion 10.
static void establecerEntorno(const string& nombre, const string& valor) {
#if defined(_WIN32)
    _putenv_s(nombre.c_str(), valor.c_str());
#else
    setenv(nombre.c_str(), valor.c_str(), 1);
#endif
}

static string recortar(const string& s) {
    size_t a = s.find_first_not_of(" \t\r\n\"'");
    if (a == string::npos) return "";
    size_t b = s.find_last_not_of(" \t\r\n\"'");
    return s.substr(a, b - a + 1);
}

static string fechaHora() {
    time_t t = time(nullptr);
    tm local{};
#if defined(_WIN32)
    localtime_s(&local, &t);
#else
    localtime_r(&t, &local);
#endif
    char buf[32];
    strftime(buf, sizeof buf, "%Y-%m-%d %H:%M:%S", &local);
    return buf;
}

// Solo cuenta los archivos .txt de BOOKS_DIR para informar cuantos libros se procesan
// en cada corrida y guardarlo en el log. No abre ningun libro ni lee libros_mapeo.txt:
// ese archivo lo escribe el generador. Devuelve -1 si la carpeta no existe o no tiene .txt.
static int contarLibros(const string& carpeta, string& error) {
    error_code ec;
    if (!fs::is_directory(carpeta, ec)) { error = "la carpeta de libros no existe: " + carpeta; return -1; }
    int n = 0;
    for (const auto& e : fs::directory_iterator(carpeta, ec)) {
        if (e.is_regular_file(ec) && e.path().extension() == ".txt") ++n;
    }
    if (ec) { error = "no se puede leer la carpeta de libros: " + carpeta; return -1; }
    if (n == 0) { error = "la carpeta de libros no contiene archivos .txt: " + carpeta; return -1; }
    return n;
}

static bool validar(const string& nombre, string& valor, string& error) {
    valor = recortar(obtenerVariableEntorno(nombre));
    if (valor.empty()) { error = "La variable de entorno " + nombre + " no esta definida en .env."; return false; }
    return true;
}

int main(int argc, char* argv[]) {
    string carpeta;
    if (ubicarCarpetaDelPrograma(argc > 0 ? argv[0] : nullptr, carpeta))
        cout << "Nota: se usa la carpeta del programa: " << carpeta << "\n";
    cargarVariablesEntorno(".env");

    // 2.4) Valores por defecto solo si se ejecuta sin argumentos; el menu siempre pasa usuario y perfil.
    string usuario = argc >= 2 ? argv[1] : "lve";
    string perfil = argc >= 3 ? argv[2] : "ADMIN";

    // 2.5) Antes de medir nada se validan las variables del .env y la existencia del generador y de Python.
    // Si falta algo, el programa termina con error y no se escribe ninguna fila en el log.
    string generador, log, pyScript, graficos, libros, pyExec, error;
    if (!validar("INDEX_EXEC", generador, error) || !validar("PATH_LOG_RENDIMIENTO", log, error)
        || !validar("PATH_PYTHON_RENDIMIENTO", pyScript, error) || !validar("PATH_GRAFICOS_RENDIMIENTO", graficos, error)
        || !validar("BOOKS_DIR", libros, error)) {
        cerr << "Error de configuracion: " << error << "\n";
        return 1;
    }
    pyExec = recortar(obtenerVariableEntorno("PYTHON_EXEC", "python"));

#if !defined(_WIN32)
    // En Linux y WSL, sh no busca ejecutables en la carpeta actual sin "./".
    // En Windows no hace falta.
    if (generador.find('/') == string::npos) generador = "./" + generador;
#endif
    if (!fs::exists(generador)) { cerr << "Error: no existe el generador del indice '" << generador << "'. Compile el proyecto.\n"; return 1; }
    if (!fs::exists(pyScript)) { cerr << "Error: no existe el programa Python '" << pyScript << "'.\n"; return 1; }
    int nLibros = contarLibros(libros, error); // 2.9) cantidad de .txt en LIBROS: es la misma en todas las ejecuciones (2.A.4)
    if (nLibros < 0) { cerr << "Error: " << error << "\n"; return 1; }

    // 2.6) El generador es un menu interactivo: opcion 1 = crear indice, opcion 0 = salir. Esa secuencia se escribe
    // en un archivo y se redirige a su entrada (<), asi corre sin intervencion manual.
    { ofstream ent("entrada_generador.txt"); ent << "1\n0\n"; }

    //2.7) Si el log no existe se crea con encabezado. Si existe, el id de la nueva ejecucion es el numero de filas + 1:
    // las ejecuciones quedan numeradas aunque se repita el analisis.
    // 2.8) Si el log ya existe se sigue numerando; si no, se crea con su encabezado.
    int id = 1;
    {
        ifstream in(log);
        if (in) {
            string linea; bool primera = true; int filas = 0;
            while (getline(in, linea)) { if (primera) { primera = false; continue; } if (!linea.empty()) ++filas; }
            id = filas + 1;
        } else {
            ofstream out(log);
            out << "id;inicio;termino;threads;libros;tiempo_s\n";
        }
    }

    const int total = static_cast<int>(sizeof(CANT_THREADS) / sizeof(CANT_THREADS[0]));
    cout << "\n============================================================\n"
         << "ANALISIS DE RENDIMIENTO DEL INDICE INVERTIDO\n"
         << "Libros: " << nLibros << "   Carpeta: " << libros << "\n"
         << "Ejecuciones: " << total << "   (CANT_THREADS: 1, 2, 4, 8, 16)\n"
         << "============================================================\n";

    // Una corrida por cada valor de CANT_THREADS. Las corridas son secuenciales:
    // la siguiente no empieza hasta que el generador termina (2.A.3).
    for (int i = 0; i < total; ++i) {
        int t = CANT_THREADS[i];

        // Fija N_THREADS para esta corrida. El generador lo lee con obtenerVariableEntorno(),
        // que revisa primero el entorno del sistema y despues el .env.
        establecerEntorno("N_THREADS", to_string(t));
        cout << "\n[" << fechaHora() << "] Ejecucion " << id << ": N_THREADS=" << t << "\n" << flush;

        string inicio = fechaHora();

        // Inicio de la medicion. steady_clock no cambia si el reloj del sistema se ajusta,
        // por eso sirve para medir duraciones (2.A.5).
        auto t0 = Reloj::now();

        // Comando del generador: ejecutable, usuario y perfil, con la entrada redirigida
        // desde entrada_generador.txt. Se ejecuta en la misma carpeta de trabajo.
        string cmd = "\"" + generador + "\" " + usuario + " " + perfil + " < entrada_generador.txt";

        // system() espera a que el proceso termine (2.A.3). Devuelve el codigo de salida
        // del generador: 0 significa que termino bien.
        int rc = system(cmd.c_str());
        double T = chrono::duration<double>(Reloj::now() - t0).count();
        string termino = fechaHora();

        // Si el generador falla, se detiene todo: una medicion incompleta no debe quedar registrada.
        if (rc != 0) {
            cerr << "Error: el generador termino con codigo " << rc << " en la ejecucion " << id
                 << ". Se detiene el analisis.\n";
            return 1;
        }

        // Agrega una fila al log con la duracion de esta corrida (2.A.6).
        // T = termino - inicio, en segundos con 3 decimales.
        ofstream out(log, ios::app);
        out << id << ';' << inicio << ';' << termino << ';' << t << ';' << nLibros << ';'
            << fixed << setprecision(3) << T << '\n';
        cout << "Tiempo total: " << fixed << setprecision(3) << T << " s\n" << flush;
        ++id;
    }

    // Python se invoca automaticamente, sin intervencion manual (2.A.7).
    cout << "\nGenerando graficos con Python...\n" << flush;

    // Llama al programa Python que lee el log y genera los graficos PNG.
    // El usuario no tiene que ejecutar Python a mano.
    string cmdPy = "\"" + pyExec + "\" \"" + pyScript + "\"";
    int rcPy = system(cmdPy.c_str());
    if (rcPy != 0) {
        cerr << "Aviso: el programa Python termino con codigo " << rcPy
             << ". Revise que '" << pyExec << "' tenga instaladas pandas y matplotlib.\n";
        return 1;
    }

    cout << "\n============================================================\n"
         << "Ejecuciones realizadas: " << total << "\n"
         << "Libros procesados por ejecucion: " << nLibros << "\n"
         << "Configuraciones de threads: 1, 2, 4, 8, 16\n"
         << "Log de ejecuciones: " << log << "\n"
         << "Graficos (PNG): " << graficos << "\n"
         << "============================================================\n";
    return 0;
}