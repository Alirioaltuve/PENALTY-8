// ============================================================
// [ENSAMBLADOR] ensamblador_asm.cpp - dos pasadas sobre el .asm
// Pasada 1: direccion de cada etiqueta. Pasada 2: codificacion.
// ============================================================

#include "ensamblador_asm.h"
#include "isa_risc.h"

#include <cctype>
#include <cerrno>
#include <cstdlib>
#include <fstream>
#include <map>
#include <sstream>

namespace asm_striker {

// ---- [ENSAMBLADOR] Una linea ya separada en etiqueta, mnem y operandos ----
struct LineaParseada {
    unsigned num_linea;
    std::string etiqueta;
    std::string mnem;
    std::vector<std::string> ops;
};

// [ENSAMBLADOR] Quita espacios por los dos extremos.
static std::string recortar(const std::string& s) {
    size_t ini = 0;
    while (ini < s.size() && std::isspace(static_cast<unsigned char>(s[ini]))) {
        ++ini;
    }
    size_t fin = s.size();
    while (fin > ini && std::isspace(static_cast<unsigned char>(s[fin - 1]))) {
        --fin;
    }
    return s.substr(ini, fin - ini);
}

static std::string a_mayusculas(std::string s) {
    for (size_t i = 0; i < s.size(); ++i) {
        s[i] = static_cast<char>(std::toupper(static_cast<unsigned char>(s[i])));
    }
    return s;
}

// [ENSAMBLADOR] Acepta R0..R7, sin distinguir mayusculas.
static bool parsear_registro(const std::string& tok, unsigned& reg) {
    std::string t = a_mayusculas(recortar(tok));
    if (t.size() == 2 && t[0] == 'R' && t[1] >= '0' && t[1] <= '7') {
        reg = static_cast<unsigned>(t[1] - '0');
        return true;
    }
    return false;
}

// [ENSAMBLADOR] Acepta decimal o hex 0x..; rechaza basura al final.
static bool parsear_numero(const std::string& tok, unsigned& val) {
    std::string t = recortar(tok);
    if (t.empty()) return false;
    char* fin = nullptr;
    errno = 0;
    unsigned long n = std::strtoul(t.c_str(), &fin, 0);
    if (errno != 0 || fin == t.c_str() || *fin != '\0') return false;
    val = static_cast<unsigned>(n);
    return true;
}

// [ENSAMBLADOR] Separa por comas y descarta operandos vacios.
static std::vector<std::string> separar_operandos(const std::string& resto) {
    std::vector<std::string> ops;
    std::stringstream ss(resto);
    std::string item;
    while (std::getline(ss, item, ',')) {
        std::string limpio = recortar(item);
        if (!limpio.empty()) ops.push_back(limpio);
    }
    return ops;
}

// ---- ~[ENSAMBLADOR] Lectura, dos pasadas y codificacion ----
ResultadoEnsamblado ensamblar_archivo(const std::string& ruta) {
    ResultadoEnsamblado res;
    res.ok = false;

    std::ifstream archivo(ruta.c_str());
    if (!archivo) {
        res.error = "No se pudo abrir el archivo: " + ruta;
        return res;
    }

    std::string linea;
    unsigned num_linea = 0;
    std::vector<LineaParseada> lineas_parseadas;

    while (std::getline(archivo, linea)) {
        ++num_linea;

        // [ENSAMBLADOR] Comentarios ';' y '#' hasta el final de la linea.
        size_t pos_pycom = linea.find(';');
        if (pos_pycom != std::string::npos) linea = linea.substr(0, pos_pycom);
        size_t pos_alm = linea.find('#');
        if (pos_alm != std::string::npos) linea = linea.substr(0, pos_alm);

        std::string limpia = recortar(linea);
        if (limpia.empty()) continue;

        LineaParseada lp;
        lp.num_linea = num_linea;

        size_t pos_dos_puntos = limpia.find(':');
        std::string cuerpo = limpia;
        if (pos_dos_puntos != std::string::npos) {
            std::string posible_etq = recortar(limpia.substr(0, pos_dos_puntos));
            if (!posible_etq.empty() && posible_etq.find_first_of(" \t") == std::string::npos) {
                lp.etiqueta = posible_etq;
                cuerpo = recortar(limpia.substr(pos_dos_puntos + 1));
            }
        }

        if (!cuerpo.empty()) {
            std::istringstream iss(cuerpo);
            std::string mnem;
            iss >> mnem;
            lp.mnem = a_mayusculas(mnem);

            std::string resto;
            std::getline(iss, resto);
            lp.ops = separar_operandos(resto);
        }

        lineas_parseadas.push_back(lp);
    }

    // ---- [ENSAMBLADOR] Pasada 1: anota la direccion de cada etiqueta ----
    std::map<std::string, unsigned> etiquetas;
    unsigned dir_actual = 0;
    for (size_t i = 0; i < lineas_parseadas.size(); ++i) {
        const LineaParseada& lp = lineas_parseadas[i];
        if (!lp.etiqueta.empty()) {
            if (etiquetas.count(lp.etiqueta)) {
                res.error = "Linea " + std::to_string(lp.num_linea) +
                            ": etiqueta duplicada '" + lp.etiqueta + "'";
                return res;
            }
            etiquetas[lp.etiqueta] = dir_actual;
        }
        if (!lp.mnem.empty()) ++dir_actual;
    }

    // ---- [ENSAMBLADOR] Pasada 2: ya estan todas las etiquetas ----
    for (size_t i = 0; i < lineas_parseadas.size(); ++i) {
        const LineaParseada& lp = lineas_parseadas[i];
        if (lp.mnem.empty()) continue;

        const std::string& mnem = lp.mnem;
        const std::vector<std::string>& ops = lp.ops;
        unsigned a = 0, b = 0, c = 0;
        uint16_t palabra = 0;

        if (mnem == "NOP") {
            if (!ops.empty()) {
                res.error = "Linea " + std::to_string(lp.num_linea) + ": NOP no acepta operandos";
                return res;
            }
            palabra = isa8::codificar_j(isa8::OP_NOP, 0);
        } else if (mnem == "HALT") {
            if (!ops.empty()) {
                res.error = "Linea " + std::to_string(lp.num_linea) + ": HALT no acepta operandos";
                return res;
            }
            palabra = isa8::codificar_j(isa8::OP_HALT, 0);
        } else if (mnem == "MOV") {
            if (ops.size() != 2 || !parsear_registro(ops[0], a) || !parsear_registro(ops[1], b)) {
                res.error = "Linea " + std::to_string(lp.num_linea) + ": sintaxis esperada MOV Rd, Rs1";
                return res;
            }
            palabra = isa8::codificar_r(isa8::OP_MOV, a, b, 0);
        } else if (mnem == "ADD" || mnem == "SUB" || mnem == "AND" || mnem == "OR" || mnem == "CMP") {
            if (ops.size() != 3 || !parsear_registro(ops[0], a) ||
                !parsear_registro(ops[1], b) || !parsear_registro(ops[2], c)) {
                res.error = "Linea " + std::to_string(lp.num_linea) + ": sintaxis esperada " + mnem + " Rd, Rs1, Rs2";
                return res;
            }
            unsigned op_code = isa8::OP_ADD;
            if (mnem == "SUB") op_code = isa8::OP_SUB;
            else if (mnem == "AND") op_code = isa8::OP_AND;
            else if (mnem == "OR") op_code = isa8::OP_OR;
            else if (mnem == "CMP") op_code = isa8::OP_CMP;
            palabra = isa8::codificar_r(op_code, a, b, c);
        } else if (mnem == "LDI" || mnem == "LD" || mnem == "ST" || mnem == "IN" || mnem == "OUT") {
            if (ops.size() != 2 || !parsear_registro(ops[0], a) || !parsear_numero(ops[1], b)) {
                res.error = "Linea " + std::to_string(lp.num_linea) + ": sintaxis esperada " + mnem + " R, imm8/dir8/puerto8";
                return res;
            }
            unsigned op_code = isa8::OP_LDI;
            if (mnem == "LD") op_code = isa8::OP_LD;
            else if (mnem == "ST") op_code = isa8::OP_ST;
            else if (mnem == "IN") op_code = isa8::OP_IN;
            else if (mnem == "OUT") op_code = isa8::OP_OUT;
            palabra = isa8::codificar_i(op_code, a, b);
        } else if   (mnem == "JMP" || mnem == "JEQ" || mnem == "JNE" ||
                    mnem == "JGE" || mnem == "JLT" || mnem == "JGT" || mnem == "JLE") {
            if (ops.size() != 1) {
                res.error = "Linea " + std::to_string(lp.num_linea) + ": sintaxis esperada " + mnem + " etiqueta|dir8";
                return res;
            }
            std::string dest = recortar(ops[0]);
            if (etiquetas.count(dest)) {
                a = etiquetas[dest];
            } else if (!parsear_numero(dest, a)) {
                res.error = "Linea " + std::to_string(lp.num_linea) + ": destino desconocido '" + dest + "'";
                return res;
            }
            unsigned op_code = isa8::OP_JMP;
            if (mnem == "JEQ") op_code = isa8::OP_JEQ;
            else if (mnem == "JNE") op_code = isa8::OP_JNE;
            else if (mnem == "JGE") op_code = isa8::OP_JGE;
            else if (mnem == "JLT") op_code = isa8::OP_JLT;
            else if (mnem == "JGT") op_code = isa8::OP_JGT;
            else if (mnem == "JLE") op_code = isa8::OP_JLE;
            palabra = isa8::codificar_j(op_code, a);
        } else {
            res.error = "Linea " + std::to_string(lp.num_linea) + ": instruccion desconocida '" + mnem + "'";
            return res;
        }

        res.palabras.push_back(palabra);
    }

    res.ok = true;
    return res;
}

// [ENSAMBLADOR] Nombre del archivo sin ruta, para las trazas.
std::string nombre_base(const std::string& ruta) {
    size_t p = ruta.find_last_of("/\\");
    return (p == std::string::npos) ? ruta : ruta.substr(p + 1);
}

} // namespace asm_striker