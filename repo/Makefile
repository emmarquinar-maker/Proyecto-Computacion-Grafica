.PHONY: all Release clean
all: Release

Release:
	cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
	cmake --build build

clean:
	cmake -E rm -rf build
