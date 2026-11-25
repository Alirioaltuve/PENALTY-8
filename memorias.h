// ============================================================
// [MEMORIA] memorias.h - memoria de instrucciones y de datos
// Instrucciones 256x16 (lectura combinacional) y datos 256x8.
// ============================================================

#ifndef STRIKER_MEMORIAS_H
#define STRIKER_MEMORIAS_H

#include <systemc.h>
#include <cstdint>
#include <cstddef>

// ---- [MEMORIA] 256x16 instrucciones, lectura combinacional ----
SC_MODULE(MemoriaInstrucciones) {
    sc_in<sc_uint<8>>  direccion;  ///< direccion de palabra (PC)
    sc_out<sc_uint<16>> dato;      ///< palabra leida

    SC_CTOR(MemoriaInstrucciones) {
        for (int i = 0; i < 256; ++i) memoria[i] = 0;
        SC_METHOD(leer);
        sensitive << direccion;
    }

    /// [MEMORIA] Lee la palabra direccionada.
    void leer();

    /// [MEMORIA] Carga un programa; si pasa de 256 se trunca y devuelve false.
    bool cargar(const uint16_t* programa, size_t tamano);

    /// [MEMORIA] Consulta directa de una palabra.
    unsigned contenido(unsigned dir) const {
        return memoria[dir & 0xFFu];
    }

    /// [MEMORIA] Borra todo el programa (todo NOP).
    void limpiar();

private:
    uint16_t memoria[256];  ///< 256 palabras de 16 bits
};

// ---- [MEMORIA] 256x8 datos, escritura en flanco, lectura directa ----
SC_MODULE(MemoriaDatos) {
    sc_in<bool>        clk;
    sc_in<sc_uint<8>>  direccion;    ///< direccion 0..255
    sc_in<sc_uint<8>>  dato_entrada; ///< byte a escribir
    sc_in<bool>        escritura;    ///< habilita ST

    SC_CTOR(MemoriaDatos) {
        for (int i = 0; i < 256; ++i) memoria[i] = 0;
        SC_METHOD(escribir);
        sensitive << clk.pos();
        dont_initialize();
    }

    /// [MEMORIA] Escribe en el flanco si escritura=1.
    void escribir();

    /// [MEMORIA] Consulta directa de un byte.
    unsigned contenido(unsigned dir) const {
        return memoria[dir & 0xFFu];
    }

    /// [MEMORIA] Escritura directa para precarga y pruebas.
    void escribir_directo(unsigned dir, unsigned dato) {
        memoria[dir & 0xFFu] = static_cast<uint8_t>(dato & 0xFFu);
    }

    /// [MEMORIA] Borra toda la memoria de datos.
    void limpiar();

private:
    uint8_t memoria[256];  ///< 256 bytes de datos
};

#endif // STRIKER_MEMORIAS_H