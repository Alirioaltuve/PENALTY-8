// ============================================================
// [REGISTROS] banco_registros.h - 8 registros de 8 bits (R0..R7)
// Escritura en flanco de subida y lectura combinacional.
// ============================================================

#ifndef STRIKER_BANCO_REGISTROS_H
#define STRIKER_BANCO_REGISTROS_H

#include <systemc.h>

// ---- [REGISTROS] 8 registros de 8 bits, escritura en flanco de subida ----
SC_MODULE(BancoRegistros) {
    sc_in<bool>        clk;
    sc_in<bool>        escritura;            ///< habilita escritura
    sc_in<sc_uint<3>>  direccion_escritura;  ///< registro destino
    sc_in<sc_uint<8>>  dato_escritura;       ///< dato a guardar

    SC_CTOR(BancoRegistros) {
        for (int i = 0; i < 8; ++i) registros[i] = 0;
        SC_METHOD(escribir);
        sensitive << clk.pos();
        dont_initialize();
    }

    /// [REGISTROS] Escribe en el flanco si escritura=1.
    void escribir();

    /// [REGISTROS] Lectura directa de Rn (indice a 3 bits).
    unsigned valor(unsigned indice) const {
        return registros[indice & 0x07u].to_uint();
    }

    /// [REGISTROS] Precarga directa para pruebas y reset.
    void fijar(unsigned indice, unsigned dato) {
        registros[indice & 0x07u] = dato & 0xFFu;
    }

    /// [REGISTROS] Deja los 8 registros a cero.
    void reiniciar() {
        for (int i = 0; i < 8; ++i) registros[i] = 0;
    }

    /// [REGISTROS] Escritura directa que usa WB al inicio del ciclo.
    void escribir_directo(unsigned indice, unsigned dato) {
        registros[indice & 0x07u] = dato & 0xFFu;
    }

private:
    sc_uint<8> registros[8];  ///< 8 registros de 8 bits
};

#endif // STRIKER_BANCO_REGISTROS_H