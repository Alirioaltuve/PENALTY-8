// ============================================================
// [ALU] alu8.cpp - calculo de 8 bits y banderas Z/C
// ============================================================

#include "alu8.h"

// ---- [ALU] ADD/SUB/AND/OR/CMP en 8 bits ----
// ~[ALU] Z = resultado cero; C = acarreo en suma y A>=B en resta/CMP.
isa8::ResultadoALU ALU8::evaluar(unsigned a, unsigned b, unsigned op) {
    return isa8::evaluar_alu(a, b, op);
}

void ALU8::calcular() {
    const isa8::ResultadoALU r = evaluar(a.read().to_uint(),
                                        b.read().to_uint(),
                                        operacion.read().to_uint());
    resultado.write(r.resultado);
    cero.write(r.cero);
    acarreo.write(r.acarreo);
} 