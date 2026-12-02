// Demo de STRIKER-8: disparos, ejecucion .asm y observacion del pipeline.

#include <systemc.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <random>
#include <sstream>
#include <string>
#include <vector>

#include "cpu_striker.h"
#include "ensamblador_asm.h"
#include "portero_simulado.h"
#include "programa_lanzamiento.h"

namespace fs = std::filesystem;

static const int ANCHO_ETAPA = 20;
static const unsigned long MAX_CICLOS_ASM = 100000;

static void titulo(const std::string& texto) {
    std::cout << "\n" << texto << "\n";
}

static std::string a_hex(unsigned valor, int digitos) {
    const unsigned mascara = (digitos == 2) ? 0xFFu : 0xFFFFu;
    std::ostringstream oss;
    oss << std::uppercase << std::hex << std::setw(digitos) << std::setfill('0')
        << (valor & mascara);
    return oss.str();
}

static bool leer_linea(const std::string& etiqueta, std::string& texto) {
    std::cout << etiqueta;
    std::cout.flush();
    return static_cast<bool>(std::getline(std::cin, texto));
}

static bool leer_entero(const std::string& etiqueta, int& valor) {
    while (true) {
        std::string texto;
        if (!leer_linea(etiqueta, texto)) return false;
        std::istringstream iss(texto);
        char resto = '\0';
        if ((iss >> valor) && !(iss >> resto)) return true;
        std::cout << "Introduce un numero entero.\n";
    }
}

static bool leer_rango(const std::string& etiqueta, int minimo,
                       int maximo, int& valor) {
    while (true) {
        if (!leer_entero(etiqueta, valor)) return false;
        if (valor >= minimo && valor <= maximo) return true;
        std::cout << "Rango permitido: " << minimo << ".." << maximo << ".\n";
    }
}

static std::vector<std::string> listar_asm() {
    std::vector<std::string> archivos;
    std::error_code ec;
    fs::directory_iterator it("examples_asm", ec);
    const fs::directory_iterator fin;
    while (!ec && it != fin) {
        std::error_code ec_tipo;
        if (it->is_regular_file(ec_tipo) && it->path().extension() == ".asm") {
            archivos.push_back(it->path().string());
        }
        it.increment(ec);
    }
    std::sort(archivos.begin(), archivos.end());
    return archivos;
}

static std::string resolver_ruta_asm(const std::string& texto) {
    const fs::path original(texto);
    std::error_code ec;
    if (fs::is_regular_file(original, ec)) return original.string();

    const fs::path en_ejemplos = fs::path("examples_asm") / original;
    ec.clear();
    if (fs::is_regular_file(en_ejemplos, ec)) return en_ejemplos.string();
    return texto;
}

static std::string desensamblar(uint16_t instruccion) {
    const unsigned op = isa8::codigo(instruccion);
    const unsigned rd = isa8::campo_d(instruccion);
    const unsigned rs1 = isa8::campo_s1(instruccion);
    const unsigned rs2 = isa8::campo_s2(instruccion);
    const unsigned imm = isa8::inmediato(instruccion);
    const std::string nombre = isa8::nombre_instruccion(op);

    if (op == isa8::OP_NOP || op == isa8::OP_HALT) return nombre;
    if (op == isa8::OP_MOV) {
        return nombre + " R" + std::to_string(rd) + ",R" + std::to_string(rs1);
    }
    if (isa8::formato_r(op)) {
        return nombre + " R" + std::to_string(rd) + ",R" + std::to_string(rs1) +
               ",R" + std::to_string(rs2);
    }
    if (op == isa8::OP_LDI) {
        return nombre + " R" + std::to_string(rd) + "," + std::to_string(imm);
    }
    if (isa8::formato_i(op)) {
        return nombre + " R" + std::to_string(rd) + ",0x" + a_hex(imm, 2);
    }
    if (isa8::formato_j(op)) return nombre + " " + std::to_string(imm);
    return "RESERVADA(0x" + a_hex(op, 2) + ")";
}

