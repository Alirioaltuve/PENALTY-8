// ============================================================
// [PRUEBAS] Banco de pruebas de STRIKER-8: el DUT y copias de modulos.
// [PRUEBAS] 15 grupos; uso: make run o ./pruebas_striker prog.asm [opciones].
// ============================================================

#include <systemc.h>
#include <iostream>
#include <iomanip>
#include <string>
#include <vector>
#include <cstdlib>

#include "cpu_striker.h"
#include "programa_lanzamiento.h"
#include "ensamblador_asm.h"
#include "portero_simulado.h"

// ---- [PRUEBAS] Contadores de la bateria y funciones verificar() ----
static int total_comprobaciones = 0;
static int total_fallos = 0;

static void verificar(const std::string& nombre, long esperado, long obtenido) {
    ++total_comprobaciones;
    if (esperado == obtenido) {
        std::cout << "  [OK]    " << std::left << std::setw(46) << nombre
                << " = " << obtenido << std::endl;
    } else {
        ++total_fallos;
        std::cout << "  [FALLO] " << std::left << std::setw(46) << nombre
                << " esperado " << esperado << ", obtenido " << obtenido
                << std::endl;
    }
}

static void verificar_bool(const std::string& nombre, bool esperado, bool obtenido) {
    verificar(nombre, esperado ? 1 : 0, obtenido ? 1 : 0);
}

static void verificar_texto(const std::string& nombre,
                            const std::string& esperado,
                            const std::string& obtenido) {
    ++total_comprobaciones;
    if (esperado == obtenido) {
        std::cout << "  [OK]    " << std::left << std::setw(46) << nombre
                  << " = " << obtenido << std::endl;
    } else {
        ++total_fallos;
        std::cout << "  [FALLO] " << std::left << std::setw(46) << nombre
                << " esperado " << esperado << ", obtenido " << obtenido
                << std::endl;
    }
}

// ---- [PRUEBAS] Programas cortos reutilizables por los grupos 12 y 15 ----
static std::vector<uint16_t> prog_operacion(unsigned op, unsigned a, unsigned b, unsigned rd) {
    return {
        isa8::codificar_i(isa8::OP_LDI, 0, a),
        isa8::codificar_i(isa8::OP_LDI, 1, b),
        isa8::codificar_r(op, rd, 0, 1),
        isa8::codificar_j(isa8::OP_HALT, 0)
    };
}

static std::vector<uint16_t> prog_salto(unsigned cond, unsigned a, unsigned b,
                                        unsigned rd, unsigned valor_no) {
    return {
        isa8::codificar_i(isa8::OP_LDI, 0, a),
        isa8::codificar_i(isa8::OP_LDI, 1, b),
        isa8::codificar_r(isa8::OP_CMP, 0, 0, 1),
        isa8::codificar_j(cond, 6),
        isa8::codificar_i(isa8::OP_LDI, rd, valor_no),
        isa8::codificar_j(isa8::OP_HALT, 0),
        isa8::codificar_i(isa8::OP_LDI, rd, 1),
        isa8::codificar_j(isa8::OP_HALT, 0)
    };
}

