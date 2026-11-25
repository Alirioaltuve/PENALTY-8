// ============================================================
// [CONTROL] unidad_control.cpp - opcode -> senales de control
// ============================================================

#include "unidad_control.h"

// ---- [CONTROL] Decodificacion combinacional del opcode ----
// [CONTROL] opcode -> senales de control, saltos y HALT.
void UnidadControl::decodificar() {
    const isa8::ControlSenales s =
        isa8::decodificar_control(codigo_operacion.read().to_uint());

    operacion_alu.write(s.operacion_alu);
    condicion.write(s.condicion);
    escribe_registro.write(s.escribe_registro);
    lee_memoria.write(s.lee_memoria);
    escribe_memoria.write(s.escribe_memoria);
    es_entrada.write(s.es_entrada);
    es_salida.write(s.es_salida);
    es_salto.write(s.es_salto);
    es_halt.write(s.es_halt);
    es_mov.write(s.es_mov);
    es_literal.write(s.es_literal);
    actualiza_banderas.write(s.actualiza_banderas);
    instruccion_invalida.write(s.instruccion_invalida);
}