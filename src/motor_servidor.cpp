// ============================================================================
// ENTREGA 4 - MOTOR DE BUSQUEDA (proceso 3, 1.8 a 1.11)
// Carga INVERTED_INDEX_FILE y BOOK_MAP_FILE una vez y queda escuchando en
// MOTOR_PORT. Por cada consulta:
//   - un thread por palabra construye el mapa libro -> frecuencia (en paralelo);
//   - se intersecta: solo libros que contienen TODAS las palabras;
//   - score = suma de las frecuencias; se ordena de mayor a menor;
//   - se recortan los TOPK primeros y se devuelve el nombre real del libro.
// El indice solo se lee despues de cargarlo: no requiere semaforos.
// ============================================================================

#include "../include/buscador.h"
#include "../include/env.h"
#include "../include/json_writer.h"
#include "../include/proceso.h"
#include "../include/red.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <set>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

using namespace std;
using Reloj = chrono::steady_clock;
using Postings = vector<pair<int, int>>;   // (id libro, frecuencia)

// MOTOR DE BUSQUEDA. Mantiene el indice en memoria desde que arranca:
// no lo relee en cada consulta. Si cambias los libros, reinicia este programa.
//   palabras: palabra -> lista de (id_libro, cantidad), de INVERTED_INDEX_FILE
//   libros:   id_libro -> nombre real del libro, de BOOK_MAP_FILE
struct IndiceEnMemoria {
    unordered_map<string, Postings> palabras;
    unordered_map<int, string> libros;      // id -> nombre real
};
static IndiceEnMemoria gIndice;
static int gTopK = 10;

static bool cargarMapeo(const string& ruta, string& error) {
    ifstream f(ruta);
    if (!f) { error = "no se puede leer el mapa de libros '" + ruta + "'"; return false; }
    string linea;
    while (getline(f, linea)) {
        size_t pos = linea.find(';');
        if (pos == string::npos) continue;
        try {
            gIndice.libros[stoi(linea.substr(0, pos))] = linea.substr(pos + 1);
        } catch (const exception&) {
        }
    }
    return true;
}

// Formato: palabra;(id,frecuencia);(id,frecuencia);...
static bool cargarIndice(const string& ruta, string& error) {
    ifstream f(ruta);
    if (!f) { error = "no se puede leer el indice '" + ruta + "'"; return false; }
    string linea;
    while (getline(f, linea)) {
        size_t pos = linea.find(';');
        if (pos == string::npos || pos == 0) continue;
        //1.22) Cada linea es una palabra: 'palabra;(id,frecuencia);(id,frecuencia)...'. Se separa por ';' y sscanf
        // convierte cada '(id,frecuencia)'. Todo queda en memoria: cada consulta solo calcula, sin releer el archivo.
        Postings lista;
        size_t inicio = pos + 1;
        while (inicio < linea.size()) {
            size_t fin = linea.find(';', inicio);
            if (fin == string::npos) fin = linea.size();
            int id = 0, cuenta = 0;
            if (sscanf(linea.substr(inicio, fin - inicio).c_str(), "(%d,%d)", &id, &cuenta) == 2)
                lista.emplace_back(id, cuenta);
            inicio = fin + 1;
        }
        gIndice.palabras[linea.substr(0, pos)] = move(lista);
    }
    if (gIndice.palabras.empty()) { error = "el indice '" + ruta + "' no tiene palabras"; return false; }
    return true;
}

