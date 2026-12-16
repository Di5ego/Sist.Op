// ============================================================================
// ENTREGA 4 - CACHE (proceso 2, 1.5, 1.6, 1.7)
// HIT : responde desde memoria; no consulta al motor (origen CACHE, motor = 0).
// MISS: consulta al MOTOR por socket, guarda la respuesta respetando CACHE_SIZE
//       (LRU) y la devuelve al buscador.
// Los tiempos se miden aqui: tiempo_cache = busqueda local (sin esperar al
// motor); tiempo_motor = lo que informa el motor.
// ============================================================================

#include "../include/buscador.h"
#include "../include/cache_lru.h"
#include "../include/env.h"
#include "../include/json_writer.h"
#include "../include/proceso.h"
#include "../include/red.h"

#include <chrono>
#include <exception>
#include <iostream>
#include <string>
#include <thread>
#include <vector>

using namespace std;
using Reloj = chrono::steady_clock;

// 1.16) CACHE ./cache_server.exe. Guarda en memoria las respuestas ya calculadas, con la clave =
// consulta normalizada. // la cache vive en memoria mientras el proceso corre: al reiniciarla 
// se pierde todo (no hay disco). Es global porque cada conexion corre en su hilo y todos usan la misma cache.
static CacheLRU* gCache = nullptr;
static ConfigBuscador gCfg;

static double ms(Reloj::time_point desde) {
    return chrono::duration<double, milli>(Reloj::now() - desde).count();
}

// 1.17) Cliente del motor (solo en MISS): conexion nueva, manda CONSULTA y lee hasta FIN. Si la conexion se corta
// antes de FIN, devuelve error y NO guarda nada: nunca se guarda en la cache una respuesta incompleta.
static bool consultarMotor(const string& clave, vector<Resultado>& res, double& tMotor, string& error) {
    socket_t s = redConectar(gCfg.motorHost, gCfg.motorPuerto, error);
    if (s == SOCKET_INVALIDO) return false;
    if (!redEnviarLinea(s, PROTO_CONSULTA + clave)) {
        redCerrar(s);
        error = "no se pudo enviar la consulta al motor";
        return false;
    }
    LectorLineas lector(s);
    string linea;
    bool fin = false;
    int r;
    while ((r = lector.leerLinea(linea)) == 1) {
        if (linea == PROTO_FIN) { fin = true; break; }
        if (linea.rfind(PROTO_RESULTADO, 0) == 0) {
            try { tMotor = stod(linea.substr(PROTO_RESULTADO.size())); } catch (const exception&) {}
            continue;
        }
        if (linea.rfind(PROTO_ERROR, 0) == 0) {
            error = linea.substr(PROTO_ERROR.size());
            redCerrar(s);
            return false;
        }
        Resultado rr;
        if (parsearResultado(linea, rr)) res.push_back(rr);
    }
    redCerrar(s);
    if (!fin) { error = "respuesta incompleta del motor"; return false; }
    return true;
}

// Formato de respuesta al buscador: ORIGEN (CACHE o MOTOR_BUSQUEDA), TIEMPO_CACHE,
// TIEMPO_MOTOR (0 en HIT, porque el motor no se consulta), los resultados y FIN.
static void responder(socket_t cliente, const string& origen, double tCache, double tMotor,
                      const vector<Resultado>& res) {
    redEnviarLinea(cliente, PROTO_ORIGEN + origen);
    redEnviarLinea(cliente, PROTO_T_CACHE + json::numero(tCache));
    redEnviarLinea(cliente, PROTO_T_MOTOR + json::numero(tMotor));
    for (const auto& r : res) redEnviarLinea(cliente, formatearResultado(r));
    redEnviarLinea(cliente, PROTO_FIN);
}

