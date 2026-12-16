// ============================================================================
// ENTREGA 4 - Configuracion (variables de entorno), validacion de archivos y
// utilidades de texto/protocolo del buscador.
// ============================================================================

#include "../include/buscador.h"
#include "../include/env.h"
#include "../include/json_writer.h"

#include <cctype>
#include <exception>
#include <fstream>

using namespace std;

static string recortar(const string& s) {
    size_t a = s.find_first_not_of(" \t\r\n\"'");
    if (a == string::npos) return "";
    size_t b = s.find_last_not_of(" \t\r\n\"'");
    return s.substr(a, b - a + 1);
}

// 1.4) Lee un entero del .env y lo valida en 3 pasos: que exista, que tenga solo digitos (maximo 9, para que
// stoi no desborde) y que este entre minimo y maximo. Si algo falla devuelve false con un mensaje y el
// programa no arranca con una configuracion invalida.
static bool leerEntero(const string& nombre, int minimo, int maximo, int& salida, string& error) {
    string valor = recortar(obtenerVariableEntorno(nombre));
    if (valor.empty()) { error = "La variable de entorno " + nombre + " no esta definida en .env."; return false; }
    bool soloDigitos = valor.size() <= 9;
    for (char c : valor) if (!isdigit(static_cast<unsigned char>(c))) soloDigitos = false;
    if (!soloDigitos) { error = nombre + "='" + valor + "' no es un entero positivo valido."; return false; }
    int n = stoi(valor);
    if (n < minimo || n > maximo) {
        error = nombre + "=" + valor + " esta fuera de rango (entre " + to_string(minimo)
              + " y " + to_string(maximo) + ").";
        return false;
    }
    salida = n;
    return true;
}

static bool leerTexto(const string& nombre, string& salida, string& error) {
    salida = recortar(obtenerVariableEntorno(nombre));
    if (salida.empty()) { error = "La variable de entorno " + nombre + " no esta definida en .env."; return false; }
    return true;
}

bool cargarConfigCache(ConfigBuscador& cfg, string& error) {
    return leerTexto("CACHE_HOST", cfg.cacheHost, error)
        && leerEntero("CACHE_PORT", 1, 65535, cfg.cachePuerto, error)
        && leerEntero("CACHE_SIZE", 1, 100000, cfg.cacheTamano, error)
        && leerTexto("MOTOR_HOST", cfg.motorHost, error)
        && leerEntero("MOTOR_PORT", 1, 65535, cfg.motorPuerto, error)
        && leerEntero("TOPK", 1, 10000, cfg.topk, error);
}

bool cargarConfigMotor(ConfigBuscador& cfg, string& error) {
    return leerEntero("MOTOR_PORT", 1, 65535, cfg.motorPuerto, error)
        && leerEntero("TOPK", 1, 10000, cfg.topk, error);
}

bool cargarConfigBuscador(ConfigBuscador& cfg, string& error) {
    return cargarConfigCache(cfg, error)
        && leerTexto("PATH_LOG_BUSCADOR", cfg.archivoLog, error);
}

static bool archivoLegible(const string& ruta) {
    ifstream f(ruta);
    return static_cast<bool>(f);
}
// 1.5) Solo comprueba que los archivos se puedan ABRIR; no valida su contenido. Si el indice esta vacio o mal
// formado, el error aparece al cargarlo en el motor. Se llama ANTES de lanzar el buscador para que el
// usuario vea el problema de inmediato.
bool validarArchivosIndice(string& error) {
    string idx = recortar(obtenerVariableEntorno("INVERTED_INDEX_FILE"));
    string mapa = recortar(obtenerVariableEntorno("BOOK_MAP_FILE"));
    if (idx.empty()) { error = "INVERTED_INDEX_FILE no esta definida en .env."; return false; }
    if (mapa.empty()) { error = "BOOK_MAP_FILE no esta definida en .env."; return false; }
    if (!archivoLegible(idx)) {
        error = "no se puede leer el indice invertido '" + idx
              + "'. Cree el indice con la opcion 8 del menu (entrega 3).";
        return false;
    }
    if (!archivoLegible(mapa)) {
        error = "no se puede leer el mapa de libros '" + mapa
              + "'. Cree el indice con la opcion 8 del menu (entrega 3).";
        return false;
    }
    return true;
}

// Letras a-z, A-Z y letras latinas en UTF-8 (C3 xx). Se pasa a minuscula.
vector<string> tokenizarConsulta(const string& texto) {
    vector<string> palabras;
    //1.26) Recorre el texto byte a byte. 'actual' acumula la palabra en curso; cualquier caracter que no sea letra
    // (espacio, numero, signo) cierra la palabra. Las letras con tilde y la n ocupan 2 bytes en UTF-8 (0xC3 + otro).
    string actual;
    auto cerrar = [&]() {
        if (!actual.empty()) { palabras.push_back(actual); actual.clear(); }
    };
    for (size_t i = 0; i < texto.size(); ++i) {
        unsigned char c = static_cast<unsigned char>(texto[i]);
        if (c >= 'A' && c <= 'Z') {
            actual += static_cast<char>(c + 32);
        } else if (c >= 'a' && c <= 'z') {
            actual += static_cast<char>(c);
        } else if (c == 0xC3 && i + 1 < texto.size()) {
            unsigned char d = static_cast<unsigned char>(texto[i + 1]);
            ++i;
            if (d == 0x97 || d == 0xB7) { cerrar(); continue; }
            if (d >= 0x80 && d <= 0x9E) d += 0x20;
            actual += static_cast<char>(0xC3);
            actual += static_cast<char>(d);
        } else {
            cerrar();
        }
    }
    cerrar();
    return palabras;
}

string normalizarConsulta(const string& texto) {
    string salida;
    for (const auto& p : tokenizarConsulta(texto)) {
        if (!salida.empty()) salida += ' ';
        salida += p;
    }
    return salida;
}

//1.27) Formato del protocolo: score<TAB>libro. Se corta en el primer TAB (no en un espacio) porque el nombre del
// libro puede tener espacios. Si el score no es un numero, la linea se descarta.
bool parsearResultado(const string& linea, Resultado& r) {
    size_t tab = linea.find('\t');
    if (tab == string::npos || tab == 0) return false;
    try {
        r.score = stoi(linea.substr(0, tab));
    } catch (const exception&) {
        return false;
    }
    r.libro = linea.substr(tab + 1);
    return !r.libro.empty();
}

string formatearResultado(const Resultado& r) {
    return to_string(r.score) + "\t" + r.libro;
}
