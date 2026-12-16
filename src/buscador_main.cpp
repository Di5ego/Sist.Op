// ============================================================================
// ENTREGA 4 - BUSCADOR (proceso 1, 1.4 y 1.12 a 1.16, 1.18)
// Uso: buscador.exe [usuario] [perfil]   (lo ejecuta la opcion "Buscador SistOpe")
// Muestra su PID, acepta una o mas consultas, muestra el JSON completo de cada
// respuesta, registra cada consulta en PATH_LOG_BUSCADOR (JSONL) y termina
// cuando el usuario escribe 0 o salir, liberando sus recursos.
// ============================================================================

#include "../include/buscador.h"
#include "../include/env.h"
#include "../include/json_writer.h"
#include "../include/proceso.h"
#include "../include/red.h"

#include <chrono>
#include <ctime>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

using namespace std;
using Reloj = chrono::steady_clock;

// Datos de una consulta: origen, tiempos y resultados, antes de armar el JSON.
struct Respuesta {
    string origen;
    double tCache = 0;
    double tMotor = 0;
    vector<Resultado> res;
};

static double ms(Reloj::time_point desde) {
    return chrono::duration<double, milli>(Reloj::now() - desde).count();
}

static string fechaHora() {
    auto ahora = chrono::system_clock::now();
    time_t t = chrono::system_clock::to_time_t(ahora);
    long long milis = chrono::duration_cast<chrono::milliseconds>(ahora.time_since_epoch()).count() % 1000;
    tm local{};
#if defined(_WIN32)
    localtime_s(&local, &t);
#else
    localtime_r(&t, &local);
#endif
    char buf[32];
    strftime(buf, sizeof buf, "%Y-%m-%d %H:%M:%S", &local);
    ostringstream o;
    o << buf << '.' << (milis < 100 ? (milis < 10 ? "00" : "0") : "") << milis;
    return o.str();
}

// Un socket por consulta: conecta con la cache, envia CONSULTA <clave> y lee lineas
// hasta que la cache CIERRA la conexion; ese cierre marca el fin de la respuesta.
// No se mantiene una conexion abierta: el buscador no guarda estado entre consultas.
static bool consultarCache(const ConfigBuscador& cfg, const string& clave, Respuesta& r, string& error) {
    socket_t s = redConectar(cfg.cacheHost, cfg.cachePuerto, error);
    if (s == SOCKET_INVALIDO) return false;
    if (!redEnviarLinea(s, PROTO_CONSULTA + clave)) {
        redCerrar(s);
        error = "no se pudo enviar la consulta al cache";
        return false;
    }
    LectorLineas lector(s);
    vector<string> lineas;
    string linea;
    int leido;
    while ((leido = lector.leerLinea(linea)) == 1) lineas.push_back(linea);
    redCerrar(s);
    if (leido < 0 || lineas.empty()) { error = "respuesta invalida del cache"; return false; }

    for (const auto& l : lineas) {
        if (l.rfind(PROTO_ERROR, 0) == 0) { error = l.substr(PROTO_ERROR.size()); return false; }
    }
    // 1.12 y 1.13: cada linea de la respuesta empieza con su etiqueta (ORIGEN, TIEMPO_CACHE,
    // TIEMPO_MOTOR) o es un resultado 'score<TAB>libro'. La linea FIN no se guarda: solo marca el final.
    for (const auto& l : lineas) {
        if (l.rfind(PROTO_ORIGEN, 0) == 0) r.origen = l.substr(PROTO_ORIGEN.size());
        else if (l.rfind(PROTO_T_CACHE, 0) == 0) { try { r.tCache = stod(l.substr(PROTO_T_CACHE.size())); } catch (...) {} }
        else if (l.rfind(PROTO_T_MOTOR, 0) == 0) { try { r.tMotor = stod(l.substr(PROTO_T_MOTOR.size())); } catch (...) {} }
        else if (l != PROTO_FIN) { Resultado x; if (parsearResultado(l, x)) r.res.push_back(x); }
    }
    return true;
}

// 1.12 a 1.15: arma el JSON a mano (sin librerias externas). Los textos pasan por json::texto
// para escapar comillas y saltos de linea; los tiempos, por json::numero. Si no hubo resultados,
// 'respuesta' queda como arreglo vacio y el campo no desaparece.
static string construirJson(const string& query, const Respuesta& r, double total, int topk) {
    ostringstream o;
    o << "{\n"
      << "  \"query\": " << json::texto(query) << ",\n"
      << "  \"origen_respuesta\": " << json::texto(r.origen) << ",\n"
      << "  \"tiempo_cache_ms\": " << json::numero(r.tCache) << ",\n"
      << "  \"tiempo_motor_ms\": " << json::numero(r.tMotor) << ",\n"
      << "  \"tiempo_total_ms\": " << json::numero(total) << ",\n"
      << "  \"topk\": " << topk << ",\n"
      << "  \"respuesta\": ";
    if (r.res.empty()) {
        o << "[]\n";
    } else {
        o << "[\n";
        for (size_t i = 0; i < r.res.size(); ++i) {
            o << "    {\n"
              << "      \"libro\": " << json::texto(r.res[i].libro) << ",\n"
              << "      \"score\": " << r.res[i].score << "\n"
              << "    }" << (i + 1 < r.res.size() ? "," : "") << "\n";
        }
        o << "  ]\n";
    }
    o << "}";
    return o.str();
}

