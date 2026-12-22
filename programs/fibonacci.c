// Works out the 20th Fibonacci number and exits with its low 8 bits:
// 6765 & 0xFF = 109.
//
//   cmake --build --preset dev --target run_fibonacci
//
// Until there's a linker setup (start.s + link.ld) and stores/jal/jalr/lui/
// auipc work, programs here have to be a single _start function with no calls,
// globals or arrays. build_program.sh reports it if one needs a linker.

// Linux-style exit: the code goes in a0, 93 (exit) in a7, then ecall.
__attribute__((always_inline, noreturn)) static inline void exit_with(unsigned code) {
    register unsigned a0 __asm__("a0") = code;
    register unsigned a7 __asm__("a7") = 93;
    __asm__ volatile("ecall" : : "r"(a0), "r"(a7));
    __builtin_unreachable();
}

__attribute__((noreturn)) void _start(void) {
    unsigned n = 20;
    // Hides n's value from the compiler, which would otherwise work out the
    // whole answer itself and leave no loop to run.
    __asm__ volatile("" : "+r"(n));

    unsigned a = 0;
    unsigned b = 1;
    while (n-- > 0) {
        unsigned next = a + b;
        a = b;
        b = next;
    }
    exit_with(a & 0xFF);
}
