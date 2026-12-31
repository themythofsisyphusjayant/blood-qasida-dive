BLOOD  ?= blood
QASIDA ?= qasida
BUILD  := build
VER    := 0.8.0

.PHONY: all check test lint build-qasida build-blood build-ui build-helpers deb verify clean

all: build-qasida build-blood build-ui build-helpers

build-qasida:
	@mkdir -p $(BUILD)
	$(QASIDA) build qasida_core/main.fg -o $(BUILD)/qasida_core

build-blood:
	@mkdir -p $(BUILD)
	$(BLOOD) build dive_agent.main -o $(BUILD)/dive_agent

build-ui:
	@mkdir -p $(BUILD)
	$(BLOOD) build dive_ui.main -o $(BUILD)/dive_ui

build-helpers:
	@mkdir -p $(BUILD)
	gcc -O2 -Wall native/dive_grab.c -o $(BUILD)/dive_grab -lX11 -lXext
	gcc -O2 -Wall native/dive_a11y.c -o $(BUILD)/dive_a11y $$(pkg-config --cflags --libs atspi-2 gobject-2.0 glib-2.0)

deb: all
	chmod +x packaging/build-deb.sh
	./packaging/build-deb.sh $(VER)

check:
	$(QASIDA) check qasida_core/main.fg --dump-capabilities --dump-effects
	$(BLOOD) check

test:
	$(QASIDA) run qasida_core/main.fg -- selftest
	$(BLOOD) test

lint:
	$(BLOOD) lint

verify: all
	chmod +x scripts/verify.sh scripts/voice_stream.sh packaging/build-deb.sh
	./scripts/verify.sh

clean:
	rm -rf $(BUILD) dist
