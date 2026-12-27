// example_mem.c (built with its main() renamed to example_mem_main) run
// end to end over the simulated bus; see example_runner.h.
#include "example_runner.h"

extern "C" int example_mem_main(void);

int main(int argc, char **argv) { example::run(argc, argv, &example_mem_main, false); }