static void imprimir_palabras(const std::vector<uint16_t>& palabras) {
    std::cout << "Palabras de 16 bits:\n";
    for (size_t i = 0; i < palabras.size(); ++i) {
        if (i % 4 == 0) std::cout << "  ";
        std::cout << std::right << std::setw(3) << std::setfill('0') << i
                  << ":0x" << a_hex(palabras[i], 4) << "  ";
        if (i % 4 == 3 || i + 1 == palabras.size()) std::cout << "\n";
    }
    std::cout << std::setfill(' ');
}

struct EtapaVisible {
    bool valido = false;
    uint16_t instruccion = 0;
    unsigned opcode = 0;
    bool retenida = false;
    bool descartada = false;
};

struct CicloVisible {
    unsigned long ciclo = 0;
    unsigned pc = 0;
    EtapaVisible etapa_if;
    EtapaVisible etapa_id;
    EtapaVisible etapa_ex;
    EtapaVisible etapa_mem;
    EtapaVisible etapa_wb;
    bool z = false;
    bool c = false;
    std::array<unsigned, 8> registros{};
};

static std::string texto_etapa(const EtapaVisible& etapa) {
    if (etapa.descartada && etapa.valido) {
        return "FLUSH " + desensamblar(etapa.instruccion);
    }
    if (etapa.retenida) return "burbuja (stall)";
    return etapa.valido ? desensamblar(etapa.instruccion) : "burbuja";
}

static void imprimir_encabezado_traza() {
    std::cout << std::right << std::setw(5) << "Ciclo" << "  "
              << std::setw(3) << "PC" << "  " << std::left
              << std::setw(ANCHO_ETAPA) << "IF"
              << std::setw(ANCHO_ETAPA) << "ID"
              << std::setw(ANCHO_ETAPA) << "EX"
              << std::setw(ANCHO_ETAPA) << "MEM"
              << std::setw(ANCHO_ETAPA) << "WB" << " Z C\n";
}

static void imprimir_ciclo(const CicloVisible& v, bool con_registros) {
    std::cout << std::right << std::setw(5) << std::dec << v.ciclo << "  "
              << std::setw(3) << v.pc << "  " << std::left
              << std::setw(ANCHO_ETAPA) << texto_etapa(v.etapa_if)
              << std::setw(ANCHO_ETAPA) << texto_etapa(v.etapa_id)
              << std::setw(ANCHO_ETAPA) << texto_etapa(v.etapa_ex)
              << std::setw(ANCHO_ETAPA) << texto_etapa(v.etapa_mem)
              << std::setw(ANCHO_ETAPA) << texto_etapa(v.etapa_wb)
              << " " << (v.z ? 1 : 0) << " " << (v.c ? 1 : 0) << "\n";
    if (con_registros) {
        std::cout << "       ";
        for (unsigned i = 0; i < v.registros.size(); ++i) {
            std::cout << "R" << i << "=" << std::right << std::setw(3)
                      << std::setfill(' ') << std::dec << v.registros[i] << " ";
        }
        std::cout << "\n";
    }
    std::cout << std::right << std::dec << std::setfill(' ');
}

static void imprimir_linea_etapa(const std::string& nombre,
                                 const EtapaVisible& etapa) {
    std::cout << "  " << nombre << ": ";
    if (etapa.valido) {
        std::cout << "0x" << a_hex(etapa.instruccion, 4) << " "
                  << desensamblar(etapa.instruccion) << "\n";
    } else {
        std::cout << "burbuja\n";
    }
}

class DemoStriker {
public:
    DemoStriker()
        : reloj("reloj", 10, SC_NS), dut("STRIKER8"), portero("PORTERO"),
          generador(std::random_device{}()) {
        conectar();
        reset.write(true);
        lanzar.write(false);
        in_x.write(0);
        in_y.write(0);
        in_p.write(0);
        in_modo.write(0);
        portero.habilitar(true);
    }

    void iniciar() {
        avanzar(2);
        reset.write(false);
        avanzar();
    }

