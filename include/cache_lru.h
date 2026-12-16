#ifndef CACHE_LRU_H
#define CACHE_LRU_H
// ============================================================================
// ENTREGA 4 - Cache clave-valor con politica de reemplazo LRU (1.7)
// ----------------------------------------------------------------------------
// LRU (Least Recently Used): al llenarse se expulsa la consulta que lleva mas
// tiempo sin usarse. Lista (orden de uso, frente = mas reciente) + unordered_map
// (acceso por clave): obtener y guardar son O(1). Mutex para los threads.
// Se eligio LRU frente a FIFO (ignora si una consulta se repite) y LFU (una
// consulta antigua muy popular nunca sale aunque ya no se use).
// ============================================================================

#include "buscador.h"

#include <cstddef>
#include <list>
#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

class CacheLRU {
public:
    explicit CacheLRU(size_t capacidad) : capacidad_(capacidad) {}
    
    // 1.13) HIT o MISS en O(1): el unordered_map encuentra la entrada por clave. Si existe, splice mueve su nodo al
    // frente de la lista (orden de uso) sin copiar la lista ni la respuesta.
    std::optional<std::vector<Resultado>> obtener(const std::string& clave) {
        std::lock_guard<std::mutex> lk(mtx_);
        auto it = mapa_.find(clave);
        if (it == mapa_.end()) return std::nullopt;
        orden_.splice(orden_.begin(), orden_, it->second.pos);
        return it->second.valor;
    }

    // 1.14) Si la clave ya estaba, solo se actualiza la respuesta y se pasa al frente. Si no estaba y la cache
    // esta llena, se expulsa el ULTIMO de la lista (el menos reciente) y se borra del mapa. Asi nunca hay
    // mas de CACHE_SIZE entradas.
    void guardar(const std::string& clave, std::vector<Resultado> valor,
                 std::string* expulsada = nullptr) {
        std::lock_guard<std::mutex> lk(mtx_);
        auto it = mapa_.find(clave);
        if (it != mapa_.end()) {
            it->second.valor = std::move(valor);
            orden_.splice(orden_.begin(), orden_, it->second.pos);
            return;
        }
        if (mapa_.size() >= capacidad_) {
            const std::string victima = orden_.back();
            mapa_.erase(victima);
            orden_.pop_back();
            if (expulsada) *expulsada = victima;
        }
        orden_.push_front(clave);
        mapa_[clave] = Entrada{ std::move(valor), orden_.begin() };
    }

    size_t tamano() {
        std::lock_guard<std::mutex> lk(mtx_);
        return mapa_.size();
    }
    size_t capacidad() const { return capacidad_; }

private:
    // 1.15) Cada entrada guarda la respuesta y un iterador a su nodo en la lista de uso. Con ese iterador la consulta
    // se mueve al frente sin recorrer la lista.
    struct Entrada {
        std::vector<Resultado> valor;
        std::list<std::string>::iterator pos;
    };
    size_t capacidad_;
    std::list<std::string> orden_;
    std::unordered_map<std::string, Entrada> mapa_;
    std::mutex mtx_;
};

#endif  // CACHE_LRU_H
