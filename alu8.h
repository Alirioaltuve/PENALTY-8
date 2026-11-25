// ============================================================
// [ALU] alu8.h - ALU de 8 bits con banderas Z y C
// ADD/SUB/AND/OR/CMP; Z = resultado cero, C = acarreo / A>=B.
// ============================================================

#ifndef STRIKER_ALU8_H
#define STRIKER_ALU8_H

#include <systemc.h>
#include "isa_risc.h"

// ---- [ALU] Modulo ALU8: version SystemC de la ALU, combinacional ----
SC_MODULE(ALU8) {
    sc_in<sc_uint<8>>  a;          ///< operando A
    sc_in<sc_uint<8>>  b;          ///< operando B
    sc_in<sc_uint<3>>  operacion;  ///< codigo de operacion
    sc_out<sc_uint<8>> resultado;  ///< resultado a 8 bits
    sc_out<bool>       cero;       ///< Z: resultado cero
    sc_out<bool>       acarreo;    ///< C: acarreo o A>=B

    SC_CTOR(ALU8) {
        SC_METHOD(calcular);
        sensitive << a << b << operacion;
    }

    /// [ALU] Calcula la salida a partir de los puertos.
    void calcular();

    /// [ALU] Misma evaluacion, sin senales SystemC.
    static isa8::ResultadoALU evaluar(unsigned a, unsigned b, unsigned op);
};

#endif // STRIKER_ALU8_H