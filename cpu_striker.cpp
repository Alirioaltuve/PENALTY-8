// ============================================================
// [PIPELINE] cpu_striker.cpp - secuenciador de la CPU (5 etapas)
// IF/ID/EX/MEM/WB, forwarding EX/MEM y MEM/WB, stall load-use,
// saltos en ID con flush y HALT. Reloj de 10 ns en la integracion.
// ============================================================

#include "cpu_striker.h"
#include "programa_lanzamiento.h"

// ---- [PIPELINE] Striker8: secuenciador de 5 etapas ----
// [PIPELINE] Estados REPOSO/ACTIVO/DETENIDO; cada flanco: WB, EX, ID, MEM.
// [FETCH] IF: el PC lee la instruccion de la memoria de programa.
// [FORWARDING] EX/MEM y MEM/WB, y bypass WB->ID con escritura primero.
// [STALL] load-use; [FLUSH] salto en ID; [HALT] termina en WB.
void Striker8::procesar() {
    // [PIPELINE] Las escrituras duran un ciclo; se bajan al inicio.
    sig_banco_escritura.write(false);
    sig_escribe_mem.write(false);
    sig_com_escribir.write(false);

    // ---- [PIPELINE] Reset sincrono: vuelve a REPOSO ----
    if (reset.read()) {
        reiniciar();
        return;
    }

    // ---- [PIPELINE] DETENIDO: solo se mantienen las salidas ----
    if (estado == DETENIDO) {
        pc_actual.write(pc_reg);
        ir_actual.write(ir_reg);
        bandera_cero.write(z);
        bandera_acarreo.write(c);
        error_instruccion.write(error_instr);
        return;
    }

    // ---- [PIPELINE] REPOSO: se espera la orden lanzar ----
    if (estado == REPOSO) {
        if (lanzar.read()) {
            estado = ACTIVO;
            ocupado.write(true);
            detenido.write(false);
            pc_reg = 0;
            parada_pendiente = false;
            inicializar_pipeline();
        }
        pc_actual.write(pc_reg);
        ir_actual.write(ir_reg);
        bandera_cero.write(z);
        bandera_acarreo.write(c);
        error_instruccion.write(error_instr);
        return;
    }

    ++ciclos;

    // ---- ~[PIPELINE] WB: escribe el banco primero ----
    // [FORWARDING] WB->ID: ID lee el dato recien escrito en este ciclo.
    if (mem_wb.valido && mem_wb.escribe_registro) {
        banco->escribir_directo(mem_wb.rd, mem_wb.dato);
    }

    // ---- ~[PIPELINE] EX: forwarding y calculo de la ALU ----
    unsigned ex_valor1 = id_ex.valor1;
    unsigned ex_valor2 = id_ex.valor2;

    // ~[FORWARDING] EX/MEM reenvia el resultado que acaba de salir de EX.
    // [STALL] Un LD/IN en MEM no se reenvia: su dato aun no existe.
    if (id_ex.usa_fuente1) {
        if (ex_mem.valido && ex_mem.control.escribe_registro &&
            !ex_mem.control.lee_memoria && !ex_mem.control.es_entrada &&
            ex_mem.rd == id_ex.fuente1) {
            ex_valor1 = ex_mem.resultado;
        } else if (mem_wb.valido && mem_wb.escribe_registro &&
                   mem_wb.rd == id_ex.fuente1) {
            ex_valor1 = mem_wb.dato;
        }
    }

    if (id_ex.usa_fuente2) {
        if (ex_mem.valido && ex_mem.control.escribe_registro &&
            !ex_mem.control.lee_memoria && !ex_mem.control.es_entrada &&
            ex_mem.rd == id_ex.fuente2) {
            ex_valor2 = ex_mem.resultado;
        } else if (mem_wb.valido && mem_wb.escribe_registro &&
                   mem_wb.rd == id_ex.fuente2) {
            ex_valor2 = mem_wb.dato;
        }
    }

    // [ALU] Siempre evalua; solo se usa el resultado si hace falta.
    const isa8::ResultadoALU alu_ex =
        ALU8::evaluar(ex_valor1, ex_valor2, id_ex.control.operacion_alu);

    unsigned ex_resultado = alu_ex.resultado;
    if (id_ex.control.es_mov) {
        // [ALU] MOV: copia Rs1 sin pasar por la ALU.
        ex_resultado = ex_valor1;
    } else if (id_ex.control.es_literal) {
        // [ALU] LDI: el resultado es el inmediato de 8 bits.
        ex_resultado = id_ex.inmediato;
    }

    // [MEMORIA] Dato que escribe ST o envia OUT.
    const unsigned ex_dato_guardar = ex_valor1;

    // ---- ~[PIPELINE] MEM: datos, E/S y buzon ----
    unsigned mem_dato = ex_mem.resultado;

    if (ex_mem.valido) {
        if (ex_mem.control.lee_memoria) {
            // [MEMORIA] LD: lectura combinacional de memoria.
            mem_dato = memoria_datos->contenido(ex_mem.direccion);
        } else if (ex_mem.control.es_entrada) {
            // [MEMORIA] IN: lectura del puerto de E/S.
            mem_dato = leer_puerto(ex_mem.direccion);
        }

        if (ex_mem.control.escribe_memoria) {
            // [MEMORIA] ST: escritura directa en memoria.
            memoria_datos->escribir_directo(ex_mem.direccion,
                                            ex_mem.dato_guardar);
        }

        if (ex_mem.control.es_salida) {
            // [MAILBOX] OUT: deja puerto y dato; el buzon los toma.
            sig_com_puerto.write(ex_mem.direccion & 0xFFu);
            sig_com_dato.write(ex_mem.dato_guardar & 0xFFu);
            sig_com_escribir.write(true);
        }
    }

    EtapaID_EX id_ex_siguiente;   ///< [PIPELINE] burbuja por defecto

    bool stall = false;
    bool salto_tomado = false;
    unsigned pc_salto = 0;
    bool halt_en_id = false;

    // ---- ~[PIPELINE] ID: decodifica, lee registros y saltos ----
    if (if_id.valido) {
        const unsigned instr = if_id.instruccion;
        const unsigned op = isa8::codigo(instr);
        const isa8::ControlSenales ctrl = isa8::decodificar_control(op);

        id_ex_siguiente.valido = true;
        id_ex_siguiente.instruccion = if_id.instruccion;
        id_ex_siguiente.pc = if_id.pc;
        id_ex_siguiente.control = ctrl;
        id_ex_siguiente.rd = isa8::campo_d(instr);
        id_ex_siguiente.inmediato = isa8::inmediato(instr);

        // ---- [REGISTROS] Lectura de Rs1 y Rs2 ----
        const unsigned rs1 = isa8::campo_s1(instr);
        const unsigned rs2 = isa8::campo_s2(instr);

        if (isa8::formato_r(op)) {
            id_ex_siguiente.fuente1 = rs1;
            id_ex_siguiente.usa_fuente1 = true;
            id_ex_siguiente.valor1 = banco->valor(rs1);

            if (op != isa8::OP_MOV) {
                id_ex_siguiente.fuente2 = rs2;
                id_ex_siguiente.usa_fuente2 = true;
                id_ex_siguiente.valor2 = banco->valor(rs2);
            }
        } else if (op == isa8::OP_ST || op == isa8::OP_OUT) {
            // [REGISTROS] En formato I, Rd es el registro fuente.
            id_ex_siguiente.fuente1 = id_ex_siguiente.rd;
            id_ex_siguiente.usa_fuente1 = true;
            id_ex_siguiente.valor1 = banco->valor(id_ex_siguiente.rd);
        }

        // ---- ~[STALL] Peligro de datos load-use ----
        // [STALL] LD/IN en EX y consumidor en ID: burbuja y congelar.
        if (id_ex.valido &&
            (id_ex.control.lee_memoria || id_ex.control.es_entrada) &&
            id_ex.control.escribe_registro &&
            ((id_ex_siguiente.usa_fuente1 &&
            id_ex.rd == id_ex_siguiente.fuente1) ||
            (id_ex_siguiente.usa_fuente2 &&
            id_ex.rd == id_ex_siguiente.fuente2))) {
            stall = true;
        }

        // ---- [FLUSH] Saltos resueltos en ID ----
        // [BANDERAS] Z y C se reenvian desde EX (CMP seguido de JLT).
        const bool z_efectivo =
            (id_ex.valido && id_ex.control.actualiza_banderas)
                ? alu_ex.cero : z;
        const bool c_efectivo =
            (id_ex.valido && id_ex.control.actualiza_banderas)
                ? alu_ex.acarreo : c;

        if (ctrl.es_salto && !parada_pendiente) {
            bool tomar = false;
            switch (op) {
                case isa8::OP_JMP: tomar = true;              break;
                case isa8::OP_JEQ: tomar = z_efectivo;        break;
                case isa8::OP_JNE: tomar = !z_efectivo;       break;
                case isa8::OP_JGE: tomar = c_efectivo;        break;
                case isa8::OP_JLT: tomar = !c_efectivo;       break;
                case isa8::OP_JGT: tomar = c_efectivo && !z_efectivo; break;
                case isa8::OP_JLE: tomar = !c_efectivo || z_efectivo; break;
                default:           tomar = false;             break;
            }
            if (tomar) {
                salto_tomado = true;
                pc_salto = id_ex_siguiente.inmediato;
                // [FLUSH] El salto no va a EX: se vuelve burbuja.
                id_ex_siguiente.valido = false;
            }
        }

        // ---- [FLUSH] HALT o instruccion invalida ----
        // [PIPELINE] Se deja llegar a WB y se corta la busqueda.
        if (ctrl.es_halt || ctrl.instruccion_invalida) {
            halt_en_id = true;
        }
    }

    // [PIPELINE] Registros de pipeline para el siguiente ciclo.
    EtapaEX_MEM ex_mem_siguiente;
    if (id_ex.valido) {
        ex_mem_siguiente.valido = true;
        ex_mem_siguiente.instruccion = id_ex.instruccion;
        ex_mem_siguiente.pc = id_ex.pc;
        ex_mem_siguiente.control = id_ex.control;
        ex_mem_siguiente.rd = id_ex.rd;
        ex_mem_siguiente.resultado = ex_resultado;
        ex_mem_siguiente.dato_guardar = ex_dato_guardar;
        ex_mem_siguiente.direccion = id_ex.inmediato;
    }

    EtapaMEM_WB mem_wb_siguiente;
    if (ex_mem.valido) {
        mem_wb_siguiente.valido = true;
        mem_wb_siguiente.instruccion = ex_mem.instruccion;
        mem_wb_siguiente.pc = ex_mem.pc;
        mem_wb_siguiente.escribe_registro = ex_mem.control.escribe_registro;
        mem_wb_siguiente.rd = ex_mem.rd;
        mem_wb_siguiente.dato = mem_dato;
        mem_wb_siguiente.es_halt = ex_mem.control.es_halt;
        mem_wb_siguiente.invalida = ex_mem.control.instruccion_invalida;
    }

    EtapaIF_ID if_id_siguiente;
    unsigned pc_siguiente = pc_reg;

    if (stall) {
        // [STALL] IF/ID y PC congelados; EX recibe una burbuja.
        if_id_siguiente = if_id;
        id_ex_siguiente.valido = false;
    } else if (salto_tomado) {
        // [FLUSH] Se descarta la instruccion buscada y se salta.
        if_id_siguiente.valido = false;
        pc_siguiente = pc_salto & 0xFFu;
    } else if (halt_en_id) {
        // [FLUSH] No se busca mas: HALT/invalida termina en WB.
        if_id_siguiente.valido = false;
        pc_siguiente = pc_reg;
        parada_pendiente = true;
    } else if (parada_pendiente) {
        // [PIPELINE] La CPU esta drenando el pipeline.
        if_id_siguiente.valido = false;
        id_ex_siguiente.valido = false;
        pc_siguiente = pc_reg;
    } else {
        // ~[FETCH] IF normal: mem[PC] y PC+1.
        if_id_siguiente.valido = true;
        if_id_siguiente.instruccion = memoria_programa->contenido(pc_reg);
        if_id_siguiente.pc = pc_reg;
        pc_siguiente = (pc_reg + 1u) & 0xFFu; //pc
    }

    // ---- ~[BANDERAS] Z y C salen de EX ----
    if (id_ex.valido && id_ex.control.actualiza_banderas) {
        z = alu_ex.cero;
        c = alu_ex.acarreo;
    }

    // ---- [PIPELINE] WB: se mira la instruccion que se retira ----
    bool parar = false;
    if (mem_wb.valido) {
        ir_reg = mem_wb.instruccion;
        if (mem_wb.es_halt || mem_wb.invalida) {
            parar = true;
            if (mem_wb.invalida) error_instr = true;
        }
    }

    // ---- [PIPELINE] Commit de registros y del PC ----
    if_id = if_id_siguiente;
    id_ex = id_ex_siguiente;
    ex_mem = ex_mem_siguiente;
    mem_wb = mem_wb_siguiente;
    pc_reg = pc_siguiente;

    if (parar) {
        estado = DETENIDO;
        ocupado.write(false);
        detenido.write(true);
        copiar_resultados();
    }

    // ---- [STRIKER8] Salidas: PC, IR, banderas y error ----
    pc_actual.write(pc_reg);
    ir_actual.write(ir_reg);
    bandera_cero.write(z);
    bandera_acarreo.write(c);
    error_instruccion.write(error_instr);
} 

