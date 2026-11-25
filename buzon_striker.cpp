// ============================================================
// [MAILBOX] buzon_striker.cpp - REQ/ACK y reaction_ticks
// Puertos 0x10..0x25; respuesta en orden estricto 0..5.
// ============================================================

#include "buzon_striker.h"

// ---- [MAILBOX] Buzon interno de STRIKER-8 ----
// [MAILBOX] PuentePenalty8 lo traduce al bus st_* de GOALKEEPER-8.
void CommunicationMailbox::limpiar_estado() {
    for (int i = 0; i < 5; ++i) req[i] = 0;
    for (int i = 0; i < 6; ++i) resp[i] = 0;

    req_mask = 0;
    req_idx = 0;
    resp_idx = 0;
    resp_count = 0;

    busy_reg = false;
    pendiente = false;
    listo_reg = false;
    error_reg = false;

    ticks_congelados = false;
    ticks_reg = 0;
}

void CommunicationMailbox::procesar() {
    // ---- [MAILBOX] Reset sincrono activo alto ----
    if (reset.read()) {
        limpiar_estado();

        req_valid.write(false);
        for (int i = 0; i < 5; ++i) req_byte[i].write(0);
        for (int i = 0; i < 6; ++i) resp_byte[i].write(0);

        busy.write(false);
        resp_ready.write(false);
        error.write(false);
        reaction_ticks.write(0);
        dato_lectura.write(0);
        return;
    }

    // [MAILBOX] req_valid es un pulso de un ciclo; se baja aqui.
    req_valid.write(false);

    // ---- [MAILBOX] Contador reaction_ticks ----
    // [MAILBOX] Cuenta ciclos y se congela con el primer byte.
    if (pendiente && !ticks_congelados && ticks_reg < 0xFFFFu) {
        ++ticks_reg;
    }

    // ---- [MAILBOX] Escrituras de la CPU (0x10..0x25) ----
    if (escribe.read()) {
        const unsigned p = puerto.read().to_uint();
        const unsigned d = dato_escritura.read().to_uint() & 0xFFu;

        switch (p) {
            case 0x10: ///< [MAILBOX] REQ: arranca la transaccion
                if (d != 0) {
                    if (solicitud_completa()) {
                        // [MAILBOX] Peticion aceptada: nueva transaccion.
                        busy_reg = true;
                        pendiente = true;
                        listo_reg = false;
                        error_reg = false;
                        resp_count = 0;
                        for (int i = 0; i < 6; ++i) resp[i] = 0;

                        req_idx = 0;
                        resp_idx = 0;
                        ticks_reg = 0;
                        ticks_congelados = false;

                        // [MAILBOX] Un pulso req_valid con los 5 bytes.
                        req_valid.write(true);
                        for (int i = 0; i < 5; ++i) req_byte[i].write(req[i]);

                        busy.write(true);
                        resp_ready.write(false);
                        for (int i = 0; i < 6; ++i) resp_byte[i].write(0);
                        reaction_ticks.write(0);
                    } else {
                        // [MAILBOX] Faltan bytes de REQ: error de protocolo.
                        error_reg = true;
                    }
                }
                break;

            case 0x11: ///< [MAILBOX] ACK: confirma la respuesta
                if (d != 0) {
                    // [MAILBOX] ACK baja listo y conserva los 6 bytes.
                    listo_reg = false;
                    resp_ready.write(false);
                }
                break;

            case 0x13: ///< [MAILBOX] REQ_IDX: elige byte de peticion
                if (d < 5) req_idx = d;
                else error_reg = true;
                break;

            case 0x14: ///< [MAILBOX] REQ_DATA: escribe byte y marca mask
                if (req_idx < 5) {
                    req[req_idx] = static_cast<uint8_t>(d);
                    req_mask |= (1u << req_idx);
                } else {
                    error_reg = true;
                }
                break;

            case 0x15: ///< [MAILBOX] RESP_IDX: elige byte de respuesta
                if (d < 6) resp_idx = d;
                else error_reg = true;
                break;

            case 0x16: ///< [MAILBOX] RESP_DATA: solo lectura
            case 0x17: ///< [MAILBOX] TICKS_L: solo lectura
            case 0x18: ///< [MAILBOX] TICKS_H: solo lectura
                break;

            case 0x24: ///< [MAILBOX] CLEAR: limpia todo el buzon
                if (d != 0) {
                    limpiar_estado();
                    req_valid.write(false);
                    for (int i = 0; i < 5; ++i) req_byte[i].write(0);
                    for (int i = 0; i < 6; ++i) resp_byte[i].write(0);
                    busy.write(false);
                    resp_ready.write(false);
                    reaction_ticks.write(0);
                }
                break;

            default:
                if (p >= 0x19 && p <= 0x1D) {
                    const unsigned i = p - 0x19;
                    req[i] = static_cast<uint8_t>(d);
                    req_mask |= (1u << i);
                }
                // [MAILBOX] Respaldo 0x19..0x1D; el resto se ignora.
                break;
        }
    }

    // ---- [MAILBOX] Respuesta 0x1E..0x23 en orden 0..5 ----
    if (resp_valid.read()) {
        const unsigned j = resp_indice.read().to_uint();

        if (listo_reg && !pendiente) {
            // [MAILBOX] Respuesta ya completa: se ignora el byte.
        } else if (!pendiente || j >= 6 || j != resp_count) {
            // [MAILBOX] Indice u orden malo: error de protocolo.
            error_reg = true;
        } else {
            resp[j] = static_cast<uint8_t>(resp_dato.read().to_uint() & 0xFFu);
            resp_byte[j].write(resp[j]);

            if (resp_count == 0 && !ticks_congelados) {
                // [MAILBOX] Primer byte: se congela reaction_ticks.
                ticks_congelados = true;
            }

            ++resp_count;
            if (resp_count == 6) {
                listo_reg = true;
                busy_reg = false;
                pendiente = false;
            }
        }
    }

    // ---- [MAILBOX] Salidas de estado ----
    busy.write(busy_reg);
    resp_ready.write(listo_reg);
    error.write(error_reg);
    reaction_ticks.write(ticks_reg);
    dato_lectura.write(leer(puerto.read().to_uint()));
}

