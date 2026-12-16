#ifndef JSON_WRITER_H
#define JSON_WRITER_H
// ============================================================================
// ENTREGA 4 - Escritura de JSON a mano. Solo se PRODUCE JSON (respuesta al
// usuario y log JSONL), por eso no hace falta un parser.
// ============================================================================
#include <iomanip>
#include <sstream>
#include <string>

namespace json {

// Cadena JSON con comillas y escape de caracteres especiales.
inline std::string texto(const std::string& s) {
    std::string o = "\"";
    for (unsigned char c : s) {
        switch (c) {
            case '"':  o += "\\\""; break;
            case '\\': o += "\\\\"; break;
            case '\n': o += "\\n";  break;
            case '\r': o += "\\r";  break;
            case '\t': o += "\\t";  break;
            default:
                if (c >= 0x20) o += static_cast<char>(c);
        }
    }
    return o + "\"";
}

//1.28) Tiempos con 3 decimales fijos (milisegundos con decimales, como pide el enunciado). setprecision fija los
// decimales: 24.5 se escribe como 24.500.
inline std::string numero(double v, int decimales = 3) {
    std::ostringstream s;
    s << std::fixed << std::setprecision(decimales) << v;
    return s.str();
}

}  // namespace json

#endif  // JSON_WRITER_H
