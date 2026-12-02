# STRIKER-8: un unico ejecutable para la demo y archivos .asm
#   make                  compila demo_striker
#   make run / make demo  abre el menu interactivo
#   make asm ASM=x.asm    ensambla y ejecuta un archivo

CXX        ?= g++
PKG_CONFIG ?= pkg-config

DEMO      := demo_striker
FUENTES   := cpu_striker.cpp alu8.cpp unidad_control.cpp \
             banco_registros.cpp memorias.cpp buzon_striker.cpp \
             ensamblador_asm.cpp demo_striker.cpp
CABECERAS := $(wildcard *.h)
ASM       ?= programa.asm

SYSTEMC_CFLAGS := $(shell $(PKG_CONFIG) --cflags systemc 2>/dev/null)
SYSTEMC_LIBS   := $(shell $(PKG_CONFIG) --libs systemc 2>/dev/null)
ifeq ($(strip $(SYSTEMC_LIBS)),)
  SYSTEMC_LIBS := -lsystemc -lpthread
endif

CXXFLAGS := -std=c++17 -O2 -Wall -Wextra $(SYSTEMC_CFLAGS)

all: $(DEMO)

$(DEMO): $(FUENTES) $(CABECERAS)
	$(CXX) $(CXXFLAGS) $(FUENTES) -o $@ $(SYSTEMC_LIBS)

run: $(DEMO)
	./$(DEMO)

demo: run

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
