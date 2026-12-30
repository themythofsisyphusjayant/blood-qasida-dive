BLOOD  ?= blood
QASIDA ?= qasida
BUILD  := build

.PHONY: all check test lint build-qasida build-blood verify clean

all: build-qasida build-blood

build-qasida:
	@mkdir -p $(BUILD)
	$(QASIDA) build qasida_core/main.fg -o $(BUILD)/qasida_core

build-blood:
	@mkdir -p $(BUILD)
	$(BLOOD) build dive_agent.main -o $(BUILD)/dive_agent

check:
	$(QASIDA) check qasida_core/main.fg --dump-capabilities --dump-effects
	$(BLOOD) check

test:
	$(QASIDA) run qasida_core/main.fg -- selftest
	$(BLOOD) test

lint:
	$(BLOOD) lint

verify: all
	chmod +x scripts/verify.sh scripts/voice_stream.sh
	./scripts/verify.sh

clean:
	rm -rf $(BUILD)