    void disparo_manual();
    void disparo_automatico();
    void ejecutar_asm_interactivo();
    int ejecutar_asm_argumento(const std::string& ruta);

private:
    sc_clock reloj;
    Striker8 dut;
    RespondedorPortero portero;
    std::mt19937 generador;

    sc_signal<bool> reset, lanzar;
    sc_signal<sc_uint<8>> in_x, in_y, in_p, in_modo;
    sc_signal<sc_uint<8>> res_x, res_y, res_t, res_p, res_id;
    sc_signal<sc_uint<8>> dbg_pc;
    sc_signal<sc_uint<16>> dbg_ir;
    sc_signal<bool> dbg_z, dbg_c, ocupado, detenido, err_instr, err_com;

    sc_signal<bool> s_req_valid;
    sc_signal<sc_uint<8>> s_req_byte[5];
    sc_signal<bool> s_resp_valid;
    sc_signal<sc_uint<3>> s_resp_indice;
    sc_signal<sc_uint<8>> s_resp_dato;
    sc_signal<sc_uint<8>> s_resp_byte[6];
    sc_signal<bool> s_solicitud_enviada, s_respuesta_lista;
    sc_signal<sc_uint<16>> s_ticks;

    void conectar();
    void avanzar(unsigned long ciclos = 1);
    CicloVisible avanzar_observado();
    bool ejecutar_hasta_halt(unsigned long maximo, bool traza);
    void preparar_lanzamiento(unsigned x, unsigned y, unsigned p, unsigned modo);
    bool lanzar_programa(unsigned x, unsigned y, unsigned p, unsigned modo);
    void comenzar_asm(const std::vector<uint16_t>& palabras);
    void restaurar_programa();

    EtapaVisible leer_if_id() const;
    EtapaVisible leer_id_ex() const;
    EtapaVisible leer_ex_mem() const;
    EtapaVisible leer_mem_wb() const;
    EtapaVisible leer_siguiente_if() const;
    bool hay_parada_en_pipeline() const;

    bool ejecutar_paso_a_paso();
    bool ejecutar_breakpoint();
    void imprimir_pipeline() const;
    void imprimir_cpu(bool halt, bool con_ir) const;
    void imprimir_registros() const;
    void imprimir_memoria_no_nula() const;
    void imprimir_resumen_disparo(bool halt) const;
};

void DemoStriker::conectar() {
    dut.clk(reloj);
    dut.reset(reset);
    dut.lanzar(lanzar);
    dut.entrada_x(in_x);
    dut.entrada_y(in_y);
    dut.entrada_potencia(in_p);
    dut.entrada_modo(in_modo);

    dut.resultado_x(res_x);
    dut.resultado_y(res_y);
    dut.resultado_tiempo(res_t);
    dut.resultado_potencia(res_p);
    dut.resultado_id(res_id);

    dut.pc_actual(dbg_pc);
    dut.ir_actual(dbg_ir);
    dut.bandera_cero(dbg_z);
    dut.bandera_acarreo(dbg_c);
    dut.ocupado(ocupado);
    dut.detenido(detenido);
    dut.error_instruccion(err_instr);
    dut.error_comunicacion(err_com);

    dut.req_valid(s_req_valid);
    for (int i = 0; i < 5; ++i) dut.req_byte[i](s_req_byte[i]);
    dut.resp_valid(s_resp_valid);
    dut.resp_indice(s_resp_indice);
    dut.resp_dato(s_resp_dato);
    for (int i = 0; i < 6; ++i) dut.resp_byte[i](s_resp_byte[i]);
    dut.solicitud_enviada(s_solicitud_enviada);
    dut.respuesta_lista(s_respuesta_lista);
    dut.reaction_ticks(s_ticks);

    portero.clk(reloj);
    portero.reset(reset);
    portero.req_valid(s_req_valid);
    portero.resp_valid(s_resp_valid);
    portero.resp_indice(s_resp_indice);
    portero.resp_dato(s_resp_dato);
}

