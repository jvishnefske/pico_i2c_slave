// example_mem_wire.cpp (built with its main() renamed to
// example_mem_wire_main) run end to end over the simulated bus; see
// example_runner.h.
#include "example_runner.h"

int example_mem_wire_main();

int main(int argc, char **argv) { example::run(argc, argv, &example_mem_wire_main, true); }
