// ============================================================
// [REGISTROS] banco_registros.cpp - escritura en flanco
// ============================================================

#include "banco_registros.h"

// ---- [REGISTROS] Banco de 8 registros de 8 bits ----
// [REGISTROS] Escritura en flanco y lectura combinacional.
void BancoRegistros::escribir() {
    if (escritura.read()) {
        registros[direccion_escritura.read().to_uint()] = dato_escritura.read();
    }
}