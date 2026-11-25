// ============================================================
// [CONTROL] unidad_control.h - decodificador opcode -> senales
// Combinacional: mira el opcode y activa escrituras, saltos y HALT.
// ============================================================

#ifndef STRIKER_UNIDAD_CONTROL_H
#define STRIKER_UNIDAD_CONTROL_H

#include <systemc.h>
#include "isa_risc.h"

// ---- [CONTROL] Modulo decodificador: opcode de 5 bits a senales ----
SC_MODULE(UnidadControl) {
    sc_in<sc_uint<5>>  codigo_operacion;      ///< opcode de la instruccion
    sc_out<sc_uint<3>> operacion_alu;         ///< operacion para la ALU
    sc_out<sc_uint<3>> condicion;             ///< condicion de salto

    sc_out<bool> escribe_registro;      ///< escribe en WB
    sc_out<bool> lee_memoria;           ///< LD
    sc_out<bool> escribe_memoria;       ///< ST
    sc_out<bool> es_entrada;            ///< IN
    sc_out<bool> es_salida;             ///< OUT
    sc_out<bool> es_salto;              ///< salto
    sc_out<bool> es_halt;               ///< HALT
    sc_out<bool> es_mov;                ///< MOV
    sc_out<bool> es_literal;            ///< LDI
    sc_out<bool> actualiza_banderas;    ///< escribe Z y C
    sc_out<bool> instruccion_invalida;  ///< opcode no valido

    SC_CTOR(UnidadControl) {
        SC_METHOD(decodificar);
        sensitive << codigo_operacion;
    }

    /// [CONTROL] Decodifica (usa isa8::decodificar_control).
    void decodificar();
};

#endif // STRIKER_UNIDAD_CONTROL_H