// ---- [PRUEBAS] BancoPruebas: DUT, portero simulado y copias sueltas ----
SC_MODULE(BancoPruebas) {
    sc_clock* reloj;
    Striker8* dut;
    sc_signal<bool>       reset, lanzar;
    sc_signal<sc_uint<8>> in_x, in_y, in_p, in_modo;
    sc_signal<sc_uint<8>> res_x, res_y, res_t, res_p, res_id;
    sc_signal<sc_uint<8>> dbg_pc;
    sc_signal<sc_uint<16>> dbg_ir;
    sc_signal<bool>       dbg_z, dbg_c, ocupado, detenido, err_instr, err_com;
    // [MAILBOX] Buzon del DUT: peticion, respuesta y reaction_ticks.
    sc_signal<bool>        s_req_valid;
    sc_signal<sc_uint<8>>  s_req_byte[5];
    sc_signal<bool>        s_resp_valid;
    sc_signal<sc_uint<3>>  s_resp_indice;
    sc_signal<sc_uint<8>>  s_resp_dato;
    sc_signal<sc_uint<8>>  s_resp_byte[6];
    sc_signal<bool>        s_solicitud_enviada, s_respuesta_lista;
    sc_signal<sc_uint<16>> s_ticks;
    RespondedorPortero* portero;
    // [ALU] ALU8 suelta para el grupo 2.
    ALU8* alu;
    sc_signal<sc_uint<8>> alu_a, alu_b, alu_r;
    sc_signal<sc_uint<3>> alu_op;
    sc_signal<bool>       alu_z, alu_c;
    // [REGISTROS] BancoRegistros suelto para el grupo 3.
    BancoRegistros* banco;
    sc_signal<bool>       banco_we;
    sc_signal<sc_uint<3>> banco_dir;
    sc_signal<sc_uint<8>> banco_dato;
    // [MEMORIA] Memorias sueltas para el grupo 4.
    MemoriaInstrucciones* mem_i;
    sc_signal<sc_uint<8>>  mem_i_dir;
    sc_signal<sc_uint<16>> mem_i_dato;
    MemoriaDatos* mem_d;
    sc_signal<sc_uint<8>> mem_d_dir, mem_d_in;
    sc_signal<bool>       mem_d_we;
    // [MAILBOX] CommunicationMailbox aislado para el grupo 11.
    CommunicationMailbox* com;
    sc_signal<bool>        com_reset, com_escribe;
    sc_signal<sc_uint<8>>  com_puerto, com_dato, com_lectura;
    sc_signal<bool>        com_req_valid;
    sc_signal<sc_uint<8>>  com_req_byte[5];
    sc_signal<bool>        com_resp_valid;
    sc_signal<sc_uint<3>>  com_resp_indice;
    sc_signal<sc_uint<8>>  com_resp_dato;
    sc_signal<sc_uint<8>>  com_resp_byte[6];
    sc_signal<bool>        com_busy, com_resp_ready, com_error;
    sc_signal<sc_uint<16>> com_ticks;
    int peticiones_vistas;
    // ============================================================
    // [PRUEBAS] Constructor: instancia, conecta y deja los estimulos en cero.
    // ============================================================
    SC_CTOR(BancoPruebas) {
        reloj = new sc_clock("reloj", 10, SC_NS);
        // [PRUEBAS] DUT y senales de observacion.
        dut = new Striker8("STRIKER8");
        dut->clk(*reloj); dut->reset(reset); dut->lanzar(lanzar);
        dut->entrada_x(in_x); dut->entrada_y(in_y);
        dut->entrada_potencia(in_p); dut->entrada_modo(in_modo);
        dut->resultado_x(res_x); dut->resultado_y(res_y);
        dut->resultado_tiempo(res_t); dut->resultado_potencia(res_p); dut->resultado_id(res_id);
        dut->pc_actual(dbg_pc); dut->ir_actual(dbg_ir);
        dut->bandera_cero(dbg_z); dut->bandera_acarreo(dbg_c);
        dut->ocupado(ocupado); dut->detenido(detenido);
        dut->error_instruccion(err_instr); dut->error_comunicacion(err_com);
        dut->req_valid(s_req_valid);
        for (int i = 0; i < 5; ++i) dut->req_byte[i](s_req_byte[i]);
        dut->resp_valid(s_resp_valid); dut->resp_indice(s_resp_indice); dut->resp_dato(s_resp_dato);
        for (int i = 0; i < 6; ++i) dut->resp_byte[i](s_resp_byte[i]);
        dut->solicitud_enviada(s_solicitud_enviada);
        dut->respuesta_lista(s_respuesta_lista);
        dut->reaction_ticks(s_ticks);
        // [MAILBOX] El portero comparte req/resp con el buzon del DUT.
        portero = new RespondedorPortero("PORTERO");
        portero->clk(*reloj); portero->reset(reset);
        portero->req_valid(s_req_valid); portero->resp_valid(s_resp_valid);
        portero->resp_indice(s_resp_indice); portero->resp_dato(s_resp_dato);
        // [ALU] ALU suelta.
        alu = new ALU8("ALU_PRUEBA");
        alu->a(alu_a); alu->b(alu_b); alu->operacion(alu_op);
        alu->resultado(alu_r); alu->cero(alu_z); alu->acarreo(alu_c);
        // [REGISTROS] Banco suelto.
        banco = new BancoRegistros("BANCO_PRUEBA");
        banco->clk(*reloj); banco->escritura(banco_we);
        banco->direccion_escritura(banco_dir); banco->dato_escritura(banco_dato);
        // [MEMORIA] Memorias de instrucciones y de datos sueltas.
        mem_i = new MemoriaInstrucciones("MEM_INSTRUCCIONES_PRUEBA");
        mem_i->direccion(mem_i_dir); mem_i->dato(mem_i_dato);
        mem_d = new MemoriaDatos("MEM_DATOS_PRUEBA");
        mem_d->clk(*reloj); mem_d->direccion(mem_d_dir);
        mem_d->dato_entrada(mem_d_in); mem_d->escritura(mem_d_we);
        // [MAILBOX] Buzon aislado.
        com = new CommunicationMailbox("MAILBOX_PRUEBA");
        com->clk(*reloj); com->reset(com_reset); com->escribe(com_escribe);
        com->puerto(com_puerto); com->dato_escritura(com_dato); com->dato_lectura(com_lectura);
        com->req_valid(com_req_valid);
        for (int i = 0; i < 5; ++i) com->req_byte[i](com_req_byte[i]);
        com->resp_valid(com_resp_valid); com->resp_indice(com_resp_indice); com->resp_dato(com_resp_dato);
        for (int i = 0; i < 6; ++i) com->resp_byte[i](com_resp_byte[i]);
        com->busy(com_busy); com->resp_ready(com_resp_ready);
        com->error(com_error); com->reaction_ticks(com_ticks);
        // [PRUEBAS] Estimulos iniciales: reset activo y entradas a cero.
        reset.write(true); lanzar.write(false);
        in_x.write(0); in_y.write(0); in_p.write(0); in_modo.write(0);
        banco_we.write(false); banco_dir.write(0); banco_dato.write(0); mem_i_dir.write(0);
        mem_d_we.write(false); mem_d_dir.write(0); mem_d_in.write(0);
        com_reset.write(false); com_escribe.write(false);
        com_puerto.write(0); com_dato.write(0);
        com_resp_valid.write(false); com_resp_indice.write(0); com_resp_dato.write(0);
        alu_op.write(0); alu_a.write(0); alu_b.write(0);
        peticiones_vistas = 0;
        // [MAILBOX] Cuenta pulsos de req_valid: uno por lanzamiento.
        SC_METHOD(contar_peticion);
        sensitive << s_req_valid.posedge_event();
        dont_initialize();
    }
    // ---- [PRUEBAS] Utilidades de estimulo y de espera ----
    void avanzar(int ciclos = 1) {
        for (int i = 0; i < ciclos; ++i) sc_start(10, SC_NS);
    }
    void contar_peticion() { ++peticiones_vistas; }
    void preparar_lanzamiento(unsigned x, unsigned y, unsigned p, unsigned modo) {
        lanzar.write(false); reset.write(true);
        in_x.write(x); in_y.write(y); in_p.write(p); in_modo.write(modo);
        peticiones_vistas = 0;
        avanzar(2);
        reset.write(false);
        avanzar(1);
    }
    bool ejecutar_hasta_halt(int maximo = 6000) {
        for (int i = 0; i < maximo; ++i) {
            avanzar(1);
            if (detenido.read()) return true;
        }
        return false;
    }
    void ejecutar_lanzamiento(unsigned x, unsigned y, unsigned p, unsigned modo) {
        preparar_lanzamiento(x, y, p, modo);
        lanzar.write(true); avanzar(1); lanzar.write(false);
        if (!ejecutar_hasta_halt()) {
            std::cout << "  [FALLO] el programa no alcanzo HALT" << std::endl;
            ++total_comprobaciones;
            ++total_fallos;
        }
    }
    void ejecutar_programa(const uint16_t* prog, size_t n) {
        dut->memoria_programa->cargar(prog, n);
        preparar_lanzamiento(0, 0, 0, 0);
        lanzar.write(true); avanzar(1); lanzar.write(false);
        if (!ejecutar_hasta_halt(2000)) {
            std::cout << "  [FALLO] el programa de prueba no alcanzo HALT"
                        << std::endl;
            ++total_comprobaciones;
            ++total_fallos;
        }
    }
    void ejecutar_asm(const std::string& ruta, unsigned int max_ciclos = 100000,
                        unsigned int mem_volcado = 32) {
        asm_striker::ResultadoEnsamblado ens = asm_striker::ensamblar_archivo(ruta);
        if (!ens.ok) {
            std::cerr << "Error de ensamblado: " << ens.error << "\n";
            ++total_comprobaciones;
            ++total_fallos;
            return;
        }
        std::cout << "Programa: " << asm_striker::nombre_base(ruta) << "\n";
        std::cout << "Instrucciones: " << ens.palabras.size() << "\n";
        std::cout << "Palabras de 16 bits:\n";
        for (size_t i = 0; i < ens.palabras.size(); ++i) {
            std::cout << "  [" << std::setw(3) << i << "] 0x" << std::hex
                        << std::uppercase << std::setw(4) << std::setfill('0')
                        << ens.palabras[i] << std::dec << std::setfill(' ') << "\n";
        }
        portero->habilitar(false);
        dut->memoria_programa->cargar(ens.palabras.data(), ens.palabras.size());
        preparar_lanzamiento(0, 0, 0, 0);
        lanzar.write(true); avanzar(1); lanzar.write(false);
        const bool fin_halt = ejecutar_hasta_halt(static_cast<int>(max_ciclos));
        std::cout << "\nCiclos ejecutados: " << dut->ciclos_ejecutados() << "\n";
        std::cout << "Estado final: " << (fin_halt ? "HALT" : "LIMITE DE CICLOS") << "\n";
        std::cout << "PC final: " << dut->valor_pc() << "  IR final: 0x"
                    << std::hex << std::uppercase << std::setw(4) << std::setfill('0')
                    << dut->valor_ir() << std::dec << std::setfill(' ') << "\n";
        std::cout << "Banderas: Z = " << (dbg_z.read() ? 1 : 0) << "  C = " << (dbg_c.read() ? 1 : 0) << "\n";
        std::cout << "\nRegistros:\n";
        for (int i = 0; i < 8; ++i) {
            std::cout << "  R" << i << " = " << std::dec << dut->valor_registro(static_cast<unsigned>(i)) << "\n";
        }
        std::cout << "\nMemoria de datos (primeras " << mem_volcado << " posiciones):\n";
        for (unsigned int i = 0; i < mem_volcado && i < 256; ++i) {
            unsigned int v = dut->valor_dato(i);
            if (v != 0) std::cout << "  [" << std::hex << std::setw(2) << std::setfill('0')
                                << i << "] = " << std::dec << v << "\n";
        }
        std::cout << "  (el resto es 0)\n";
        dut->cargar_programa_predeterminado();
        portero->habilitar(true);
    }
    // ---- [MAILBOX] Utilidades del buzon aislado (grupo 11) ----
    void com_resetear() {
        com_reset.write(true); avanzar(1);
        com_reset.write(false); avanzar(1);
    }
    void com_escribir(unsigned puerto, unsigned dato) {
        com_puerto.write(puerto & 0xFFu);
        com_dato.write(dato & 0xFFu);
        com_escribe.write(true); avanzar(1);
        com_escribe.write(false); avanzar(1);
    }
    void com_responder(unsigned indice, unsigned dato) {
        com_resp_indice.write(indice & 0x7u);
        com_resp_dato.write(dato & 0xFFu);
        com_resp_valid.write(true); avanzar(1);
        com_resp_valid.write(false); avanzar(1);
    }
    void com_peticion_completa(const uint8_t pet[5]) {
        for (unsigned i = 0; i < 5; ++i) com_escribir(0x19u + i, pet[i]);
    }
    // [MAILBOX] Peticion nueva: reset, 5 bytes y pulso REQ.
    void com_nueva_peticion(const uint8_t pet[5]) {
        com_resetear();
        com_peticion_completa(pet);
        com_escribir(0x10, 1);
    }
    // ---- [ISA] Grupo 1: opcodes, formatos R/I/J y reservados ----
    void probar_isa() {
        std::cout << "\n== 1. Codificacion de la ISA de 16 bits ==" << std::endl;
        verificar("palabras del programa", 99, static_cast<long>(TAMANO_PROGRAMA_STRIKER));
        verificar("primera palabra = IN R0,0x00", 0x5000, programa_striker[0]);
        verificar("ultima palabra = HALT", 0x9800, programa_striker[TAMANO_PROGRAMA_STRIKER - 1]);
        verificar("opcode de la primera palabra", isa8::OP_IN, isa8::codigo(programa_striker[0]));
        verificar("Rd de IN R0", 0, isa8::campo_d(programa_striker[0]));
        verificar("puerto de IN R0", 0, isa8::inmediato(programa_striker[0]));
        // [ISA] Ida y vuelta de campos en los tres formatos.
        verificar("codificar_r(ADD,4,4,1)", 0x1484, isa8::codificar_r(isa8::OP_ADD, 4, 4, 1));
        verificar("codificar_i(LD,7,0xE0)", 0x47E0, isa8::codificar_i(isa8::OP_LD, 7, 0xE0));
        verificar("codificar_j(JMP,36)", 0x6024, isa8::codificar_j(isa8::OP_JMP, 36));
        const uint16_t mov42 = isa8::codificar_r(isa8::OP_MOV, 4, 2, 0);
        verificar("decodificar Rd de MOV R4,R2", 4, isa8::campo_d(mov42));
        verificar("decodificar Rs1 de MOV R4,R2", 2, isa8::campo_s1(mov42));
        // [ISA] Instrucciones concretas del programa entregable.
        struct PalabraCaso { const char* nombre; unsigned indice; long valor; };
        const PalabraCaso palabras[5] = {
            {"programa[22] = MOV R4,R2", 22, 0x0C40},
            {"programa[50] = ST R0,0x10", 50, 0x4810},
            {"programa[67] = OUT R2,0x10 (REQ)", 67, 0x5A10},
            {"programa[70] = IN R2,0x11 (ACK)", 70, 0x5211},
            {"programa[97] = OUT R2,0x11 (ACK)", 97, 0x5A11}
        };
        for (int i = 0; i < 5; ++i) {
            verificar(palabras[i].nombre, palabras[i].valor, programa_striker[palabras[i].indice]);
        }
        // [ISA] Cada opcode tiene un solo formato R, I o J.
        struct FormatoCaso { const char* nombre; unsigned op; int tipo; };
        const FormatoCaso formatos[6] = {
            {"ADD es formato R", isa8::OP_ADD, 0},
            {"CMP es formato R", isa8::OP_CMP, 0},
            {"LDI es formato I", isa8::OP_LDI, 1},
            {"OUT es formato I", isa8::OP_OUT, 1},
            {"JMP es formato J", isa8::OP_JMP, 2},
            {"JLE es formato J", isa8::OP_JLE, 2}
        };
        for (int i = 0; i < 6; ++i) {
            const FormatoCaso& f = formatos[i];
            const bool ok = (f.tipo == 0) ? isa8::formato_r(f.op)
                        : (f.tipo == 1) ? isa8::formato_i(f.op)
                                        : isa8::formato_j(f.op);
            verificar_bool(f.nombre, true, ok);
        }
        verificar_bool("NOP no es formato R/I/J", false,
                        isa8::formato_r(isa8::OP_NOP) ||
                        isa8::formato_i(isa8::OP_NOP) ||
                        isa8::formato_j(isa8::OP_NOP));
        // [ISA] 0x00..0x13 validos; 0x14..0x1F reservados.
        int validos = 0;
        for (unsigned op = 0x00; op <= 0x13; ++op) {
            if (isa8::es_valida(op)) ++validos;
        }
        verificar("opcodes validos 0x00..0x13", 20, validos);
        int invalidos = 0;
        for (unsigned op = 0x14; op <= 0x1F; ++op) {
            if (!isa8::es_valida(op)) ++invalidos;
        }
        verificar("opcodes invalidos 0x14..0x1F", 12, invalidos);
        verificar_bool("0x14 no es valido", false,
                        isa8::es_valida(isa8::OP_RESERVADO));
        // [ISA] Nombre canonico de cada opcode.
        verificar_texto("mnemonico ADD", "ADD", isa8::nombre_instruccion(isa8::OP_ADD));
        verificar_texto("mnemonico LDI", "LDI", isa8::nombre_instruccion(isa8::OP_LDI));
        verificar_texto("mnemonico JLT", "JLT", isa8::nombre_instruccion(isa8::OP_JLT));
        verificar_texto("mnemonico HALT", "HALT", isa8::nombre_instruccion(isa8::OP_HALT));
        verificar_texto("mnemonico reservado", "RESERVADA", isa8::nombre_instruccion(isa8::OP_RESERVADO));
    }
    // ---- [ALU] Grupo 2: ALU de 8 bits y banderas Z/C ----
    void probar_alu() {
        std::cout << "\n== 2. ALU de 3 bits y banderas Z/C ==" << std::endl;
        unsigned r = 0;
        bool z = false, c = false;
        auto evaluar = [&](unsigned va, unsigned vb, unsigned op) {
            alu_a.write(va); alu_b.write(vb); alu_op.write(op);
            sc_start(1, SC_NS);
            r = alu_r.read().to_uint(); z = alu_z.read(); c = alu_c.read();
        };
        struct CasoALU {
            const char* nombre; unsigned a, b, op; long r;
            const char* nombre_z; const char* nombre_c; bool z, c;
            bool ver_r, ver_z, ver_c;
        };
        const CasoALU casos[] = {
            {"ADD 20+8", 20, 8, isa8::ALU_ADD, 28, "ADD 20+8 Z", "ADD 20+8 C", false, false, true, true, true},
            {"ADD 0+0", 0, 0, isa8::ALU_ADD, 0, "ADD 0+0 Z", "ADD 0+0 C", true, false, true, true, true},
            {"ADD 255+1 (8 bits)", 255, 1, isa8::ALU_ADD, 0, "ADD 255+1 Z", "ADD 255+1 C", true, true, true, true, true},
            {"ADD 200+100 (8 bits)", 200, 100, isa8::ALU_ADD, 44, "ADD 200+100 Z", "ADD 200+100 C", false, true, true, true, true},
            {"SUB 20-8", 20, 8, isa8::ALU_SUB, 12, "SUB 20-8 Z", "SUB 20-8 C (A>=B)", false, true, true, true, true},
            {"SUB 8-20 (8 bits)", 8, 20, isa8::ALU_SUB, 244, "SUB 8-20 Z", "SUB 8-20 C (A<B)", false, false, true, true, true},
            {"SUB 255-255", 255, 255, isa8::ALU_SUB, 0, "SUB 255-255 Z", "SUB 255-255 C (A>=B)", true, true, true, true, true},
            {"SUB 0-1 (8 bits)", 0, 1, isa8::ALU_SUB, 255, "SUB 0-1 Z", "SUB 0-1 C (A<B)", false, false, true, false, true},
            {"AND 0xF0 & 0x0F", 0xF0, 0x0F, isa8::ALU_AND, 0x00, "AND Z", "AND C", true, false, true, true, true},
            {"OR 0xF0 | 0x0F", 0xF0, 0x0F, isa8::ALU_OR, 0xFF, "OR Z", "OR C", false, false, true, true, true},
            {"CMP 20,8", 20, 8, isa8::ALU_CMP, 12, "CMP 20,8 Z", "CMP 20,8 C (A>=B)", false, true, false, true, true},
            {"CMP 8,20", 8, 20, isa8::ALU_CMP, 244, "CMP 8,20 Z", "CMP 8,20 C (A<B)", false, false, false, true, true},
            {"CMP 8,8", 8, 8, isa8::ALU_CMP, 0, "CMP 8,8 Z", "CMP 8,8 C (A>=B)", true, true, false, true, true},
            {"ALU op 5 devuelve A", 0x5A, 0x00, 5, 0x5A, "ALU op 5 Z", "ALU op 5 C", false, false, true, false, true}
        };
        for (size_t i = 0; i < sizeof(casos) / sizeof(casos[0]); ++i) {
            const CasoALU& caso = casos[i];
            evaluar(caso.a, caso.b, caso.op);
            if (caso.ver_r) verificar(caso.nombre, caso.r, r);
            if (caso.ver_z) verificar_bool(caso.nombre_z, caso.z, z);
            if (caso.ver_c) verificar_bool(caso.nombre_c, caso.c, c);
        }
    }
    // ---- [REGISTROS] Grupo 3: 8 registros, reset, WE e indice ----
    void probar_banco() {
        std::cout << "\n== 3. Banco de 8 registros ==" << std::endl;
        banco->reiniciar();
        verificar("R0 tras reiniciar", 0, banco->valor(0));
        verificar("R7 tras reiniciar", 0, banco->valor(7));
        banco_dir.write(5); banco_dato.write(0xA5); banco_we.write(true);
        avanzar(1); banco_we.write(false);
        verificar("escritura de R5", 0xA5, banco->valor(5));
        verificar("R4 no se altera", 0, banco->valor(4));
        banco_dir.write(7); banco_dato.write(0x5A); banco_we.write(true);
        avanzar(1); banco_we.write(false);
        verificar("escritura de R7", 0x5A, banco->valor(7));
        verificar("R5 conserva su valor", 0xA5, banco->valor(5));
        banco_dir.write(6); banco_dato.write(0xFF); banco_we.write(false);
        avanzar(1);
        verificar("sin WE no se escribe R6", 0, banco->valor(6));
        for (unsigned i = 0; i < 8; ++i) banco->fijar(i, i + 1);
        banco->reiniciar();
        unsigned suma = 0;
        for (unsigned i = 0; i < 8; ++i) suma += banco->valor(i);
        verificar("reinicio de los 8 registros", 0, suma);
        // [REGISTROS] El indice se enmascara a 3 bits: 0x0B es R3.
        banco->fijar(0x0B, 0x33);
        verificar("indice 0x0B accede a R3", 0x33, banco->valor(3));
    }
    // ---- [MEMORIA] Grupo 4: memorias de 256 palabras y 256 bytes ----
    void probar_memorias() {
        std::cout << "\n== 4. Memorias ==" << std::endl;
        // [MEMORIA] Memoria de instrucciones: 256 palabras de 16 bits.
        mem_i->limpiar();
        verificar_bool("carga del programa completo", true, mem_i->cargar(programa_striker, TAMANO_PROGRAMA_STRIKER));
        verificar("mem. instrucciones [0]", 0x5000, mem_i->contenido(0));
        verificar("mem. instrucciones [98]", 0x9800, mem_i->contenido(98));
        mem_i_dir.write(0); sc_start(1, SC_NS);
        verificar("lectura combinacional [0]", 0x5000, mem_i_dato.read().to_uint());
        mem_i_dir.write(98); sc_start(1, SC_NS);
        verificar("lectura combinacional [98]", 0x9800, mem_i_dato.read().to_uint());
        // [MEMORIA] Programa de mas de 256 palabras: se rechaza.
        uint16_t grande[300];
        for (unsigned i = 0; i < 300; ++i) grande[i] = static_cast<uint16_t>(0x1000u + i);
        verificar_bool("programa > 256 se trunca", false, mem_i->cargar(grande, 300));
        verificar("carga truncada [0]", 0x1000, mem_i->contenido(0));
        verificar("carga truncada [255]", 0x1000 + 255, mem_i->contenido(255));
        verificar_bool("cargar puntero nulo", false, mem_i->cargar(nullptr, 8));
        uint16_t exacto[256];
        for (unsigned i = 0; i < 256; ++i) exacto[i] = static_cast<uint16_t>(i);
        verificar_bool("programa de 256 palabras cabe", true, mem_i->cargar(exacto, 256));
        // [MEMORIA] Un programa corto no deja residuos del anterior.
        const uint16_t corto[2] = {isa8::codificar_i(isa8::OP_LDI, 0, 0x2A),
                                    isa8::codificar_j(isa8::OP_HALT, 0)};
        verificar_bool("programa corto sobre uno largo", true, mem_i->cargar(corto, 2));
        verificar("palabra copiada [0]", static_cast<long>(isa8::codificar_i(isa8::OP_LDI, 0, 0x2A)), mem_i->contenido(0));
        verificar("sin residuos en [2]", 0, mem_i->contenido(2));
        verificar("sin residuos en [255]", 0, mem_i->contenido(255));
        mem_i->limpiar();
        verificar("limpieza de la memoria de instrucciones", 0, mem_i->contenido(0xFF));
        // [MEMORIA] Memoria de datos: 256 bytes.
        mem_d->limpiar();
        mem_d_dir.write(0x40); mem_d_in.write(0x7E); mem_d_we.write(true);
        avanzar(1); mem_d_we.write(false);
        verificar("mem. datos [0x40]", 0x7E, mem_d->contenido(0x40));
        verificar("mem. datos [0x41] intacta", 0, mem_d->contenido(0x41));
        mem_d_dir.write(0xFE); mem_d_in.write(0x11); mem_d_we.write(true);
        avanzar(1); mem_d_we.write(false);
        verificar("mem. datos [0xFE]", 0x11, mem_d->contenido(0xFE));
        verificar("mem. datos [0x40] conserva", 0x7E, mem_d->contenido(0x40));
        mem_d->escribir_directo(0x20, 0x99);
        verificar("escritura directa [0x20]", 0x99, mem_d->contenido(0x20));
        mem_d->limpiar();
        verificar("limpieza de la memoria de datos", 0, mem_d->contenido(0xFE));
        // [MEMORIA] Restaura las constantes del entregable.
        for (size_t i = 0; i < NUM_CONSTANTES_STRIKER; ++i) {
            mem_d->escribir_directo(constantes_striker[i].direccion, constantes_striker[i].valor);
        }
    }
    // ---- [PRUEBAS] Comprobacion comun de un lanzamiento completo ----
    void comprobar_lanzamiento(const std::string& nombre, unsigned ex, unsigned ey,
                                unsigned et, unsigned ep, unsigned edx, unsigned edy,
                                const uint8_t pet[5], const uint8_t resp[6],
                                bool con_respuesta) {
        std::cout << "  -- " << nombre << " --" << std::endl;
        verificar("resultado X", ex, res_x.read().to_uint());
        verificar("resultado Y", ey, res_y.read().to_uint());
        verificar("tiempo de vuelo", et, res_t.read().to_uint());
        verificar("potencia final", ep, res_p.read().to_uint());
        verificar("identificador", ID_MENSAJE_STRIKER, res_id.read().to_uint());
        const long mem_esperado[7] = {ex, ey, et, ep, edx, edy, ID_MENSAJE_STRIKER};
        const unsigned mem_puerto[7] = {RES_X, RES_Y, RES_T, RES_P, RES_DX, RES_DY, RES_ID};
        const char* mem_nombre[7] = {"memoria RES_X", "memoria RES_Y", "memoria RES_T",
                                    "memoria RES_P", "memoria RES_DX", "memoria RES_DY",
                                    "memoria RES_ID"};
        for (int i = 0; i < 7; ++i) verificar(mem_nombre[i], mem_esperado[i], dut->valor_dato(mem_puerto[i]));
        for (unsigned i = 0; i < 5; ++i) {
            verificar("peticion[" + std::to_string(i) + "]", pet[i], s_req_byte[i].read().to_uint());
            verificar("mailbox peticion[" + std::to_string(i) + "]", pet[i], dut->comunicacion->contenido_solicitud(i));
        }
        verificar("un pulso REQ por lanzamiento", 1, peticiones_vistas);
        verificar_bool("CPU detenida (HALT)", true, detenido.read());
        verificar_bool("CPU ya no esta ocupada", false, ocupado.read());
        verificar_bool("sin error de instruccion", false, err_instr.read());
        verificar_bool("sin error de comunicacion", false, err_com.read());
        verificar("PC tras HALT", 99, dbg_pc.read().to_uint());
        verificar("IR = HALT", 0x9800, dbg_ir.read().to_uint());
        verificar("registro R0 = X", ex, dut->valor_registro(0));
        verificar("registro R1 = Y", ey, dut->valor_registro(1));
        verificar("registro R4 = Pf", ep, dut->valor_registro(4));
        verificar("registro R5 = T", et, dut->valor_registro(5));
        // [REGISTROS] R2, R3 y R6 son temporales; dx solo va a memoria.
        verificar("registro R7 = dy", edy, dut->valor_registro(7));
        if (con_respuesta) {
            for (unsigned i = 0; i < 6; ++i) {
                verificar("respuesta[" + std::to_string(i) + "]", resp[i],
                            s_resp_byte[i].read().to_uint());
                verificar("mailbox respuesta[" + std::to_string(i) + "]", resp[i],
                            dut->comunicacion->contenido_respuesta(i));
                verificar("memoria respuesta[" + std::to_string(i) + "]", resp[i],
                            dut->valor_dato(RES_RESPUESTA_0 + i));
            }
            verificar("estado de respuesta", 1, dut->valor_dato(RES_ESTADO));
            const unsigned ticks = dut->comunicacion->valor_ticks();
            verificar_bool("reaction_ticks > 0", true, ticks > 0);
            verificar("ticks guardados (bajo)", ticks & 0xFFu, dut->valor_dato(RES_TICKS_L));
            verificar("ticks guardados (alto)", (ticks >> 8) & 0xFFu, dut->valor_dato(RES_TICKS_H));
            verificar("salida reaction_ticks", ticks, s_ticks.read().to_uint());
            verificar_bool("ACK limpio tras confirmar", false, s_respuesta_lista.read());
            verificar_bool("buzon ya no ocupado", false, s_solicitud_enviada.read());
        } else {
            verificar("estado de respuesta (timeout)", 0, dut->valor_dato(RES_ESTADO));
            verificar_bool("sin ACK en timeout", false, s_respuesta_lista.read());
        }
    }
    // [PRUEBAS] Configura el portero, lanza y comprueba el caso completo.
    void lanzar_caso(const std::string& nombre, unsigned x, unsigned y, unsigned p,
                    unsigned modo, const uint8_t resp[6], const uint8_t pet[5],
                    unsigned ex, unsigned ey, unsigned et, unsigned ep, unsigned edx, unsigned edy) {
        portero->configurar(resp, 3, true);
        ejecutar_lanzamiento(x, y, p, modo);
        comprobar_lanzamiento(nombre, ex, ey, et, ep, edx, edy, pet, resp, true);
    }
    // ---- [PRUEBAS] Grupo 5: lanzamiento manual (20, 8, 85, 0) ----
    void probar_lanzamiento_manual() {
        std::cout << "\n== 5. Lanzamiento manual (20, 8, 85, 0) ==" << std::endl;
        const uint8_t resp[6] = {0xB2, 0x01, 0x02, 0x03, 0x04, 0x05};
        const uint8_t pet[5]  = {0xA1, 0x14, 0x08, 0x1F, 0x5D};
        lanzar_caso("manual", 20, 8, 85, 0, resp, pet, 20, 8, 31, 93, 4, 0);
    }
    // ---- [PRUEBAS] Grupo 6: lanzamiento automatico (modo = 1) ----
    void probar_lanzamiento_automatico() {
        std::cout << "\n== 6. Lanzamiento automatico (modo = 1) ==" << std::endl;
        const uint8_t resp[6] = {0xB2, 0x11, 0x22, 0x33, 0x44, 0x55};
        const uint8_t pet[5]  = {0xA1, 0x1C, 0x0C, 0x24, 0x64};
        lanzar_caso("automatico", 5, 3, 50, 1, resp, pet, 28, 12, 36, 100, 12, 4);
    }
    // ---- [PRUEBAS] Grupo 7: saturacion de parametros ----
    void probar_lanzamiento_saturado() {
        std::cout << "\n== 7. Saturacion de parametros ==" << std::endl;
        const uint8_t resp[6] = {0xB2, 0x06, 0x07, 0x08, 0x09, 0x0A};
        const uint8_t pet[5]  = {0xA1, 0x1F, 0x0F, 0x2A, 0x64};
        lanzar_caso("saturado", 200, 200, 200, 0, resp, pet, 31, 15, 42, 100, 15, 7);
    }
    // ---- [PRUEBAS] Grupo 8: caso extremo (0, 0, 0, 0) ----
    void probar_lanzamiento_extremos() {
        std::cout << "\n== 8. Caso extremo (0, 0, 0, 0) ==" << std::endl;
        const uint8_t resp[6] = {0xB2, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F};
        const uint8_t pet[5]  = {0xA1, 0x00, 0x00, 0x90, 0x00};
        lanzar_caso("extremo", 0, 0, 0, 0, resp, pet, 0, 0, 144, 0, 16, 8);
    }
    // ---- [PRUEBAS] Grupo 9: tiro por encima del centro ----
    void probar_lanzamiento_centro() {
        std::cout << "\n== 9. Tiro por encima del centro (5, 12, 50, 0) ==" << std::endl;
        const uint8_t resp[6] = {0xB2, 0x10, 0x20, 0x30, 0x40, 0x50};
        const uint8_t pet[5]  = {0xA1, 0x05, 0x0C, 0x49, 0x3E};
        lanzar_caso("centro", 5, 12, 50, 0, resp, pet, 5, 12, 73, 62, 11, 4);
    }
    // ---- [MAILBOX] Grupo 10: timeout sin GOALKEEPER-8 ----
    void probar_sin_portero() {
        std::cout << "\n== 10. Timeout autonomo sin GOALKEEPER-8 ==" << std::endl;
        const uint8_t vacio[6] = {0, 0, 0, 0, 0, 0};
        const uint8_t pet[5]   = {0xA1, 0x14, 0x08, 0x1F, 0x5D};
        portero->configurar(vacio, 0, false);
        ejecutar_lanzamiento(20, 8, 85, 0);
        verificar("X calculada sin portero", 20, res_x.read().to_uint());
        verificar("Y calculada sin portero", 8, res_y.read().to_uint());
        verificar("T calculada sin portero", 31, res_t.read().to_uint());
        verificar("Pf calculada sin portero", 93, res_p.read().to_uint());
        verificar("estado de respuesta (timeout)", 0, dut->valor_dato(RES_ESTADO));
        verificar_bool("CPU detenida por timeout", true, detenido.read());
        verificar_bool("sin error de instruccion", false, err_instr.read());
        verificar_bool("sin error de comunicacion", false, err_com.read());
        verificar("un pulso REQ", 1, peticiones_vistas);
        verificar_bool("peticion completa antes de REQ", true,
                        dut->comunicacion->solicitud_completa());
        verificar_bool("buzon sigue pendiente", true, s_solicitud_enviada.read());
        verificar_bool("sin respuesta lista", false, s_respuesta_lista.read());
        for (unsigned i = 0; i < 5; ++i) {
            verificar("peticion[" + std::to_string(i) + "]", pet[i],
                        dut->comunicacion->contenido_solicitud(i));
        }
    }
    // ---- [MAILBOX] Grupo 11: buzon aislado, mapa 0x10..0x25 ----
    void probar_mailbox_aislado() {
        std::cout << "\n== 11. CommunicationMailbox aislado ==" << std::endl;
        const uint8_t pet[5] = {0xA1, 0x14, 0x08, 0x1F, 0x5D};
        // ---- [MAILBOX] Estado inicial tras reset ----
        com_resetear();
        verificar_bool("com: sin busy", false, com_busy.read());
        verificar_bool("com: sin ready", false, com_resp_ready.read());
        verificar_bool("com: sin error", false, com_error.read());
        verificar("com: ticks iniciales", 0, com_ticks.read().to_uint());
        verificar_bool("com: solicitud incompleta", false, com->solicitud_completa());
        verificar_bool("com: respuesta incompleta", false, com->respuesta_completa());
        verificar("com: STATE inicial", 0, com->leer(0x12));
        // ---- [MAILBOX] Peticion incompleta: REQ falla ----
        com_escribir(0x19, 0xA1);
        com_escribir(0x1A, 0x14);
        com_escribir(0x1B, 0x08);
        verificar_bool("com: aun incompleta", false, com->solicitud_completa());
        com_escribir(0x10, 1);
        verificar_bool("com: REQ incompleta -> error", true, com_error.read());
        verificar_bool("com: REQ incompleta -> no busy", false, com_busy.read());
        verificar_bool("com: REQ incompleta -> no ready", false, com_resp_ready.read());
        // ---- [MAILBOX] REQ completo: busy y pulso de un ciclo ----
        com_resetear();
        com_peticion_completa(pet);
        verificar_bool("com: peticion completa", true, com->solicitud_completa());
        for (unsigned i = 0; i < 5; ++i) verificar("com: peticion[" + std::to_string(i) + "]", pet[i], com->contenido_solicitud(i));
        com_puerto.write(0x10); com_dato.write(1); com_escribe.write(true);
        avanzar(1);
        verificar_bool("com: req_valid activo", true, com_req_valid.read());
        verificar_bool("com: busy tras REQ", true, com_busy.read());
        verificar("com: STATE busy+pendiente", 0x03, com->leer(0x12));
        com_escribe.write(false); avanzar(1);
        verificar_bool("com: req_valid es un pulso", false, com_req_valid.read());
        // ---- [MAILBOX] Ticks avanzan y se congelan ----
        const unsigned t0 = com->valor_ticks(); avanzar(4);
        const unsigned t1 = com->valor_ticks();
        verificar_bool("com: ticks avanza", true, t1 > t0);
        com_resp_indice.write(0); com_resp_dato.write(0x60);
        com_resp_valid.write(true); avanzar(1); com_resp_valid.write(false); avanzar(1);
        const unsigned t2 = com->valor_ticks(); avanzar(4);
        const unsigned t3 = com->valor_ticks();
        verificar_bool("com: ticks se congela", true, t2 == t3);
        verificar("com: byte 0 recibido", 0x60, com->contenido_respuesta(0));
        verificar("com: byte 0 en puerto 0x1E", 0x60, com->leer(0x1E));
        // ---- [MAILBOX] Resto de la respuesta en orden ----
        for (unsigned i = 1; i < 6; ++i) com_responder(i, 0x60u + i);
        verificar_bool("com: respuesta completa", true, com_resp_ready.read());
        verificar_bool("com: busy al terminar", false, com_busy.read());
        verificar_bool("com: respuesta_completa()", true, com->respuesta_completa());
        verificar("com: STATE listo", 0x04, com->leer(0x12));
        verificar("com: IRQ activo", 1, com->leer(0x25));
        verificar("com: ACK activo", 1, com->leer(0x11));
        for (unsigned i = 0; i < 6; ++i) verificar("com: respuesta[" + std::to_string(i) + "]", 0x60u + i, com->contenido_respuesta(i));
        // ---- [MAILBOX] ACK limpia ready e IRQ, conserva bytes ----
        com_escribir(0x11, 1);
        verificar_bool("com: ACK limpia ready", false, com_resp_ready.read());
        verificar_bool("com: ACK conserva bytes", true, com->contenido_respuesta(0) == 0x60);
        verificar("com: IRQ tras ACK", 0, com->leer(0x25));
        verificar_bool("com: respuesta_completa() tras ACK", false, com->respuesta_completa());
        // ---- [MAILBOX] Respuesta fuera de orden: error ----
        com_nueva_peticion(pet);
        com_responder(1, 0xAA);
        verificar_bool("com: fuera de orden -> error", true, com_error.read());
        verificar("com: fuera de orden no acepta byte", 0, com->contenido_respuesta(1));
        verificar_bool("com: fuera de orden no ready", false, com_resp_ready.read());
        // ---- [MAILBOX] Indices 6 y 7: error ----
        com_nueva_peticion(pet);
        com_responder(6, 0xAA);
        verificar_bool("com: indice 6 -> error", true, com_error.read());
        com_responder(7, 0xAA);
        verificar_bool("com: indice 7 -> error", true, com_error.read());
        // ---- [MAILBOX] CLEAR deja el buzon limpio ----
        com_nueva_peticion(pet);
        com_responder(0, 0x11);
        com_escribir(0x24, 1);
        verificar_bool("com: CLEAR no busy", false, com_busy.read());
        verificar_bool("com: CLEAR sin solicitud", false, com->solicitud_completa());
        verificar_bool("com: CLEAR sin error", false, com_error.read());
        verificar("com: CLEAR ticks", 0, com->valor_ticks());
        verificar("com: CLEAR respuesta", 0, com->contenido_respuesta(0));
        // ---- [MAILBOX] Puertos de indice y dato ----
        com_resetear();
        com_escribir(0x13, 3);
        com_escribir(0x14, 0x77);
        verificar("com: REQ_IDX lee 3", 3, com->leer(0x13));
        verificar("com: REQ_DATA lee 0x77", 0x77, com->leer(0x14));
        verificar("com: byte 3 = 0x77", 0x77, com->contenido_solicitud(3));
        verificar_bool("com: mascara parcial", false, com->solicitud_completa());
        com_escribir(0x13, 7);
        verificar_bool("com: REQ_IDX 7 -> error", true, com_error.read());
        com_escribir(0x15, 6);
        verificar_bool("com: RESP_IDX 6 -> error", true, com_error.read());
        // ---- [MAILBOX] Reset a mitad de transaccion ----
        com_nueva_peticion(pet);
        verificar_bool("com: transaccion en curso", true, com_busy.read());
        com_reset.write(true); avanzar(1);
        com_reset.write(false); avanzar(1);
        verificar_bool("com: reset no busy", false, com_busy.read());
        verificar_bool("com: reset sin error", false, com_error.read());
        verificar("com: reset ticks", 0, com->valor_ticks());
        verificar_bool("com: reset sin solicitud", false, com->solicitud_completa());
    }
    // ---- [BANDERAS] Grupo 12: Z/C y saltos JLT/JGT ----
    void probar_banderas_cpu() {
        std::cout << "\n== 12. Banderas Z/C y saltos JLT/JGT ==" << std::endl;
        portero->habilitar(false);
        // [BANDERAS] ADD 255+1: Z=1 y C=1.
        const auto p_add = prog_operacion(isa8::OP_ADD, 255, 1, 2); ejecutar_programa(p_add.data(), p_add.size());
        verificar("ADD CPU: R2", 0, dut->valor_registro(2));
        verificar_bool("ADD CPU: Z", true, dbg_z.read());
        verificar_bool("ADD CPU: C", true, dbg_c.read());
        // [BANDERAS] SUB 3-5: Z=0 y C=0 (A<B).
        const auto p_sub1 = prog_operacion(isa8::OP_SUB, 3, 5, 2); ejecutar_programa(p_sub1.data(), p_sub1.size());
        verificar("SUB CPU: R2", 254, dut->valor_registro(2));
        verificar_bool("SUB CPU: Z", false, dbg_z.read());
        verificar_bool("SUB CPU: C (A<B)", false, dbg_c.read());
        // [BANDERAS] SUB 5-5: Z=1 y C=1.
        const auto p_sub2 = prog_operacion(isa8::OP_SUB, 5, 5, 2); ejecutar_programa(p_sub2.data(), p_sub2.size());
        verificar("SUB iguales: R2", 0, dut->valor_registro(2));
        verificar_bool("SUB iguales: Z", true, dbg_z.read());
        verificar_bool("SUB iguales: C", true, dbg_c.read());
        // [BANDERAS] CMP 5,9: Z=0 y C=0.
        const auto p_cmp1 = prog_operacion(isa8::OP_CMP, 5, 9, 0); ejecutar_programa(p_cmp1.data(), p_cmp1.size());
        verificar_bool("CMP 5,9: Z", false, dbg_z.read());
        verificar_bool("CMP 5,9: C", false, dbg_c.read());
        // [BANDERAS] CMP 9,5: Z=0 y C=1.
        const auto p_cmp2 = prog_operacion(isa8::OP_CMP, 9, 5, 0); ejecutar_programa(p_cmp2.data(), p_cmp2.size());
        verificar_bool("CMP 9,5: Z", false, dbg_z.read());
        verificar_bool("CMP 9,5: C", true, dbg_c.read());
        // [FLUSH] JLT tomado salta a la 6 y deja R2=1.
        const auto p_jlt = prog_salto(isa8::OP_JLT, 5, 9, 2, 0); ejecutar_programa(p_jlt.data(), p_jlt.size());
        verificar("JLT tomado: R2", 1, dut->valor_registro(2));
        verificar("JLT tomado: PC", 8, dbg_pc.read().to_uint());
        // [FLUSH] JLT no tomado sigue de largo con R2=7.
        const auto p_jlt_no = prog_salto(isa8::OP_JLT, 9, 5, 2, 7); ejecutar_programa(p_jlt_no.data(), p_jlt_no.size());
        verificar("JLT no tomado: R2", 7, dut->valor_registro(2));
        // [FLUSH] JGT tomado salta a la 6 y deja R3=1.
        const auto p_jgt = prog_salto(isa8::OP_JGT, 9, 5, 3, 0); ejecutar_programa(p_jgt.data(), p_jgt.size());
        verificar("JGT tomado: R3", 1, dut->valor_registro(3));
        verificar("JGT tomado: PC", 8, dbg_pc.read().to_uint());
        // [FLUSH] JGT no tomado sigue de largo con R3=7.
        const auto p_jgt_no = prog_salto(isa8::OP_JGT, 5, 9, 3, 7); ejecutar_programa(p_jgt_no.data(), p_jgt_no.size());
        verificar("JGT no tomado: R3", 7, dut->valor_registro(3));
        // [PRUEBAS] Restaura el programa y las constantes.
        dut->cargar_programa_predeterminado();
        portero->habilitar(true);
    }
    // ---- [PRUEBAS] Grupo 13: modo fuera de rango (modo = 2) ----
    void probar_modo_fuera_de_rango() {
        std::cout << "\n== 13. Modo fuera de rango (modo = 2) ==" << std::endl;
        const uint8_t resp[6] = {0xB2, 0x21, 0x22, 0x23, 0x24, 0x25};
        const uint8_t pet[5]  = {0xA1, 0x1C, 0x0C, 0x24, 0x64};
        lanzar_caso("modo=2 (automatico)", 5, 3, 50, 2, resp, pet,
                    28, 12, 36, 100, 12, 4);
    }
    // ---- [ISA] Grupo 14: instruccion reservada y NOP + HALT ----
    void probar_instruccion_reservada() {
        std::cout << "\n== 14. Instruccion reservada y NOP + HALT ==" << std::endl;
        portero->habilitar(false);
        // [ISA] Opcode 0x14: la CPU se detiene con error.
        const uint16_t prog_reservado[] = {
            static_cast<uint16_t>(isa8::OP_RESERVADO << 11),
            isa8::codificar_j(isa8::OP_HALT, 0)
        };
        ejecutar_programa(prog_reservado, 2);
        verificar_bool("la CPU se detiene ante 0x14", true, detenido.read());
        verificar_bool("error_instruccion activo", true, err_instr.read());
        verificar("PC no consume la palabra siguiente", 1, dbg_pc.read().to_uint());
        verificar("IR conserva la instruccion invalida",
                    static_cast<long>(isa8::OP_RESERVADO << 11),
                    dbg_ir.read().to_uint());
        // [ISA] NOP + HALT termina normal y sin error.
        const uint16_t prog_nop[] = {
            isa8::codificar_i(isa8::OP_NOP, 0, 0),
            isa8::codificar_j(isa8::OP_HALT, 0)
        };
        ejecutar_programa(prog_nop, 2);
        verificar_bool("NOP + HALT termina", true, detenido.read());
        verificar_bool("NOP no marca error", false, err_instr.read());
        verificar("PC tras NOP + HALT", 2, dbg_pc.read().to_uint());
        dut->cargar_programa_predeterminado();
        portero->habilitar(true);
    }
    // ---- [PIPELINE] Grupo 15: 20 LDI + HALT, latencia del cauce ----
    void probar_pipeline() {
        std::cout << "\n== 15. Pipeline: solapamiento de instrucciones ==" << std::endl;
        portero->habilitar(false);
        // [PIPELINE] 20 LDI + HALT: el multiciclo tardaba 63 ciclos.
        uint16_t prog[21];
        for (unsigned i = 0; i < 20; ++i) {
            prog[i] = isa8::codificar_i(isa8::OP_LDI, i % 8, i + 1);
        }
        prog[20] = isa8::codificar_j(isa8::OP_HALT, 0);
        ejecutar_programa(prog, 21);
        const unsigned long ciclos = dut->ciclos_ejecutados();
        std::cout << "  ciclos del pipeline: " << ciclos << std::endl;
        verificar_bool("el pipeline solapa instrucciones", true, ciclos < 63);
        verificar_bool("latencia menor que 40 ciclos", true, ciclos < 40);
        verificar("ultimo LDI R3 = 20", 20, dut->valor_registro(3));
        verificar_bool("pipeline termina en HALT", true, detenido.read());
        dut->cargar_programa_predeterminado();
        portero->habilitar(true);
    }
    // ---- [PRUEBAS] Bateria completa: los 15 grupos y el resumen final ----
    void ejecutar_todo() {
        std::cout << "\n======================================================" << std::endl;
        std::cout << "   PENALTY-8 : PRUEBAS DE STRIKER-8 (v1.0)" << std::endl;
        std::cout << "======================================================" << std::endl;
        probar_isa(); probar_alu(); probar_banco(); probar_memorias();
        probar_lanzamiento_manual(); probar_lanzamiento_automatico();
        probar_lanzamiento_saturado(); probar_lanzamiento_extremos();
        probar_lanzamiento_centro(); probar_sin_portero();
        probar_mailbox_aislado(); probar_banderas_cpu();
        probar_modo_fuera_de_rango(); probar_instruccion_reservada();
        probar_pipeline();
        std::cout << "\n======================================================" << std::endl;
        std::cout << "  Comprobaciones: " << total_comprobaciones << "   Fallos: " << total_fallos << std::endl;
        std::cout << (total_fallos == 0 ? "  RESULTADO: TODAS LAS PRUEBAS PASARON"
                                        : "  RESULTADO: HAY PRUEBAS FALLIDAS") << std::endl;
        std::cout << "======================================================" << std::endl;
    }
    int fallos_totales() const { return total_fallos; }
};

// ---- [PRUEBAS] sc_main: 15 grupos, o un .asm con --max-ciclos/--mem ----
int sc_main(int argc, char* argv[]) {
    BancoPruebas banco_pruebas("BANCO_PRUEBAS");
    std::string archivo_asm;
    unsigned int max_ciclos = 100000;
    unsigned int mem_volcado = 32;
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "--max-ciclos" && i + 1 < argc) {
            max_ciclos = static_cast<unsigned int>(std::atoi(argv[++i]));
        } else if (a == "--mem" && i + 1 < argc) {
            mem_volcado = static_cast<unsigned int>(std::atoi(argv[++i]));
        } else if (archivo_asm.empty()) {
            archivo_asm = a;
        }
    }
    if (!archivo_asm.empty()) {
        banco_pruebas.ejecutar_asm(archivo_asm, max_ciclos, mem_volcado);
        return (total_fallos == 0) ? 0 : 1;
    }
    banco_pruebas.ejecutar_todo();
    return banco_pruebas.fallos_totales() == 0 ? 0 : 1;
}