void DemoStriker::avanzar(unsigned long ciclos) {
    for (unsigned long i = 0; i < ciclos; ++i) sc_start(10, SC_NS);
}

EtapaVisible DemoStriker::leer_if_id() const {
    return {dut.if_id_valido(), dut.if_id_instruccion(), dut.if_id_opcode()};
}

EtapaVisible DemoStriker::leer_id_ex() const {
    return {dut.id_ex_valido(), dut.id_ex_instruccion(), dut.id_ex_opcode()};
}

EtapaVisible DemoStriker::leer_ex_mem() const {
    return {dut.ex_mem_valido(), dut.ex_mem_instruccion(), dut.ex_mem_opcode()};
}

EtapaVisible DemoStriker::leer_mem_wb() const {
    return {dut.mem_wb_valido(), dut.mem_wb_instruccion(), dut.mem_wb_opcode()};
}

bool DemoStriker::hay_parada_en_pipeline() const {
    const std::array<EtapaVisible, 4> etapas =
        {leer_if_id(), leer_id_ex(), leer_ex_mem(), leer_mem_wb()};
    for (const EtapaVisible& etapa : etapas) {
        if (!etapa.valido) continue;
        const isa8::ControlSenales control = isa8::decodificar_control(etapa.opcode);
        if (control.es_halt || control.instruccion_invalida) return true;
    }
    return false;
}

EtapaVisible DemoStriker::leer_siguiente_if() const {
    if (detenido.read() || hay_parada_en_pipeline()) return {};
    const uint16_t palabra =
        static_cast<uint16_t>(dut.memoria_programa->contenido(dut.valor_pc()));
    return {true, palabra, isa8::codigo(palabra)};
}

CicloVisible DemoStriker::avanzar_observado() {
    const unsigned pc_antes = dut.valor_pc();
    const EtapaVisible id = leer_if_id();
    const EtapaVisible ex = leer_id_ex();
    const EtapaVisible mem = leer_ex_mem();
    const EtapaVisible wb = leer_mem_wb();

    avanzar();

    CicloVisible v;
    v.ciclo = dut.ciclos_ejecutados();
    v.pc = dut.valor_pc();
    v.etapa_if = leer_if_id();

    // IF representa la busqueda; ID/EX/MEM/WB trabajan con sus entradas previas.
    const isa8::ControlSenales control_ex = isa8::decodificar_control(ex.opcode);
    if (ex.valido && (control_ex.lee_memoria || control_ex.es_entrada) &&
        id.valido && v.etapa_if.valido && v.pc == pc_antes &&
        id.instruccion == v.etapa_if.instruccion) {
        v.etapa_if.retenida = true;
    }
    const isa8::ControlSenales control_id = isa8::decodificar_control(id.opcode);
    if (id.valido && control_id.es_salto && !v.etapa_if.valido) {
        const uint16_t palabra =
            static_cast<uint16_t>(dut.memoria_programa->contenido(pc_antes));
        v.etapa_if = {true, palabra, isa8::codigo(palabra), false, true};
    }

    v.etapa_id = id;
    v.etapa_ex = ex;
    v.etapa_mem = mem;
    v.etapa_wb = wb;
    v.z = dbg_z.read();
    v.c = dbg_c.read();
    for (unsigned i = 0; i < v.registros.size(); ++i) {
        v.registros[i] = dut.valor_registro(i);
    }
    return v;
}

bool DemoStriker::ejecutar_hasta_halt(unsigned long maximo, bool traza) {
    if (traza) imprimir_encabezado_traza();
    while (!detenido.read() && dut.ciclos_ejecutados() < maximo) {
        const CicloVisible v = avanzar_observado();
        if (traza) imprimir_ciclo(v, false);
    }
    return detenido.read();
}

void DemoStriker::preparar_lanzamiento(unsigned x, unsigned y, unsigned p,
                                       unsigned modo) {
    lanzar.write(false);
    reset.write(true);
    in_x.write(x & 0xFFu);
    in_y.write(y & 0xFFu);
    in_p.write(p & 0xFFu);
    in_modo.write(modo & 0xFFu);
    avanzar(2);
    reset.write(false);
    avanzar();
}

