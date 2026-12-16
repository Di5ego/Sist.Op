#ifndef BUSCADOR_H
#define BUSCADOR_H
// ============================================================================
// TEMA 1.1 - Buscador con memoria cache (enunciado 1.3)
// ----------------------------------------------------------------------------
// Tres programas independientes que se comunican por sockets TCP:
//   buscador.exe         BUSCADOR (interfaz, proceso 1)
//   cache_server.exe     CACHE (proceso 2): HIT -> responde; MISS -> consulta al motor
//   motor_servidor.exe   MOTOR DE BUSQUEDA (proceso 3): indice en memoria, score, TOPK
// Todas las configuraciones salen de variables de entorno (.env).
// ============================================================================

#include <string>
#include <vector>

// Un libro de la respuesta. score = suma de las apariciones de las palabras consultadas.
struct Resultado {
    int score = 0;
    std::string libro;      // nombre real (BOOK_MAP_FILE)
};

struct ConfigBuscador {
    std::string cacheHost;      // CACHE_HOST
    int cachePuerto = 0;        // CACHE_PORT
    int cacheTamano = 0;        // CACHE_SIZE: maximo de consultas distintas
    std::string motorHost;      // MOTOR_HOST
    int motorPuerto = 0;        // MOTOR_PORT
    int topk = 0;               // TOPK: maximo de resultados
    std::string archivoLog;     // PATH_LOG_BUSCADOR (JSONL)
};

bool cargarConfigCache(ConfigBuscador& cfg, std::string& error);     // CACHE_*, MOTOR_*, TOPK
bool cargarConfigMotor(ConfigBuscador& cfg, std::string& error);     // MOTOR_PORT, TOPK
bool cargarConfigBuscador(ConfigBuscador& cfg, std::string& error);  // cache + log
// 1.2: existencia y lectura de INVERTED_INDEX_FILE y BOOK_MAP_FILE, antes de ejecutar.
bool validarArchivosIndice(std::string& error);

// Consulta -> palabras (minusculas, letras acentuadas incluidas).
std::vector<std::string> tokenizarConsulta(const std::string& texto);
std::string normalizarConsulta(const std::string& texto);

// Protocolo interno (texto, una linea por mensaje; separador TAB):
//   buscador -> cache : "CONSULTA <clave>"
//   cache    -> buscador : "ORIGEN <CACHE|MOTOR_BUSQUEDA>", "TIEMPO_CACHE <ms>",
//                          "TIEMPO_MOTOR <ms>", lineas "score<TAB>libro", "FIN"
//                          o "ERROR<TAB>mensaje"
//   cache    -> motor   : "CONSULTA <clave>"
//   motor    -> cache   : "RESULTADO <ms>", lineas "score<TAB>libro", "FIN"

// 1.2) una linea por mensaje, en texto plano. Se eligio texto (y no binario) para poder probar
// la comunicacion con telnet y leer los logs sin herramientas especiales. La primera palabra de cada
// linea indica el tipo de mensaje; el resto son los datos.

inline const std::string PROTO_CONSULTA = "CONSULTA ";
inline const std::string PROTO_FIN      = "FIN";
inline const std::string PROTO_ERROR    = "ERROR\t";
inline const std::string PROTO_ORIGEN   = "ORIGEN ";
inline const std::string PROTO_T_CACHE  = "TIEMPO_CACHE ";
inline const std::string PROTO_T_MOTOR  = "TIEMPO_MOTOR ";
inline const std::string PROTO_RESULTADO = "RESULTADO ";

bool parsearResultado(const std::string& linea, Resultado& r);
std::string formatearResultado(const Resultado& r);

#endif  // BUSCADOR_H
