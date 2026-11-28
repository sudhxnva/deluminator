.DEFAULT_GOAL := help

PIO ?= pio
PYTHON ?= python3
UV ?= uv
ARDUINO_CLI ?= arduino-cli
FQBN ?= esp32:esp32:XIAO_ESP32S3
SKETCH ?= IRBasic
PIO_ENV ?=
BENCH_ARGS ?= --wand-only --port 8766 --open

.PHONY: help build test test-python test-protocol test-core bench-compile deluminator-compile bench-dashboard

help:
	@printf '%s\n' \
		'make build            Compile the default PlatformIO environments' \
		'make build PIO_ENV=name Compile one PlatformIO environment' \
		'make test             Run host-side Python and C++ tests' \
		'make bench-compile    Compile SKETCH=IRBasic for FQBN=esp32:esp32:XIAO_ESP32S3' \
		'make deluminator-compile Compile bench/Deluminator for wand, C3 lamp and classic ESP32 lamp' \
		'make bench-dashboard Launch the XIAO wand dashboard'

build:
	"$(PIO)" run $(if $(PIO_ENV),-e "$(PIO_ENV)")

test: test-protocol test-core test-python

test-python:
	"$(PYTHON)" -m unittest discover -s tests -p 'test_*.py'

test-protocol:
	@set -eu; \
		test_dir=$$(mktemp -d); \
		trap 'rm -rf "$$test_dir"' EXIT; \
		$(CXX) $(CPPFLAGS) $(CXXFLAGS) -std=c++11 -Wall -Wextra -Werror -Iinclude tests/protocol.cpp -o "$$test_dir/protocol-test"; \
		"$$test_dir/protocol-test"

test-core:
	@set -eu; \
		test_dir=$$(mktemp -d); \
		trap 'rm -rf "$$test_dir"' EXIT; \
		$(CXX) $(CPPFLAGS) $(CXXFLAGS) -std=c++17 -Wall -Wextra -Werror -Ibench/Deluminator/src tests/deluminator/*.cpp -o "$$test_dir/core-test"; \
		"$$test_dir/core-test"

deluminator-compile:
	"$(ARDUINO_CLI)" compile --fqbn esp32:esp32:XIAO_ESP32S3 bench/Deluminator
	"$(ARDUINO_CLI)" compile --fqbn esp32:esp32:esp32c3:CDCOnBoot=cdc bench/Deluminator
	"$(ARDUINO_CLI)" compile --fqbn esp32:esp32:esp32 bench/Deluminator

bench-compile:
	"$(ARDUINO_CLI)" compile --fqbn "$(FQBN)" "bench/$(SKETCH)"

bench-dashboard:
	"$(UV)" run --no-project --with pyserial python -m scripts.ir_dashboard $(BENCH_ARGS)