bool DemoStriker::lanzar_programa(unsigned x, unsigned y, unsigned p,
                                  unsigned modo) {
    preparar_lanzamiento(x, y, p, modo);
    lanzar.write(true);
    avanzar();
    lanzar.write(false);
    return ejecutar_hasta_halt(20000, false);
}

void DemoStriker::comenzar_asm(const std::vector<uint16_t>& palabras) {
    portero.habilitar(false);
    dut.memoria_datos->limpiar();
    dut.memoria_programa->cargar(palabras.data(), palabras.size());
    preparar_lanzamiento(0, 0, 0, 0);
    lanzar.write(true);
    avanzar();
    lanzar.write(false);
}

void DemoStriker::restaurar_programa() {
    dut.cargar_programa_predeterminado();
    portero.habilitar(true);
}

void DemoStriker::imprimir_registros() const {
    std::cout << "Registros:\n";
    for (unsigned fila = 0; fila < 2; ++fila) {
        std::cout << "  ";
        for (unsigned col = 0; col < 4; ++col) {
            const unsigned i = fila * 4 + col;
            std::cout << "R" << i << "=" << std::right << std::setw(3)
                      << std::setfill(' ') << std::dec << dut.valor_registro(i)
                      << "  ";
        }
        std::cout << "\n";
    }
}

void DemoStriker::imprimir_cpu(bool halt, bool con_ir) const {
    std::cout << "CPU: ciclos=" << dut.ciclos_ejecutados()
              << " PC=" << dut.valor_pc();
    if (con_ir) std::cout << " IR=0x" << a_hex(dut.valor_ir(), 4);
    std::cout << " Z=" << (dbg_z.read() ? 1 : 0)
              << " C=" << (dbg_c.read() ? 1 : 0)
              << " estado=" << (halt ? "HALT" : "pausa/limite") << "\n";
    if (err_instr.read()) std::cout << "Error: instruccion invalida.\n";
    if (err_com.read()) std::cout << "Error: comunicacion del buzon.\n";
}

void DemoStriker::imprimir_resumen_disparo(bool halt) const {
    std::cout << "Resultado: X=" << dut.valor_dato(RES_X)
              << " Y=" << dut.valor_dato(RES_Y)
              << " T=" << dut.valor_dato(RES_T)
              << " Pf=" << dut.valor_dato(RES_P) << "\n";
    imprimir_cpu(halt, false);
    imprimir_registros();
}

void DemoStriker::imprimir_memoria_no_nula() const {
    std::cout << "Memoria no nula:";
    unsigned contador = 0;
    for (unsigned dir = 0; dir < 256; ++dir) {
        const unsigned valor = dut.valor_dato(dir);
        if (valor == 0) continue;
        if (contador % 6 == 0) std::cout << "\n  ";
        std::cout << "[0x" << a_hex(dir, 2) << "]=" << valor << "  ";
        ++contador;
    }
    if (contador == 0) std::cout << " ninguna";
    std::cout << "\n";
}

void DemoStriker::imprimir_pipeline() const {
    std::cout << "Ciclo=" << dut.ciclos_ejecutados() << " PC=" << dut.valor_pc()
              << " Z=" << (dbg_z.read() ? 1 : 0)
              << " C=" << (dbg_c.read() ? 1 : 0) << "\n";
    imprimir_linea_etapa("IF", leer_siguiente_if());
    imprimir_linea_etapa("ID", leer_if_id());
    imprimir_linea_etapa("EX", leer_id_ex());
    imprimir_linea_etapa("MEM", leer_ex_mem());
    imprimir_linea_etapa("WB", leer_mem_wb());
    imprimir_registros();
}