// [PIPELINE] Deja las 4 etapas como burbujas.
void Striker8::inicializar_pipeline() {
    if_id = EtapaIF_ID();
    id_ex = EtapaID_EX();
    ex_mem = EtapaEX_MEM();
    mem_wb = EtapaMEM_WB();
}

// [STRIKER8] Reset: estado REPOSO y todo a cero.
void Striker8::reiniciar() {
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

    sig_pc.write(0);
    sig_ir.write(0);
    sig_codigo_operacion.write(isa8::OP_NOP);

    sig_alu_a.write(0);
    sig_alu_b.write(0);

    sig_banco_escritura.write(false);
    sig_banco_direccion.write(0);
    sig_banco_dato.write(0);

    sig_escribe_mem.write(false);
    sig_dir_datos.write(0);
    sig_dato_escritura_mem.write(0);

    sig_com_escribir.write(false);
    sig_com_puerto.write(0);
    sig_com_dato.write(0);

    banco->reiniciar();

    ocupado.write(false);
    detenido.write(false);
    error_instruccion.write(false);

    pc_actual.write(0);
    ir_actual.write(0);
    bandera_cero.write(false);
    bandera_acarreo.write(false);

    resultado_x.write(0);
    resultado_y.write(0);
    resultado_tiempo.write(0);
    resultado_potencia.write(0);
    resultado_id.write(0);
}

