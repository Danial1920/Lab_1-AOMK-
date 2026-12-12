#!/bin/sh
set -eu
cd "$(dirname "$0")"
build=AssemblyFiles/EcoOS/aarch64_gcc_13_2_1
make -B -C "Eco.MemoryManager1Lab/$build" "$@"
make -B -C "MySimpleEcoOS/$build" Pi3-64 "$@"
