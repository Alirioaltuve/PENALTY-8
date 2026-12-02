# ============================================================
# [BUILD] Makefile - compila demo_striker y ejecuta ejemplos .asm
#   make                  compila demo_striker
#   make run / make demo  abre el menu interactivo
#   make asm ASM=x.asm    ensambla y ejecuta un archivo
# ============================================================

# [BUILD] Herramientas y nombres de salida
CXX        ?= g++
PKG_CONFIG ?= pkg-config

DEMO      := demo_striker
FUENTES   := cpu_striker.cpp alu8.cpp unidad_control.cpp \
             banco_registros.cpp memorias.cpp buzon_striker.cpp \
             ensamblador_asm.cpp demo_striker.cpp
# [BUILD] Fuentes del computador y programa de ejemplo por defecto
CABECERAS := $(wildcard *.h)
ASM       ?= examples_asm/suma.asm

# [BUILD] SystemC desde pkg-config, con respaldo en -lsystemc
SYSTEMC_CFLAGS := $(shell $(PKG_CONFIG) --cflags systemc 2>/dev/null)
SYSTEMC_LIBS   := $(shell $(PKG_CONFIG) --libs systemc 2>/dev/null)
ifeq ($(strip $(SYSTEMC_LIBS)),)
  SYSTEMC_LIBS := -lsystemc -lpthread
endif

# [BUILD] C++17 con todos los avisos activados
CXXFLAGS := -std=c++17 -O2 -Wall -Wextra $(SYSTEMC_CFLAGS)

# [BUILD] Reglas principales
all: $(DEMO)

$(DEMO): $(FUENTES) $(CABECERAS)
	$(CXX) $(CXXFLAGS) $(FUENTES) -o $@ $(SYSTEMC_LIBS)

run: $(DEMO)
	./$(DEMO)

demo: run

# [ASM] Acepta ruta completa o nombre dentro de examples_asm/
asm: $(DEMO)
	@if echo "$(ASM)" | grep -q "/"; then \
		./$(DEMO) "$(ASM)"; \
	else \
		if [ -f "examples_asm/$(ASM)" ]; then \
			./$(DEMO) "examples_asm/$(ASM)"; \
		else \
			./$(DEMO) "$(ASM)"; \
		fi; \
	fi

clean:
	-$(RM) $(DEMO)

.PHONY: all run demo asm clean