// [MEMORIA] Copia los resultados que dejo el programa.
void Striker8::copiar_resultados() {
    resultado_x.write(memoria_datos->contenido(RES_X));
    resultado_y.write(memoria_datos->contenido(RES_Y));
    resultado_tiempo.write(memoria_datos->contenido(RES_T));
    resultado_potencia.write(memoria_datos->contenido(RES_P));
    resultado_id.write(memoria_datos->contenido(RES_ID));
}

// ---- [STRIKER8] Puertos de E/S ----
// [STRIKER8] 0x00..0x03 entradas, 0x10..0x25 buzon, otro 0.
unsigned Striker8::leer_puerto(unsigned puerto) const {
    switch (puerto) {
        case 0x00: return entrada_x.read().to_uint();
        case 0x01: return entrada_y.read().to_uint();
        case 0x02: return entrada_potencia.read().to_uint();
        case 0x03: return entrada_modo.read().to_uint();
        default:
            if (puerto >= 0x10 && puerto <= 0x25) {
                return comunicacion->leer(puerto);
            }
            return 0;
    }
}

// [MEMORIA] Carga el programa y las constantes.
void Striker8::cargar_programa_predeterminado() {
    memoria_programa->cargar(programa_striker, TAMANO_PROGRAMA_STRIKER);

    // [MEMORIA] Datos limpios y constantes del programa.
    memoria_datos->limpiar();
    for (size_t i = 0; i < NUM_CONSTANTES_STRIKER; ++i) {
        memoria_datos->escribir_directo(constantes_striker[i].direccion,
                                        constantes_striker[i].valor);
    }
}

// ---- ~[ISA] Nombres de la ISA para trazas y pruebas ----
namespace isa8 {

const char* nombre_instruccion(unsigned operacion) {
    switch (operacion) {
        case OP_NOP:  return "NOP";
        case OP_MOV:  return "MOV";
        case OP_ADD:  return "ADD";
        case OP_SUB:  return "SUB";
        case OP_AND:  return "AND";
        case OP_OR:   return "OR";
        case OP_CMP:  return "CMP";
        case OP_LDI:  return "LDI";
        case OP_LD:   return "LD";
        case OP_ST:   return "ST";
        case OP_IN:   return "IN";
        case OP_OUT:  return "OUT";
        case OP_JMP:  return "JMP";
        case OP_JEQ:  return "JEQ";
        case OP_JNE:  return "JNE";
        case OP_JGE:  return "JGE";
        case OP_JLT:  return "JLT";
        case OP_JGT:  return "JGT";
        case OP_JLE:  return "JLE";
        case OP_HALT: return "HALT";
        default:      return "RESERVADA";
    }
}

} // fin de isa8