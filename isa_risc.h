// ============================================================
// [ISA] isa_risc.h - ISA RISC load/store de 16 bits de STRIKER-8
// Opcode de 5 bits, formatos R/I/J, ALU, banderas y decodificacion.
// Todo lo que es "contrato" de la ISA esta en este archivo.
// ============================================================

#ifndef STRIKER_ISA_RISC_H
#define STRIKER_ISA_RISC_H

#include <cstdint>
#include <cstddef>

// ---- [ISA] ISA RISC load/store de 16 bits, opcode en [15:11] (5 bits) ----
namespace isa8 {

/// ~[ISA] Opcodes de 5 bits (0x00..0x13). (OP_MOV, OP_ADD, OP_JMP, OP_HALT)
enum CodigoOperacion {
    OP_NOP = 0x00, ///< NOP: no cambia nada
    OP_MOV = 0x01, ///< MOV: Rd = Rs1
    OP_ADD = 0x02, ///< ADD: Rd = Rs1 + Rs2, Z y C
    OP_SUB = 0x03, ///< SUB: Rd = Rs1 - Rs2, Z y C
    OP_AND = 0x04, ///< AND: Rd = Rs1 & Rs2, Z, C=0
    OP_OR  = 0x05, ///< OR: Rd = Rs1 | Rs2, Z, C=0
    OP_CMP = 0x06, ///< CMP: solo banderas de Rs1 - Rs2
    OP_LDI = 0x07, ///< LDI: Rd = imm8
    OP_LD  = 0x08, ///< LD: Rd = mem[dir8]
    OP_ST  = 0x09, ///< ST: mem[dir8] = Rd
    OP_IN  = 0x0A, ///< IN: Rd = puerto8
    OP_OUT = 0x0B, ///< OUT: puerto8 = Rd
    OP_JMP = 0x0C, ///< JMP: PC = dir8
    OP_JEQ = 0x0D, ///< JEQ: salta si Z=1
    OP_JNE = 0x0E, ///< JNE: salta si Z=0
    OP_JGE = 0x0F, ///< JGE: salta si C=1
    OP_JLT = 0x10, ///< JLT: salta si C=0
    OP_JGT = 0x11, ///< JGT: salta si C=1 y Z=0
    OP_JLE = 0x12, ///< JLE: salta si C=0 o Z=1
    OP_HALT = 0x13 ///< HALT: para la CPU
};

/// ~[ISA] 0x14 no existe; el control lo marca invalido.
static const unsigned OP_RESERVADO = 0x14;

/// ~[ALU] Codigos de ALU de 3 bits.
enum OperacionALU {
    ALU_ADD = 0, ///< suma: C = acarreo
    ALU_SUB = 1, ///< resta: C = A>=B
    ALU_AND = 2, ///< AND: C = 0
    ALU_OR  = 3, ///< OR: C = 0
    ALU_CMP = 4  ///< CMP: como SUB, solo banderas
};

/// [BANDERAS] Condiciones de salto (3 bits).
enum Condicion {
    COND_SIEMPRE = 0, ///< siempre (JMP)
    COND_EQ = 1,      ///< Z=1
    COND_NE = 2,      ///< Z=0
    COND_GE = 3,      ///< C=1
    COND_LT = 4,      ///< C=0
    COND_GT = 5,      ///< C=1 y Z=0
    COND_LE = 6       ///< C=0 o Z=1
};

// ---- [CONTROL] Decodificacion combinacional opcode -> senales ----
struct ControlSenales {
    unsigned operacion_alu;    ///< operacion de 3 bits para la ALU
    unsigned condicion;        ///< condicion de salto (enum Condicion)
    bool escribe_registro;     ///< escribe en el banco (WB)
    bool lee_memoria;          ///< LD: lectura en MEM
    bool escribe_memoria;      ///< ST: escritura en MEM
    bool es_entrada;           ///< IN: lee puerto en MEM
    bool es_salida;            ///< OUT: escribe puerto en MEM
    bool es_salto;             ///< salto: se resuelve en ID
    bool es_halt;              ///< HALT: para al llegar a WB
    bool es_mov;               ///< MOV: el dato sale de Rs1
    bool es_literal;           ///< LDI: el dato es imm8
    bool actualiza_banderas;   ///< ADD/SUB/AND/OR/CMP: escribe Z y C
    bool instruccion_invalida; ///< opcode fuera de la ISA
};

/// ~[CONTROL] Traduce el opcode a senales; si no lo conoce deja todo a 0 y marca error.
inline ControlSenales decodificar_control(unsigned op) {
    ControlSenales s;
    s.operacion_alu = ALU_ADD;
    s.condicion = COND_SIEMPRE;
    s.escribe_registro = false;
    s.lee_memoria = false;
    s.escribe_memoria = false;
    s.es_entrada = false;
    s.es_salida = false;
    s.es_salto = false;
    s.es_halt = false;
    s.es_mov = false;
    s.es_literal = false;
    s.actualiza_banderas = false;
    s.instruccion_invalida = false;

    switch (op) {
        case OP_NOP:
            break;

        case OP_MOV:
            s.escribe_registro = true;
            s.es_mov = true;
            break;

        case OP_ADD:
            s.escribe_registro = true;
            s.actualiza_banderas = true;
            s.operacion_alu = ALU_ADD;
            break;

        case OP_SUB:
            s.escribe_registro = true;
            s.actualiza_banderas = true;
            s.operacion_alu = ALU_SUB;
            break;

        case OP_AND:
            s.escribe_registro = true;
            s.actualiza_banderas = true;
            s.operacion_alu = ALU_AND;
            break;

        case OP_OR:
            s.escribe_registro = true;
            s.actualiza_banderas = true;
            s.operacion_alu = ALU_OR;
            break;

        case OP_CMP:
            s.actualiza_banderas = true;
            s.operacion_alu = ALU_CMP;
            break;

        case OP_LDI:
            s.escribe_registro = true;
            s.es_literal = true;
            break;

        case OP_LD:
            s.escribe_registro = true;
            s.lee_memoria = true;
            break;

        case OP_ST:
            s.escribe_memoria = true;
            break;

        case OP_IN:
            s.escribe_registro = true;
            s.es_entrada = true;
            break;

        case OP_OUT:
            s.es_salida = true;
            break;

        case OP_JMP:
            s.es_salto = true;
            s.condicion = COND_SIEMPRE;
            break;

        case OP_JEQ:
            s.es_salto = true;
            s.condicion = COND_EQ;
            break;

        case OP_JNE:
            s.es_salto = true;
            s.condicion = COND_NE;
            break;

        case OP_JGE:
            s.es_salto = true;
            s.condicion = COND_GE;
            break;

        case OP_JLT:
            s.es_salto = true;
            s.condicion = COND_LT;
            break;

        case OP_JGT:
            s.es_salto = true;
            s.condicion = COND_GT;
            break;

        case OP_JLE:
            s.es_salto = true;
            s.condicion = COND_LE;
            break;

        case OP_HALT:
            s.es_halt = true;
            break;

        default:
            s.instruccion_invalida = true;
            break;
    }
    return s;
}

// ---- [ALU] ADD/SUB/AND/OR/CMP en 8 bits; Z = cero, C = acarreo y A>=B ----
/// [ALU] Salida de la ALU: dato de 8 bits y las banderas Z y C.
struct ResultadoALU {
    unsigned resultado; ///< resultado a 8 bits
    bool cero;          ///< Z: resultado cero
    bool acarreo;       ///< C: acarreo o A>=B
};

/// ~[ALU] Hace la operacion y devuelve resultado, Z y C.
inline ResultadoALU evaluar_alu(unsigned a, unsigned b, unsigned op) {
    ResultadoALU r;
    r.resultado = 0;
    r.acarreo = false;

    switch (op) {
        case ALU_ADD: {
            const unsigned suma = a + b;
            r.resultado = suma & 0xFFu;
            r.acarreo = (suma > 0xFFu);
            break;
        }
        case ALU_SUB:
            r.resultado = (a - b) & 0xFFu;
            r.acarreo = (a >= b);
            break;
        case ALU_AND:
            r.resultado = a & b;
            r.acarreo = false;
            break;
        case ALU_OR:
            r.resultado = a | b;
            r.acarreo = false;
            break;
        case ALU_CMP:
            r.resultado = (a - b) & 0xFFu;
            r.acarreo = (a >= b);
            break;
        default:
            r.resultado = a;
            r.acarreo = false;
            break;
    }

    r.cero = (r.resultado == 0);
    return r;
}

// ---- [ISA] Instruccion de 16 bits; R: op|Rd|Rs1|Rs2|00, I: op|reg|imm8, J: op|000|dir8 ----

/// [ISA] Saca el opcode de 5 bits.
inline unsigned codigo(uint16_t instruccion) {
    return (instruccion >> 11) & 0x1Fu;
}
/// [ISA] Saca Rd (3 bits).
inline unsigned campo_d(uint16_t instruccion) {
    return (instruccion >> 8) & 0x07u;
}
/// [ISA] Saca Rs1 (formato R).
inline unsigned campo_s1(uint16_t instruccion) {
    return (instruccion >> 5) & 0x07u;
}
/// [ISA] Saca Rs2 (formato R).
inline unsigned campo_s2(uint16_t instruccion) {
    return (instruccion >> 2) & 0x07u;
}
/// [ISA] Saca el byte: imm8, dir8 o puerto.
inline unsigned inmediato(uint16_t instruccion) {
    return instruccion & 0xFFu;
}

// Codificadores para el programa y las pruebas.
/// [ISA] Arma una instruccion formato R.
inline uint16_t codificar_r(unsigned op, unsigned rd, unsigned rs1, unsigned rs2) {
    return static_cast<uint16_t>(((op & 0x1Fu) << 11) |
                                ((rd & 0x07u) << 8) |
                                ((rs1 & 0x07u) << 5) |
                                ((rs2 & 0x07u) << 2));
}

/// [ISA] Arma una instruccion formato I.
inline uint16_t codificar_i(unsigned op, unsigned r, unsigned imm) {
    return static_cast<uint16_t>(((op & 0x1Fu) << 11) |
                                ((r & 0x07u) << 8) |
                                (imm & 0xFFu));
}

/// [ISA] Arma una instruccion formato J.
inline uint16_t codificar_j(unsigned op, unsigned addr) {
    return static_cast<uint16_t>(((op & 0x1Fu) << 11) |
                                (addr & 0xFFu));
}

/// [ISA] True si el opcode es 0x00..0x13.
inline bool es_valida(unsigned op) {
    return op <= OP_HALT;
}

/// [ISA] True para MOV..CMP.
inline bool formato_r(unsigned op) {
    return op >= OP_MOV && op <= OP_CMP;
}

/// [ISA] True para LDI..OUT.
inline bool formato_i(unsigned op) {
    return op >= OP_LDI && op <= OP_OUT;
}

/// [ISA] True para JMP y saltos condicionales.
inline bool formato_j(unsigned op) {
    return op >= OP_JMP && op <= OP_JLE;
}

/// [ISA] Nombre del opcode (esta en cpu_striker.cpp).
const char* nombre_instruccion(unsigned op);

} // namespace isa8

#endif // STRIKER_ISA_RISC_H