unsigned CommunicationMailbox::leer(unsigned p) const {
    switch (p) {
        case 0x10: ///< [MAILBOX] REQ: 1 si hay transaccion en curso
            return (busy_reg || pendiente) ? 1u : 0u;

        case 0x11: ///< [MAILBOX] ACK: 1 si la respuesta esta completa
            return listo_reg ? 1u : 0u;

        case 0x12: ///< [MAILBOX] STATE: busy, pendiente, listo, error
            return  (busy_reg  ? 0x01u : 0u) |
                    (pendiente ? 0x02u : 0u) |
                    (listo_reg ? 0x04u : 0u) |
                    (error_reg ? 0x08u : 0u);

        case 0x13: ///< [MAILBOX] REQ_IDX: indice de peticion
            return req_idx;

        case 0x14: ///< [MAILBOX] REQ_DATA: byte de peticion
            return (req_idx < 5) ? req[req_idx] : 0u;

        case 0x15: ///< [MAILBOX] RESP_IDX: indice de respuesta
            return resp_idx;

        case 0x16: ///< [MAILBOX] RESP_DATA: byte de respuesta
            return (resp_idx < 6) ? resp[resp_idx] : 0u;

        case 0x17: ///< [MAILBOX] TICKS_L: byte bajo de ticks
            return ticks_reg & 0xFFu;

        case 0x18: ///< [MAILBOX] TICKS_H: byte alto de ticks
            return (ticks_reg >> 8) & 0xFFu;

        case 0x24: ///< [MAILBOX] CLEAR: solo escritura, lee 0
            return 0u;

        case 0x25: ///< [MAILBOX] IRQ: 1 si hay respuesta lista
            return listo_reg ? 1u : 0u;

        default:
            if (p >= 0x19 && p <= 0x1D) return req[p - 0x19];
            if (p >= 0x1E && p <= 0x23) return resp[p - 0x1E];
            return 0u;
    }
}