//1.29) Una linea JSON por consulta (JSONL). Se abre en modo append: el log crece entre ejecuciones y nada se
// borra. pandas lo lee con lines=True porque cada linea es un registro completo.
static void registrarLog(const ConfigBuscador& cfg, long pid, const string& query, const Respuesta& r,
                         double total) {
    ofstream f(cfg.archivoLog, ios::app);
    if (!f) { cerr << "Aviso: no se pudo escribir el log '" << cfg.archivoLog << "'\n"; return; }
    f << "{\"fecha_hora\":" << json::texto(fechaHora())
      << ",\"pid\":" << pid
      << ",\"query\":" << json::texto(query)
      << ",\"origen_respuesta\":" << json::texto(r.origen)
      << ",\"tiempo_cache_ms\":" << json::numero(r.tCache)
      << ",\"tiempo_motor_ms\":" << json::numero(r.tMotor)
      << ",\"tiempo_total_ms\":" << json::numero(total)
      << ",\"topk\":" << cfg.topk
      << ",\"cantidad_resultados\":" << r.res.size() << "}\n";
}

static string recortar(const string& s) {
    size_t a = s.find_first_not_of(" \t\r\n");
    if (a == string::npos) return "";
    size_t b = s.find_last_not_of(" \t\r\n");
    return s.substr(a, b - a + 1);
}

int main(int argc, char* argv[]) {
    string carpeta;
    if (ubicarCarpetaDelPrograma(argc > 0 ? argv[0] : nullptr, carpeta))
        cout << "Nota: se usa la carpeta del programa: " << carpeta << "\n";
    cargarVariablesEntorno(".env");

    string usuario = argc >= 2 ? argv[1] : "anonimo";
    string error;
    if (!validarArchivosIndice(error)) { cerr << "Error: " << error << "\n"; return 1; }
    ConfigBuscador cfg;
    if (!cargarConfigBuscador(cfg, error)) { cerr << "Error de configuracion: " << error << "\n"; return 1; }

    // Inicializa la red (en Windows, WSAStartup). Debe llamarse antes de cualquier socket.
    if (!redInicializar()) { cerr << "No se pudo inicializar la red.\n"; return 1; }

    // PID del proceso: el enunciado (1.4) pide mostrarlo al usuario.
    const long pid = pidActual();
    cout << "\n============================================================\n"
         << "BUSCADOR SistOpe\n"
         << "PID: " << pid << "   usuario: " << usuario << "\n"
         << "Escriba una o mas palabras. Escriba 0 para salir.\n"
         << "============================================================\n";

    string linea;
    // Ciclo principal (1.4): pide una consulta, la consulta a la cache, muestra el JSON y
    // lo registra en el log. Se repite hasta que el usuario escribe 0 o salir.
    while (true) {
        cout << "\nIngrese consulta: " << flush;
        if (!getline(cin, linea)) break;
        string t = recortar(linea);
        if (t == "0" || t == "salir") break;
        if (t.empty()) continue;

        string clave = normalizarConsulta(t);
        if (clave.empty()) { cout << "Ingrese al menos una palabra.\n"; continue; }

        // 1.12: tiempo_total_ms se mide desde ANTES de conectar con la cache hasta tener la
        // respuesta completa: incluye los sockets y el tiempo de la cache y del motor.
        auto t0 = Reloj::now();
        Respuesta r;
        // Si la cache no responde (o el motor no esta encendido), la consulta no se cuenta:
        // se informa el error y se vuelve a pedir la siguiente consulta sin cerrar el buscador.
        if (!consultarCache(cfg, clave, r, error)) {
            cout << "Error: " << error << "\n"
                 << "Verifique que cache_server.exe y motor_servidor.exe esten ejecutandose.\n";
            continue;
        }
        double total = ms(t0);
        cout << construirJson(clave, r, total, cfg.topk) << "\n";
        registrarLog(cfg, pid, clave, r, total);
    }

    redFinalizar();
    cout << "BUSCADOR SistOpe (PID " << pid << ") finalizado. Recursos liberados.\n";
    return 0;
}