void DemoStriker::disparo_manual() {
    titulo("Disparo manual");
    int x = 0, y = 0, p = 0;
    if (!leer_rango("X (0..255): ", 0, 255, x)) return;
    if (!leer_rango("Y (0..255): ", 0, 255, y)) return;
    if (!leer_rango("Potencia (0..255): ", 0, 255, p)) return;

    const uint8_t respuesta[6] = {0xB2, 0x01, 0x02, 0x03, 0x04, 0x05};
    portero.configurar(respuesta, 3, true);
    dut.cargar_programa_predeterminado();
    const bool halt = lanzar_programa(static_cast<unsigned>(x),
                                      static_cast<unsigned>(y),
                                      static_cast<unsigned>(p), 0);
    imprimir_resumen_disparo(halt);
}

void DemoStriker::disparo_automatico() {
    titulo("Disparo automatico aleatorio");
    std::uniform_int_distribution<unsigned> distribuir_x(0, 31);
    std::uniform_int_distribution<unsigned> distribuir_y(0, 15);
    std::uniform_int_distribution<unsigned> distribuir_potencia(1, 100);
    const unsigned x = distribuir_x(generador);
    const unsigned y = distribuir_y(generador);
    const unsigned potencia = distribuir_potencia(generador);
    std::cout << "Entrada generada: X=" << x << " Y=" << y
              << " Potencia=" << potencia << "\n";

    const uint8_t respuesta[6] = {0xB2, 0x11, 0x22, 0x33, 0x44, 0x55};
    portero.configurar(respuesta, 3, true);
    dut.cargar_programa_predeterminado();

    // La CPU calcula los valores generados; no usa la esquina fija del modo 1.
    const bool halt = lanzar_programa(x, y, potencia, 0);
    imprimir_resumen_disparo(halt);
}

bool DemoStriker::ejecutar_paso_a_paso() {
    std::cout << "Enter: ciclo | q: menu\n";
    imprimir_encabezado_traza();
    while (!detenido.read() && dut.ciclos_ejecutados() < MAX_CICLOS_ASM) {
        std::string orden;
        if (!leer_linea("> ", orden)) return detenido.read();
        if (orden == "q" || orden == "Q") return false;
        if (!orden.empty()) continue;
        imprimir_ciclo(avanzar_observado(), true);
    }
    return detenido.read();
}

bool DemoStriker::ejecutar_breakpoint() {
    std::cout << "Breakpoint: 1=ciclo, 2=PC\n";
    int tipo = 1;
    if (!leer_rango("Tipo: ", 1, 2, tipo)) return false;

    int objetivo = 0;
    if (tipo == 1) {
        if (!leer_rango("Ciclo: ", 0, static_cast<int>(MAX_CICLOS_ASM), objetivo)) {
            return false;
        }
    } else if (!leer_rango("PC (0..255): ", 0, 255, objetivo)) {
        return false;
    }

    while (!detenido.read() && dut.ciclos_ejecutados() < MAX_CICLOS_ASM) {
        if (tipo == 1 && dut.ciclos_ejecutados() >= static_cast<unsigned long>(objetivo)) {
            break;
        }
        if (tipo == 2 && dut.valor_pc() == static_cast<unsigned>(objetivo)) break;
        avanzar();
    }

    const bool alcanzado =
        (tipo == 1 && dut.ciclos_ejecutados() >= static_cast<unsigned long>(objetivo)) ||
        (tipo == 2 && dut.valor_pc() == static_cast<unsigned>(objetivo));
    if (!alcanzado) {
        std::cout << "Breakpoint no alcanzado.\n";
        return detenido.read();
    }

    titulo("Pipeline detenido");
    imprimir_pipeline();
    imprimir_memoria_no_nula();
    std::cout << "Enter: ciclo | q: menu\n";
    imprimir_encabezado_traza();

    while (!detenido.read() && dut.ciclos_ejecutados() < MAX_CICLOS_ASM) {
        std::string orden;
        if (!leer_linea("> ", orden)) return detenido.read();
        if (orden == "q" || orden == "Q") return false;
        if (!orden.empty()) continue;
        imprimir_ciclo(avanzar_observado(), true);
    }
    return detenido.read();
}

