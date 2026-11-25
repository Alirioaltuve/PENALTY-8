// ============================================================
// [ENSAMBLADOR] ensamblador_asm.h - .asm a palabras de 16 bits
// Dos pasadas: etiquetas y codificacion. Formatos R, I y J.
// ============================================================

#ifndef STRIKER_ENSAMBLADOR_ASM_H
#define STRIKER_ENSAMBLADOR_ASM_H

#include <cstdint>
#include <string>
#include <vector>

namespace asm_striker {

/// [ENSAMBLADOR] Resultado: ok, error con linea y palabras listas.
struct ResultadoEnsamblado {
    bool ok;
    std::string error;
    std::vector<uint16_t> palabras;
};

/// [ENSAMBLADOR] Ensambla un archivo .asm; no lanza excepciones.
ResultadoEnsamblado ensamblar_archivo(const std::string& ruta);

/// [ENSAMBLADOR] Nombre del archivo sin ruta, para las trazas.
std::string nombre_base(const std::string& ruta);

} // namespace asm_striker

#endif // STRIKER_ENSAMBLADOR_ASM_H