// 1.23)Trabajo de UN hilo: busca una palabra en el indice (solo lectura) y arma su mapa libro -> frecuencia.
// Cada hilo escribe en su propio mapa, por eso no hace falta mutex.
static void hiloPalabra(const string* palabra, unordered_map<int, int>* salida) {
static void hiloPalabra(const string* palabra, unordered_map<int, int>* salida) {
    auto it = gIndice.palabras.find(*palabra);
    if (it == gIndice.palabras.end()) return;
    salida->reserve(it->second.size());
    for (const auto& par : it->second) (*salida)[par.first] = par.second;
}

//1.24) ALGORITMO (criterio AND). 1) Un hilo por palabra arma su mapa en paralelo. 2) Si una palabra no aparece
// en ningun libro, no hay resultados. 3) Se recorre el mapa mas chico y, por cada libro, se busca en los demas;
// si falta una palabra se descarta. 4) score = suma de frecuencias. 5) Se ordena de mayor a menor y se recorta a TOPK.
static vector<Resultado> buscar(const vector<string>& tokens) {
    set<string> unicas(tokens.begin(), tokens.end());
    vector<string> palabras(unicas.begin(), unicas.end());
    const size_t n = palabras.size();

    vector<unordered_map<int, int>> mapas(n);
    vector<thread> hilos;
    hilos.reserve(n);
    for (size_t i = 0; i < n; ++i) hilos.emplace_back(hiloPalabra, &palabras[i], &mapas[i]);
    for (auto& h : hilos) h.join();

    // Si alguna palabra no existe, su mapa queda vacio y ningun libro puede contenerlas todas.
    for (const auto& m : mapas) if (m.empty()) return {};   

    size_t base = 0;
    for (size_t i = 1; i < n; ++i) if (mapas[i].size() < mapas[base].size()) base = i;

    vector<Resultado> resultados;

    // Interseccion: un libro solo sirve si contiene TODAS las palabras. Se recorre el mapa
    // mas pequeño y se busca cada libro en los demas. El score es la suma de las
    // cantidades de cada palabra en ese libro.
    for (const auto& par : mapas[base]) {
        int suma = 0;
        bool estaEnTodas = true;
        for (size_t i = 0; i < n; ++i) {
            auto it = mapas[i].find(par.first);
            if (it == mapas[i].end()) { estaEnTodas = false; break; }
            suma += it->second;
        }
        if (!estaEnTodas) continue;
        auto nombre = gIndice.libros.find(par.first);
        resultados.push_back({ suma, nombre != gIndice.libros.end()
                                         ? nombre->second
                                         : "libro_" + to_string(par.first) });
    }
    // Orden: mayor score primero; si empatan, por nombre. Luego se recorta a TOPK (1.10).
    sort(resultados.begin(), resultados.end(), [](const Resultado& a, const Resultado& b) {
        if (a.score != b.score) return a.score > b.score;
        return a.libro < b.libro;
    });
    if (resultados.size() > static_cast<size_t>(gTopK)) resultados.resize(gTopK);   // TOPK (1.10)
    return resultados;
}

// Protocolo con la caché: recibe "CONSULTA <clave>" y responde "RESULTADO <ms>",
// una linea "score<TAB>libro" por libro, y "FIN". El <ms> mide solo la busqueda en
// el indice, sin contar el tiempo de red.
static void atenderCliente(socket_t cliente) {
    LectorLineas lector(cliente);
    string linea;
    if (lector.leerLinea(linea) == 1 && linea.rfind(PROTO_CONSULTA, 0) == 0) {
        string clave = normalizarConsulta(linea.substr(PROTO_CONSULTA.size()));
        //1.25) tiempo_motor_ms: mide solo el calculo de la busqueda. El envio por el socket queda fuera de ese tiempo.
        auto t0 = Reloj::now();
        vector<Resultado> res;
        vector<string> tokens = tokenizarConsulta(clave);
        if (!tokens.empty()) res = buscar(tokens);
        double ms = chrono::duration<double, milli>(Reloj::now() - t0).count();

        redEnviarLinea(cliente, PROTO_RESULTADO + json::numero(ms));
        for (const auto& r : res) redEnviarLinea(cliente, formatearResultado(r));
        redEnviarLinea(cliente, PROTO_FIN);
        cout << "[motor] '" << clave << "' -> " << res.size() << " resultados en "
             << json::numero(ms) << " ms\n" << flush;
    } else {
        redEnviarLinea(cliente, PROTO_ERROR + "comando no reconocido");
    }
    redCerrar(cliente);
}

int main(int argc, char* argv[]) {
    string carpeta;
    if (ubicarCarpetaDelPrograma(argc > 0 ? argv[0] : nullptr, carpeta))
        cout << "Nota: se usa la carpeta del programa: " << carpeta << "\n";
    cargarVariablesEntorno(".env");

    ConfigBuscador cfg;
    string error;
    if (!cargarConfigMotor(cfg, error)) { cerr << "Error de configuracion: " << error << "\n"; return 1; }
    if (!validarArchivosIndice(error)) { cerr << "Error: " << error << "\n"; return 1; }
    gTopK = cfg.topk;

    cout << "MOTOR DE BUSQUEDA - PID " << pidActual() << "\n";
    cout << "Cargando indice invertido..." << flush;
    if (!cargarMapeo(obtenerVariableEntorno("BOOK_MAP_FILE"), error)
        || !cargarIndice(obtenerVariableEntorno("INVERTED_INDEX_FILE"), error)) {
        cerr << "\nError: " << error << "\n";
        return 1;
    }
    cout << " " << gIndice.palabras.size() << " palabras, " << gIndice.libros.size() << " libros.\n";

    if (!redInicializar()) { cerr << "No se pudo inicializar la red.\n"; return 1; }
    socket_t servidor = redCrearServidor(cfg.motorPuerto, error);
    if (servidor == SOCKET_INVALIDO) {
        cerr << "No se pudo iniciar el motor en el puerto " << cfg.motorPuerto << ": " << error << "\n";
        return 1;
    }
    cout << "Motor escuchando en el puerto " << cfg.motorPuerto << " (TOPK=" << gTopK
         << "). Ctrl+C para detener.\n" << flush;

    while (true) {
        string ip;
        socket_t cliente = redAceptar(servidor, ip);
        if (cliente == SOCKET_INVALIDO) continue;
        thread(atenderCliente, cliente).detach();
    }
    return 0;
}
