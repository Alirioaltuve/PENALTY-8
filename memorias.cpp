// ============================================================
// [MEMORIA] memorias.cpp - carga, lectura y escritura
// ============================================================

#include "memorias.h"

// ---- [MEMORIA] 256 palabras de 16 bits ----
// [MEMORIA] Lectura combinacional por PC y carga del programa.
void MemoriaInstrucciones::leer() {
    dato.write(memoria[direccion.read().to_uint()]);
}

bool MemoriaInstrucciones::cargar(const uint16_t* programa, size_t tamano) {
    if (programa == nullptr) return false;

    bool completo = true;
    if (tamano > 256u) {
        tamano = 256u;      ///< [MEMORIA] tope de 256 palabras
        completo = false;
    }
    // [MEMORIA] Se limpia antes de copiar para no dejar restos.
    for (int i = 0; i < 256; ++i) {
        memoria[i] = 0;
    }
    for (size_t i = 0; i < tamano; ++i) {
        memoria[i] = programa[i];
    }

    // [MEMORIA] Se refresca la salida para el primer ciclo.
    leer();
    return completo;
}

void MemoriaInstrucciones::limpiar() {
    for (int i = 0; i < 256; ++i) memoria[i] = 0;
    leer();
}

// ---- [MEMORIA] 256 bytes de datos ----
// [MEMORIA] Escritura sincrona con ST y lectura directa.
void MemoriaDatos::escribir() {
    if (escritura.read()) {
        memoria[direccion.read().to_uint()] =
            static_cast<uint8_t>(dato_entrada.read().to_uint());
    }
}

void MemoriaDatos::limpiar() {
    for (int i = 0; i < 256; ++i) memoria[i] = 0;
}