void DemoStriker::ejecutar_asm_interactivo() {
    titulo("Ejecutar archivo .asm");
    const std::vector<std::string> archivos = listar_asm();
    if (archivos.empty()) {
        std::cout << "No hay archivos en examples_asm/.\n";
        return;
    }
    for (size_t i = 0; i < archivos.size(); ++i) {
        std::cout << std::right << std::setw(2) << (i + 1) << ". "
                  << asm_striker::nombre_base(archivos[i]) << "\n";
    }

    int seleccion = 0;
    if (!leer_rango("Archivo (0=volver): ", 0,
                    static_cast<int>(archivos.size()), seleccion) || seleccion == 0) {
        return;
    }
    const std::string& ruta = archivos[static_cast<size_t>(seleccion - 1)];
    const asm_striker::ResultadoEnsamblado ens =
        asm_striker::ensamblar_archivo(ruta);
    if (!ens.ok) {
        std::cout << "Error: " << ens.error << "\n";
        return;
    }
    if (ens.palabras.empty() || ens.palabras.size() > 256) {
        std::cout << "El programa debe contener entre 1 y 256 instrucciones.\n";
        return;
    }

    std::cout << asm_striker::nombre_base(ruta) << ": " << ens.palabras.size()
              << " instrucciones\n";
    imprimir_palabras(ens.palabras);
    std::cout << "1. Traza completa\n2. Paso a paso\n3. Breakpoint\n0. Volver\n";
    int modo = 0;
    if (!leer_rango("Modo: ", 0, 3, modo) || modo == 0) return;

    comenzar_asm(ens.palabras);
    bool halt = false;
    if (modo == 1) halt = ejecutar_hasta_halt(MAX_CICLOS_ASM, true);
    if (modo == 2) halt = ejecutar_paso_a_paso();
    if (modo == 3) halt = ejecutar_breakpoint();

    imprimir_cpu(halt, true);
    imprimir_registros();
    imprimir_memoria_no_nula();
    restaurar_programa();
}

int DemoStriker::ejecutar_asm_argumento(const std::string& argumento) {
    const std::string ruta = resolver_ruta_asm(argumento);
    const asm_striker::ResultadoEnsamblado ens =
        asm_striker::ensamblar_archivo(ruta);
    if (!ens.ok) {
        std::cerr << "Error de ensamblado: " << ens.error << "\n";
        return 1;
    }
    if (ens.palabras.empty() || ens.palabras.size() > 256) {
        std::cerr << "El programa debe contener entre 1 y 256 instrucciones.\n";
        return 1;
    }

    std::cout << "Programa: " << asm_striker::nombre_base(ruta) << " ("
              << ens.palabras.size() << " instrucciones)\n";
    imprimir_palabras(ens.palabras);
    comenzar_asm(ens.palabras);
    const bool halt = ejecutar_hasta_halt(MAX_CICLOS_ASM, false);
    imprimir_cpu(halt, true);
    imprimir_registros();
    imprimir_memoria_no_nula();
    restaurar_programa();
    return (halt && !err_instr.read()) ? 0 : 1;
}

static void mostrar_menu() {
    std::cout << "\nSTRIKER-8\n"
              << "1. Disparo manual\n"
              << "2. Disparo automatico\n"
              << "3. Ejecutar archivo .asm (Pipeline + Breakpoint)\n"
              << "0. Salir\n";
}

int sc_main(int argc, char* argv[]) {
    if (argc > 2) {
        std::cerr << "Uso: ./demo_striker [archivo.asm]\n";
        return 2;
    }

    DemoStriker demo;
    demo.iniciar();
    if (argc == 2) return demo.ejecutar_asm_argumento(argv[1]);

    bool salir = false;
    while (!salir) {
        mostrar_menu();
        int opcion = -1;
        if (!leer_rango("Opcion: ", 0, 3, opcion)) break;
        if (opcion == 1) demo.disparo_manual();
        if (opcion == 2) demo.disparo_automatico();
        if (opcion == 3) demo.ejecutar_asm_interactivo();
        if (opcion == 0) salir = true;
    }
    return 0;
}
