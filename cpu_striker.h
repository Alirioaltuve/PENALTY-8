// ============================================================
// [STRIKER8] cpu_striker.h - el computador completo (CPU)
// Pipeline IF/ID/EX/MEM/WB con forwarding, stall load-use y flush.
// ============================================================

#ifndef STRIKER_CPU_STRIKER_H
#define STRIKER_CPU_STRIKER_H

#include <systemc.h>
#include <cstdint>
#include <cstddef>

#include "isa_risc.h"
#include "alu8.h"
#include "unidad_control.h"
#include "banco_registros.h"
#include "memorias.h"
#include "buzon_striker.h"

// ---- [STRIKER8] Top del computador: reloj, reset activo alto, entradas y resultados ----
// [PIPELINE] IF/ID/EX/MEM/WB, forwarding EX/MEM y MEM/WB, stall load-use, saltos en ID con flush.
SC_MODULE(Striker8) {

    // Entradas
    sc_in<bool>        clk;
    sc_in<bool>        reset;             ///< reset activo alto
    sc_in<bool>        lanzar;            ///< orden de lanzamiento
    sc_in<sc_uint<8>>  entrada_x;         ///< puerto 0x00
    sc_in<sc_uint<8>>  entrada_y;         ///< puerto 0x01
    sc_in<sc_uint<8>>  entrada_potencia;  ///< puerto 0x02
    sc_in<sc_uint<8>>  entrada_modo;      ///< puerto 0x03: manual/auto

    // Resultados
    sc_out<sc_uint<8>> resultado_x;        ///< X calculada
    sc_out<sc_uint<8>> resultado_y;        ///< Y calculada
    sc_out<sc_uint<8>> resultado_tiempo;   ///< instante del lanzamiento
    sc_out<sc_uint<8>> resultado_potencia; ///< potencia final
    sc_out<sc_uint<8>> resultado_id;       ///< id del disparo

    // ~Observabilidad de la CPU
    sc_out<sc_uint<8>>  pc_actual;         ///< PC de IF
    sc_out<sc_uint<16>> ir_actual;         ///< instruccion retirada (WB)
    sc_out<bool>        bandera_cero;      ///< Z
    sc_out<bool>        bandera_acarreo;   ///< C
    sc_out<bool>        ocupado;           ///< CPU ejecutando
    sc_out<bool>        detenido;          ///< parada por HALT o error
    sc_out<bool>        error_instruccion; ///< opcode invalido
    sc_out<bool>        error_comunicacion;///< error del buzon

    // Lado GOALKEEPER-8 (buzon)
    sc_out<bool>        req_valid;         ///< pulso de peticion
    sc_out<sc_uint<8>>  req_byte[5];       ///< bytes 0..4 de la peticion
    sc_in<bool>         resp_valid;        ///< llega un byte
    sc_in<sc_uint<3>>   resp_indice;       ///< indice 0..5
    sc_in<sc_uint<8>>   resp_dato;         ///< byte de respuesta
    sc_out<sc_uint<8>>  resp_byte[6];      ///< bytes 0..5 de la respuesta
    sc_out<bool>        solicitud_enviada; ///< busy del buzon
    sc_out<bool>        respuesta_lista;   ///< respuesta completa
    sc_out<sc_uint<16>> reaction_ticks;    ///< ciclos hasta la respuesta

    // Unidades
    ALU8*                 alu;              ///< ALU de 8 bits
    UnidadControl*        control;          ///< decodificador
    BancoRegistros*       banco;            ///< 8 registros
    MemoriaInstrucciones* memoria_programa; ///< 256x16
    MemoriaDatos*         memoria_datos;    ///< 256x8
    CommunicationMailbox* comunicacion;     ///< buzon con GOALKEEPER-8

    SC_CTOR(Striker8) {
        alu              = new ALU8("ALU");
        control          = new UnidadControl("UNIDAD_CONTROL");
        banco            = new BancoRegistros("BANCO_REGISTROS");
        memoria_programa = new MemoriaInstrucciones("MEMORIA_INSTRUCCIONES");
        memoria_datos    = new MemoriaDatos("MEMORIA_DATOS");
        comunicacion     = new CommunicationMailbox("COMMUNICATION_MAILBOX");

        // ALU: operandos y resultados
        alu->a(sig_alu_a);
        alu->b(sig_alu_b);
        alu->operacion(sig_operacion_alu);
        alu->resultado(sig_alu_resultado);
        alu->cero(sig_alu_cero);
        alu->acarreo(sig_alu_acarreo);

        // Control: opcode y senales
        control->codigo_operacion(sig_codigo_operacion);
        control->operacion_alu(sig_operacion_alu);
        control->condicion(sig_condicion);
        control->escribe_registro(sig_cu_escribe_reg);
        control->lee_memoria(sig_cu_lee_mem);
        control->escribe_memoria(sig_cu_escribe_mem);
        control->es_entrada(sig_cu_entrada);
        control->es_salida(sig_cu_salida);
        control->es_salto(sig_cu_salto);
        control->es_halt(sig_cu_halt);
        control->es_mov(sig_cu_mov);
        control->es_literal(sig_cu_literal);
        control->actualiza_banderas(sig_cu_banderas);
        control->instruccion_invalida(sig_cu_invalida);

        // Banco: reloj y escritura
        banco->clk(clk);
        banco->escritura(sig_banco_escritura);
        banco->direccion_escritura(sig_banco_direccion);
        banco->dato_escritura(sig_banco_dato);

        // Memoria de instrucciones: PC -> instruccion
        memoria_programa->direccion(sig_pc);
        memoria_programa->dato(sig_instruccion);

        // Memoria de datos: direccion, dato y ST
        memoria_datos->clk(clk);
        memoria_datos->direccion(sig_dir_datos);
        memoria_datos->dato_entrada(sig_dato_escritura_mem);
        memoria_datos->escritura(sig_escribe_mem);

        // Buzon: lado CPU
        comunicacion->clk(clk);
        comunicacion->reset(reset);
        comunicacion->escribe(sig_com_escribir);
        comunicacion->puerto(sig_com_puerto);
        comunicacion->dato_escritura(sig_com_dato);
        comunicacion->dato_lectura(sig_com_lectura);

        // [MAILBOX] Se conecta directo a los puertos del top para no perder ciclos.
        comunicacion->req_valid(req_valid);
        for (int i = 0; i < 5; ++i) comunicacion->req_byte[i](req_byte[i]);
        comunicacion->resp_valid(resp_valid);
        comunicacion->resp_indice(resp_indice);
        comunicacion->resp_dato(resp_dato);
        for (int i = 0; i < 6; ++i) comunicacion->resp_byte[i](resp_byte[i]);
        comunicacion->busy(solicitud_enviada);
        comunicacion->resp_ready(respuesta_lista);
        comunicacion->error(error_comunicacion);
        comunicacion->reaction_ticks(reaction_ticks);

        // Secuenciador: estado inicial
        estado = REPOSO;
        z = false;
        c = false;
        error_instr = false;
        error_com = false;
        ciclos = 0;
        pc_reg = 0;
        ir_reg = 0;
        parada_pendiente = false;
        inicializar_pipeline();

        SC_METHOD(procesar);
        sensitive << clk.pos();
        dont_initialize();

        cargar_programa_predeterminado();
    }

    /// [PIPELINE] Ciclo IF -> ID -> EX -> MEM -> WB.
    void procesar();

    /// [STRIKER8] Carga el programa y las constantes del lanzamiento.
    void cargar_programa_predeterminado();

    // Utilidades para pruebas e integracion
    unsigned long ciclos_ejecutados() const { return ciclos; }        ///< ciclos desde el lanzamiento
    bool esta_detenido() const { return estado == DETENIDO; }         ///< HALT alcanzado
    unsigned valor_registro(unsigned i) const { return banco->valor(i); } ///< lectura de Rn
    unsigned valor_dato(unsigned dir) const { return memoria_datos->contenido(dir); } ///< byte de memoria
    unsigned valor_pc() const { return pc_reg; }                      ///< PC actual
    unsigned valor_ir() const { return ir_reg; }                      ///< ultima instruccion

    // [PIPELINE] Consultas de solo lectura para trazas y breakpoints.
    bool if_id_valido() const { return if_id.valido; }
    uint16_t if_id_instruccion() const { return if_id.instruccion; }
    unsigned if_id_opcode() const { return isa8::codigo(if_id.instruccion); }

    bool id_ex_valido() const { return id_ex.valido; }
    uint16_t id_ex_instruccion() const { return id_ex.instruccion; }
    unsigned id_ex_opcode() const { return isa8::codigo(id_ex.instruccion); }

    bool ex_mem_valido() const { return ex_mem.valido; }
    uint16_t ex_mem_instruccion() const { return ex_mem.instruccion; }
    unsigned ex_mem_opcode() const { return isa8::codigo(ex_mem.instruccion); }

    bool mem_wb_valido() const { return mem_wb.valido; }
    uint16_t mem_wb_instruccion() const { return mem_wb.instruccion; }
    unsigned mem_wb_opcode() const { return isa8::codigo(mem_wb.instruccion); }

private:
    enum Estado { REPOSO, ACTIVO, DETENIDO };  ///< REPOSO: espera; ACTIVO: ejecuta; DETENIDO: HALT

    // ---- [PIPELINE] Cada registro lleva valido; valido=false es una burbuja ----

    /// [PIPELINE] Registro IF/ID: instruccion buscada y su PC.
    struct EtapaIF_ID {
        bool     valido;        ///< false: burbuja
        uint16_t instruccion;   ///< palabra de 16 bits
        unsigned pc;            ///< direccion de la instruccion

        EtapaIF_ID() : valido(false), instruccion(0), pc(0) {}
    };

    /// [PIPELINE] Registro ID/EX: control decodificado y operandos.
    struct EtapaID_EX {
        bool                  valido;       ///< false: burbuja
        uint16_t              instruccion;  ///< instruccion original
        unsigned              pc;           ///< PC de la instruccion
        isa8::ControlSenales  control;      ///< control ya decodificado
        unsigned              rd;           ///< registro destino
        unsigned              fuente1;      ///< numero de Rs1
        unsigned              fuente2;      ///< numero de Rs2
        bool                  usa_fuente1;  ///< Rs1 se usa
        bool                  usa_fuente2;  ///< Rs2 se usa
        unsigned              valor1;       ///< valor de Rs1
        unsigned              valor2;       ///< valor de Rs2
        unsigned              inmediato;    ///< imm8 / dir8 / puerto8

        EtapaID_EX()
            : valido(false), instruccion(0), pc(0), control(), rd(0),
              fuente1(0), fuente2(0), usa_fuente1(false), usa_fuente2(false),
              valor1(0), valor2(0), inmediato(0) {}
    };

    /// [PIPELINE] Registro EX/MEM: resultado de la ALU y control.
    struct EtapaEX_MEM {
        bool                  valido;       ///< false: burbuja
        uint16_t              instruccion;  ///< instruccion original
        unsigned              pc;           ///< PC de la instruccion
        isa8::ControlSenales  control;      ///< control copiado de ID/EX
        unsigned              rd;           ///< registro destino
        unsigned              resultado;    ///< resultado de la ALU
        unsigned              dato_guardar; ///< dato para ST/OUT
        unsigned              direccion;    ///< dir8 / puerto8

        EtapaEX_MEM()
            : valido(false), instruccion(0), pc(0), control(), rd(0),
              resultado(0), dato_guardar(0), direccion(0) {}
    };

    /// [PIPELINE] Registro MEM/WB: dato final y escritura.
    struct EtapaMEM_WB {
        bool     valido;          ///< false: burbuja
        uint16_t instruccion;     ///< instruccion original
        unsigned pc;              ///< PC de la instruccion
        bool     escribe_registro;///< WB escribe Rd
        unsigned rd;              ///< registro destino
        unsigned dato;            ///< dato a escribir
        bool     es_halt;         ///< es HALT
        bool     invalida;        ///< opcode invalido

        EtapaMEM_WB()
            : valido(false), instruccion(0), pc(0), escribe_registro(false),
              rd(0), dato(0), es_halt(false), invalida(false) {}
    };

    Estado        estado;    ///< REPOSO/ACTIVO/DETENIDO
    bool          z;                 ///< bandera cero
    bool          c;                 ///< bandera acarreo
    bool          error_instr;       ///< hubo opcode invalido
    bool          error_com;         ///< error del buzon
    unsigned long ciclos;            ///< ciclos desde el lanzamiento

    unsigned      pc_reg;            ///< PC de IF
    unsigned      ir_reg;            ///< instruccion retirada
    bool          parada_pendiente;  ///< HALT/invalida en camino

    EtapaIF_ID    if_id;   ///< IF -> ID
    EtapaID_EX    id_ex;   ///< ID -> EX
    EtapaEX_MEM   ex_mem;  ///< EX -> MEM
    EtapaMEM_WB   mem_wb;  ///< MEM -> WB

    // ---- [PIPELINE] Cables internos de un ciclo entre submodulos ----

    // [FETCH] PC e instruccion que viajan del IF a la memoria de programa.
    sc_signal<sc_uint<8>>  sig_pc;          ///< PC a la memoria de programa
    sc_signal<sc_uint<16>> sig_ir;          ///< instruccion retirada
    sc_signal<sc_uint<16>> sig_instruccion; ///< palabra leida

    sc_signal<sc_uint<5>> sig_codigo_operacion; ///< opcode al control
    sc_signal<sc_uint<3>> sig_operacion_alu;    ///< operacion de la ALU
    sc_signal<sc_uint<3>> sig_condicion;        ///< condicion de salto
    sc_signal<bool> sig_cu_escribe_reg, sig_cu_lee_mem, sig_cu_escribe_mem; ///< control: banco, LD, ST
    sc_signal<bool> sig_cu_entrada, sig_cu_salida, sig_cu_salto, sig_cu_halt; ///< control: IN, OUT, salto, HALT
    sc_signal<bool> sig_cu_mov, sig_cu_literal, sig_cu_banderas, sig_cu_invalida; ///< control: MOV, LDI, Z/C, error

    sc_signal<sc_uint<8>> sig_alu_a, sig_alu_b, sig_alu_resultado; ///< operandos y salida
    sc_signal<bool>       sig_alu_cero, sig_alu_acarreo;           ///< Z y C de la ALU

    sc_signal<bool>       sig_banco_escritura;  ///< escritura del banco
    sc_signal<sc_uint<3>> sig_banco_direccion;  ///< Rd a escribir
    sc_signal<sc_uint<8>> sig_banco_dato;       ///< dato para Rd

    sc_signal<sc_uint<8>> sig_dir_datos, sig_dato_escritura_mem; ///< direccion y dato de ST
    sc_signal<bool>       sig_escribe_mem;                       ///< escritura de memoria

    sc_signal<bool>       sig_com_escribir;                      ///< escritura al buzon
    sc_signal<sc_uint<8>> sig_com_puerto, sig_com_dato, sig_com_lectura; ///< puerto, dato y lectura

    // ---- [STRIKER8] Ayudantes del secuenciador ----
    void reiniciar();              ///< reset: estado y pipeline
    void inicializar_pipeline();   ///< vacia los registros (burbujas)
    void copiar_resultados();      ///< publica resultados y trazas
    unsigned leer_puerto(unsigned puerto) const; ///< IN: 0x00..0x03 y buzon
};

#endif // STRIKER_CPU_STRIKER_H