// 1.3) La CACHE cumple dos roles: es SERVIDOR para el buscador (escucha en CACHE_PORT) y es CLIENTE del
// motor (se conecta a MOTOR_PORT solo cuando hay MISS). Los procesos no comparten memoria: todo viaja por sockets.
static void atenderCliente(socket_t cliente) {
    LectorLineas lector(cliente);
    string linea;
    if (lector.leerLinea(linea) == 1 && linea.rfind(PROTO_CONSULTA, 0) == 0) {
        string clave = normalizarConsulta(linea.substr(PROTO_CONSULTA.size()));

        // 1.19)tiempo_cache_ms: solo la busqueda local en la cache (lock + find + splice). Se mide antes de decidir
        // HIT o MISS y NO incluye la espera de la respuesta del motor.
        auto tc0 = Reloj::now();

        // Busqueda en la caché. Si la clave existe, obtener() la mueve al frente de la lista
        // LRU (pasa a ser la mas reciente). tCache mide solo esta busqueda local.
        auto encontrado = gCache->obtener(clave);
        double tCache = ms(tc0);

     
        if (encontrado) {   //1.18) HIT: respuesta desde memoria. El motor no se consulta, por eso tiempo_motor = 0.
            cout << "[cache] HIT  '" << clave << "'\n" << flush;
            responder(cliente, "CACHE", tCache, 0.0, *encontrado);

        // MISS: se pide la respuesta al motor. Si responde, se guarda en la caché y se devuelve.
        // tCache suma el tiempo de guardar; tMotor es el tiempo que informo el motor.
        } else {
            cout << "[cache] MISS '" << clave << "' -> motor\n" << flush;
            vector<Resultado> res;
            double tMotor = 0;
            string error;
            if (!consultarMotor(clave, res, tMotor, error)) {
                cout << "[cache] error: " << error << "\n" << flush;
                redEnviarLinea(cliente, PROTO_ERROR + "motor no disponible: " + error);
            } else {
                auto tg0 = Reloj::now();
                string expulsada;

                // Guardar respetando CACHE_SIZE. Si la caché estaba llena, 'expulsada' recibe la clave
                // que se elimina: la consulta que llevaba mas tiempo sin usarse (politica LRU).
                gCache->guardar(clave, res, &expulsada);
                //1.20) En MISS, guardar la respuesta tambien es trabajo de la cache: ese tiempo se suma a tCache. El tiempo
                // del motor va aparte, en tMotor.
                tCache += ms(tg0);
                if (!expulsada.empty()) cout << "[cache] LRU expulsa '" << expulsada << "'\n";
                cout << "[cache] guardada '" << clave << "' (" << gCache->tamano()
                     << "/" << gCache->capacidad() << ")\n" << flush;
                responder(cliente, "MOTOR_BUSQUEDA", tCache, tMotor, res);
            }
        }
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

    string error;
    if (!cargarConfigCache(gCfg, error)) { cerr << "Error de configuracion: " << error << "\n"; return 1; }
    // Capacidad maxima = CACHE_SIZE. La caché nunca guarda mas consultas distintas que eso.
    CacheLRU cache(static_cast<size_t>(gCfg.cacheTamano));
    gCache = &cache;

    if (!redInicializar()) { cerr << "No se pudo inicializar la red.\n"; return 1; }
    socket_t servidor = redCrearServidor(gCfg.cachePuerto, error);
    if (servidor == SOCKET_INVALIDO) {
        cerr << "No se pudo iniciar la cache en el puerto " << gCfg.cachePuerto << ": " << error << "\n";
        return 1;
    }
    cout << "CACHE - PID " << pidActual() << "\n";
    cout << "CACHE escuchando en el puerto " << gCfg.cachePuerto << " (CACHE_SIZE="
         << gCfg.cacheTamano << ", politica LRU). Motor: " << gCfg.motorHost << ":"
         << gCfg.motorPuerto << ". Ctrl+C para detener.\n" << flush;

    while (true) {
        string ip;
        socket_t cliente = redAceptar(servidor, ip);
        if (cliente == SOCKET_INVALIDO) continue;
        // 1.21) Un hilo por conexion: mientras una consulta espera al motor, el accept sigue recibiendo otras.
        // detach() porque el servidor no necesita esperar a cada hilo; la cache se protege con su mutex.
        thread(atenderCliente, cliente).detach();
    }
    return 0;
}
