.PHONY: configure build test install

configure:
	cmake -S . -B build

build: configure
	cmake --build build

test: build
	ctest --test-dir build --output-on-failure

install: build
	cmake --install build
